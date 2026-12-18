// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Plug-in chrome around the pedal: calibration, input meter, camera views and output trim above; presets and window
// size below. None of it is part of the pedal. FRACTURE is unrestricted freeware: no activation, account or network.

import LOGO_SVG from '../assets/shortwav-labs-logo.svg';  // the Shortwav Labs symbol, the maker's own asset

const SIZES = [620, 720, 840, 980];                   // PluginProcessor.h kEditorSizes; the index is what is saved
const SIZE_NAMES = ['Small', 'Medium', 'Large', 'X-Large'];
const h = (tag, props = {}, ...children) => {
  const e = Object.assign(document.createElement(tag), props);
  e.append(...children);
  return e;
};
// A select drawn as a field, its chevron in CSS (style.css .pick): the page's CSP allows no data: images.
const pick = (select) => h('span', { className: 'pick' }, select);

// A small in-page dialog (WKWebView in a plug-in shows no prompt() or confirm()).
function dialog(root, { message, value, confirm }) {
  return new Promise((resolve) => {
    const input = value === undefined ? null : h('input', { type: 'text', value, maxLength: 64, spellcheck: false });
    if (input) input.setAttribute('aria-label', message);
    const ok = h('button', { type: 'submit', textContent: confirm });
    const cancel = h('button', { type: 'button', textContent: 'Cancel' });
    const form = h('form', { className: 'dialog' }, h('p', { textContent: message }), ...(input ? [input] : []), h('div', {}, cancel, ok));
    form.setAttribute('role', 'dialog');
    form.setAttribute('aria-modal', 'true');
    const veil = h('div', { className: 'veil' }, form);
    const done = (v) => { veil.remove(); resolve(v); };
    form.addEventListener('submit', (ev) => { ev.preventDefault(); done(input ? input.value.trim() : true); });
    cancel.addEventListener('click', () => done(null));
    veil.addEventListener('keydown', (ev) => { if (ev.key === 'Escape') done(null); });
    root.append(veil);
    (input ?? ok).focus();
    input?.select();
  });
}

// The input meter (WebEditor.cpp sendMeter): 20 log10 of the largest |g x| since the last 30 Hz tick, where x is the
// host's input sample and g = 10^((N - 12) / 20) the calibration gain (engine.cpp), floored at -60 dB. It is a sample
// peak taken after the calibration and before the effect. The reading undoes g once, giving the interface's level
// in dBFS, then applies the calibration's meaning once (0 dBFS = N dBu): the level of a sine with that peak, in dBu.
// The two steps cancel to meterDb + 12 at every N, since the measurement is already calibrated; what N moves is the
// interface's full scale: OVER (0 dBFS, N dBu) and the top of the bar.
const HOUSE_DBU = 12;        // PluginProcessor.h kHouseReferenceDbu: the module's full scale at the input
const METER_FLOOR_DB = -60;  // WebEditor.h kMeterFloorDb
const OVER_DBFS = -0.01;            // the interface's full scale: a 24-bit converter's largest code reads -0.000001 dB
const OVER_HOLD_MS = 1500, READING_MS = 500, SETTLE_MS = 150;  // SETTLE: the engine ramps a new calibration over 50 ms
function inputLevel(meterDb, n) {
  const dbfs = meterDb - (n - HOUSE_DBU);
  return { dbfs, dbu: dbfs + n, floor: meterDb <= METER_FLOOR_DB, over: dbfs >= OVER_DBFS };
}
const MINUS = '−';
const signed = (v, d = 1) => `${v < 0 ? MINUS : '+'}${Math.abs(v).toFixed(d)}`;
// A value that keeps the width of its widest text (style.css .sized), whatever the font: neighbours never move.
const sized = (className, ...widest) => {
  const e = h('span', { className: `${className} sized` });
  widest.forEach((w, i) => { e.dataset[`w${i + 1}`] = w; });
  return e;
};
const vPeak = (dbu) => (0.7746 * Math.SQRT2 * 10 ** (dbu / 20)).toFixed(2);  // 0 dBu = 0.7746 V rms

