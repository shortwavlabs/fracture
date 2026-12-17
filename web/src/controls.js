// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// One focusable element per physical control, placed over its hit target. It is both the
// pointer target and the accessible control, so there is one focus target per control.
// On the flat (public) page it also draws the control; over the 3D pedal it is clear.

const QUALITY = ['Digital', 'Vintage Digital', 'Clean Tape', 'Dirty Tape'];
export const LED_MODE_COLOURS = { 0: [192, 192, 208], 1: [0, 255, 192], 2: [255, 144, 0], 3: [128, 0, 48] };
const DRAG_PX = 240;  // a full turn of a knob, in pixels of vertical drag; Shift: 10 times finer

export function knobAngle(control, v) {  // degrees, counter-clockwise (Blender +Z)
  const [lo, hi] = control.range_deg;
  return hi - (hi - lo) * v;  // mapping: angle(v) = 150 - 300 v
}

function element(control, role, label) {
  const e = document.createElement('div');
  e.className = `control ${control.kind}`;
  e.dataset.id = control.parameter_id ?? control.action;
  e.tabIndex = 0;
  e.setAttribute('role', role);
  e.setAttribute('aria-label', label);
  return e;
}

// A gesture that ends exactly once, whatever ends it.
function gesture(binding) {
  let open = false;
  return {
    begin() { if (!open) { open = true; binding.begin(); } },
    end() { if (open) { open = false; binding.end(); } },
  };
}

function continuous(control, binding, texts, ui) {
  const e = element(control, 'slider', control.label);
  e.setAttribute('aria-valuemin', '0');
  e.setAttribute('aria-valuemax', '100');
  const g = gesture(binding);
  let start = null;
  const reset = () => { g.begin(); binding.set(control.default); g.end(); };
  e.addEventListener('pointerdown', (ev) => {
    if (ev.button !== 0) return;
    if (ev.altKey) { reset(); return; }
    e.setPointerCapture(ev.pointerId);
    start = { y: ev.clientY, v: binding.value };
    g.begin();
    ev.preventDefault();
  });
  e.addEventListener('pointermove', (ev) => {
    if (!start) return;
    const scale = ev.shiftKey ? 10 : 1;
    // Fine adjust re-anchors so that pressing Shift mid-drag does not jump.
    if (start.scale !== scale) start = { y: ev.clientY, v: binding.value, scale };
    binding.set(start.v + (start.y - ev.clientY) / (DRAG_PX * scale));
  });
  const stop = () => { start = null; g.end(); };
  e.addEventListener('pointerup', stop);
  e.addEventListener('pointercancel', stop);
  e.addEventListener('lostpointercapture', stop);
  e.addEventListener('dblclick', reset);
  e.addEventListener('keydown', (ev) => {
    const step = ev.shiftKey ? 0.001 : 0.01;
    const to = { ArrowUp: binding.value + step, ArrowRight: binding.value + step, ArrowDown: binding.value - step,
                 ArrowLeft: binding.value - step, PageUp: binding.value + 0.1, PageDown: binding.value - 0.1,
                 Home: 0, End: 1 }[ev.key];
    if (to === undefined) return;
    ev.preventDefault();
    g.begin(); binding.set(to); g.end();
  });
  ui.cleanups.push(stop);
  binding.subscribe((v) => {
    e.setAttribute('aria-valuenow', String(Math.round(v * 100)));
    e.style.setProperty('--angle', `${-knobAngle(control, v)}deg`);
    ui.onVisual(control, v);
  });
  texts.subscribe(control.parameter_id, (t) => {
    e.setAttribute('aria-valuetext', t);
    e.dataset.tip = `${control.label}: ${t}`;
  });
  return e;
}

function toggle(control, binding, texts, ui) {
  const e = element(control, 'switch', control.label);
  // state_values: the plain value of OFF and ON (seedMode: ON = Continuous = 0).
  const plain = control.state_values.map(Number);
  const isOn = (v) => Math.round(v) === plain[1];
  const flip = () => binding.set(isOn(binding.value) ? plain[0] : plain[1]);
  e.addEventListener('click', flip);
  e.addEventListener('keydown', (ev) => { if (ev.key === ' ' || ev.key === 'Enter') { ev.preventDefault(); flip(); } });
  binding.subscribe((v) => {
    e.setAttribute('aria-checked', String(isOn(v)));
    e.dataset.on = String(isOn(v));
    ui.onVisual(control, v);
  });
  texts.subscribe(control.parameter_id, (t) => { e.dataset.tip = `${control.label}: ${isOn(binding.value) ? 'ON' : 'OFF'} (${t})`; });
  return e;
}

