// The 3D pedal: the private runtime GLB (docs/P3-ASSETS.md) drawn behind the page's controls.
// The DOM controls stay the pointer and focus targets, placed by p3-layout.json; this module only draws.
// Every pose is absolute (rest pose + the value's angle), so automation can never drift it.
// Renders on demand: one frame per change, nothing while idle.
import {
  BufferAttribute, Color, DoubleSide, EquirectangularReflectionMapping, Euler, MathUtils, Matrix4, Mesh,
  MeshBasicMaterial, MeshPhysicalMaterial, MeshStandardMaterial, NeutralToneMapping, OrthographicCamera, PlaneGeometry,
  PMREMGenerator, Quaternion, Scene, SpotLight, SRGBColorSpace, Vector3, WebGLRenderer,
} from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { HDRLoader } from 'three/examples/jsm/loaders/HDRLoader.js';
import { knobAngle, LED_MODE_COLOURS } from './controls.js';

const EXPOSURE = 0.76;          // the V03 master's view: Khronos PBR Neutral at -0.4 EV (2^-0.4)

// The V03 master's studio, translated (P3-INTEGRATION §10): its world (studio_small_09 at strength 0.4, turned 90 deg
// about the vertical), its grey ground and its four area lights, all seen by the metals as reflections and by every
// surface as image-based light. Lights as Blender gives them: location mm, XYZ Euler deg, size m, power W.
export const STUDIO = {
  hdri: 'studio_env.hdr', hdriStrength: 0.4, hdriTurnDeg: 90,
  ground: { albedo: [0.2345, 0.2462, 0.2623], z_mm: -1, radiance: 1.0 },   // radiance: a fitted factor
  // gain: the light as a card in the environment (reflections, image light). spot: also as a spot light from its centre,
  // which moves its highlight across the panel and draws the spun inserts' brushing, as the master's key does.
  lights: [
    { name: 'key', loc: [-192, -96, 363.6], rot: [31.8, 0, -63.4], size: [0.16, 0.32], watts: 2.304, gain: 0, spot: 1 },
    { name: 'fill', loc: [272, 80, 267.6], rot: [48.6, 0, 106.4], size: [0.192, 0.384], watts: 0.256, gain: 1 },
    { name: 'rear', loc: [-64, 368, 131.6], rot: [74.4, 0, -170.1], size: [0.256, 0.108], watts: 0.768, gain: 1 },
    { name: 'scrim', loc: [-30, 140, 420], rot: [20.4, 0, -167.9], size: [0.45, 0.65], watts: 0.35, gain: 0.8 },  // fitted: the footswitch cap
  ],
  probe_mm: [0, 0, 60],     // where the environment is captured from: above the panel, in open air
};

// Blender (+Z up) to glTF (+Y up): (x, y, z) -> (x, z, -y). Blender's XYZ Euler is three.js's 'ZYX' order.
const TO_GLTF = new Matrix4().set(1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1);
const fromBlender = ([x, y, z]) => new Vector3(x, z, -y).multiplyScalar(0.001);

const radiance = (l) => l.gain * l.watts / (Math.PI * l.size[0] * l.size[1]);
const place = (o, l) => {
  const r = new Matrix4().makeRotationFromEuler(new Euler(...l.rot.map(MathUtils.degToRad), 'ZYX'));
  o.quaternion.setFromRotationMatrix(TO_GLTF.clone().multiply(r));    // both emit along their local -Z
  o.position.copy(fromBlender(l.loc));
};
const directLights = (studio) => studio.lights.filter((l) => l.spot > 0).map((l) => {
  // On its axis a flat emitter of power P has an intensity of P / pi; decay 2, aimed at the pedal's centre.
  const light = new SpotLight(0xffffff, l.spot * l.watts / Math.PI, 0, Math.PI / 3, 1, 2);
  light.position.copy(fromBlender(l.loc));
  return light;
});