export function buildHeader(header, backend, texts, onView = null) {
  // The maker's symbol, top left: the asset unchanged, drawn black over the backdrop (style.css .logo).
  const logo = new DOMParser().parseFromString(LOGO_SVG, 'image/svg+xml').documentElement;
  logo.removeAttribute('width');
  logo.removeAttribute('height');
  logo.classList.add('logo');

  // Calibration: what the interface's 0 dBFS is in dBu. Session state, not a parameter.
  const calibration = h('select', { id: 'calibration' });
  for (let v = -10; v <= 24; v += 0.5)
    calibration.append(h('option', { value: String(v), textContent: `${v > 0 ? '+' : v < 0 ? MINUS : ''}${Math.abs(v).toFixed(1)} dBu` }));
  calibration.value = String(HOUSE_DBU);  // until the plug-in's state arrives
  calibration.setAttribute('aria-label', 'Input calibration, 0 dBFS equals');
  calibration.addEventListener('change', () => backend.call.calibration(Number(calibration.value)));
  const calLabel = h('label', { htmlFor: 'calibration', className: 'lab', textContent: '0 dBFS =' });
  // The reset keeps its place when hidden (at +12), so nothing beside it moves.
  const calReset = h('button', { type: 'button', className: 'reset', textContent: '↺', disabled: true });
  calReset.setAttribute('aria-label', 'Reset input calibration to +12.0 dBu');
  calReset.dataset.tip = 'Reset to the house reference, +12.0 dBu';
  const resetCalibration = () => { calibration.value = String(HOUSE_DBU); backend.call.calibration(HOUSE_DBU); };
  calReset.addEventListener('click', resetCalibration);
  calLabel.addEventListener('dblclick', resetCalibration);
  const calField = h('div', { className: 'field cal' }, calLabel, pick(calibration), calReset);
  let n = HOUSE_DBU;

  const fill = h('i', { className: 'fill' }), mark = h('i', { className: 'mark' });
  const reading = sized('reading', '+00.0 dBu', `${MINUS}00.0 dBu`);
  const meter = h('div', { className: 'field meter' }, h('span', { className: 'lab', textContent: 'IN' }),
                  h('span', { className: 'track' }, fill, mark), reading);
  meter.setAttribute('role', 'meter');
  meter.setAttribute('aria-label', 'Input peak, dBu');
  // The bar runs from the meter's floor to the interface's full scale (where OVER begins), linear in dB; the mark is
  // the module's full scale when it falls inside. Moved by transforms: no layout, no repaint of the field.
  const bottom = METER_FLOOR_DB + HOUSE_DBU;          // -48 dBu
  const span = () => n - bottom;                      // dB from the floor to 0 dBFS (N dBu)
  const describe = () => {
    calField.dataset.tip = `Your interface's full scale: 0 dBFS = ${signed(n)} dBu (${vPeak(n)} V peak).\n`
      + `House reference ${signed(HOUSE_DBU)} dBu: ↺, or double-click the label.`;
    meter.dataset.tip = 'Input peak before the effect, as the dBu of a sine with that peak.\n'
      + `OVER: the interface's full scale, ${signed(n)} dBu. Mark: the module's, ${signed(HOUSE_DBU)} dBu.`;
    meter.setAttribute('aria-valuemin', String(bottom));
    meter.setAttribute('aria-valuemax', String(n));
    const at = (HOUSE_DBU - bottom) / span();  // the module's full scale (+12 dBu) on the bar
    mark.hidden = at >= 0.999;
    mark.style.left = `${(at * 100).toFixed(1)}%`;
  };
  // The reading is text, and a repaint is WebKit's one expensive step: written at most every 500 ms (trailing write),
  // showing the highest peak since the last write; OVER holds 1.5 s from the last overload.
  // The editor sends a value only when it changed: no event means the same peak again, not silence.
  let peak = -Infinity, floorSeen = false, writtenAt = -Infinity, timer = 0, overUntil = 0, overTimer = 0;
  let last = METER_FLOOR_DB, settleUntil = 0, settleTimer = 0;
  const holdOver = () => {
    overUntil = performance.now() + OVER_HOLD_MS;
    clearTimeout(overTimer);
    overTimer = setTimeout(() => {  // the hold ends even if no value follows, unless the same overload goes on
      if (inputLevel(last, n).over && performance.now() >= settleUntil) holdOver();
      write();
    }, OVER_HOLD_MS + 20);
  };
  const write = () => {
    clearTimeout(timer);
    timer = 0;
    writtenAt = performance.now();
    if (peak === -Infinity && !floorSeen) {
      const level = inputLevel(last, n);
      if (level.floor) floorSeen = true; else peak = level.dbu;
    }
    const over = performance.now() < overUntil;
    meter.classList.toggle('over', over);
    const text = over ? 'OVER' : floorSeen && peak === -Infinity ? `<${MINUS}48 dBu` : `${signed(peak)} dBu`;
    if (reading.textContent !== text) reading.textContent = text;
    meter.setAttribute('aria-valuetext', text);
    peak = -Infinity;
    floorSeen = false;
  };
  const schedule = () => {
    if (timer) return;
    const wait = writtenAt + READING_MS - performance.now();
    if (wait <= 0) write(); else timer = setTimeout(write, wait);
  };
  const show = (db) => {
    last = db;
    const level = inputLevel(db, n);
    fill.style.transform = `scaleX(${level.floor ? 0 : Math.max(0, Math.min(1, (level.dbu - METER_FLOOR_DB - HOUSE_DBU) / span())).toFixed(3)})`;
    if (level.floor) floorSeen = true; else peak = Math.max(peak, level.dbu);
    meter.setAttribute('aria-valuenow', String(Math.round(level.floor ? METER_FLOOR_DB + HOUSE_DBU : level.dbu)));
    if (level.over && performance.now() >= settleUntil) {
      const first = performance.now() >= overUntil;
      holdOver();
      if (first) { write(); return; }  // an overload shows at once
    }
    schedule();
  };

  // Camera views (P4.2): in place now so the header's layout is final; the 3D page enables them.
  // The selection is drawn over the select, as the presets' is: after a rotation the select holds no value, so choosing
  // the view it came from (Front included) takes the camera back to it.
  const view = h('select', { id: 'view', disabled: true });
  for (const v of ['Front', 'Right ¾', 'Left ¾', 'Rear ¾']) view.append(h('option', { value: v, textContent: v }));
  view.setAttribute('aria-label', 'Camera view: Front');
  view.dataset.tip = 'Camera view. Drag the background to rotate the pedal; double-click it to return to Front.';
  const viewShown = h('span', { textContent: 'Front' });
  const viewPick = pick(view);
  viewPick.append(h('span', { className: 'shown' }, viewShown));
  const viewReset = h('button', { type: 'button', className: 'reset view-reset', textContent: '↺', disabled: true });
  viewReset.setAttribute('aria-label', 'Reset the view to Front');
  viewReset.dataset.tip = 'Back to the Front view (or double-click the background)';
  if (onView) {
    view.addEventListener('change', () => onView(view.value));
    viewReset.addEventListener('click', () => onView('Front'));
  }
  const views = h('div', { className: 'group views' }, viewPick, viewReset);

  const trim = backend.parameters.get('outputTrim');
  const trimDefault = () => (0 - trim.properties.start) / (trim.properties.end - trim.properties.start);
  const out = h('div', { className: 'field out', tabIndex: 0 });
  out.setAttribute('role', 'slider');
  out.setAttribute('aria-label', 'Output trim');
  const outText = sized('value', '+00.0 dB', '-00.0 dB');
  out.append(h('span', { className: 'lab', textContent: 'OUT' }), outText, h('span', { className: 'glyph', textContent: '↕' }));
  let drag = null;
  out.addEventListener('pointerdown', (ev) => {
    if (ev.button !== 0) return;
    if (ev.altKey) { trim.begin(); trim.set(trimDefault()); trim.end(); return; }
    out.setPointerCapture(ev.pointerId);
    drag = { x: ev.clientX, y: ev.clientY, v: trim.value };
    trim.begin();
  });
  out.addEventListener('pointermove', (ev) => {
    if (!drag) return;
    const px = (ev.clientX - drag.x) - (ev.clientY - drag.y);
    trim.set(drag.v + px / (ev.shiftKey ? 3600 : 360));
  });
  const stop = () => { if (drag) { drag = null; trim.end(); } };
  out.addEventListener('pointerup', stop);
  out.addEventListener('pointercancel', stop);
  out.addEventListener('lostpointercapture', stop);
  out.addEventListener('dblclick', () => { trim.begin(); trim.set(trimDefault()); trim.end(); });
  out.addEventListener('keydown', (ev) => {
    const span = trim.properties.end - trim.properties.start, step = (ev.shiftKey ? 0.1 : 0.5) / span;
    const to = { ArrowUp: trim.value + step, ArrowRight: trim.value + step, ArrowDown: trim.value - step,
                 ArrowLeft: trim.value - step, Home: 0, End: 1 }[ev.key];
    if (to === undefined) return;
    ev.preventDefault();
    trim.begin(); trim.set(to); trim.end();
  });
  trim.subscribe((v) => out.setAttribute('aria-valuenow', String(Math.round(v * 1000) / 10)));
  texts.subscribe('outputTrim', (t) => {  // after the relay's properties (the range): WebEditor.cpp resendAll
    const trimRange = `${signed(trim.properties.start, 0)} to ${signed(trim.properties.end, 0)} dB`;
    outText.textContent = t;
    out.setAttribute('aria-valuetext', t);
    out.dataset.tip = `Output trim ${t} (${trimRange}, the wet signal only).\nDrag or arrow keys (Shift: fine); double-click: 0 dB.`;
  });

  header.append(h('div', { className: 'group' }, logo, calField, meter), views, out);
  describe();
  show(METER_FLOOR_DB);

  return {
    status(s) {
      if (document.activeElement !== calibration) calibration.value = String(s.calibration);
      if (s.calibration === n) return;
      // The last measurement as the new calibration will measure the same input; no OVER while the gain ramps.
      if (last > METER_FLOOR_DB) last = Math.max(METER_FLOOR_DB + 0.001, last + s.calibration - n);
      n = s.calibration;
      settleUntil = performance.now() + SETTLE_MS;
      clearTimeout(settleTimer);
      settleTimer = setTimeout(() => show(last), SETTLE_MS + 10);  // a steady input sends no new value: judge it again
      calReset.classList.toggle('away', n !== HOUSE_DBU);
      calReset.disabled = n === HOUSE_DBU;
      describe();
      peak = -Infinity;
      show(last);
    },
    meter: show,
    endDrag: stop,  // OUT's drag and its host gesture, ended from outside (main.js: a view change, a lost focus)
    // The camera's state (main.js): the view it is at or was rotated from, and whether it is exactly there.
    view(name, exact) {
      view.disabled = false;
      viewShown.textContent = name;
      view.value = exact ? name : '';
      view.setAttribute('aria-label', `Camera view: ${name}${exact ? '' : ', rotated'}`);
      viewReset.disabled = exact && name === 'Front';
    },
  };
}

