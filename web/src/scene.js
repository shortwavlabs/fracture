// The 3D pedal: the private runtime GLB (docs/P3-ASSETS.md) drawn behind the page's controls.
// The DOM controls stay the pointer and focus targets, placed by p3-layout.json; this module only draws.
//
// The editor's camera is the master's front camera and never moves, so the GLB carries Cycles renders of the master
// for that view (P3-INTEGRATION §10): the pedal in its default state (RT_BASE), each switch, button and LED group in
// each of its states (patches, shown over the base), the spun knob inserts and the display with every dot lit. Each
// knob and trim is rendered turned through one repeat of its flutes (frames); the editor shows the two frames either
// side of the knob's angle, each turned the rest of the way, blended. Only the painted pointer turns as a mesh, shaded
// by its surface normal from a matcap (a sphere of its paint, rendered where the knob stands).
// Colours are the renders' own: no lighting and no tone mapping here.
// Every pose is absolute (rest pose + the value's angle), so automation can never drift it.
// Renders on demand: one frame per change, nothing while idle.
import {
  DataTexture, LinearFilter, MathUtils, NearestFilter, OrthographicCamera, Quaternion, RGBAFormat, Scene,
  ShaderMaterial, SRGBColorSpace, Vector3, WebGLRenderer,
} from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { knobAngle } from './controls.js';
import { COLUMNS, ROWS } from './display.js';

const UP = new Vector3(0, 1, 0);           // a knob turns about the panel normal (glTF +Y)
const RECOVERY_KEY = 'fracture.graphicsRecovery';
const MAX_TAPS = 8;                        // per axis: a render up to 8 texels per screen pixel is box-filtered exactly

// A box filter over the screen pixel's footprint, in linear light with premultiplied alpha: a render shown smaller
// than it was rendered keeps its detail without shimmer, at every window size and pixel ratio (no mipmaps).
const FOOTPRINT = /* glsl */ `
  vec4 footprint(sampler2D t, vec2 uv) {
    vec2 fw = fwidth(uv);
    ivec2 n = clamp(ivec2(ceil(fw * vec2(textureSize(t, 0)) - 0.01)), 1, ${MAX_TAPS});
    vec2 step = fw / vec2(n), o = uv - 0.5 * fw + 0.5 * step;
    vec4 s = vec4(0.0);
    for (int j = 0; j < ${MAX_TAPS}; ++j) {
      if (j >= n.y) break;
      for (int i = 0; i < ${MAX_TAPS}; ++i) {
        if (i >= n.x) break;
        vec4 c = texture(t, o + step * vec2(i, j));
        s += vec4(c.rgb * c.a, c.a);
      }
    }
    return s / float(n.x * n.y);
  }`;
const QUAD_VERTEX = /* glsl */ `
  varying vec2 vUv;
  void main() { vUv = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }`;
const quadMaterial = (map) => new ShaderMaterial({
  uniforms: { map: { value: map } },
  vertexShader: QUAD_VERTEX,
  fragmentShader: /* glsl */ `
    uniform sampler2D map;
    varying vec2 vUv;
    ${FOOTPRINT}
    void main() {
      vec4 s = footprint(map, vUv);
      gl_FragColor = vec4(s.a > 0.0 ? s.rgb / s.a : vec3(0.0), s.a);
      #include <colorspace_fragment>
    }`,
  transparent: true, depthTest: false, depthWrite: false,
});

const MM_VERTEX = /* glsl */ `
  varying vec2 vMM;
  void main() {
    vec4 w = modelMatrix * vec4(position, 1.0);
    vMM = vec2(w.x, -w.z) * 1000.0;                    // glTF (x, y, z) = Blender (x, z, -y), in mm
    gl_Position = projectionMatrix * viewMatrix * w;
  }`;