// The environment the pedal is lit by: the HDRI, the ground and the lights as emitting cards (radiance P / (pi A)).
function studioEnvironment(renderer, hdr, studio) {
  const env = new Scene();
  env.background = hdr;
  env.backgroundIntensity = studio.hdriStrength;
  env.backgroundRotation.set(0, MathUtils.degToRad(studio.hdriTurnDeg), 0);
  const g = studio.ground;
  const ground = new Mesh(new PlaneGeometry(2, 2),
    new MeshBasicMaterial({ color: new Color(...g.albedo).multiplyScalar(g.radiance), side: DoubleSide }));
  ground.rotation.x = -Math.PI / 2;
  ground.position.y = g.z_mm / 1000;
  env.add(ground);
  for (const l of studio.lights.filter((l) => l.gain > 0)) {
    const card = new Mesh(new PlaneGeometry(...l.size), new MeshBasicMaterial({ color: new Color(1, 1, 1)
      .multiplyScalar(radiance(l)), side: DoubleSide }));
    place(card, l);
    env.add(card);
  }
  const pmrem = new PMREMGenerator(renderer);
  const target = pmrem.fromScene(env, 0, 0.001, 10, { size: 256, position: fromBlender(studio.probe_mm) });
  pmrem.dispose();
  env.traverse((o) => { o.geometry?.dispose(); o.material?.dispose(); });
  return target.texture;
}
const LENS_GLOW = 0.15;         // a lit LED: a faint glow in the glass lens ...
const DIE_GLOW = 27;            // ... and the die under it carries the light (the master's 9, x 3: image light only)
// Finishes the baked maps cannot carry (P3-INTEGRATION §10): spun knob inserts and the turned footswitch cap are
// brushed around their shaft. Strength fitted against the V03 front render (the master drives it from a texture).
const SPUN = 0.5, TURNED = 0.27;
// Glass lenses: transmission, IOR 1.52, and the master's absorption (density 320/m, colour c) over 3 mm: exp(-320 (1 - c) 0.003).
const LENS_ATTENUATION = { RT_LED_BYPASS_LENS: [0.953, 0.396, 0.394], RT_LED_MODE_LENS: [0.908, 0.908, 0.908] };
// A Blender local axis as the glTF exporter (+Y up) writes it: (x, y, z) -> (x, z, -y).
const AXIS = { X: new Vector3(1, 0, 0), Y: new Vector3(0, 0, -1), Z: new Vector3(0, 1, 0) };
const UP = AXIS.Z;                         // a knob turns about the panel normal
const RECOVERY_KEY = 'fracture.graphicsRecovery';

