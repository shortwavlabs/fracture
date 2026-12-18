// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// FRACTURE GLB proof of concept: the exported PBR GLB in three.js, in a plain browser page (no JUCE).
// The rig is an earlier project's accepted configuration (the master's HDRI, its area lights as
// cards in a PMREM studio, the key softbox as a decaying spot light, local reflection probes above each control,
// Khronos PBR Neutral), re-derived from FRACTURE's own V03-final master. Nothing here is pre-rendered.
//   ?glb=asset/fracture_pbr.glb  &view=CAM_FRONT_ORTHO  &size=1440  &mode=Digital
//   &shots=name:view:size[:mode],…   capture each and POST it to /save/<name>.png, then title = "done"
//   &look={"scrim":1.6,…}            override any look value (lookdev); window.poc.lookdev({...}) does it live
// The rig itself (renderer, lights, materials, LEDs) is web/src/rig.js, the module the plug-in's editor draws with; this
// page adds what only QA needs: every camera, orbit, captures, look overrides, the studio probes.
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { createRig } from '/web/src/rig.js';

const Q = new URLSearchParams(location.search);
const $ = (id) => document.getElementById(id);
const status = (t) => { $('status').textContent = t; };
const canvas = $('c');
let rig, THREE, renderer, scene, pedal, look, stats, patch, cameras = {}, camera, orbit, viewName;

function setView(name) {
  const c = cameras[name]; if (!c) throw Error(`no camera ${name}`);
  viewName = name;
  // a depth range around the product: print lies 3 um above the paint, which a near plane at the lens cannot resolve
  const d = new THREE.Vector3().fromArray(c.position).distanceTo(new THREE.Vector3().fromArray(c.target)), near = Math.max(0.01, d - 0.2);
  if (c.type === 'ortho') { const h = c.ortho_scale / 2; camera = new THREE.OrthographicCamera(-h, h, h, -h, near, d + 3); }
  else camera = new THREE.PerspectiveCamera(c.fov, 1, near, d + 3);
  camera.position.fromArray(c.position); camera.up.fromArray(c.up); camera.lookAt(new THREE.Vector3().fromArray(c.target));
  orbit?.dispose();
  orbit = new OrbitControls(camera, canvas); orbit.target.fromArray(c.target); orbit.update();   // its constructor aims at the origin
  orbit.enabled = $('orbit').checked;
  orbit.addEventListener('change', render);
}

function render() {
  renderer.render(scene, camera);
  const i = renderer.info;
  status(`${viewName}  ${canvas.width}px  tris ${i.render.triangles.toLocaleString()}  calls ${i.render.calls}  tex ${i.memory.textures}  ` +
    `probes ${stats.probes ?? 0} (${stats.probeMs ?? 0} ms)  load ${stats.loadMs ?? '-'} ms  ${stats.mode ?? ''}`);
}

function lookdev(change = {}) {
  rig.bypass = $('bypass').checked;
  rig.lookdev(change);
  if (camera) render();
  return look;
}

function resize(size) {
  renderer.setPixelRatio(1); renderer.setSize(size, size, false);
  canvas.style.height = 'min(100vh, 100vw)'; canvas.style.width = 'min(100vh, 100vw)';
}

async function capture(name, view, size, mode) {
  if (mode) rig.setMode(mode);
  setView(view); resize(size); renderer.shadowMap.needsUpdate = true; render(); render();
  const blob = await new Promise((r) => canvas.toBlob(r, 'image/png'));
  const res = await fetch(`/save/${name}.png`, { method: 'POST', body: blob });
  if (!res.ok) throw Error(`save ${name}: ${res.status}`);
}

