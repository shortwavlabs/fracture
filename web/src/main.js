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

  installTips();
  const header = buildHeader($('header'), backend, texts);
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
  // The loading state ends with the pedal's first frame: relayout() below draws it; it reaches the screen with the next
  // paint, and so do the LOADING mark's removal and the symbol's fade to black. Without a pedal, at once.
  const loaded = () => {
    loading?.remove();
    document.body.classList.remove('awaiting-pedal');
    if (pedal) pedal.rig.stats.revealedAt = performance.now();  // tests: against stats.firstFrameAt
  };
  if (!pedal) loaded();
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

  const relayout = () => {
    view.scale = Math.min(window.innerWidth, window.innerHeight) / span;
    place(enclosure, layout.enclosure);
    place(display, layout.display.window);
    for (const e of controls) place(e, JSON.parse(e.dataset.box));
    for (const [l, box] of labels) place(l, box);
    const led = (e, [x, y]) => place(e, [x - 1.6, y - 1.6, x + 1.6, y + 1.6]);
    led(leds.mode, layout.leds.LED_MODE);
    led(leds.bypass, layout.leds.LED_BYPASS);
    document.documentElement.style.setProperty('--mm', `${view.scale}px`);
    pedal?.resize(span * view.scale);
    renderDisplay();
  };
  window.addEventListener('resize', relayout);
  // A window moved between displays of different density: same size, new devicePixelRatio.
  const watchRatio = () => matchMedia(`(resolution: ${window.devicePixelRatio}dppx)`)
    .addEventListener('change', () => { relayout(); watchRatio(); }, { once: true });
  watchRatio();
  relayout();
  if (pedal) requestAnimationFrame(loaded);

  const onStatus = (s) => {
    footer.status(s);
    header.status(s);
    const name = s.preset.kind === 'none' ? mapping.display.default_text : s.preset.name;
    if (name !== presetName) { presetName = name; renderDisplay(); }
  };
  backend.on('fractureState', onStatus);
  backend.on('fractureMeter', (db) => header.meter(db));

  // Pointer gestures end with the page, whatever ends it.
  const endAll = () => ui.cleanups.forEach((f) => f());
  window.addEventListener('blur', endAll);
  window.addEventListener('pagehide', () => { endAll(); pedal?.dispose(); });

  // Listeners are ready: ask for the whole state (values, texts, presets, meter).
  onStatus(await backend.call.sync());
  if (backend.mock) showError('Browser preview: not connected to the plug-in.');
}

main().catch((e) => showError(`The editor could not start: ${e.message}`));
