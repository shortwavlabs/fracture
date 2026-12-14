// The 3D pedal: the private runtime GLB (docs/P3-ASSETS.md) drawn behind the page's controls.
// The DOM controls stay the pointer and focus targets, placed by p3-layout.json; this module only draws.
// Every pose is absolute (rest pose + the value's angle), so automation can never drift it.
// Renders on demand: one frame per change, nothing while idle.
import {
  Color, MathUtils, NeutralToneMapping, OrthographicCamera, PMREMGenerator, Quaternion, Scene,
  SRGBColorSpace, Vector3, WebGLRenderer,
} from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { RoomEnvironment } from 'three/examples/jsm/environments/RoomEnvironment.js';
import { knobAngle, LED_MODE_COLOURS } from './controls.js';

const EXPOSURE = 0.76;          // matched to the V03 front render (P3-INTEGRATION §10)
const LENS_GLOW = 2.2;          // emissive intensity of a lit LED lens
const TOGGLE_AXIS = new Vector3(1, 0, 0);  // levers tilt about the panel's X axis (Blender X = glTF X)
const UP = new Vector3(0, 1, 0);           // a knob turns about the panel normal (Blender Z = glTF Y)
const RECOVERY_KEY = 'fracture.graphicsRecovery';

export async function createPedal(stage, mapping, layout, url = 'fracture_runtime.glb') {
  const canvas = Object.assign(document.createElement('canvas'), { className: 'pedal' });
  canvas.setAttribute('aria-hidden', 'true');
  stage.prepend(canvas);

  const renderer = new WebGLRenderer({ canvas, antialias: true, alpha: true });
  renderer.outputColorSpace = SRGBColorSpace;
  renderer.toneMapping = NeutralToneMapping;
  renderer.toneMappingExposure = EXPOSURE;

  const scene = new Scene();
  const pmrem = new PMREMGenerator(renderer);
  const environment = pmrem.fromScene(new RoomEnvironment(), 0.04).texture;
  scene.environment = environment;
  pmrem.dispose();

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

  const ledMode = { lens: material('RT_LED_MODE_LENS'), die: material('RT_LED_MODE_DIE') };
  const ledBypass = { lens: material('RT_LED_BYPASS_LENS'), die: material('RT_LED_BYPASS_DIE') };
  const light = (led, rgb) => {
    led.lens.emissive = rgb ? new Color().setRGB(...rgb.map((v) => v / 255), SRGBColorSpace) : new Color(0);
    led.lens.emissiveIntensity = rgb ? LENS_GLOW : 0;
    led.die.emissive = led.lens.emissive;
    led.die.emissiveIntensity = rgb ? LENS_GLOW / 2 : 0;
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
        turn(o, TOGGLE_AXIS, at(on) - at(control.states.indexOf(control.default_state)));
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
      renderer.dispose();
    },
  };
}
