// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// The 3D pedal: the private PBR GLB (docs/P3-ASSETS.md) lit and drawn in three.js behind the page's controls.
// The DOM controls stay the pointer and focus targets, placed by p3-layout.json; this module only draws.
//
// Genuine geometry and materials, lit by rig.js as the V03-final master is lit: nothing is pre-rendered. The default
// camera is the master's front camera; the ¾ views and the rotation (P4.2) move the camera, never the pedal or the rig.
// Every pose is absolute (the exported rest pose is the default; a value sets the angle), so automation cannot drift it.
// Draws on demand: one frame per change, a loop only while a switch or a button travels, nothing while idle.
import { Box3, OrthographicCamera, PerspectiveCamera, Spherical, Vector3, WebGLRenderTarget } from 'three';
import { createRig } from './rig.js';
import { QUALITY } from './controls.js';
import { drawDisplay, fontReady } from './display.js';

const RECOVERY_KEY = 'fracture.graphicsRecovery';
const ASSETS = { glb: 'fracture_pbr_opt.glb', hdri: 'studio_small_09_2k.hdr', plateLight: 'plate_light.png', groundAO: 'ground_ao.png' };
const BYPASS_RED = [255, 20, 12], TOGGLE_MS = 70, PRESS_MS = 45;
const TEXELS_PER_MM = 64, GLOW_MM = 0.6, LIFT = 1e-5;      // the preset display's texture
const rad = (d) => d * Math.PI / 180;
// The ¾ views: the master's ¾ cameras (tools/glb/harness/cameras.json) with a narrower lens (P4.0, approved for P4.2),
// each moved across its view so the pedal sits centred in the frame. Editor presets only: the GLB and the Blender
// cameras are untouched. glTF metres; up +Y.
const VIEWS = {
  'Right ¾': { fov: 21.09, at: [0.22071, 0.43874, 0.184], target: [0.01008, 0.0311, 0.00726] },
  'Left ¾': { fov: 20.90, at: [-0.23032, 0.44329, 0.14173], target: [-0.01178, 0.03089, 0.00517] },
  'Rear ¾': { fov: 20.90, at: [0.17963, 0.3917, -0.29062], target: [0.00733, 0.02872, -0.01494] },
};
// Rotation: at most 60° from vertical, the camera at least 30° above the plate (the owner's P4.2 review; P4.0 proposed
// 70°, and with the fit Rear ¾ at 70° showed past the 2 m ground in one corner).
const POLAR = [rad(0.6), rad(60)];
// During a rotation the frame widens just enough to keep the whole pedal inside the window's sides and clear of the
// header's and footer's bands (style.css: 1.4 + 9 mm of the 140 mm frame); never narrower than the view's own framing.
const FIT = { side: 0.95, band: 1 - 10.4 / 70 };      // NDC