export function buildFooter(footer, backend, onError) {
  const select = h('select', { id: 'presets' });
  select.setAttribute('aria-label', 'Preset');
  const status = h('option', { disabled: true });
  const shown = h('span');
  let state = null, pending = false;

  // WebKit's open popup is a snapshot applied by row position: the first row is a fixed
  // status row, and the rows below never move while the popup may be open. A list that
  // changes meanwhile waits, and is applied before the popup can open again (mousedown,
  // keydown: before their default action opens it) or once it has closed (change, blur).
  const rebuild = (force = false) => {
    if (!force && document.activeElement === select) { pending = true; return; }
    pending = false;
    select.replaceChildren(status);
    const factory = h('optgroup', { label: 'Factory' });
    state.factory.forEach((n, i) => factory.append(h('option', { value: `f:${i}`, textContent: n })));
    select.append(factory);
    if (state.user.length) {  // no empty group, no hidden rows
      const user = h('optgroup', { label: 'User' });
      state.user.forEach((n) => user.append(h('option', { value: `u:${n}`, textContent: n })));
      select.append(user);
    }
    select.value = '';
    select.selectedIndex = 0;
  };
  const flush = () => { if (pending) rebuild(true); };
  for (const t of ['mousedown', 'keydown', 'blur']) select.addEventListener(t, flush);
  select.addEventListener('change', () => {
    const v = select.value;
    select.selectedIndex = 0;
    setTimeout(flush);  // the popup has closed
    const result = v.startsWith('f:') ? backend.call.preset('factory', Number(v.slice(2)))
                 : backend.call.preset('user', v.slice(2));
    result.then(report);
  });

  const report = (r) => {
    if (r && r.ok === false) onError(r.error || 'The preset operation failed.');
    if (r?.state) render(r.state);
    return r;
  };

  const button = (text, title, f) => {
    const b = h('button', { type: 'button', textContent: text });
    b.dataset.tip = title;
    b.addEventListener('click', f);
    return b;
  };
  const current = () => state?.preset;
  const save = button('Save', 'Save over the selected user preset', () =>
    backend.call.preset('save', current().name, true).then(report));
  const saveAs = button('Save As', 'Save the current settings as a new user preset', async () => {
    const name = await dialog(document.body, { message: 'Save preset as', value: current()?.kind === 'user' ? current().name : '', confirm: 'Save' });
    if (!name) return;
    const r = await backend.call.preset('save', name, false);
    if (r?.ok === false && r.error.startsWith('A preset with this name')) {  // not a foreign file of that name
      if (await dialog(document.body, { message: `Replace "${name}"?`, confirm: 'Replace' }))
        report(await backend.call.preset('save', name, true));
      return;
    }
    report(r);
  });
  const rename = button('Rename', 'Rename the selected user preset', async () => {
    const to = await dialog(document.body, { message: `Rename "${current().name}" to`, value: current().name, confirm: 'Rename' });
    if (to && to !== current().name) report(await backend.call.preset('rename', current().name, to));
  });
  const remove = button('Delete', 'Delete the selected user preset', async () => {
    if (await dialog(document.body, { message: `Delete "${current().name}"? It goes to the Trash.`, confirm: 'Delete' }))
      report(await backend.call.preset('delete', current().name));
  });

  const size = h('select', { id: 'size' });
  size.setAttribute('aria-label', 'Window size');
  SIZES.forEach((_, i) => size.append(h('option', { value: String(i), textContent: SIZE_NAMES[i] })));
  size.addEventListener('change', () => backend.call.size(Number(size.value)));
  if (SIZES.includes(innerWidth)) size.value = String(SIZES.indexOf(innerWidth));  // until the state arrives
  save.disabled = rename.disabled = remove.disabled = true;                         // no preset to act on yet

  const presets = pick(select);
  presets.append(h('span', { className: 'shown' }, shown));
  footer.append(h('div', { className: 'group' }, presets, save, saveAs, rename, remove), h('div', { className: 'group' }, pick(size)));

  const render = (s) => {
    const listChanged = !state || JSON.stringify(state.factory) !== JSON.stringify(s.factory)
                     || JSON.stringify(state.user) !== JSON.stringify(s.user);
    state = s;
    const p = s.preset;
    status.textContent = shown.textContent = p.kind === 'none' ? 'Choose a preset…' : `${p.name}${p.modified ? ' (modified)' : ''}`;
    select.dataset.tip = p.kind === 'none' ? 'Choose a preset' : `${p.kind === 'user' ? 'User' : 'Factory'} preset: ${status.textContent}`;
    if (listChanged) rebuild();
    const user = p.kind === 'user';
    save.disabled = !user || !p.modified;
    rename.disabled = remove.disabled = !user;
    if (document.activeElement !== size) size.value = String(s.sizeIndex);
  };
  return { status: render };
}