export async function createPedal(stage, mapping, layout, url = 'fracture_runtime.glb', studio = STUDIO) {
  const canvas = Object.assign(document.createElement('canvas'), { className: 'pedal' });
  canvas.setAttribute('aria-hidden', 'true');
  stage.prepend(canvas);

  const renderer = new WebGLRenderer({ canvas, antialias: true, alpha: true });
  renderer.outputColorSpace = SRGBColorSpace;
  renderer.toneMapping = NeutralToneMapping;
  renderer.toneMappingExposure = EXPOSURE;

  const scene = new Scene();
  const hdr = await new HDRLoader().loadAsync(studio.hdri);
  hdr.mapping = EquirectangularReflectionMapping;
  let environment = studioEnvironment(renderer, hdr, studio);
  scene.environment = environment;
  let direct = directLights(studio);
  if (direct.length) scene.add(...direct);

  // The design's front camera (CAM_FRONT_ORTHO): looking down the panel normal, Blender +Y up the screen.
  const half = layout.camera.ortho_scale_mm / 2000, [cx, cy] = layout.camera.centre_mm.map((v) => v / 1000);
  const camera = new OrthographicCamera(-half, half, half, -half, 0.01, 2);
  camera.position.set(cx, 1, -cy);
  camera.up.set(0, 0, -1);
  camera.lookAt(cx, 0, -cy);

  const gltf = await new GLTFLoader().loadAsync(url);
  const pedal = gltf.scene;
  scene.add(pedal);

  const nodes = new Map();
  pedal.traverse((o) => {
    nodes.set(o.name, o);
    if (o.name.startsWith('HIT_')) o.visible = false;  // the page's controls are the hit targets
  });
  const need = (name) => {
    const o = nodes.get(name);
    if (!o) throw new Error(`the pedal asset has no ${name}`);
    return o;
  };
  const materials = new Map();
  pedal.traverse((o) => { if (o.material) materials.set(o.material.name, o.material); });
  const material = (name) => {
    const m = materials.get(name);
    if (!m) throw new Error(`the pedal asset has no material ${name}`);
    return m;
  };
  // A physical copy of a standard material, given to the named meshes (or every mesh using it), extra props set.
  const physical = (base, props) => {
    const m = new MeshPhysicalMaterial();
    MeshStandardMaterial.prototype.copy.call(m, base);
    m.defines = { STANDARD: '', PHYSICAL: '' };
    return Object.assign(m, props);
  };
  const replace = (name, props) => {
    const m = physical(material(name), props);
    pedal.traverse((o) => { if (o.material?.name === name) o.material = m; });
    materials.set(name, m);
  };
  for (const [name, att] of Object.entries(LENS_ATTENUATION)) {
    replace(name, { transmission: 1, ior: 1.52, roughness: 0.02, metalness: 0, thickness: 0.003,
      attenuationDistance: 0.003, attenuationColor: new Color(...att), color: new Color(1, 1, 1) });
  }
  replace('RT_DISPLAY_GLASS', { transmission: 1, ior: 1.5, roughness: 0.04, transparent: false, opacity: 1 });
  // Circular brushing: each vertex's tangent runs around the part's own shaft (the panel normal at rest). The tangent
  // no longer matches the bake's, so these parts drop the shared normal map (flat at this scale: a turned face).
  const brushAround = (mesh, m) => {
    const g = mesh.geometry, p = g.attributes.position;
    g.computeBoundingBox();
    const c = g.boundingBox.getCenter(new Vector3());
    const axis = UP.clone().applyQuaternion(mesh.getWorldQuaternion(new Quaternion()).invert()).normalize();
    const t = new Float32Array(p.count * 4), v = new Vector3(), d = new Vector3();
    for (let i = 0; i < p.count; i++) {
      d.crossVectors(axis, v.fromBufferAttribute(p, i).sub(c));
      if (d.lengthSq() < 1e-14) d.set(1, 0, 0);        // on the axis itself: any direction
      d.normalize();
      t.set([d.x, d.y, d.z, 1], i * 4);
    }
    g.setAttribute('tangent', new BufferAttribute(t, 4));
    mesh.material = m;
  };
  pedal.updateMatrixWorld(true);
  const spun = physical(material('RT_KNOBS'), { anisotropy: SPUN, normalMap: null });
  const turned = physical(material('RT_HARDWARE'), { anisotropy: TURNED, normalMap: null });
  pedal.traverse((o) => {
    if (o.isMesh && o.name.startsWith('GG_HW_KnobInsert_')) brushAround(o, spun);
    if (o.isMesh && o.name === 'GG_HW_FootswitchCap') brushAround(o, turned);
  });

  // Rest poses, recorded once: each pose is rest x the value's rotation (or offset).
  const rest = new Map();
  const restOf = (o) => {
    if (!rest.has(o)) rest.set(o, { q: o.quaternion.clone(), p: o.position.clone() });
    return rest.get(o);
  };
  const turn = (o, axis, degrees) => {
    const r = restOf(o);
    o.quaternion.copy(r.q).multiply(new Quaternion().setFromAxisAngle(axis, MathUtils.degToRad(degrees)));
  };
  const controls = new Map(mapping.controls.map((c) => [c, need(c.node)]));
  for (const o of controls.values()) restOf(o);
  // A toggle's lever pivot names its own axis (rig extras: "Y", lever left at -16 deg, right at +16).
  const leverAxis = (o) => {
    const a = AXIS[o.userData.rotation_axis_local];
    if (!a) throw new Error(`the pedal asset's ${o.name} has no rotation axis`);
    return a;
  };
  for (const [c, o] of controls) if (c.kind === 'toggle') leverAxis(o);

  const ledMode = { lens: material('RT_LED_MODE_LENS'), die: material('RT_LED_MODE_DIE') };
  const ledBypass = { lens: material('RT_LED_BYPASS_LENS'), die: material('RT_LED_BYPASS_DIE') };
  const light = (led, rgb) => {
    led.lens.emissive = rgb ? new Color().setRGB(...rgb.map((v) => v / 255), SRGBColorSpace) : new Color(0);
    led.lens.emissiveIntensity = rgb ? LENS_GLOW : 0;
    led.die.emissive = led.lens.emissive;
    led.die.emissiveIntensity = rgb ? DIE_GLOW : 0;
  };

  // Coalesced, on-demand drawing.
  let pending = 0, state = 'ready';
  const draw = () => { pending = 0; if (state === 'ready') renderer.render(scene, camera); };
  const invalidate = () => { if (!pending && state === 'ready') pending = requestAnimationFrame(draw); };

  // A lost context: the page reloads (its start path rebuilds everything and reads the plug-in's state).
  // At most 3 reloads a minute; then a message asks to reopen the editor.
  let recovery = 0;
  const recover = (fail) => {
    if (state !== 'lost') return;
    clearTimeout(recovery);
    state = 'recovering';
    try {
      const now = Date.now();
      const log = JSON.parse(sessionStorage.getItem(RECOVERY_KEY) || '[]').filter((t) => now - t < 60000);
      if (log.length >= 3) throw new Error('too many');
      sessionStorage.setItem(RECOVERY_KEY, JSON.stringify([...log, now]));
    } catch {
      state = 'failed';
      fail('The graphics were lost. Close and reopen the editor.');
      return;
    }
    location.reload();
  };

  return {
    canvas,
    // Visual state for one control's normalised value (the binding's subscriber).
    visual(control, v) {
      const o = controls.get(control);
      if (control.kind === 'knob' || control.kind === 'trim') turn(o, UP, knobAngle(control, v) - control.rest_angle_deg);
      else if (control.kind === 'toggle') {
        const on = Math.round(v) === Number(control.state_values[1]) ? 1 : 0;  // as controls.js
        const at = (s) => control.state_angles_deg[s];
        turn(o, leverAxis(o), at(on) - at(control.states.indexOf(control.default_state)));
      }
      if (control.parameter_id === 'quality') light(ledMode, LED_MODE_COLOURS[Math.round(v * 3)]);
      if (control.parameter_id === 'bypass') light(ledBypass, v < 0.5 ? [255, 40, 30] : null);
      invalidate();
    },
    press(control, down) {
      const o = controls.get(control), r = restOf(o);
      o.position.copy(r.p);
      if (down) o.position.y += control.press_offset_mm / 1000;
      invalidate();
    },
    // Browser preview only (main.js exposes it with the mock bridge): rebuild the environment from a changed studio.
    finishes: { spun, turned },
    restudio(changed) {
      environment.dispose();
      environment = scene.environment = studioEnvironment(renderer, hdr, changed);
      scene.remove(...direct);
      direct = directLights(changed);
      if (direct.length) scene.add(...direct);
      draw();
      return canvas;
    },
    resize(px) {
      renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
      renderer.setSize(px, px);
      if (pending) cancelAnimationFrame(pending);
      pending = 0;
      draw();  // at once: a resize must not show a stretched frame
    },
    watchContext(fail) {
      canvas.addEventListener('webglcontextlost', (e) => {
        e.preventDefault();
        if (state !== 'ready') return;
        state = 'lost';
        recovery = setTimeout(() => recover(fail), 10000);
      });
      canvas.addEventListener('webglcontextrestored', () => recover(fail));
    },
    dispose() {
      state = 'disposed';
      clearTimeout(recovery);
      if (pending) cancelAnimationFrame(pending);
      pedal.traverse((o) => {
        o.geometry?.dispose();
        for (const t of Object.values(o.material ?? {})) if (t?.isTexture) t.dispose();
        o.material?.dispose();
      });
      environment.dispose();
      hdr.dispose();
      renderer.dispose();
    },
  };
}
