// The 3D pedal: the private PBR GLB (docs/P3-ASSETS.md) lit and drawn in three.js behind the page's controls.
// The DOM controls stay the pointer and focus targets, placed by p3-layout.json; this module only draws.
//
// Genuine geometry and materials, lit by rig.js as the V03-final master is lit: nothing is pre-rendered. The camera is
// the master's front camera and never moves here (orbit and the other cameras are the QA harness's, tools/glb/harness).
// Every pose is absolute (the exported rest pose is the default; a value sets the angle), so automation cannot drift it.
// Draws on demand: one frame per change, a loop only while a switch or a button travels, nothing while idle.
import { OrthographicCamera } from 'three';
import { createRig } from './rig.js';
import { QUALITY } from './controls.js';
import { drawDisplay, fontReady } from './display.js';

const RECOVERY_KEY = 'fracture.graphicsRecovery';
const ASSETS = { glb: 'fracture_pbr_opt.glb', hdri: 'studio_small_09_2k.hdr', plateLight: 'plate_light.png', groundAO: 'ground_ao.png' };
const BYPASS_RED = [255, 20, 12], TOGGLE_MS = 70, PRESS_MS = 45;
const TEXELS_PER_MM = 64, GLOW_MM = 0.6, LIFT = 1e-5;      // the preset display's texture
const rad = (d) => d * Math.PI / 180;