// A knob's frames: frame k shows it turned k steps; at angle theta, frames floor(theta / step) and the next, each
// turned the rest of the way about the knob's axis, are blended. Footprint-filtered like the other renders.
const framesMaterial = (atlas, u) => new ShaderMaterial({
  uniforms: { atlas: { value: atlas }, axis: { value: u.rt_axis_mm }, grid: { value: [u.rt_cols, u.rt_rows] },
              span: { value: u.rt_span_mm }, cellPx: { value: u.rt_cell_px }, count: { value: u.rt_count },
              step: { value: u.rt_step_deg }, theta: { value: 0 } },
  vertexShader: MM_VERTEX,
  fragmentShader: /* glsl */ `
    uniform sampler2D atlas;
    uniform vec2 axis, grid;
    uniform float span, cellPx, count, step, theta;
    varying vec2 vMM;
    vec4 frame(float k, vec2 p) {                     // frame k, turned to theta, at p (mm from the axis)
      float d = radians(theta - k * step);
      vec2 f = 0.5 + mat2(cos(d), -sin(d), sin(d), cos(d)) * p / span;
      if (any(lessThan(f, vec2(0.0))) || any(greaterThan(f, vec2(1.0)))) return vec4(0.0);
      float i = mod(k, count), row = floor(i / grid.x), col = i - row * grid.x;
      vec4 c = texture(atlas, vec2((col + f.x) / grid.x, (row + 1.0 - f.y) / grid.y));
      return vec4(c.rgb * c.a, c.a);
    }
    void main() {
      vec2 fw = fwidth(vMM);
      ivec2 n = clamp(ivec2(ceil(fw * cellPx / span - 0.01)), 1, ${MAX_TAPS});
      vec2 st = fw / vec2(n), o = vMM - axis - 0.5 * fw + 0.5 * st;
      float a = theta / step, k0 = floor(a), t = a - k0;
      vec4 s = vec4(0.0);
      for (int j = 0; j < ${MAX_TAPS}; ++j) {
        if (j >= n.y) break;
        for (int i = 0; i < ${MAX_TAPS}; ++i) {
          if (i >= n.x) break;
          vec2 p = o + st * vec2(i, j);
          s += mix(frame(k0, p), frame(k0 + 1.0, p), t);
        }
      }
      s /= float(n.x * n.y);
      gl_FragColor = vec4(s.a > 0.0 ? s.rgb / s.a : vec3(0.0), s.a);
      #include <colorspace_fragment>
    }`,
  transparent: true, depthTest: false, depthWrite: false,
});

// The display: inside a lit dot's cell the all-lit render, elsewhere the base, chosen per footprint sample.
const displayMaterial = (lit, base, litRect, baseRect, grid, mask) => new ShaderMaterial({
  uniforms: { lit: { value: lit }, base: { value: base }, mask: { value: mask },
              litRect: { value: litRect }, baseRect: { value: baseRect }, grid: { value: grid } },
  vertexShader: MM_VERTEX,
  fragmentShader: /* glsl */ `
    uniform sampler2D lit, base, mask;
    uniform vec4 litRect, baseRect, grid;             // grid: x0, y0, pitch, dot (mm)
    varying vec2 vMM;
    vec2 uvIn(vec4 r, vec2 p) { vec2 f = (p - r.xy) / (r.zw - r.xy); return vec2(f.x, 1.0 - f.y); }
    bool on(vec2 p) {
      vec2 c = floor((p - grid.xy - 0.5 * grid.w) / grid.z + 0.5);
      if (any(lessThan(c, vec2(0.0))) || any(greaterThanEqual(c, vec2(${COLUMNS}.0, ${ROWS}.0)))) return false;
      return texelFetch(mask, ivec2(c), 0).r > 0.5;
    }
    void main() {
      vec2 fw = fwidth(vMM);
      float texel = (baseRect.z - baseRect.x) / float(textureSize(base, 0).x);
      ivec2 n = clamp(ivec2(ceil(fw / texel - 0.01)), 1, ${MAX_TAPS});
      vec2 step = fw / vec2(n), o = vMM - 0.5 * fw + 0.5 * step;
      vec3 s = vec3(0.0);
      for (int j = 0; j < ${MAX_TAPS}; ++j) {
        if (j >= n.y) break;
        for (int i = 0; i < ${MAX_TAPS}; ++i) {
          if (i >= n.x) break;
          vec2 p = o + step * vec2(i, j);
          s += on(p) ? texture(lit, uvIn(litRect, p)).rgb : texture(base, uvIn(baseRect, p)).rgb;
        }
      }
      gl_FragColor = vec4(s / float(n.x * n.y), 1.0);
      #include <colorspace_fragment>
    }`,
  transparent: true, depthTest: false, depthWrite: false,
});

// A painted mark that turns, coloured by its world normal from the matcap of its paint. The matcap is the sphere seen
// by the front camera: normal n sits at 0.5 + 0.5 n.xy / pad (Blender x, y), clamped inside the sphere's rim. Drawn
// over its knob's frames, front faces only.
const matcapMaterial = (matcap, pad) => new ShaderMaterial({
  uniforms: { matcap: { value: matcap }, pad: { value: pad } },
  vertexShader: /* glsl */ `
    varying vec3 vN;
    void main() { vN = mat3(modelMatrix) * normal; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }`,
  fragmentShader: /* glsl */ `
    uniform sampler2D matcap;
    uniform float pad;
    varying vec3 vN;
    void main() {
      vec3 n = normalize(vN);
      vec2 d = vec2(n.x, n.z);                         // Blender (x, -y): the image's u and v (rows top down)
      float l = length(d);
      if (l > 0.985) d *= 0.985 / l;
      gl_FragColor = vec4(texture(matcap, 0.5 + 0.5 * d / pad).rgb, 1.0);
      #include <colorspace_fragment>
    }`,
  transparent: true, depthTest: false, depthWrite: false,
});