// Convex hull of 2D points (monotone chain), counter-clockwise in screen space.
function hull(p) {
  p.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
  const cross = (o, a, b) => (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]);
  const half = (pts) => { const h = []; for (const q of pts) { while (h.length > 1 && cross(h[h.length - 2], h[h.length - 1], q) <= 0) h.pop(); h.push(q); } h.pop(); return h; };
  return [...half(p), ...half(p.slice().reverse())];
}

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

  // Views. Choosing Front puts this camera back exactly as above. One perspective camera serves every ¾ view and its
  // rotation: three.js keeps a transmission target (the glass) per camera, the size of the canvas, so the inactive
  // camera's is released (passes) and the editor never holds two.
  const FRONT = { position: camera.position.clone(), up: camera.up.clone(), target: new Vector3(cx, 0.034, -cy) };
  const persp = new PerspectiveCamera(21, 1, 0.05, 3);
  const target = FRONT.target.clone(), passes = new Map(), setSize = WebGLRenderTarget.prototype.setSize;
  let active = camera, viewName = 'Front', home = true, size = 1;
  const render = () => {
    if (passes.has(active)) { renderer.render(scene, active); return; }
    const cam = active;      // three.js sizes the camera's transmission target at each frame: note it, once
    WebGLRenderTarget.prototype.setSize = function (...a) { if (this.samples > 0 && this.texture.generateMipmaps) passes.set(cam, this); return setSize.apply(this, a); };
    try { renderer.render(scene, cam); } finally { WebGLRenderTarget.prototype.setSize = setSize; }
    if (!passes.has(cam)) passes.set(cam, null);
  };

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
    render();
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

  // Hit regions follow the camera: each control's GLB hit proxy (HIT_*, hidden), projected; and the display's lit plane,
  // for its tooltip.
  const hits = new Map(mapping.controls.map((c) => [c.hit, pedal.getObjectByName(c.hit)]));
  for (const [name, mesh] of hits) if (!mesh?.geometry) throw new Error(`the pedal asset has no hit proxy ${name}`);
  hits.set('display', lit);
  const p = new Vector3(), sph = new Spherical(), offset = new Vector3();

  // The pedal's extent for the frame's fit: the corners of each visible part's box (a little generous on round parts).
  const corners = [], box = new Box3();
  pedal.traverse((o) => { if (o.isMesh && o.visible && !o.name.startsWith('HIT_')) { box.setFromObject(o);
    for (const x of [box.min.x, box.max.x]) for (const y of [box.min.y, box.max.y]) for (const z of [box.min.z, box.max.z]) corners.push(new Vector3(x, y, z)); } });
  const extent = () => {      // NDC at zoom 1: the widest x, the highest and the lowest y
    active.updateMatrixWorld();
    let x = 0, top = 0, bottom = 0;
    for (const c of corners) { p.copy(c).project(active); x = Math.max(x, Math.abs(p.x)); top = Math.max(top, p.y); bottom = Math.max(bottom, -p.y); }
    return { x: x / active.zoom, top: top / active.zoom, bottom: bottom / active.zoom };
  };
  const limitsOf = (e) => ({ x: Math.max(FIT.side, e.x), top: Math.max(FIT.band, e.top), bottom: Math.max(FIT.band, e.bottom) });
  let limits = limitsOf(extent());      // the view's: its own framing where it already reaches further than FIT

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
    canvas, rig, camera, persp, tweens, draw,      // rig, the cameras, tweens and draw: for the editor harness's measurements only
    rendered,
    get active() { return active; },
    get target() { return target; },
    // The camera: at a named view exactly (home), or rotated from it.
    view(name) {
      const v = VIEWS[name], next = v ? persp : camera;
      if (v) {
        persp.fov = v.fov; persp.position.fromArray(v.at); target.fromArray(v.target);
        const d = persp.position.distanceTo(target);
        persp.near = Math.max(0.05, d - 0.25); persp.far = d + 2.5; persp.zoom = 1; persp.updateProjectionMatrix();
        persp.up.set(0, 1, 0); persp.lookAt(target);
      } else {
        camera.position.copy(FRONT.position); camera.up.copy(FRONT.up); target.copy(FRONT.target); camera.lookAt(target);
        camera.zoom = 1; camera.updateProjectionMatrix();
      }
      if (next !== active) { passes.get(active)?.dispose(); active = next; }      // three.js allocates it again if used
      limits = limitsOf(extent());
      viewName = v ? name : 'Front'; home = true;
      invalidate(false);
    },
    // Rotation about the view's target, by angles in radians (OrbitControls' convention); from Front the camera stays
    // orthographic, so a rotation starts without a change of projection. The distance never changes; the frame widens
    // only as the fit needs (FIT), and the view's own framing returns with the view.
    orbit(dTheta, dPhi) {
      sph.setFromVector3(offset.subVectors(active.position, target));
      sph.theta += dTheta; sph.phi = Math.min(POLAR[1], Math.max(POLAR[0], sph.phi + dPhi));
      active.position.copy(target).add(offset.setFromSpherical(sph));
      active.up.set(0, 1, 0); active.lookAt(target);
      const e = extent();
      active.zoom = Math.min(1, limits.x / e.x, limits.top / e.top, limits.bottom / e.bottom); active.updateProjectionMatrix();
      home = false;
      invalidate(false);
    },
    get viewName() { return viewName; },
    get home() { return home; },
    isFront() { return home && viewName === 'Front'; },
    // Each hit region on the canvas (CSS px): its convex outline, and its mean depth (NDC z, larger = farther).
    silhouettes() {
      active.updateMatrixWorld();      // project() uses the camera's inverse, which three.js otherwise updates only when it draws
      const out = new Map();
      for (const [name, mesh] of hits) {
        mesh.updateWorldMatrix(true, false);
        const pos = mesh.geometry.attributes.position, pts = [];
        let z = 0;
        for (let i = 0; i < pos.count; i++) {
          p.fromBufferAttribute(pos, i).applyMatrix4(mesh.matrixWorld).project(active);
          pts.push([(p.x + 1) / 2 * size, (1 - p.y) / 2 * size]); z += p.z;
        }
        out.set(name, { outline: hull(pts), depth: z / pos.count });
      }
      return out;
    },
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
      size = px;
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