export async function createPedal(stage, mapping, layout, urls = ASSETS) {
  const canvas = Object.assign(document.createElement('canvas'), { className: 'pedal' });
  canvas.setAttribute('aria-hidden', 'true');
  stage.prepend(canvas);

  // Tests only (tests/editor_harness.mm --look): look overrides for this page, kept across its reload.
  let test = null; try { test = JSON.parse(sessionStorage.getItem('fractureTest')); } catch { /* no storage, or not JSON: the product's look */ }
  const rig = await createRig({ canvas, urls, look: test ?? {} });
  const { THREE, renderer, scene, pedal } = rig;

  // The design's front camera (CAM_FRONT_ORTHO): 0.5 m up the panel normal, Blender +Y up the screen. The depth range
  // is kept around the product: print lies 3 um above the paint, which a near plane at the lens cannot resolve.
  const half = layout.camera.ortho_scale_mm / 2000, [cx, cy] = layout.camera.centre_mm.map((v) => v / 1000);
  const camera = new OrthographicCamera(-half, half, half, -half, 0.266, 3.466);
  camera.position.set(cx, 0.5, -cy);
  camera.up.set(0, 0, -1);
  camera.lookAt(cx, 0.034, -cy);

  // Coalesced drawing. The shadow maps are redrawn only when a part moved.
  const tweens = new Map();       // node -> { set(k), from, to, t0, ms, down, then }
  let pending = 0, dirty = true, state = 'ready', firstFrame;
  const rendered = new Promise((resolve) => { firstFrame = resolve; });      // the first frame actually drawn (main.js)
  const draw = (now = performance.now()) => {
    pending = 0;
    if (state !== 'ready') return;
    let moved = dirty; dirty = false;
    for (const [node, t] of tweens) {
      const k = Math.min(1, (now - t.t0) / t.ms);
      t.set(t.from + (t.to - t.from) * k * k * (3 - 2 * k)); moved = true;
      if (k === 1) { tweens.delete(node); t.then?.(); }
    }
    if (moved) renderer.shadowMap.needsUpdate = true;
    renderer.render(scene, camera);
    if (rig.stats.firstFrameAt === undefined) { rig.stats.firstFrameAt = performance.now(); firstFrame(); }
    if (tweens.size) pending ||= requestAnimationFrame(draw);
  };
  const invalidate = (moved = true) => { dirty ||= moved; if (state === 'ready') pending ||= requestAnimationFrame(draw); };
  const tween = (node, get, set, to, ms) => { tweens.set(node, { set, from: get(), to, t0: performance.now(), ms }); invalidate(); };

  // Poses, from the exported rest transforms. Every control at its default must be the exported pose: the rules below
  // are checked against the file, so an asset that does not match the mapping is refused (the page then draws flat).
  const node = (c) => { const n = pedal.getObjectByName(c.node); if (!n) throw new Error(`the pedal asset has no node ${c.node}`); return n; };
  const knobY = (c, v) => rad(c.range_deg[1] - (c.range_deg[1] - c.range_deg[0]) * v);       // glTF +Y = Blender +Z
  const toggleZ = (c, v) => -rad(c.state_angles_deg[Math.round(v) === Number(c.state_values[1]) ? 1 : 0]);   // about glTF Z, reversed
  const rest = new Map(), near = (a, b) => Math.abs(a - b) < 2e-3;
  for (const c of mapping.controls) {
    const n = node(c), e = new THREE.Euler().setFromQuaternion(n.quaternion, 'YXZ');
    rest.set(n, n.position.y);
    let ok;
    if (c.kind === 'knob' || c.kind === 'trim') ok = near(Math.sin(e.y), Math.sin(knobY(c, c.default))) && near(Math.cos(e.y), Math.cos(knobY(c, c.default)));
    else if (c.kind === 'toggle') ok = near(e.z, toggleZ(c, c.state_values[c.states.indexOf(c.default_state)]));
    else ok = near(n.userData.press_offset * 1000, c.press_offset_mm);
    if (!ok) throw new Error(`the pedal asset's ${c.node} does not match the control mapping`);
  }

  // The preset name is lit dots ON the display: a canvas texture on a plane lying on the GLB's own dot lattice, under
  // its glass. Its light is added after the glass is drawn (seen through three.js's transmission it would be blurred
  // and tone-mapped with the glass), so the glass over it stops writing depth; nothing else lies under it.
  const lattice = pedal.getObjectByName('GG_HW_DisplayDotGrid'), glass = pedal.getObjectByName('GG_HW_DisplayWindow');
  if (!lattice || !glass) throw new Error('the pedal asset has no preset display');
  lattice.geometry.computeBoundingBox();
  const lb = lattice.geometry.boundingBox;
  const grid = [lb.min.x * 1000, -lb.max.z * 1000, lb.max.x * 1000, -lb.min.z * 1000];      // mm, y up the panel (glTF -z)
  const area = [grid[0] - GLOW_MM, grid[1] - GLOW_MM, grid[2] + GLOW_MM, grid[3] + GLOW_MM];
  await fontReady();
  const dots = document.createElement('canvas');
  const drawDots = (name) => drawDisplay(dots, name, { area, grid, scale: TEXELS_PER_MM / (window.devicePixelRatio || 1) });   // the same texels at any density
  drawDots('');      // sized before its texture exists: a texture's size is fixed at its first upload
  const dotsMap = new THREE.CanvasTexture(dots);
  dotsMap.colorSpace = THREE.SRGBColorSpace; dotsMap.anisotropy = renderer.capabilities.getMaxAnisotropy();
  const lit = new THREE.Mesh(new THREE.PlaneGeometry((area[2] - area[0]) / 1000, (area[3] - area[1]) / 1000).rotateX(-Math.PI / 2),
    new THREE.MeshBasicMaterial({ map: dotsMap, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false, toneMapped: false,
      polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }));
  glass.onBeforeRender = (r, s, c, g, material) => { material.depthWrite = false; };      // at each draw: the probes give the glass its own material
  lit.position.set((lb.min.x + lb.max.x) / 2, lb.max.y + LIFT, (lb.min.z + lb.max.z) / 2);
  lit.renderOrder = 1; lit.castShadow = lit.receiveShadow = false;
  lattice.add(lit);

  const tLook = performance.now();
  rig.lookdev();      // the studio, the key lights and the reflection probes
  rig.stats.lookdevMs = Math.round(performance.now() - tLook);      // of which rig.stats.probeMs is the probes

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
    canvas, rig, camera, tweens, draw,      // rig, camera, tweens and draw: for the editor harness's measurements only
    rendered,
    // Visual state for one control's normalised value (the binding's subscriber).
    visual(c, v) {
      const n = node(c);
      if (c.kind === 'knob' || c.kind === 'trim') { n.rotation.set(0, knobY(c, v), 0); invalidate(); }
      else if (c.kind === 'toggle') tween(n, () => n.rotation.z, (z) => n.rotation.set(0, 0, z), toggleZ(c, v), TOGGLE_MS);
      else if (c.parameter_id === 'quality') { rig.setMode(QUALITY[Math.round(v * 3)]); invalidate(false); }
      else if (c.parameter_id === 'bypass') { rig.bypass = v < 0.5; rig.setLed('LED_BYPASS', rig.srgb(...BYPASS_RED), rig.bypass); invalidate(false); }
    },
    // A release waits for the cap to reach the bottom: a click's down and up can arrive inside one frame, and the cap
    // would never be seen to move.
    press(c, down) {
      const n = node(c), go = () => { tween(n, () => n.position.y, (y) => { n.position.y = y; }, rest.get(n) + (down ? c.press_offset_mm / 1000 : 0), PRESS_MS); tweens.get(n).down = down; };
      const t = tweens.get(n);
      if (!down && t?.down) t.then = go; else go();
    },
    // The preset name, lit on the display (display.js truncates a long one).
    display(name) { drawDots(name); dotsMap.needsUpdate = true; invalidate(false); },
    resize(px) {
      renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
      renderer.setSize(px, px);
      if (pending) cancelAnimationFrame(pending);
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
      rig.dispose();
    },
  };
}
