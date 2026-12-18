// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// FRACTURE editor page. The plug-in owns every value; this page shows them and sends edits.
import mapping from '../../docs/design/p2-mapping-v03.json';
import layout from '../../docs/design/p3-layout.json';
import { connect } from './bridge.js';
import { buildControls, LED_MODE_COLOURS } from './controls.js';
import { buildFooter, buildHeader } from './chrome.js';
import { drawDisplay, fontReady } from './display.js';
import { installTips } from './tip.js';

const $ = (id) => document.getElementById(id);
const PARAMETERS = [...new Set(mapping.controls.filter((c) => c.parameter_id).map((c) => c.parameter_id)), 'outputTrim'];

function showError(message) {
  const e = $('error');
  e.textContent = message;
  e.title = 'Click to dismiss';
  e.onclick = () => { e.hidden = true; };
  e.hidden = false;
}

// Host-formatted value texts ("35 %", "delay", "+1.5 dB"), pushed by the plug-in.
function textStore() {
  const values = new Map(), subscribers = new Map();
  return {
    subscribe(id, f) {
      subscribers.set(id, [...(subscribers.get(id) ?? []), f]);
      if (values.has(id)) f(values.get(id));
    },
    update(changed) {
      for (const [id, t] of Object.entries(changed ?? {})) {
        values.set(id, t);
        (subscribers.get(id) ?? []).forEach((f) => f(t));
      }
    },
  };
}

