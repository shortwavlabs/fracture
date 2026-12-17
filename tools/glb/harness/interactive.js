// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Phase B: the pedal's controls move. The editor's own page logic (web/src: controls, mock backend, dot-matrix
// display) drives the GLB's nodes; nothing in web/ is changed. Front view only: the hit boxes and the display are
// laid out on the panel plane as the editor's camera frames it (docs/design/p3-layout.json).
//   ?interactive=1 &size=620|720|840|980 (CSS px) &dpr=1|2 (default: the display's) &name=TEXT (the preset display)
import { buildControls, QUALITY } from '/web/src/controls.js';
import { connect } from '/web/src/bridge.js';
import { drawDisplay, fitName, fontReady } from '/web/src/display.js';

const Q = new URLSearchParams(location.search);
const $ = (id) => document.getElementById(id);
const rad = (d) => d * Math.PI / 180;
const RED = [255, 20, 12], TOGGLE_MS = 70, PRESS_MS = 45;
const DISPLAY_GAIN = 1;      // the lit dots' radiance, x the editor's dot colour

export async function start(poc) {
  const { THREE, pedal, renderer, stats } = poc, canvas = renderer.domElement, stage = $('stage');
  const [mapping, layout] = await Promise.all(['/design/p2-mapping-v03.json', '/design/p3-layout.json'].map((u) => fetch(u).then((r) => r.json())));
  document.body.classList.add('interactive');
  const dprGiven = Q.get('dpr');
  if (dprGiven) Object.defineProperty(window, 'devicePixelRatio', { get: () => +dprGiven, configurable: true });   // display.js reads it

  // --- drawing on demand: one frame per change, a loop only while something travels ---
  const tweens = new Map();       // node -> { set(k), from, to, t0, ms }
  let pending = 0;
  stats.frames = 0; stats.shadowFrames = 0;
  const draw = (now) => {
    pending = 0;
    let moved = draw.dirty; draw.dirty = false;
    for (const [node, t] of tweens) {
      const k = Math.min(1, (now - t.t0) / t.ms);
      t.set(t.from + (t.to - t.from) * k * k * (3 - 2 * k)); moved = true;
      if (k === 1) { tweens.delete(node); t.then?.(); }
    }
    if (moved) { renderer.shadowMap.needsUpdate = true; stats.shadowFrames++; }
    poc.render(); stats.frames++;
    if (tweens.size) pending ||= requestAnimationFrame(draw);
  };
  const invalidate = (moved = true) => { draw.dirty ||= moved; pending ||= requestAnimationFrame(draw); };
  const tween = (node, get, set, to, ms) => { tweens.set(node, { set, from: get(), to, t0: performance.now(), ms }); invalidate(); };

  // --- poses, from the exported rest transforms ---
  const node = (c) => { const n = pedal.getObjectByName(c.node); if (!n) throw Error(`no node ${c.node}`); return n; };
  const knobY = (c, v) => rad(c.range_deg[1] - (c.range_deg[1] - c.range_deg[0]) * v);       // glTF +Y = Blender +Z
  const toggleZ = (c, v) => -rad(c.state_angles_deg[Math.round(v) === Number(c.state_values[1]) ? 1 : 0]);   // the export turns about glTF Z, reversed
  const rest = new Map();         // node -> its exported y (press travel is relative to it)
  // Every control at its default must be the exported pose: the pose rules above are read off the file, not its notes.
  const near = (a, b) => Math.abs(a - b) < 2e-3;
  for (const c of mapping.controls) {
    const n = node(c), e = new THREE.Euler().setFromQuaternion(n.quaternion, 'YXZ');
    rest.set(n, n.position.y);
    if (c.kind === 'knob' || c.kind === 'trim') { if (!near(Math.sin(e.y), Math.sin(knobY(c, c.default))) || !near(Math.cos(e.y), Math.cos(knobY(c, c.default)))) throw Error(`${c.node}: rest pose is not its default`); }
    else if (c.kind === 'toggle') { if (!near(e.z, toggleZ(c, c.state_values[c.states.indexOf(c.default_state)]))) throw Error(`${c.node}: rest pose is not its default`); }
    else if (!near(n.userData.press_offset * 1000, c.press_offset_mm)) throw Error(`${c.node}: press travel differs from the mapping`);
  }
  stats.restPoses = mapping.controls.length;

  const bypassLed = (on) => { $('bypass').checked = on; poc.setLed('LED_BYPASS', poc.srgb(...RED), on); };
  const pedalUi = {
    visual(c, v) {
      const n = node(c);
      if (c.kind === 'knob' || c.kind === 'trim') { n.rotation.set(0, knobY(c, v), 0); invalidate(); }
      else if (c.kind === 'toggle') tween(n, () => n.rotation.z, (z) => n.rotation.set(0, 0, z), toggleZ(c, v), TOGGLE_MS);
      else if (c.parameter_id === 'quality') { poc.setMode(QUALITY[Math.round(v * 3)]); $('mode').value = poc.stats.mode; invalidate(false); }
      else if (c.parameter_id === 'bypass') { bypassLed(v < 0.5); invalidate(false); }
    },
    // A release waits for the cap to reach the bottom: a click's down and up can arrive inside one frame (the nav
    // keys release as soon as the preset call answers), and the cap would never be seen to move.
    press(c, down) {
      const n = node(c), go = () => { tween(n, () => n.position.y, (y) => { n.position.y = y; }, rest.get(n) + (down ? c.press_offset_mm / 1000 : 0), PRESS_MS); tweens.get(n).down = down; };
      const t = tweens.get(n);
      if (!down && t?.down) t.then = go; else go();
    },
  };

  // --- the editor's backend stand-in, with what the plug-in does and the mock leaves out ---
  const ids = [...new Set(mapping.controls.filter((c) => c.parameter_id).map((c) => c.parameter_id))];
  const backend = await connect(ids), P = backend.parameters, mock = backend.call.preset;
  let status = await backend.call.sync(), relock = 0;
  backend.call.preset = (op, a) => op === 'step' ? mock('factory', (status.preset.index + a + status.factory.length) % status.factory.length) : mock(op, a);
  backend.call.seed = (down) => {       // src/plugin/PluginEditor.cpp: a press gates; a 4 s hold re-locks Continuous
    clearTimeout(relock);
    if (down) { P.get('seedMode').set(1); relock = setTimeout(() => P.get('seedMode').set(0), 4000); }
    return Promise.resolve(down);
  };
  const mode0 = stats.mode;      // the mode the page opened in
  const defaults = () => { for (const c of mapping.controls) {
    if (c.kind === 'knob' || c.kind === 'trim') P.get(c.parameter_id).set(c.default);
    if (c.kind === 'toggle') P.get(c.parameter_id).set(Number(c.state_values[c.states.indexOf(c.default_state)]));
  } P.get('quality').set(QUALITY.indexOf(mode0) / 3); P.get('bypass').set(0); };

  // --- the page: the editor's controls over their hit boxes, the preset display over the blank screen ---
  const texts = { subscribe() {} }, ui = { cleanups: [], onVisual: pedalUi.visual, onPress: pedalUi.press, onMode() {} };
  const controls = buildControls(stage, mapping, layout, backend, texts, ui);
  // The preset name is lit dots ON the display: a canvas texture on a plane lying on the GLB's own dot lattice, under
  // its glass, a child of the lattice mesh. Its place, turn and size are that mesh's; nothing is laid out on the page.
  // Its light is added after the glass is drawn: seen through three.js's transmission it would be blurred and
  // tone-mapped with the glass (measured: half the brightness, dots smeared). So the glass over it stops writing
  // depth (nothing else lies under it), and the plane is still depth-tested against every opaque part in front.
  const lattice = pedal.getObjectByName('GG_HW_DisplayDotGrid'), TEXELS_PER_MM = 64, GLOW_MM = 0.6, LIFT = 1e-5;
  lattice.geometry.computeBoundingBox();
  const lb = lattice.geometry.boundingBox, mm = (v) => v * 1000;
  const grid = [mm(lb.min.x), -mm(lb.max.z), mm(lb.max.x), -mm(lb.min.z)];      // the lattice in the node's own mm, y up the panel (glTF -z)
  const area = [grid[0] - GLOW_MM, grid[1] - GLOW_MM, grid[2] + GLOW_MM, grid[3] + GLOW_MM];
  await fontReady();
  const display = document.createElement('canvas');
  drawDisplay(display, '', { area, grid, scale: TEXELS_PER_MM / window.devicePixelRatio });      // sized before its texture exists: a texture's size is fixed at its first upload
  const displayMap = new THREE.CanvasTexture(display);
  displayMap.colorSpace = THREE.SRGBColorSpace; displayMap.anisotropy = renderer.capabilities.getMaxAnisotropy();
  const displayLit = new THREE.Mesh(new THREE.PlaneGeometry((area[2] - area[0]) / 1000, (area[3] - area[1]) / 1000).rotateX(-Math.PI / 2),
    new THREE.MeshBasicMaterial({ map: displayMap, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false, toneMapped: false,
      polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }));
  // set at each draw, not once: re-capturing the probes gives the glass a fresh material
  pedal.getObjectByName('GG_HW_DisplayWindow').onBeforeRender = (r, sc, cam, geo, material) => { material.depthWrite = !displayLit.visible; };
  displayLit.material.color.setScalar(+(Q.get('displayGain') ?? DISPLAY_GAIN));
  displayLit.position.set((lb.min.x + lb.max.x) / 2, lb.max.y + LIFT, (lb.min.z + lb.max.z) / 2);
  displayLit.name = 'DISPLAY_PRESET_Lit'; displayLit.renderOrder = 1; displayLit.castShadow = displayLit.receiveShadow = false;
  lattice.add(displayLit);
  await fontReady();
  const span = layout.camera.ortho_scale_mm, [cx, cy] = layout.camera.centre_mm;
  let size = +(Q.get('size') ?? 720), scale = size / span, name = Q.get('name') ?? status.preset.name, front = true;
  const place = (e, [x0, y0, x1, y1]) => Object.assign(e.style, { left: `${(x0 - cx + span / 2) * scale}px`, top: `${(span / 2 - (y1 - cy)) * scale}px`,
    width: `${(x1 - x0) * scale}px`, height: `${(y1 - y0) * scale}px` });
  const showName = () => {
    drawDisplay(display, name, { area, grid, scale: TEXELS_PER_MM / window.devicePixelRatio });      // the same texels at any display density
    displayMap.needsUpdate = true; stats.displayDraws = (stats.displayDraws ?? 0) + 1;
    canvas.setAttribute('aria-label', `FRACTURE pedal. Preset display: ${name}`); $('name').value = name; invalidate(false);
  };
  const relayout = () => {
    scale = size / span;
    const px = Math.round(size * window.devicePixelRatio);
    renderer.setPixelRatio(1); renderer.setSize(px, px, false);
    canvas.style.width = canvas.style.height = `${size}px`;
    for (const e of controls) place(e, JSON.parse(e.dataset.box));
    invalidate(false);
  };
  const setFront = () => { front = poc.viewName === 'CAM_FRONT_ORTHO' && !$('orbit').checked; for (const e of controls) e.hidden = !front; };
  let preset = status.preset.name;      // a name typed in the bar stays until the preset itself changes
  backend.on('fractureState', (s) => { status = s; if (s.preset.name !== preset) { preset = name = s.preset.name; showName(); } });
  const endAll = () => ui.cleanups.forEach((f) => f());
  window.addEventListener('blur', endAll);

  for (const s of [620, 720, 840, 980]) $('size').add(new Option(`${s} px`, s));
  $('size').value = size; $('size').onchange = () => { size = +$('size').value; relayout(); };
  $('name').onchange = () => { name = $('name').value; showName(); };
  $('defaults').onclick = defaults;
  $('bypass').onchange = () => P.get('bypass').set($('bypass').checked ? 0 : 1);
  $('mode').onchange = () => P.get('quality').set(QUALITY.indexOf($('mode').value) / 3);
  $('view').onchange = () => { poc.setView($('view').value); setFront(); invalidate(false); };
  // leaving orbit returns to the chosen camera: the hit boxes are laid out for it, not for where the orbit stopped
  $('orbit').onchange = () => { if ($('orbit').checked) poc.orbit.enabled = true; else poc.setView($('view').value); setFront(); invalidate(false); };
  matchMedia(`(resolution: ${window.devicePixelRatio}dppx)`).addEventListener('change', relayout);

  defaults(); relayout(); showName(); setFront();

  // --- evidence: the frame as drawn (the display is in it) ---
  const settle = () => new Promise((r) => { const wait = () => (pending || tweens.size ? requestAnimationFrame(wait) : r()); wait(); });
  async function capture(file, opts = {}) {
    if (opts.name !== undefined) { name = opts.name; showName(); }
    if (opts.size || opts.dpr || opts.name !== undefined) capture.resize(opts.size, opts.dpr);
    await settle(); renderer.shadowMap.needsUpdate = true; poc.render(); poc.render();
    const out = Object.assign(document.createElement('canvas'), { width: canvas.width, height: canvas.height }), g = out.getContext('2d');
    g.drawImage(canvas, 0, 0);
    const res = await fetch(`/save/${file}.png`, { method: 'POST', body: await new Promise((r) => out.toBlob(r, 'image/png')) });
    if (!res.ok) throw Error(`save ${file}: ${res.status}`);
  }
  // --- the unoptimized scene's cost (the baseline for the optimization that follows) ---
  // A frame is timed from the draw call to a one-pixel read-back, which waits for the GPU to finish it.
  async function perf({ n = 40, sizes = [620, 720, 840, 980], dprs = [1, 2] } = {}) {
    const gl = renderer.getContext(), one = new Uint8Array(4), knob = pedal.getObjectByName('CTRL_PITCH_ROTATE'), y0 = knob.rotation.y;
    const timed = (each) => {
      const t = [];
      for (let i = 0; i < n; i++) { each(i); const t0 = performance.now(); poc.render(); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, one); t.push(performance.now() - t0); }
      t.sort((a, b) => a - b);
      return { median: +t[n >> 1].toFixed(1), p90: +t[Math.floor(n * 0.9)].toFixed(1), max: +t[n - 1].toFixed(1) };
    };
    const frames = {};
    for (const s of sizes) for (const d of dprs) {
      await capture.resize(s, d); await settle();
      frames[`${s}@${d}x`] = { buffer: canvas.width,
        still: timed(() => {}),                                                                        // nothing moved: no shadow pass
        turning: timed((i) => { knob.rotation.y = y0 + i * 0.05; renderer.shadowMap.needsUpdate = true; }) };   // a knob turns: six shadow maps redrawn
      knob.rotation.y = y0;
    }
    // paced by the display, as a drag is: frames drawn in two seconds of turning one knob, at the default editor size
    const drag = {};
    for (const d of dprs) {
      await capture.resize(720, d); await settle();
      const before = stats.frames, t0 = performance.now(); let ticks = 0;
      await new Promise((r) => { const step = () => { set('pitch', 0.5 + 0.4 * Math.sin(performance.now() / 300)); ticks++; performance.now() - t0 < 2000 ? requestAnimationFrame(step) : r(); }; requestAnimationFrame(step); });
      await settle(); drag[`720@${d}x`] = { seconds: 2, framesDrawn: stats.frames - before, displayTicks: ticks };
    }
    defaults(); await settle();
    const idle0 = stats.frames; await new Promise((r) => setTimeout(r, 3000));
    const idle = { seconds: 3, framesDrawn: stats.frames - idle0, loopPending: !!pending };
    // memory: what the page can see. GPU bytes are estimated from sizes (RGBA8 with mipmaps; half-float environments)
    const textures = new Map(), envs = new Map(); let geometry = 0, triangles = 0; const geos = new Set();
    pedal.traverse((o) => {
      if (!o.isMesh) return;
      if (!geos.has(o.geometry)) { geos.add(o.geometry); for (const a of Object.values(o.geometry.attributes)) geometry += a.array.byteLength; geometry += o.geometry.index?.array.byteLength ?? 0;
        triangles += (o.geometry.index?.count ?? o.geometry.attributes.position.count) / 3; }
      for (const m of [o.material, o.material.userData.probeOf]) for (const v of Object.values(m ?? {})) if (v?.isTexture && v.image?.width) textures.set(v.uuid, v.image.width * v.image.height);
      if (o.material.envMap) envs.set(o.material.envMap.uuid, 1);
    });
    const sum = (m) => [...m.values()].reduce((a, b) => a + b, 0), MB = (b) => +(b / 2 ** 20).toFixed(1);
    const envCount = envs.size;
    const shadows = poc.scene.children.filter((o) => o.isSpotLight && o.castShadow).length;
    const memory = { jsHeapUsedMB: performance.memory ? MB(performance.memory.usedJSHeapSize) : null, renderer: { ...renderer.info.memory },
      estimatedGpuMB: { materialTextures: MB(sum(textures) * 4 * 4 / 3), materialTextureCount: textures.size, probeEnvironments: MB(envCount * 384 * 512 * 8), probeEnvironmentCount: envCount,      // a 128 px PMREM atlas, half float (its image has no size to read)
        shadowMaps: MB(shadows * poc.look.shadowMap ** 2 * 4), shadowMapCount: shadows, geometry: MB(geometry) }, triangles: Math.round(triangles) };
    const out = { at: new Date().toISOString(), userAgent: navigator.userAgent, hidden: document.hidden, gpu: gl.getParameter(gl.getExtension('WEBGL_debug_renderer_info')?.UNMASKED_RENDERER_WEBGL ?? gl.RENDERER),
      load: { glbAndHdriMs: stats.loadMs, probesMs: stats.probeMs, readyMs: stats.readyMs }, frames, drag, idle, memory, drawCalls: renderer.info.render.calls };
    await fetch('/save/perf.json', { method: 'POST', body: JSON.stringify(out, null, 1) });
    return out;
  }
  // --- the benchmark (Phase C): one editor size, both densities; every figure with its spread, and whether the page was on screen ---
  // still / turning: draw to a one-pixel read-back (the GPU has finished). drag: frames as the display paces them, by their intervals.
  async function bench(label, { size: s = 720, dprs = [1, 2], n = 60, dragMs = 3000 } = {}) {
    const gl = renderer.getContext(), one = new Uint8Array(4), knob = pedal.getObjectByName('CTRL_PITCH_ROTATE'), y0 = knob.rotation.y;
    const q = (t, f) => +t[Math.min(t.length - 1, Math.floor(t.length * f))].toFixed(2);
    const dist = (t) => { t.sort((a, b) => a - b); return { median: q(t, 0.5), p10: q(t, 0.1), p90: q(t, 0.9), max: q(t, 1), over50ms: t.filter((x) => x > 50).length, n: t.length }; };
    const timed = (each) => { const t = []; for (let i = -10; i < n; i++) { each(i); const t0 = performance.now(); poc.render(); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, one); if (i >= 0) t.push(performance.now() - t0); } return dist(t); };
    const out = { label, at: new Date().toISOString(), glb: new URLSearchParams(location.search).get('glb') ?? 'asset/fracture_pbr.glb', query: location.search, hiddenAtStart: document.hidden, size: s, runs: {} };
    for (const d of dprs) {
      capture.resize(s, d); await settle();
      const r = { buffer: canvas.width, still: timed(() => {}) }; r.stillInfo = { triangles: renderer.info.render.triangles, calls: renderer.info.render.calls };
      r.turning = timed((i) => { knob.rotation.y = y0 + i * 0.05; renderer.shadowMap.needsUpdate = true; }); r.turningInfo = { triangles: renderer.info.render.triangles, calls: renderer.info.render.calls };
      knob.rotation.y = y0;
      for (const rep of [0, 1]) {      // twice: the two must agree before either is believed
        const stamps = [], render0 = poc.render; poc.render = () => { render0(); stamps.push(performance.now()); };
        const t0 = performance.now(); let ticks = 0;
        await new Promise((res) => { const step = () => { set('pitch', 0.5 + 0.4 * Math.sin(performance.now() / 300)); ticks++; performance.now() - t0 < dragMs ? requestAnimationFrame(step) : res(); }; requestAnimationFrame(step); });
        await settle(); poc.render = render0;
        const iv = stamps.slice(1).map((t, i) => t - stamps[i]);
        r[`drag${rep}`] = { frames: stamps.length, displayTicks: ticks, fps: +(stamps.length / (dragMs / 1000)).toFixed(1), intervalMs: iv.length ? dist(iv) : null };
      }
      out.runs[`${s}@${d}x`] = r;
    }
    defaults(); await settle();
    const idle0 = stats.frames; await new Promise((r) => setTimeout(r, 2000)); out.idleFramesIn2s = stats.frames - idle0;
    let tris = 0, bytes = 0; const geos = new Set(), tex = new Map();
    pedal.traverse((o) => { if (!o.isMesh || o.name.startsWith('HIT_')) return;
      if (!geos.has(o.geometry)) { geos.add(o.geometry); tris += (o.geometry.index?.count ?? o.geometry.attributes.position.count) / 3; for (const a of Object.values(o.geometry.attributes)) bytes += a.array.byteLength; bytes += o.geometry.index?.array.byteLength ?? 0; }
      for (const m of [o.material, o.material.userData.probeOf]) for (const v of Object.values(m ?? {})) if (v?.isTexture && v.image?.width) tex.set(v.uuid, v.image.width * v.image.height * (v.isCompressedTexture ? 1 : 4) * 4 / 3); });
    out.scene = { triangles: Math.round(tris), geometryMiB: +(bytes / 2 ** 20).toFixed(1), materialTextures: tex.size, materialTextureMiB: +([...tex.values()].reduce((a, b) => a + b, 0) / 2 ** 20).toFixed(1), jsHeapMiB: performance.memory ? +(performance.memory.usedJSHeapSize / 2 ** 20).toFixed(1) : null };
    out.load = { glbAndHdriMs: stats.loadMs, probesMs: stats.probeMs, readyMs: stats.readyMs, probes: stats.probes };
    out.hiddenAtEnd = document.hidden; capture.resize(s, window.devicePixelRatio);
    await fetch(`/save/bench_${label}.json`, { method: 'POST', body: JSON.stringify(out, null, 1) });
    return out;
  }
  capture.resize = (s, d) => {      // an editor size and a display density, whatever this display's is
    if (s) { size = s; $('size').value = s; }
    if (d) Object.defineProperty(window, 'devicePixelRatio', { get: () => d, configurable: true });
    relayout();
  };
  const set = (id, v) => P.get(id).set(v);
  const pressNode = (name, down) => pedalUi.press(mapping.controls.find((c) => c.node === name), down);
  Object.assign(poc, { interactive: { set, press: pressNode, capture, perf, bench, settle, defaults, relayout, fitName, mapping, layout, backend,
    get size() { return size; }, setName(n) { name = n; showName(); }, tweens, displayLit, invalidate } });
}
