// The pedal's rig: the PBR GLB lit in three.js as the V03-final master is lit in Blender. Nothing here is pre-rendered.
// (an earlier project's accepted configuration, re-derived from FRACTURE's own master: its HDRI, its area lights as cards in
// a PMREM studio, the key softbox as shadow-casting spot lights, local reflection probes above each control, Khronos
// PBR Neutral.) the private P3 GLB recovery record has the measurements behind every value.
// One module for the plug-in's editor (scene.js) and the QA harness (tools/glb/harness/viewer.js): the caller owns the
// camera and decides when to draw; this owns the renderer, the scene, the lights, the materials and the LEDs.
import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { HDRLoader } from 'three/examples/jsm/loaders/HDRLoader.js';

// urls: { glb, hdri, plateLight, groundAO }; plateLight and groundAO may be null (none), but one that is named must load.
// look: overrides of the look values below. Call rig.lookdev() once before the first frame (and again to change a value).
export async function createRig({ canvas, urls, look: overrides = {}, mode, noProbe = [], antialias = true, preserveDrawingBuffer = false }) {
  const t0 = performance.now(), rig = { bypass: true };
  // The V03-final master's studio, as Blender has it (metres, XYZ Euler radians, watts): work/master_inventory.json.
  const MASTER = {
    ground: { albedo: [0.23455, 0.2462, 0.26225], roughness: 0.72, z: -0.001 },
    lights: {
      key: { loc: [-0.192, -0.096, 0.3636], rot: [0.55581, 0, -1.10715], size: [0.16, 0.32], watts: 2.304 },
      fill: { loc: [0.272, 0.08, 0.2676], rot: [0.84894, 0, 1.85685], size: [0.192, 0.384], watts: 0.256 },
      scrim: { loc: [-0.03, 0.14, 0.42], rot: [0.35604, 0, -2.9305], size: [0.45, 0.65], watts: 0.35 },
      rear: { loc: [-0.064, 0.368, 0.1316], rot: [1.29924, 0, -2.9694], size: [0.256, 0.108], watts: 0.768 },
    },
  };
  // Look values. Cards: a gain on the master light's own radiance. The key softbox is split by lobe: reflections see the
  // whole card in the environment; its diffuse light comes from shadow-casting spot lights at the softbox's place.
  const look = {
    exposure: 2 ** -0.4,            // the master's view: Khronos PBR Neutral at -0.4 EV
    world: 0.4, worldTurn: -90,     // the master's HDRI strength; its Mapping rotation of +90 deg about Z turns the lookup, so the
                                    // world itself turns -90 deg (confirmed on the mirror ball: +90, 0 and 180 put the softboxes elsewhere)
    key: 1, fill: 1, scrim: 1, rear: 1,
    keyDirect: 1,                   // gain on the key's direct (diffuse) light, watts / pi candela: the softbox seen from the pedal
    spotAngle: 60, spotPenumbra: 0.6,
    keyGrid: [2, 3],                // the key softbox sampled by this many spot lights (soft shadows, area highlights)
    keyRooks: 1,                    // 1 = the same number of lights, each at its own place along both sides of the softbox
                                    // (six steps of a sixth across a shadow's edge where the grid gives three or two of a half or a third)
    groundShadowRadius: 3,          // the ground's shadow filter, x shadowRadius: its shadows fall from 34 mm, the plate's from a knob's 15 mm
    shadowTaps: 8,                  // samples of each shadow map per pixel (three.js: 5), over shadowRadius texels; read at load only.
                                    // Phase C: 16 (the Gate 4 reference) and 8 differ in 0.012 % of the front view's pixels
    shadowFocus: 0.45,
    dirFill: 0,                     // B3 had 0.06; here the fill softbox is whole in the environment
    ground: 0.8,                    // the ground's radiance in the reflections, x its albedo
    envY: 0.05,                     // where the studio environment is captured from (m above the ground)
    probes: 1, probeSize: 128, probeLift: 0.002,
    probePassRelease: 1,            // 0 = three.js keeps each probe camera's transmission target (A/B)
    probeMerge: 0,                  // m: controls whose centres lie within this of a group's share one probe (0 = one each)
    probeGlass: 1,                  // 0 = the display glass and LED lenses are hidden from the probes (no transmission pass per probe face)
    leanShadowMaps: 1,              // 0 = three.js's own shadow-map targets (A/B)
    fillShadowMap: 2048,            // the fill light's shadow map, px (the key's six are shadowMap)
    shadowRadius: 5, shadowMap: 2048,   // radius in texels of a 2048 px map (0.2 mm on the plate), kept in mm at other map sizes. Fitted on the key-only view against Cycles' (cycles_light_split.py):
                                    // 3 to 8 score alike on the plate, 14 bleeds the knobs' shadows; the ground takes 3 x this
    shadowNormalBias: 0.00012, shadowBias: -0.00002,   // metres along the normal / depth units
    showGround: 1,
    turnedNormal: 6,                // gain on the footswitch cap's baked normal map. Fitted by eye: its scratches are narrower than
                                    // a texel (17 um at 4096), so the bake averages their slopes away and at 1 none shows
    groundAO: 1,                    // strength of the ground's baked occlusion by the pedal (bake_ground_ao.py)
    ledDie: 27, ledGlass: 0,        // B3: the master's die emission 9 x 3. The master's coloured lenses do not emit
    ledCup: 4,                      // the reflector lit by its die: a rasteriser has no bounce, so it emits. The same for every state
                                    // (fitted: at 4 the lit core has the pale mint, salmon and pink of the master's coloured states)
    ledCavity: 0.03,                // what comes back through the lens beside the reflector: the lens body sits in an unlit hole
    ledCore: 0.8,                   // the lit part of the reflector, as a share of its radius (fitted: the master's core is 3.0 mm)
    aniso: 1,                       // gain on every exported anisotropy strength
    spunTaps: 64,                   // environment samples along the stretched roughness (spun and turned metal); 0 = stock three.js
    spunGrooves: 30000,             // turned grooves per metre of radius (0.033 mm pitch): see patchSpun
    hardwareAniso: 0,               // the turned hardware's anisotropy (materials PBR_Hardware_Axxx): 0 = isotropic (the gate: the trial did not bring
                                    // the toggles nearer the master, record section 11), 1 = about the part's shaft, 2 = three.js's own from the exported tangents. Read at load
    spunRadialT: 0,                 // 1 = stretch the roughness across the brushing instead (A/B)
    linear: 0,                      // 1 = no tone curve (sRGB of radiance x exposure): what cycles_light_split.py renders
    keyShadow: 1,                   // 0 = the key's lights cast no shadow (A/B)
    plateLight: 1,                  // 1 = the plate's occlusion is the lesser of its baked one and plate_light.png (bake_ground_ao.py plate)
    backShadows: 1,                 // 1 = shadow maps hold the faces turned away from the light (see lookdev)
    enclosed: 0.3,                  // the top and the enclosure: a texel whose baked occlusion is under this gets no key light either
                                    // (none under 0.3 of it). The shadow maps' filter (1 mm) is wider than the slot round a nav key's
                                    // cap (0.4 mm). Measured on the plate: 0.07 to 0.10 in that slot, 0.64 beside a trim or a knob,
                                    // 0.90 in the open. The baked map alone: with the plate's light map the rule also ate the key's
                                    // penumbra beside knobs and trims. 0 = off. Read at load
    metalOcclusion: 0.5,            // the toggles' and jacks' PBR_Hardware (METAL_FIX): reflections are held back only where the baked
                                    // occlusion is under this. three.js dims a mirror by the share of sky its texel sees, whichever way
                                    // it reflects: a washer under its nut (0.5) lost half of a reflection Cycles shows whole. A bore
                                    // (under 0.1) stays dark. 0 = three.js's own. 0.5 is one setting, not a fit: with it the input
                                    // jack's nut face and rim read 58.7 and 72.1 (Cycles 57.4 and 71.5; 47.3 and 60.7 without), its
                                    // bore wall 21.8 (Cycles 2.4; 12.3 without). Read at load
    transmissionScale: 1,           // the resolution of three.js's transmission pass (LED lenses, display glass), x the frame's
    ...overrides,
  };

  const TO_GLTF = new THREE.Matrix4().set(1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1);
  const fromBlender = ([x, y, z]) => new THREE.Vector3(x, z, -y);
  // Measured in Cycles on a mirror ball (tools/glb/cycles_studio_probe.py): the key reads 14.33, the rear 8.85.
  const radiance = (l) => l.watts / (Math.PI * l.size[0] * l.size[1]);

  const renderer = new THREE.WebGLRenderer({ canvas, antialias, preserveDrawingBuffer });
  renderer.toneMapping = THREE.NeutralToneMapping;
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFShadowMap;
  renderer.shadowMap.autoUpdate = false;
  if (look.shadowTaps !== 5) {
    const five = /shadow = \(\s*texture\( shadowMap[\s\S]*?\) \* 0\.2;/, chunk = THREE.ShaderChunk.shadowmap_pars_fragment;
    if (!five.test(chunk)) throw Error('three.js shadow filter changed: shadowTaps needs a new patch');
    THREE.ShaderChunk.shadowmap_pars_fragment = chunk.replace(five, `shadow = 0.0;
      for ( int i = 0; i < ${look.shadowTaps}; i ++ ) shadow += texture( shadowMap, vec3( shadowCoord.xy + vogelDiskSample( i, ${look.shadowTaps}, phi ) * radius, shadowCoord.z ) );
      shadow /= ${look.shadowTaps}.0;`);
  }
  const scene = new THREE.Scene();
  scene.background = new THREE.Color(0x101112);

  const ROOKS = { 6: [2, 5, 1, 4, 0, 3], 8: [0, 3, 6, 1, 4, 7, 2, 5] };      // one light per row and per column of the softbox
  const cardMatrix = (l) => TO_GLTF.clone().multiply(new THREE.Matrix4().makeRotationFromEuler(new THREE.Euler(...l.rot, 'ZYX')));   // Blender XYZ Euler
  let keySpots = [];
  // three.js gives every shadow map an RGBA colour buffer that nothing reads (16 MB at 2048 px, seven lights). This
  // makes the same map it would (WebGLShadowMap, PCF), with one 8-bit channel there instead: 12 MB less each.
  const leanShadowMap = (light, size) => {
    if (!look.leanShadowMaps || !light.castShadow) return;
    const map = new THREE.WebGLRenderTarget(size, size, { format: THREE.RedFormat }), depth = new THREE.DepthTexture(size, size, THREE.UnsignedIntType);
    Object.assign(depth, { format: THREE.DepthFormat, compareFunction: THREE.LessEqualCompare, minFilter: THREE.LinearFilter, magFilter: THREE.LinearFilter });
    map.depthTexture = depth; light.shadow.map = map; light.shadow.camera.updateProjectionMatrix();
  };
  // The key softbox as nx x ny spot lights spread over its rectangle: together they shade like the area light (soft
  // shadow edges, a highlight the size of the softbox) where one spot gave hard shadows and a pin highlight.
  function buildKey() {
    for (const s of keySpots) { scene.remove(s, s.target); s.shadow.map?.dispose(); s.dispose(); }
    const l = MASTER.lights.key, [nx, ny] = look.keyGrid, m = cardMatrix(l), centre = fromBlender(l.loc);
    const candela = look.keyDirect * l.watts / Math.PI;      // radiance x area
    keySpots = [];
    const n = nx * ny, rooks = look.keyRooks && ROOKS[n];
    for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) {
      const k = i * ny + j, [u, v] = rooks ? [(rooks[k] + 0.5) / n, (k + 0.5) / n] : [(i + 0.5) / nx, (j + 0.5) / ny];
      const s = new THREE.SpotLight(0xffffff, candela / (nx * ny), 0, THREE.MathUtils.degToRad(look.spotAngle), look.spotPenumbra, 2);
      s.position.set((u - 0.5) * l.size[0], (v - 0.5) * l.size[1], 0).applyMatrix4(m).add(centre);
      s.target.position.set(0, 0.02, 0);
      s.castShadow = candela > 0 && !!look.keyShadow; s.shadow.mapSize.set(look.shadowMap, look.shadowMap); s.shadow.radius = look.shadowRadius * look.shadowMap / 2048;
      s.shadow.focus = look.shadowFocus; Object.assign(s.shadow.camera, { near: 0.05, far: 1.5 });
      // With look.backShadows no lit face is in a shadow map and these do nothing visible (0 / 0 gives the same picture).
      // Without it the lit faces shadow themselves (a hatch that took 15 % of the key's light from the open plate), and
      // a bias that hides it (0.0006 / -0.0002) also flattens the 0.18 mm paisley relief.
      s.shadow.normalBias = look.shadowNormalBias; s.shadow.bias = look.shadowBias;
      leanShadowMap(s, look.shadowMap);
      scene.add(s, s.target); keySpots.push(s);
    }
  }
  const dirFill = new THREE.DirectionalLight(0xffffff, 0);
  dirFill.position.copy(fromBlender(MASTER.lights.fill.loc));
  dirFill.castShadow = true; dirFill.shadow.mapSize.set(look.fillShadowMap, look.fillShadowMap);
  Object.assign(dirFill.shadow.camera, { left: -0.12, right: 0.12, bottom: -0.12, top: 0.12, near: 0.05, far: 1.2 });
  dirFill.shadow.normalBias = 0.00012; dirFill.shadow.bias = -0.00002;
  leanShadowMap(dirFill, look.fillShadowMap);
  scene.add(dirFill);

  const ground = new THREE.Mesh(new THREE.PlaneGeometry(2, 2),
    new THREE.MeshStandardMaterial({ color: new THREE.Color(...MASTER.ground.albedo), roughness: MASTER.ground.roughness }));
  ground.rotation.x = -Math.PI / 2; ground.position.y = MASTER.ground.z; ground.receiveShadow = true;
  scene.add(ground);

  let world, pedal, environment, probes = [], probeMaterials = new Map();
  const stats = {};

  function studioCards() {
    const group = new THREE.Group();
    for (const [name, l] of Object.entries(MASTER.lights)) {
      const card = new THREE.Mesh(new THREE.PlaneGeometry(...l.size),
        // additive: a Cycles lamp adds its light to what lies behind it, it does not hide the world
        new THREE.MeshBasicMaterial({ color: new THREE.Color(1, 1, 1).multiplyScalar(look[name] * radiance(l)), side: THREE.DoubleSide,
          transparent: true, blending: THREE.AdditiveBlending, depthWrite: false }));
      card.quaternion.setFromRotationMatrix(cardMatrix(l));
      card.position.copy(fromBlender(l.loc)); card.name = name;
      group.add(card);
    }
    return group;
  }
  const dispose = (root) => root.traverse((o) => { o.geometry?.dispose(); o.material?.dispose?.(); });

  // The master light-links its scrim ("Hardware reflection scrim") to 48 hardware parts (GG_REFLECTION_RECEIVERS, exported
  // as the extra "scrim"): only they see it. So every environment exists without the scrim, and with it for those parts.
  function studioEnvironment(scrim, key = true, size = 256) {
    const room = new THREE.Scene(), pmrem = new THREE.PMREMGenerator(renderer);
    room.background = world; room.backgroundIntensity = look.world;
    room.backgroundRotation.set(0, THREE.MathUtils.degToRad(look.worldTurn), 0);
    const cards = studioCards(); cards.getObjectByName('scrim').visible = scrim; cards.getObjectByName('key').visible = key; room.add(cards);
    const floor = new THREE.Mesh(new THREE.PlaneGeometry(2, 2),
      new THREE.MeshBasicMaterial({ color: new THREE.Color(...MASTER.ground.albedo).multiplyScalar(look.ground) }));
    floor.rotation.x = -Math.PI / 2; floor.position.y = MASTER.ground.z; room.add(floor);
    const target = pmrem.fromScene(room, 0, 0.0005, 10, { size, position: new THREE.Vector3(0, look.envY, 0) });
    dispose(room); pmrem.dispose();
    return target;
  }

  // The key softbox, split by lobe. Measured on the mirror ball, a quarter-strength card plus spot highlights (B3's
  // split) reads 3.6 and six dots where Cycles shows one rectangle at 14.3: dull, dotted chrome and glass. So:
  // - every reflection environment holds the whole key card: highlights have the softbox's shape at any roughness;
  // - the key's diffuse light comes from the spot lights, with their shadows; their own highlights are dropped;
  // - the environment's diffuse light is read from a second environment without the key, so nothing counts twice.
  const LED_GEOM = {}, LED_CAVITY = { value: new THREE.Vector2() };      // (ledCavity, ledCore);      // lens material -> { value: (axis x, die top y, axis z, reflector radius) }
  const PLATE_LIGHT = { value: null }, PLATE_RECT = { value: new THREE.Vector4(-0.06, 0.056, 1 / 0.12, -1 / 0.112) }, PLATE_GAIN = { value: 0 };
  const keyless = new Map();       // `${size}:${scrim}` -> { value: texture, target }: the studio without its key softbox
  function keylessEnv(size, scrim) {
    const k = `${size}:${scrim}`;
    if (!keyless.has(k)) keyless.set(k, { value: null, target: null, size, scrim });
    return keyless.get(k);
  }
  function refreshKeyless(all) {
    for (const e of keyless.values()) {
      if (e.target && !all) continue;
      e.target?.dispose(); e.target = studioEnvironment(e.scrim, false, e.size); e.value = e.target.texture;
    }
  }
  // Every lit material: diffuse environment light without the key, no highlights from the direct lights; LED lenses and
  // spun metal add their own parts. `size` and `scrim` name the material's own environment (the keyless twin must match).
  function patch(m, size = 256, scrim = false, fix = false) {
    const source = m.userData.probeOf ?? m, env = keylessEnv(size, scrim), spun = isSpun(source), lens = /^LED_.*_Lens$/.test(source.name);
    const top = /^PBR_(Paisley|Enclosure|Print_)/.test(source.name) && !!m.aoMap, plate = top && !!PLATE_LIGHT.value;
    const metal = fix && source.name.startsWith('PBR_Hardware') && !!m.aoMap && look.metalOcclusion > 0;
    m.onBeforeCompile = (shader) => {
      shader.uniforms.envKeyless = env;
      shader.fragmentShader = shader.fragmentShader
        .replace('#include <envmap_physical_pars_fragment>', `#include <envmap_physical_pars_fragment>
          #if defined( USE_ENVMAP ) && defined( ENVMAP_TYPE_PMREM )
          uniform samplerCube envKeyless;
          vec3 keylessIrradiance( const in vec3 normal ) {
            vec3 worldNormal = transformNormalByInverseViewMatrix( normal, viewMatrix );
            return PI * textureLod( envKeyless, envMapRotation * worldNormal, ENVMAP_MAX_LOD ).rgb * envMapIntensity;
          }
          #endif`)
        .replace('#include <lights_fragment_maps>', `
          #if defined( USE_ENVMAP ) && defined( ENVMAP_TYPE_PMREM )
            #define getIBLIrradiance keylessIrradiance
          #endif
          #include <lights_fragment_maps>`)
        .replace('#include <lights_fragment_end>', '#include <lights_fragment_end>\nreflectedLight.directSpecular = vec3( 0.0 );');
      // An LED lens is solid epoxy from its dome down to the die, in an unlit hole. At each point of the dome the glass is
      // as thick as that point is high above the die (three.js's one thickness for the whole lens bends the rim's rays far
      // too deep and fills the dome with the reflector). A ray that heads down and lands beside the reflector goes on down
      // the lens body and little comes back: the dark dome around the lit core in the master's renders. A ray that crosses
      // the dome sideways leaves through its far side and shows what is behind, as clear glass does.
      // The reflector is a polished cup: its wall and rim throw the die's light up, its floor mirrors the dark dome. Only
      // the wall and rim emit. The floor ends at 0.44 of the radius (0.4 of 0.9 mm); the master's renders show the dark
      // reaching about 0.5, the foot of the wall mirroring the dome too.
      if (/^LED_.*_Cup$/.test(source.name)) {
        shader.uniforms.ledCup = LED_GEOM[source.name];
        shader.fragmentShader = shader.fragmentShader
          .replace('#include <common>', '#include <common>\nuniform vec4 ledCup;')
          .replace('#include <emissivemap_fragment>', `#include <emissivemap_fragment>
            totalEmissiveRadiance *= smoothstep( 0.48, 0.54, length( ( inverse( viewMatrix ) * vec4( - vViewPosition, 1.0 ) ).xz - ledCup.xz ) / ledCup.w );`);
      }
      if (lens) {
        shader.uniforms.ledCup = LED_GEOM[source.name]; shader.uniforms.ledCavity = LED_CAVITY;
        shader.fragmentShader = shader.fragmentShader
          .replace('#include <transmission_pars_fragment>', '#include <transmission_pars_fragment>\nuniform vec4 ledCup;\nuniform vec2 ledCavity;')
          .replace('#include <transmission_fragment>', THREE.ShaderChunk.transmission_fragment
            .replace('material.thickness = thickness;', 'material.thickness = max( vWorldPosition.y - ledCup.y, 0.0 );')
            .replace('totalDiffuse = mix( totalDiffuse, transmitted.rgb, material.transmission );', `
              vec3 ledRay = getVolumeTransmissionRay( n, v, material.thickness, material.ior, modelMatrix ), ledExit = pos + ledRay;
              transmitted.rgb *= mix( 1.0, ledCavity.x, smoothstep( 0.25, 0.6, - ledRay.y / max( length( ledRay ), 1e-6 ) ) * smoothstep( 0.97, 1.03, length( ledExit.xz - ledCup.xz ) / ( ledCup.w * ledCavity.y ) ) );
              totalDiffuse = mix( totalDiffuse, transmitted.rgb, material.transmission );`));
      }
      // The pedal's top: light that casts no shadow in the rig (HDRI, fill, rear, scrim) is held back by the knobs and
      // hardware standing on it, as baked on a plane at the paint's height. The lesser of that and the material's own baked
      // occlusion, at the paint's height only (the plate, the enclosure's rim around it, print; not the enclosure's sides).
      if (plate) {
        Object.assign(shader.uniforms, { plateLight: PLATE_LIGHT, plateRect: PLATE_RECT, plateGain: PLATE_GAIN });
        shader.vertexShader = shader.vertexShader
          .replace('#include <common>', '#include <common>\nuniform vec4 plateRect;\nvarying vec3 vPlateUv;')
          .replace('#include <begin_vertex>', '#include <begin_vertex>\nvec4 plateWorld = modelMatrix * vec4( transformed, 1.0 );\nvPlateUv = vec3( ( plateWorld.xz - plateRect.xy ) * plateRect.zw, plateWorld.y );');
        shader.fragmentShader = shader.fragmentShader
          .replace('#include <common>', '#include <common>\nuniform sampler2D plateLight;\nuniform float plateGain;\nvarying vec3 vPlateUv;');
      }
      // The baked occlusion, in three.js's own chunk: the plate's light map above, then the two rules of look.enclosed and
      // look.metalOcclusion.
      let ao = THREE.ShaderChunk.aomap_fragment;
      const swap = (from, to) => { if (!ao.includes(from)) throw Error('three.js aomap_fragment changed: the occlusion patch needs a new one'); ao = ao.replace(from, to); };
      const DIFFUSE = 'reflectedLight.indirectDiffuse *= ambientOcclusion;';
      if (plate) swap(DIFFUSE, `ambientOcclusion = min( ambientOcclusion, mix( 1.0, texture2D( plateLight, vPlateUv.xy ).r, plateGain * smoothstep( 0.0325, 0.0338, vPlateUv.z ) * ( 1.0 - smoothstep( 0.0345, 0.035, vPlateUv.z ) ) ) );\n\t${DIFFUSE}`);
      if (top && look.enclosed > 0) swap(DIFFUSE, `${DIFFUSE}\n\treflectedLight.directDiffuse *= smoothstep( ${(look.enclosed * 0.3).toFixed(4)}, ${look.enclosed.toFixed(4)}, texture2D( aoMap, vAoMapUv ).r );`);
      if (metal) swap('computeSpecularOcclusion( dotNV, ambientOcclusion, material.roughness )', `computeSpecularOcclusion( dotNV, smoothstep( 0.0, ${look.metalOcclusion.toFixed(4)}, ambientOcclusion ), material.roughness )`);
      if (ao !== THREE.ShaderChunk.aomap_fragment) shader.fragmentShader = shader.fragmentShader.replace('#include <aomap_fragment>', ao);
      if (m === ground.material && look.groundShadowRadius !== 1) {
        const begin = THREE.ShaderChunk.lights_fragment_begin, wide = begin.replace('spotLightShadow.shadowRadius', `spotLightShadow.shadowRadius * ${look.groundShadowRadius.toFixed(3)}`);
        if (wide === begin) throw Error('three.js light loop changed: groundShadowRadius needs a new patch');
        shader.fragmentShader = shader.fragmentShader.replace('#include <lights_fragment_begin>', wide);
      }
      if (spun && look.spunTaps) patchSpun(shader, source.userData.cycles_anisotropic ?? 0, isTurnedHW(source));
    };
    m.customProgramCacheKey = () => `rig:${source.name.startsWith('LED_') ? source.name : ''}:${plate ? 'plate' : ''}:${top ? 'top' + look.enclosed : ''}:${metal ? 'metal' + look.metalOcclusion : ''}:${spun && isTurnedHW(source) ? 'around' : ''}:${m === ground.material ? 'ground' + look.groundShadowRadius : ''}:${spun && look.spunTaps ? 'spun' + look.spunRadialT : ''}`;
    m.needsUpdate = true;
  }

  // Local reflection probes (B3): one per assembly / indicator, 2 mm above its bounding box in open air, the probed node
  // hidden during its capture; the node's meshes get their own material clones carrying the probe.
  const PROBED = /^(GG_ASSEMBLY_|LED_|DISPLAY_PRESET$|VIS_STATIC$)/;
  const METAL_FIX = /^GG_HW_(Toggle|Jack)/;   // look.metalOcclusion: the third pass's parts only; every other part keeps three.js's own
  const NO_PROBE = noProbe;      // material name prefixes that keep the studio environment
  function bakeProbes() {
    for (const p of probes) p.dispose();
    probes = [];
    for (const [mesh, original] of probeMaterials) mesh.material = original;
    probeMaterials.clear();
    if (!look.probes || !pedal) return;
    const t0 = performance.now(), pmrem = new THREE.PMREMGenerator(renderer), saved = scene.background;
    // PMREMGenerator makes a camera per probe, and three.js keeps a transmission target (multisampled half float) per
    // camera until the renderer is disposed: about 520 MB for cameras that never render again. They are noted here as
    // three.js sizes them, and released after the bake.
    const passes = new Set(), setSize = THREE.WebGLRenderTarget.prototype.setSize;
    if (look.probePassRelease) THREE.WebGLRenderTarget.prototype.setSize = function (...a) { if (this.samples > 0 && this.texture.generateMipmaps) passes.add(this); return setSize.apply(this, a); };
    scene.background = world; scene.backgroundIntensity = look.world;
    scene.backgroundRotation.set(0, THREE.MathUtils.degToRad(look.worldTurn), 0);
    const cards = studioCards(); scene.add(cards);
    const wasGround = ground.visible; ground.visible = true;
    renderer.shadowMap.needsUpdate = true;
    const box = new THREE.Box3(), centre = new THREE.Vector3(), nodes = [], scrimCard = cards.getObjectByName('scrim');
    const give = (meshes, texture, size, scrim) => {
      const own = new Map();
      for (const child of meshes) {
        const m = child.material, fix = METAL_FIX.test(child.name), k = m.uuid + fix;
        if (!own.has(k)) {
          const c = m.clone(); c.envMap = texture; c.userData.probeOf = m; own.set(k, c);
          patch(c, size, scrim, fix);
        }
        probeMaterials.set(child, m); child.material = own.get(k);
      }
    };
    const probed = (o) => o.isMesh && !o.name.startsWith('HIT_') && o.material.isMeshStandardMaterial && !probeMaterials.has(o) &&
      !NO_PROBE.some((p) => o.material.name.startsWith(p));
    pedal.traverse((o) => { if (PROBED.test(o.name)) nodes.push(o); });
    const glass = []; if (!look.probeGlass) pedal.traverse((o) => { if (o.isMesh && o.material.transmission && o.visible) { o.visible = false; glass.push(o); } });
    // One probe per node, or per group of nodes whose centres are within look.probeMerge of the group's first.
    const groups = [];
    for (const node of nodes) {
      box.setFromObject(node); if (box.isEmpty()) continue;
      const c = box.getCenter(new THREE.Vector3()); c.y = box.max.y + look.probeLift;
      const g = look.probeMerge > 0 && groups.find((g) => Math.hypot(g.at[0].x - c.x, g.at[0].z - c.z) <= look.probeMerge);
      if (g) { g.nodes.push(node); g.at.push(c); } else groups.push({ nodes: [node], at: [c] });
    }
    for (const g of groups) {
      centre.set(0, 0, 0); for (const c of g.at) centre.add(c); centre.divideScalar(g.at.length); centre.y = Math.max(...g.at.map((c) => c.y));
      const meshes = []; for (const node of g.nodes) node.traverse((o) => { if (probed(o)) meshes.push(o); });
      for (const scrim of [false, true]) {
        const group = meshes.filter((o) => !!o.userData.scrim === scrim); if (!group.length) continue;
        scrimCard.visible = scrim; for (const node of g.nodes) node.visible = false;
        const probe = pmrem.fromScene(scene, 0, 0.001, 2, { size: look.probeSize, position: centre.clone() });
        for (const node of g.nodes) node.visible = true;
        probes.push(probe); give(group, probe.texture, look.probeSize, scrim);
      }
    }
    for (const o of glass) o.visible = true;
    const rest = []; pedal.traverse((o) => { if (probed(o) && o.userData.scrim) rest.push(o); });   // receivers outside every probe
    if (rest.length) { const e = studioEnvironment(true); probes.push(e); give(rest, e.texture, 256, true); }
    scene.remove(cards); dispose(cards); ground.visible = wasGround;
    scene.background = saved; scene.backgroundIntensity = 1; scene.backgroundRotation.set(0, 0, 0);
    pmrem.dispose();
    THREE.WebGLRenderTarget.prototype.setSize = setSize; for (const t of passes) t.dispose();
    stats.probePassesReleased = passes.size;      // 0 with transmissive materials in the scene = three.js changed (tests/editor_harness.mm --early)
    world.dispose();      // the GPU copies of the HDRI (and the cube map three.js made of it as a background): 110 MB; its data stays for another bake
    stats.probes = probes.length; stats.probeMs = Math.round(performance.now() - t0);
  }

  // Print is offset in raster depth, never in geometry (B3): each distinct print height gets the next offset.
  function applyPrintLayers(root) {
    const prints = [], box = new THREE.Box3();
    root.updateMatrixWorld(true);
    root.traverse((o) => { if (o.isMesh && o.material.name.startsWith('PBR_Print')) prints.push({ o, top: Math.round(box.setFromObject(o).max.y * 1e6) }); });
    const heights = [...new Set(prints.map((p) => p.top))].sort((a, b) => a - b), clones = new Map();
    for (const { o, top } of prints) {
      const layer = heights.indexOf(top) + 1, key = `${o.material.uuid}:${layer}`;
      if (!clones.has(key)) { const m = o.material.clone(); m.polygonOffset = true; m.polygonOffsetFactor = -layer; m.polygonOffsetUnits = -layer; clones.set(key, m); }
      o.material = clones.get(key); o.castShadow = false;
    }
    return heights.length;
  }

  // Spun and turned metal (knob inserts, footswitch cap): brushed in circles about the part's own shaft.
  // The master shades them with Cycles' anisotropic GGX: Tangent node (Radial, the direction around the shaft) and
  // Anisotropic a, which stretch the roughness along that tangent: alpha_t = r^2 / k, alpha_b = r^2 k, k = sqrt(1 - 0.9 a).
  // three.js has the same distribution (alphaT, roughness^2), so the patch sets exactly those from the baked roughness and
  // the master's a (the GLB material's extras.cycles_anisotropic), with the tangent computed from the position: no pole,
  // no UV seam. Direct lights then use three.js's own anisotropic GGX. Its image-based anisotropy only bends the
  // reflection at a slant and does nothing seen straight on (bent normal = normal), which is this product's main view:
  // so the environment is sampled along the stretch instead, at the GGX slope distribution's quantiles.
  function patchSpun(shader, a, around) {
    {
      shader.uniforms.spunTaps = { value: look.spunTaps };
      shader.uniforms.spunAniso = { value: a }; shader.uniforms.spunGrooves = { value: look.spunGrooves };
      shader.vertexShader = shader.vertexShader
        .replace('#include <common>', '#include <common>\nattribute vec3 spunRadial;\nvarying vec3 vSpunRadial;')
        .replace('#include <begin_vertex>', '#include <begin_vertex>\nvSpunRadial = ( modelViewMatrix * vec4( spunRadial, 0.0 ) ).xyz;');
      shader.fragmentShader = shader.fragmentShader
        .replace('#include <common>', `#include <common>
          varying vec3 vSpunRadial;
          uniform int spunTaps;
          uniform float spunAniso, spunGrooves;`)
        .replace('#include <lights_physical_fragment>', `#include <lights_physical_fragment>
          #ifdef USE_ANISOTROPY
            vec3 spunR = vSpunRadial - normal * dot( vSpunRadial, normal );
            if ( dot( spunR, spunR ) > 1e-12 ) {
              ${around ? `material.anisotropyT = normalize( spunR );                                   // the attribute already runs around the shaft
              material.anisotropyB = normalize( cross( normal, material.anisotropyT ) );` : `material.anisotropyB = normalize( spunR );                                   // across the brushing
              material.anisotropyT = normalize( cross( normal, material.anisotropyB ) );   // along it: the stretched direction`}
              ${look.spunRadialT ? 'vec3 spunSwap = material.anisotropyT; material.anisotropyT = material.anisotropyB; material.anisotropyB = spunSwap;' : ''}
            }
            float spunK = sqrt( 1.0 - 0.9 * spunAniso ), spunAlpha = pow2( material.roughness );
            material.alphaT = min( 1.0, spunAlpha / spunK );
            material.roughness = sqrt( spunAlpha * spunK );
            material.anisotropy = sqrt( saturate( ( material.alphaT - spunAlpha * spunK ) / ( 1.0 - spunAlpha * spunK ) ) );
          #endif`)
        .replace('#include <lights_fragment_maps>', `
          #ifdef USE_ANISOTROPY
            #define getIBLAnisotropyRadiance spunIBL
          #endif
          #include <lights_fragment_maps>`)
        .replace('#include <lights_physical_pars_fragment>', `#include <lights_physical_pars_fragment>
          #ifdef USE_ANISOTROPY
          vec3 spunIBL( in vec3 viewDir, in vec3 n, in float roughness, in vec3 bitangent, in float anisotropy ) {
            vec3 t = normalize( cross( bitangent, n ) );
            float alphaT = mix( roughness * roughness, 1.0, anisotropy * anisotropy );
            vec3 sum = vec3( 0.0 );
            // Each turned groove takes its own place within the taps' spacing. With fixed taps, a small lamp far out in
            // the lobe lands on one tap here and on none there: blotches, and wedges too bright (one tap of 32 is 3.1 %
            // of the lobe where the lamp holds about 1.3 %). Jittered by groove, the taps cover the lobe ring by ring.
            // Only where the lobe is long (the inserts, 0.88): the footswitch cap (0.45) has a short lobe the taps cover.
            float ring = mix( 0.5, fract( sin( floor( length( vSpunRadial ) * spunGrooves ) * 12.9898 ) * 43758.5453 ), smoothstep( 0.5, 0.8, spunAniso ) );
            for ( int i = 0; i < 64; i ++ ) {
              if ( i >= spunTaps ) break;
              float u = min( 0.995, 2.0 * ( float( i ) + ring ) / float( spunTaps ) - 1.0 );
              float slope = alphaT * u / sqrt( 1.0 - u * u );
              sum += getIBLRadiance( viewDir, normalize( n + slope * t ), roughness );
            }
            return sum / float( spunTaps );
          }
          #endif`);
    }
  }
  const isTurnedHW = (m) => /^PBR_Hardware_A\d/.test(m.name);      // export.py --aniso: toggles' and jacks' nickel and chrome
  const isSpun = (m) => /^PBR_(Spun|Turned)/.test(m.name) || (isTurnedHW(m) && look.hardwareAniso === 1);
  // Each vertex's offset from the shaft: from the centre of the part's bounds, less the part's thin direction (its shaft).
  // With `axis` (the turned hardware), the direction around that shaft instead, which is Cycles' Radial tangent itself:
  // the offset projected on the surface vanishes on every wall of a cylinder and down the middle of every flat of a hex
  // nut, and the direction around the shaft does not.
  function spunRadial(geo, axis) {
    geo.computeBoundingBox();
    const c = geo.boundingBox.getCenter(new THREE.Vector3()), size = geo.boundingBox.getSize(new THREE.Vector3());
    const shaft = axis ?? ['x', 'y', 'z'].reduce((a, k) => (size[k] < size[a] ? k : a));
    const p = geo.attributes.position, r = new Float32Array(p.count * 3), v = new THREE.Vector3();
    for (let i = 0; i < p.count; i++) { v.fromBufferAttribute(p, i).sub(c); v[shaft] = 0; if (axis) v.set(v.z, 0, -v.x); v.toArray(r, i * 3); }
    geo.setAttribute('spunRadial', new THREE.BufferAttribute(r, 3));
  }

  // LED states. One lens, die and cup per LED; only colours change between states, never geometry or lens material.
  const srgb = (r, g, b) => new THREE.Color().setRGB(r / 255, g / 255, b / 255, THREE.SRGBColorSpace);
  const MODES = {};       // label -> { die: linear colour, tint: the lens's absorption colour }, from LED_MODE's extras
  const allMaterials = (pred) => { const s = new Set(); pedal.traverse((o) => { if (o.isMesh && pred(o.material)) s.add(o.material); }); return [...s]; };
  // A state is a die colour and the lens's tint, nothing else: the die, the reflector and the glass emit by the same three
  // factors in every state. (The master gives Digital alone a lens that emits, 0.35, so its whole dome lights: the defect.)
  function setLed(prefix, colour, on, tint) {
    for (const m of allMaterials((m) => (m.userData.probeOf ?? m).name.startsWith(prefix))) {
      const name = (m.userData.probeOf ?? m).name;
      if (name.endsWith('_Die')) { m.emissive.copy(colour); m.emissiveIntensity = on ? look.ledDie : 0; m.color.copy(colour).multiplyScalar(on ? 0.35 : 0.06); }
      if (name.endsWith('_Cup')) { m.emissive.copy(colour); m.emissiveIntensity = on ? look.ledCup : 0; }
      if (name.endsWith('_Lens')) {
        m.emissive.copy(colour); m.emissiveIntensity = on ? look.ledGlass : 0;
        if (tint) m.attenuationColor.setRGB(...tint.colour.map((c) => Math.exp(-tint.density * (1 - c) * m.attenuationDistance)));
      }
    }
  }
  function setMode(name) { const s = MODES[name]; if (s) { setLed('LED_MODE', s.die, true, s.tint); stats.mode = name; } }

  function lookdev(change = {}) {
    Object.assign(look, change);
    renderer.toneMapping = look.linear ? THREE.LinearToneMapping : THREE.NeutralToneMapping;
    renderer.toneMappingExposure = look.exposure; renderer.transmissionResolutionScale = look.transmissionScale; LED_CAVITY.value.set(look.ledCavity, look.ledCore);
    environment?.dispose(); environment = studioEnvironment(false); scene.environment = environment.texture;
    for (const size of [256, look.probeSize]) for (const scrim of [false, true]) keylessEnv(size, scrim);
    refreshKeyless(true);
    buildKey();
    dirFill.intensity = look.dirFill; dirFill.castShadow = look.dirFill > 0; dirFill.shadow.radius = look.shadowRadius * look.fillShadowMap / 2048;
    ground.visible = !!look.showGround; ground.material.aoMapIntensity = look.groundAO; PLATE_GAIN.value = look.plateLight;
    ground.material.needsUpdate = true;      // groundShadowRadius is compiled in
    if (pedal) for (const m of allMaterials((m) => m.userData.aniso0 !== undefined)) m.anisotropy = m.userData.aniso0 * look.aniso;
    if (pedal) for (const m of allMaterials((m) => (m.userData.probeOf ?? m).name === 'PBR_Turned')) {
      m.userData.normal0 ??= m.normalScale.clone(); m.normalScale.copy(m.userData.normal0).multiplyScalar(look.turnedNormal);
    }
    // glTF materials arrive double-sided, and three.js then draws both faces into a shadow map: the lit face shadows itself
    // (acne). Closed solids cast the same shadow from the faces turned away from the light, which are never lit.
    if (pedal) for (const m of allMaterials(() => true)) for (const x of [m, m.userData.probeOf]) if (x) x.shadowSide = look.backShadows ? THREE.BackSide : null;
    bakeProbes();
    if (pedal) { if (stats.mode) setMode(stats.mode); setLed('LED_BYPASS', srgb(255, 20, 12), rig.bypass); }
    renderer.shadowMap.needsUpdate = true;
    return look;
  }

  // --- load ---
  const image = (url) => (url ? new THREE.TextureLoader().loadAsync(url) : null);
  const gltfLoader = new GLTFLoader();
  // PROTOTYPE, not in the product (build.mjs FRACTURE_X_KTX2, off unless the build sets it): maps as KTX2 files of plain
  // ASTC blocks, which KTX2Loader gives to the GPU as they are (no transcoder, worker or WebAssembly is started).
  if (typeof FRACTURE_X_KTX2 !== 'undefined' && FRACTURE_X_KTX2) gltfLoader.setKTX2Loader(new (await import('three/examples/jsm/loaders/KTX2Loader.js')).KTX2Loader().detectSupport(renderer));
  const [gltf, hdr, plateLight, groundAO] = await Promise.all([gltfLoader.loadAsync(urls.glb), new HDRLoader().loadAsync(urls.hdri),
    image(urls.plateLight), image(urls.groundAO)]);
  stats.fetchMs = Math.round(performance.now() - t0);      // GLB and HDRI fetched, parsed, images decoded
  world = hdr; world.mapping = THREE.EquirectangularReflectionMapping;
  pedal = gltf.scene;
  pedal.traverse((o) => {
    if (o.name.startsWith('HIT_')) { o.visible = false; return; }
    if (!o.isMesh) return;
    o.castShadow = true; o.receiveShadow = true;
    const m = o.material;
    if (isTurnedHW(m) && !look.hardwareAniso) m.anisotropy = 0;      // before aniso0, or lookdev() restores it
    if (m.anisotropy && m.userData.aniso0 === undefined) m.userData.aniso0 = m.anisotropy;
    if (m.transmission) o.castShadow = false;
    if (isSpun(m)) spunRadial(o.geometry, isTurnedHW(m) ? 'y' : undefined);      // the hardware's shaft is the part's own Blender Z
  });
  stats.printLayers = applyPrintLayers(pedal);
  // A texture's decoded image is only needed until it is on the GPU (once: the page reloads after a lost context).
  // Kept, the 21 maps cost a WKWebView's content process about 3 GB (measured: the private P3 GLB recovery record section 15).
  for (const m of allMaterials(() => true)) for (const t of Object.values(m)) if (t?.isTexture) t.onUpdate = () => { t.image?.close?.(); if (t.isCompressedTexture) t.mipmaps = []; t.onUpdate = null; };
  PLATE_LIGHT.value = plateLight; stats.plateLight = !!plateLight;
  for (const m of allMaterials((m) => m.isMeshStandardMaterial)) patch(m);
  // the pedal's occlusion of the ground: 0.4 m square at the centre of the 2 m plane, its unoccluded border clamped beyond
  if (groundAO) { groundAO.repeat.set(5, 5); groundAO.offset.set(-2, -2); ground.material.aoMap = groundAO; }
  stats.groundAO = !!groundAO;
  patch(ground.material);
  scene.add(pedal); pedal.updateMatrixWorld(true);
  for (const k of ['Mode', 'Bypass']) {      // each LED's reflector axis and radius and its die's height, for the lens (patch())
    const lens = pedal.getObjectByName(`GG_HW_LEDLens_${k}`), die = pedal.getObjectByName(`GG_HW_LED_Die_${k}`), cup = pedal.getObjectByName(`GG_HW_LED_Reflector_${k}`);
    if (!lens || !die || !cup) continue;
    const c = new THREE.Box3().setFromObject(cup), centre = c.getCenter(new THREE.Vector3());
    LED_GEOM[lens.material.name] = LED_GEOM[cup.material.name] = { value: new THREE.Vector4(centre.x, new THREE.Box3().setFromObject(die).max.y, centre.z, (c.max.x - c.min.x) / 2) };
  }
  const states = JSON.parse(pedal.getObjectByName('LED_MODE')?.userData.mode_led_states ?? '{}');
  for (const label of pedal.getObjectByName('LED_MODE')?.userData.state_labels ?? []) {
    const s = states[label.toUpperCase().replaceAll(' ', '_')]; if (!s) continue;
    MODES[label] = { die: new THREE.Color().setRGB(...s.die_emission), tint: s.lens_volume };
  }
  stats.mode = mode ?? Object.keys(MODES)[0];
  stats.loadMs = Math.round(performance.now() - t0); stats.loadStartMs = Math.round(t0);

  // Everything this made on the GPU, and the context itself: an editor that closes leaves nothing for the next one.
  const disposeAll = () => {
    for (const p of probes) p.dispose();
    environment?.dispose();
    for (const e of keyless.values()) e.target?.dispose();
    for (const l of [...keySpots, dirFill]) l.dispose();      // their shadow maps
    const free = (m) => { for (const v of Object.values(m)) if (v?.isTexture) v.dispose(); m.dispose(); };
    scene.traverse((o) => { o.geometry?.dispose(); for (const m of [o.material, probeMaterials.get(o)]) if (m) free(m); });
    world.dispose(); plateLight?.dispose();
    renderer.dispose(); renderer.forceContextLoss();
  };
  const held = () => ({ probes, environment, keyless: [...keyless.values()], world, plateLight, groundAO, probeMaterials });      // tests: what to free, one class at a time
  return Object.assign(rig, { THREE, renderer, scene, pedal, ground, look, stats, MODES, lookdev, setMode, setLed, srgb, bakeProbes, patch, held, dispose: disposeAll });
}