// A latching button still travels while the pointer holds it (the 3D pedal shows it).
function travel(e, control, ui) {
  e.addEventListener('pointerdown', (ev) => { if (ev.button === 0) ui.onPress(control, true); });
  for (const t of ['pointerup', 'pointercancel', 'pointerleave']) e.addEventListener(t, () => ui.onPress(control, false));
}

function modeButton(control, binding, ui) {
  const e = element(control, 'button', 'Mode');
  travel(e, control, ui);
  const index = (v) => Math.round(v * 3);
  const cycle = () => binding.set(((index(binding.value) + 1) % 4) / 3);
  e.addEventListener('click', cycle);
  e.addEventListener('keydown', (ev) => { if (ev.key === ' ' || ev.key === 'Enter') { ev.preventDefault(); cycle(); } });
  binding.subscribe((v) => {
    const name = QUALITY[index(v)];
    e.setAttribute('aria-label', `Mode: ${name}`);
    e.dataset.tip = `MODE: ${name}`;  // the mode in words, not only the LED's colour
    ui.onVisual(control, v);
  });
  return e;
}

function seedButton(control, binding, call, ui) {
  const e = element(control, 'button', 'Seed / Tap');
  e.dataset.tip = 'SEED / TAP: hold to re-seed';
  e.setAttribute('aria-description', 'Hold to re-seed; hold 4 seconds to lock continuous mode.');
  let held = false;
  const press = (down) => {
    if (held === down) return;
    held = down;
    e.setAttribute('aria-pressed', String(down));
    e.dataset.pressed = String(down);
    ui.onPress(control, down);
    call.seed(down);
  };
  e.addEventListener('pointerdown', (ev) => { if (ev.button === 0) { e.setPointerCapture(ev.pointerId); press(true); } });
  for (const t of ['pointerup', 'pointercancel', 'lostpointercapture', 'blur']) e.addEventListener(t, () => press(false));
  e.addEventListener('keydown', (ev) => { if ((ev.key === ' ' || ev.key === 'Enter') && !ev.repeat) { ev.preventDefault(); press(true); } });
  e.addEventListener('keyup', (ev) => { if (ev.key === ' ' || ev.key === 'Enter') press(false); });
  ui.cleanups.push(() => press(false));
  binding.subscribe((v) => ui.onVisual(control, v));
  return e;
}

function bypassSwitch(control, binding, ui) {
  const e = element(control, 'button', 'Bypass');
  travel(e, control, ui);
  const flip = () => binding.set(binding.value > 0.5 ? 0 : 1);
  e.addEventListener('click', flip);
  e.addEventListener('keydown', (ev) => { if (ev.key === ' ' || ev.key === 'Enter') { ev.preventDefault(); flip(); } });
  binding.subscribe((v) => {
    const bypassed = v > 0.5;
    e.setAttribute('aria-pressed', String(bypassed));
    e.dataset.tip = bypassed ? 'BYPASS: bypassed (press to engage)' : 'BYPASS: engaged (press to bypass)';
    ui.onVisual(control, v);
  });
  return e;
}

function action(control, call, ui) {
  const step = control.action === 'preset_prev' ? -1 : 1;
  const e = element(control, 'button', step < 0 ? 'Previous preset' : 'Next preset');
  e.dataset.tip = step < 0 ? 'Previous preset' : 'Next preset';
  const go = () => { ui.onPress(control, true); call.preset('step', step).finally(() => ui.onPress(control, false)); };
  e.addEventListener('click', go);
  e.addEventListener('keydown', (ev) => { if (ev.key === ' ' || ev.key === 'Enter') { ev.preventDefault(); go(); } });
  return e;
}

// Builds every control of the mapping over `stage`; place(e, box) positions an element.
export function buildControls(stage, mapping, layout, backend, texts, ui) {
  const out = [];
  for (const c of mapping.controls) {
    const b = backend.parameters.get(c.parameter_id);
    const e = c.kind === 'knob' || c.kind === 'trim' ? continuous(c, b, texts, ui)
            : c.kind === 'toggle' ? toggle(c, b, texts, ui)
            : c.parameter_id === 'quality' ? modeButton(c, b, ui)
            : c.parameter_id === 'seed' ? seedButton(c, b, backend.call, ui)
            : c.parameter_id === 'bypass' ? bypassSwitch(c, b, ui)
            : action(c, backend.call, ui);
    e.dataset.box = JSON.stringify(layout.hits[c.hit].box);
    stage.append(e);
    out.push(e);
  }
  return out;
}

export { QUALITY };