async function main() {
  document.addEventListener('contextmenu', (e) => e.preventDefault());
  const stage = $('stage');
  document.body.classList.toggle('flat', !FRACTURE_HAS_PEDAL);
  // Until the pedal's first frame is on screen: the symbol light over the dark page (style.css .logo).
  document.body.classList.toggle('awaiting-pedal', FRACTURE_HAS_PEDAL);

  const backend = await connect(PARAMETERS);

  let pedal = null;      // arrives after the header and footer (below); the hooks in `ui` tolerate its absence
  let loading = null;
  const texts = textStore();
  backend.on('fractureText', (t) => texts.update(t));

  // mm on the panel plane -> CSS pixels, as the design's front camera frames it.
  const view = { scale: 1 };
  const span = layout.camera.ortho_scale_mm, [cx, cy] = layout.camera.centre_mm;
  const place = (e, [x0, y0, x1, y1]) => {
    Object.assign(e.style, {
      left: `${(x0 - cx + span / 2) * view.scale}px`, top: `${(span / 2 - (y1 - cy)) * view.scale}px`,
      width: `${(x1 - x0) * view.scale}px`, height: `${(y1 - y0) * view.scale}px`,
    });
  };

  // Visual state the flat page draws itself; the 3D pedal replaces these hooks.
  const leds = {
    mode: Object.assign(document.createElement('div'), { className: 'led mode' }),
    bypass: Object.assign(document.createElement('div'), { className: 'led bypass' }),
  };
  const ui = {
    cleanups: [],
    onVisual(control, v) {
      pedal?.visual(control, v);
      if (control.parameter_id === 'quality') leds.mode.style.setProperty('--led', `rgb(${LED_MODE_COLOURS[Math.round(v * 3)].join(',')})`);
      if (control.parameter_id === 'bypass') leds.bypass.dataset.on = String(v < 0.5);
    },
    onPress(control, down) { pedal?.press(control, down); },
  };

  // Pointer gestures (and their host gestures) end with the page, whatever ends it, and before the camera changes.
  const endAll = () => ui.cleanups.forEach((f) => f());

  const tips = installTips();
  let setView = null;      // the camera's, once the 3D pedal is up (below)
  const header = buildHeader($('header'), backend, texts, (name) => setView?.(name));
  ui.cleanups.push(header.endDrag);
  const footer = buildFooter($('footer'), backend, showError);
  // The 3D pedal, when the build has the private asset; else (or if it fails) the flat page.
  if (FRACTURE_HAS_PEDAL) {
    // The header and footer are already on screen; the stage says what it is doing until the pedal's first frame.
    loading = Object.assign(document.createElement('div'), { className: 'loading', textContent: 'LOADING' });
    loading.setAttribute('role', 'status');
    stage.append(loading);
    try {
      const { createPedal } = await import('./scene.js');  // only the asset build carries three.js
      pedal = await createPedal(stage, mapping, layout);
      pedal.watchContext(showError);
      globalThis.fracturePedal = pedal;  // tests only (tests/editor_harness.mm): frame timing and teardown counts
    } catch (e) {
      document.body.classList.add('flat');
      showError(`The 3D pedal could not load (${e.message}): showing the flat editor.`);
    }
  }
  // The loading state ends when the pedal's first frame is drawn (relayout() below draws it): the frame, the LOADING
  // mark's removal and the symbol's fade to black reach the screen with the same paint. Without a pedal, at once.
  const loaded = () => {
    loading?.remove();
    document.body.classList.remove('awaiting-pedal');
    if (pedal) pedal.rig.stats.revealedAt = performance.now();  // tests: against stats.firstFrameAt
  };
  if (pedal) pedal.rendered.then(loaded); else loaded();
  const controls = buildControls(stage, mapping, layout, backend, texts, ui);

  const enclosure = Object.assign(document.createElement('div'), { className: 'enclosure' });
  const display = Object.assign(document.createElement('canvas'), { className: 'display' });
  display.setAttribute('role', 'img');
  const labels = mapping.controls.filter((c) => c.kind !== 'action').map((c) => {
    const l = Object.assign(document.createElement('span'), { className: 'legend', textContent: c.label });
    l.setAttribute('aria-hidden', 'true');  // the control itself carries the name
    // A big knob is drawn at 80% of its hit box (style.css): its legend sits in the margin.
    const [x0, y0, x1, y1] = layout.hits[c.hit].box;
    const lift = c.kind === 'knob' ? 0.1 * (y1 - y0) : 0;
    return [l, [x0 - 4, y0 + lift - 4, x1 + 4, y0 + lift - 0.3]];
  });
  stage.prepend(enclosure, display, leds.mode, leds.bypass, ...labels.map(([l]) => l));

  await fontReady();
  let presetName = mapping.display.default_text;
  const renderDisplay = () => {
    if (pedal) pedal.display(presetName);   // the pedal lights the dots of its own display
    else drawDisplay(display, presetName, { area: layout.display.window, grid: layout.display.dot_grid, scale: view.scale,
                                            unlit: 'rgba(80, 92, 104, 0.35)' });
    display.dataset.tip = presetName;  // the full name, however it was truncated
    display.setAttribute('aria-label', `Preset display: ${presetName}`);
  };

  // The pointer and focus targets: the design's boxes in the Front view; elsewhere each control's hit proxy as the camera
  // sees it, an outline clipped from its bounding box, nearer controls above farther ones (and the display's tooltip
  // target the same way). Each control keeps its own gestures, keys and tooltip in every view.
  const rings = new Map();  // element -> its outline as polygon points, in projected views
  const placeTargets = () => {
    const front = !pedal || pedal.isFront();
    rings.clear();
    const targets = [...controls.map((e, i) => [e, mapping.controls[i].hit]), [display, 'display']];
    if (front) {
      place(display, layout.display.window);
      for (const e of controls) place(e, JSON.parse(e.dataset.box));
      for (const [e] of targets) Object.assign(e.style, { clipPath: '', webkitClipPath: '', borderRadius: '', zIndex: '' });
      drawRing();
      return;
    }
    const shapes = pedal.silhouettes();
    const order = [...shapes.keys()].sort((a, b) => shapes.get(b).depth - shapes.get(a).depth);      // far to near
    for (const [e, name] of targets) {
      const { outline } = shapes.get(name), xs = outline.map((q) => q[0]), ys = outline.map((q) => q[1]);
      const x0 = Math.min(...xs), y0 = Math.min(...ys);
      const clip = `polygon(${outline.map(([x, y]) => `${(x - x0).toFixed(1)}px ${(y - y0).toFixed(1)}px`).join(', ')})`;
      Object.assign(e.style, { left: `${x0}px`, top: `${y0}px`, width: `${Math.max(...xs) - x0}px`, height: `${Math.max(...ys) - y0}px`,
        clipPath: clip, webkitClipPath: clip, borderRadius: '0', zIndex: String(1 + order.indexOf(name)) });
      rings.set(e, outline.map(([x, y]) => `${x.toFixed(1)},${y.toFixed(1)}`).join(' '));
    }
    drawRing();
  };
  // Keyboard focus in a projected view: the control's outline drawn over it (its own ring, a box-shadow, is clipped with
  // it). Front keeps the CSS ring on the design's box.
  const svg = (tag) => document.createElementNS('http://www.w3.org/2000/svg', tag);
  const ring = svg('svg'), ringShape = svg('polygon');
  ring.classList.add('focus-ring');
  ring.append(ringShape);
  stage.append(ring);
  function drawRing() {
    const e = document.activeElement, points = rings.get(e);
    let shown = false;
    try { shown = !!points && e.matches(':focus-visible'); } catch { /* WebKit without :focus-visible (macOS 11): no ring, as at Front */ }
    ring.style.display = shown ? '' : 'none';
    if (shown) ringShape.setAttribute('points', points);
  }
  document.addEventListener('focusin', drawRing);
  document.addEventListener('focusout', () => { ring.style.display = 'none'; });

  const relayout = () => {
    view.scale = Math.min(window.innerWidth, window.innerHeight) / span;
    place(enclosure, layout.enclosure);
    for (const [l, box] of labels) place(l, box);
    const led = (e, [x, y]) => place(e, [x - 1.6, y - 1.6, x + 1.6, y + 1.6]);
    led(leds.mode, layout.leds.LED_MODE);
    led(leds.bypass, layout.leds.LED_BYPASS);
    document.documentElement.style.setProperty('--mm', `${view.scale}px`);
    pedal?.resize(span * view.scale);
    placeTargets();
    renderDisplay();
  };
  window.addEventListener('resize', relayout);
  // A window moved between displays of different density: same size, new devicePixelRatio.
  const watchRatio = () => matchMedia(`(resolution: ${window.devicePixelRatio}dppx)`)
    .addEventListener('change', () => { relayout(); watchRatio(); }, { once: true });
  watchRatio();
  relayout();

  // Camera (3D pedal only). A drag on the background (anything on the stage but a control; never the header or the
  // footer) rotates the pedal; a control's own gesture never does, and a rotation never sets a parameter. A double-click
  // on the background, the reset button or choosing Front returns to the exact Front view. The view and rotation are
  // presentation state: kept across window sizes, never saved; the editor opens at Front. One frame per change, none
  // when still.
  if (pedal) {
    const afterCamera = () => { placeTargets(); header.view(pedal.viewName, pedal.home); };
    setView = (name) => { endAll(); tips.hide(); pedal.view(name); afterCamera(); };  // a held gesture ends first
    let orbiting = null;
    stage.addEventListener('pointerdown', (ev) => {
      if (ev.button !== 0 || ev.target.closest('.control')) return;
      ev.preventDefault();
      orbiting = { id: ev.pointerId, x: ev.clientX, y: ev.clientY };
      try { stage.setPointerCapture(ev.pointerId); } catch { /* a synthetic event (tests): no pointer to capture */ }
      tips.hide();
      document.body.classList.add('orbiting');
    });
    stage.addEventListener('pointermove', (ev) => {
      if (orbiting?.id !== ev.pointerId) return;
      const k = 2 * Math.PI / stage.clientHeight;      // a full turn per window height, as OrbitControls
      pedal.orbit(-(ev.clientX - orbiting.x) * k, -(ev.clientY - orbiting.y) * k);
      orbiting.x = ev.clientX; orbiting.y = ev.clientY;
      afterCamera();
    });
    const endOrbit = () => { orbiting = null; document.body.classList.remove('orbiting'); };
    for (const t of ['pointerup', 'pointercancel', 'lostpointercapture']) stage.addEventListener(t, endOrbit);
    ui.cleanups.push(endOrbit);
    stage.addEventListener('dblclick', (ev) => { if (!ev.target.closest('.control')) setView('Front'); });
    afterCamera();
    // Tests only (tests/editor_harness.mm): the same path as the picker and a drag.
    globalThis.fractureCamera = { view: setView, orbit: (dTheta, dPhi) => { pedal.orbit(dTheta, dPhi); afterCamera(); },
                                  targets: () => controls.map((e, i) => [mapping.controls[i].hit, e]) };
  }

  const onStatus = (s) => {
    footer.status(s);
    header.status(s);
    const name = s.preset.kind === 'none' ? mapping.display.default_text : s.preset.name;
    if (name !== presetName) { presetName = name; renderDisplay(); }
  };
  backend.on('fractureState', onStatus);
  backend.on('fractureMeter', (db) => header.meter(db));

  window.addEventListener('blur', endAll);
  window.addEventListener('pagehide', () => { endAll(); pedal?.dispose(); });

  // Listeners are ready: ask for the whole state (values, texts, presets, meter).
  onStatus(await backend.call.sync());
  if (backend.mock) showError('Browser preview: not connected to the plug-in.');
}

main().catch((e) => showError(`The editor could not start: ${e.message}`));