// ?probe=ball|card: what tools/glb/cycles_studio_probe.py renders in Cycles, here: a mirror ball or a white matte
// card at the pedal's place, the pedal hidden, linear at -4 EV. View PROBE. The pair calibrates the rig.
function studioProbe(kind) {
  pedal.visible = false; look.probes = 0; look.exposure = 1 / 16; look.linear = 1;
  look.groundAO = 0;             // the ground's baked map holds the pedal's shadow, and the pedal is hidden here
  const mesh = kind === 'ball'
    ? new THREE.Mesh(new THREE.SphereGeometry(0.02, 128, 64), new THREE.MeshStandardMaterial({ color: 0xffffff, metalness: 1, roughness: 0 }))
    : new THREE.Mesh(new THREE.CircleGeometry(0.02, 64).rotateX(-Math.PI / 2),
      new THREE.MeshPhysicalMaterial({ color: new THREE.Color(0.8, 0.8, 0.8), roughness: 1, specularIntensity: 0 }));
  mesh.position.y = kind === 'ball' ? 0.054 : 0.034; mesh.castShadow = mesh.receiveShadow = true; scene.add(mesh); patch(mesh.material);
  cameras.PROBE = { type: 'ortho', ortho_scale: 0.044, position: [0, 0.3, 0], target: [0, 0.034, 0], up: [0, 0, -1] };
}

async function main() {
  const glb = Q.get('glb') ?? (Q.get('candidate') ? 'asset/fracture_pbr_opt.glb' : 'asset/fracture_pbr.glb');
  const none = (k, d) => (Q.get(k) === 'none' ? null : Q.get(k) ?? d);
  [rig, cameras] = await Promise.all([
    createRig({ canvas, urls: { glb, hdri: Q.get('hdri') ?? 'asset/studio_small_09_2k.hdr', plateLight: none('platelight', 'asset/plate_light.png'), groundAO: none('groundao', 'asset/ground_ao.png') },
      // the rig's own values are the optimized candidate's (Phase C); without ?candidate=1 this is the Gate 4 reference
      look: { ...(Q.get('candidate') ? {} : { shadowTaps: 16 }), ...JSON.parse(Q.get('look') ?? '{}') },
      mode: Q.get('mode') ?? undefined, noProbe: Q.get('noprobe')?.split(',') ?? [], antialias: Q.get('aa') !== '0', preserveDrawingBuffer: true }),
    fetch('./cameras.json').then((r) => r.json())]);
  ({ THREE, renderer, scene, pedal, look, stats, patch } = rig);
  const { setMode, setLed, srgb, bakeProbes } = rig;
  for (const k of Object.keys(rig.MODES)) $('mode').add(new Option(k, k));
  for (const k of Object.keys(cameras)) $('view').add(new Option(k, k));
  if (Q.get('probe')) studioProbe(Q.get('probe'));

  setView(Q.get('view') ?? 'CAM_FRONT_ORTHO'); $('view').value = viewName; $('mode').value = stats.mode ?? '';
  resize(+(Q.get('size') ?? 1440));
  lookdev({});
  $('view').onchange = () => { setView($('view').value); render(); };
  $('mode').onchange = () => { setMode($('mode').value); render(); };
  $('bypass').onchange = () => lookdev({});
  $('orbit').onchange = () => { orbit.enabled = $('orbit').checked; };
  window.poc = { THREE, scene, renderer, pedal, look, lookdev, setView, setMode, setLed, srgb, bakeProbes, render, capture, stats, cameras,
    get camera() { return camera; }, get orbit() { return orbit; }, get viewName() { return viewName; } };
  if (Q.get('interactive')) await (await import('./interactive.js')).start(window.poc);      // Phase B: the controls move
  if (Q.get('bakeNormal')) stats.bake = await (await import('./bake_normal.js')).bakeNormal(window.poc, Q.get('bakeNormal'), +(Q.get('bakeSize') ?? 4096));      // Phase C
  const shots = Q.get('shots');
  if (shots) {
    for (const s of shots.split(',')) { const [name, view, size, mode] = s.split(':'); await capture(name, view, +size, mode); }
    await fetch('/save/status.json', { method: 'POST', body: JSON.stringify({ shots: shots.split(',').length, stats, look, info: renderer.info.render, at: Date.now() }) });
  }
  stats.readyMs = Math.round(performance.now());      // since the page's navigation began
  document.title = 'done';
}
main().catch((e) => { status(`ERROR ${e.message}\n${e.stack}`); document.title = 'error'; fetch('/save/status.json', { method: 'POST', body: JSON.stringify({ error: String(e), stack: e.stack }) }); });