// mm rect [x0, y0, x1, y1] of a quad, from its world bounds.
const rectOf = (mesh) => {
  mesh.geometry.computeBoundingBox();
  const b = mesh.geometry.boundingBox.clone().applyMatrix4(mesh.matrixWorld);
  return [b.min.x * 1000, -b.max.z * 1000, b.max.x * 1000, -b.min.z * 1000];
};
const ORDER = { base: 0, patch: 1, display: 2, frames: 3, mark: 4, insert: 5 };

export async function createPedal(stage, mapping, layout, url = 'fracture_runtime.glb') {
  const canvas = Object.assign(document.createElement('canvas'), { className: 'pedal' });
  canvas.setAttribute('aria-hidden', 'true');
  stage.prepend(canvas);

  const renderer = new WebGLRenderer({ canvas, antialias: true, alpha: true });
  renderer.outputColorSpace = SRGBColorSpace;          // the renders are display-referred sRGB: shown unchanged

  // The design's front camera (CAM_FRONT_ORTHO): looking down the panel normal, Blender +Y up the screen.
  const half = layout.camera.ortho_scale_mm / 2000, [cx, cy] = layout.camera.centre_mm.map((v) => v / 1000);
  const camera = new OrthographicCamera(-half, half, half, -half, 0.01, 2);
  camera.position.set(cx, 1, -cy);
  camera.up.set(0, 0, -1);
  camera.lookAt(cx, 0, -cy);

  const scene = new Scene();
  const pedal = (await new GLTFLoader().loadAsync(url)).scene;
  scene.add(pedal);
  pedal.updateMatrixWorld(true);

  const nodes = new Map(), quads = [];
  pedal.traverse((o) => {
    nodes.set(o.name, o);
    if (o.name.startsWith('HIT_')) o.visible = false;  // the page's controls are the hit targets
    if (o.isMesh && o.userData.rt_role) quads.push(o);
  });
  const role = (r) => quads.filter((q) => q.userData.rt_role === r);
  const shown = (mesh, order) => {
    const map = mesh.material.map;
    map.minFilter = LinearFilter;                      // the footprint filter replaces mipmaps
    map.generateMipmaps = false;
    mesh.material.dispose();
    mesh.material = quadMaterial(map);
    mesh.renderOrder = order;
  };

  const [base] = role('base');
  if (!base) throw new Error('the pedal asset has no RT_BASE');
  shown(base, ORDER.base);
  const patches = new Map();                           // group -> state -> mesh
  for (const q of role('patch')) {
    shown(q, ORDER.patch);
    const { rt_group: g, rt_state: s } = q.userData;
    if (!patches.has(g)) patches.set(g, new Map());
    patches.get(g).set(s, q);
  }
  for (const q of role('insert')) shown(q, ORDER.insert);

  // The display: an 89 x 7 mask of the lit dots over the all-lit render.
  const [lit] = role('display_lit');
  if (!lit) throw new Error('the pedal asset has no RT_DISPLAY_LIT');
  const maskData = new Uint8Array(COLUMNS * ROWS * 4);
  const mask = new DataTexture(maskData, COLUMNS, ROWS, RGBAFormat);
  mask.magFilter = mask.minFilter = NearestFilter;
  mask.needsUpdate = true;
  const g = lit.userData.rt_grid_mm, pitch = (g[2] - g[0] - 0.216) / (COLUMNS - 1);
  const litMap = lit.material.map;
  litMap.minFilter = LinearFilter;
  litMap.generateMipmaps = false;
  lit.material.dispose();
  lit.material = displayMaterial(litMap, base.material.uniforms.map.value, rectOf(lit), rectOf(base),
                                 [g[0], g[1], pitch, 0.216], mask);
  lit.renderOrder = ORDER.display;

  // The knobs and trims: their frames, and their painted marks shaded from their matcaps.
  const frames = new Map(), matcaps = new Map();       // node -> frames material; node -> matcap
  for (const q of role('frames')) {
    const atlas = q.material.map;
    atlas.minFilter = LinearFilter;
    atlas.generateMipmaps = false;
    q.material.dispose();
    q.material = framesMaterial(atlas, q.userData);
    q.renderOrder = ORDER.frames;
    frames.set(q.userData.rt_node, q.material);
  }
  for (const q of role('matcap')) {
    q.visible = false;                                 // a texture carrier, never drawn
    matcaps.set(q.userData.rt_node, { map: q.material.map, pad: q.userData.rt_pad });
  }
  const controls = new Map(mapping.controls.map((c) => [c, c.node && nodes.get(c.node)]));
  for (const [c, o] of controls) {
    if (c.kind !== 'knob' && c.kind !== 'trim') continue;
    if (!o) throw new Error(`the pedal asset has no ${c.node}`);
    if (!frames.has(c.node)) throw new Error(`the pedal asset has no frames for ${c.node}`);
    const mc = matcaps.get(c.node);
    o.traverse((m) => {
      if (!m.isMesh) return;
      if (m.material.name !== 'RT_KNOB_LINE' || !mc) throw new Error(`the pedal asset's ${m.name} has no matcap`);
      m.material.dispose();
      m.material = matcapMaterial(mc.map, mc.pad);
      m.renderOrder = ORDER.mark;
    });
  }

  // Rest poses, recorded once: each pose is rest x the value's rotation.
  const rest = new Map();
  for (const [c, o] of controls) if (o && (c.kind === 'knob' || c.kind === 'trim')) rest.set(o, o.quaternion.clone());
  const turn = (c, o, degrees) => {
    o.quaternion.copy(rest.get(o)).multiply(new Quaternion().setFromAxisAngle(UP, MathUtils.degToRad(degrees)));
    frames.get(c.node).uniforms.theta.value = degrees;
  };

  // Switch, button and LED groups: one patch shown per group, for the group's current state.
  const indicator = (id) => mapping.indicators.find((i) => i.parameter_id === id);
  const QUALITY = Object.keys(indicator('quality').states);
  const groups = new Map([...patches.keys()].map((k) => [k, { press: 'RELEASED', led: null, state: null }]));
  const group = (c) => (c.kind === 'toggle' ? `TOGGLE_${c.parameter_id}`
    : { seed: 'SEED', quality: 'MODE', bypass: 'BYPASS', preset_prev: 'PRESET_PREV', preset_next: 'PRESET_NEXT' }[c.parameter_id ?? c.action]);
  for (const c of mapping.controls) {
    const k = group(c);
    if (k && !patches.has(k)) throw new Error(`the pedal asset has no patches for ${k}`);
  }
  const refresh = (k) => {
    const s = groups.get(k), states = patches.get(k);
    const want = s.state ?? (s.led ? `${s.press}.${s.led}` : s.press), mesh = states.get(want);
    if (!mesh) throw new Error(`the pedal asset has no ${k} patch for ${want}`);
    for (const m of states.values()) m.visible = m === mesh;
  };
  // Until the plug-in's values arrive, the default states (the base shows them; the patches agree with it).
  groups.get('MODE').led = indicator('quality').default;
  groups.get('BYPASS').led = indicator('bypass').default;
  for (const c of mapping.controls) if (c.kind === 'toggle') groups.get(group(c)).state = c.default_state;
  for (const k of groups.keys()) refresh(k);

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
      if (control.kind === 'knob' || control.kind === 'trim') turn(control, o, knobAngle(control, v) - control.rest_angle_deg);
      else if (control.kind === 'toggle') {
        const on = Math.round(v) === Number(control.state_values[1]) ? 1 : 0;  // as controls.js
        groups.get(group(control)).state = control.states[on];
        refresh(group(control));
      }
      if (control.parameter_id === 'quality') { groups.get('MODE').led = QUALITY[Math.round(v * 3)]; refresh('MODE'); }
      if (control.parameter_id === 'bypass') { groups.get('BYPASS').led = v < 0.5 ? 'ON' : 'OFF'; refresh('BYPASS'); }
      invalidate();
    },
    press(control, down) {
      const k = group(control);
      groups.get(k).press = down ? 'PRESSED' : 'RELEASED';
      refresh(k);
      invalidate();
    },
    // The display's lit dots, [column, row] with row 0 at the bottom (display.js litDots).
    display(dots) {
      maskData.fill(0);
      for (const [c, r] of dots) {
        if (c >= 0 && c < COLUMNS && r >= 0 && r < ROWS) maskData.fill(255, (r * COLUMNS + c) * 4, (r * COLUMNS + c + 1) * 4);
      }
      mask.needsUpdate = true;
      invalidate();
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
        for (const u of Object.values(o.material?.uniforms ?? {})) if (u.value?.isTexture) u.value.dispose();
        for (const t of Object.values(o.material ?? {})) if (t?.isTexture) t.dispose();
        o.material?.dispose();
      });
      mask.dispose();
      renderer.dispose();
    },
  };
}
