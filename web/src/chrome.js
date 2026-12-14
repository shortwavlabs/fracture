// Plug-in chrome around the pedal: calibration, input meter, output trim and the licence
// note above; presets and window size below. None of it is part of the pedal.

const SIZES = [620, 720, 840, 980];
const h = (tag, props = {}, ...children) => {
  const e = Object.assign(document.createElement(tag), props);
  e.append(...children);
  return e;
};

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

export function buildHeader(header, backend, texts) {
  // Calibration: what the interface's 0 dBFS is in dBu. Session state, not a parameter.
  const calibration = h('select', { id: 'calibration' });
  for (let v = -10; v <= 24; v += 0.5)
    calibration.append(h('option', { value: String(v), textContent: `${v > 0 ? '+' : ''}${v.toFixed(1)} dBu` }));
  calibration.addEventListener('change', () => backend.call.calibration(Number(calibration.value)));
  const calLabel = h('label', { htmlFor: 'calibration', textContent: '0 dBFS =' });
  calLabel.title = 'Input calibration: the level your interface reaches at 0 dBFS. +12 dBu is the house reference.';

  const fill = h('div', { className: 'fill' });
  const meter = h('div', { className: 'meter' }, fill);
  meter.setAttribute('role', 'meter');
  meter.setAttribute('aria-label', 'Input level, dB below the module full scale');
  meter.setAttribute('aria-valuemin', '-60');
  meter.setAttribute('aria-valuemax', '0');
  meter.title = 'Input peak after calibration, before the effect. 0 dB is the module full scale (+12 dBu).';

  const trim = backend.parameters.get('outputTrim');
  const trimDefault = () => (0 - trim.properties.start) / (trim.properties.end - trim.properties.start);
  const out = h('div', { className: 'trim', tabIndex: 0 });
  out.setAttribute('role', 'slider');
  out.setAttribute('aria-label', 'Output trim');
  const outText = h('span');
  out.append(h('span', { textContent: 'OUT ' }), outText);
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
  texts.subscribe('outputTrim', (t) => {
    outText.textContent = t;
    out.setAttribute('aria-valuetext', t);
    out.title = `Output trim: ${t} (drag, arrows; double-click for 0 dB)`;
  });

  // Licence placeholder: says what is true today, collects nothing.
  const licence = h('button', { type: 'button', className: 'licence', textContent: 'FREE' });
  licence.title = 'FRACTURE is free. No activation is required.';
  licence.setAttribute('aria-label', 'Licence: FRACTURE is free. No activation is required.');
  licence.addEventListener('click', () =>
    dialog(document.body, { message: 'FRACTURE is free. No activation is required.', confirm: 'OK' }));

  header.append(h('div', { className: 'group' }, calLabel, calibration, meter), h('div', { className: 'group' }, out, licence));

  return {
    status(s) { if (document.activeElement !== calibration) calibration.value = String(s.calibration); },
    meter(db) {
      fill.style.transform = `scaleX(${Math.max(0, Math.min(1, (db + 60) / 60))})`;
      meter.setAttribute('aria-valuenow', String(Math.round(db)));
      meter.classList.toggle('hot', db > -1);
    },
  };
}

export function buildFooter(footer, backend, onError) {
  const select = h('select', { id: 'presets' });
  select.setAttribute('aria-label', 'Preset');
  const status = h('option', { disabled: true });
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
    const b = h('button', { type: 'button', textContent: text, title });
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
  SIZES.forEach((s, i) => size.append(h('option', { value: String(i), textContent: `${s} px` })));
  size.addEventListener('change', () => backend.call.size(Number(size.value)));

  footer.append(h('div', { className: 'group' }, select, save, saveAs, rename, remove), h('div', { className: 'group' }, size));

  const render = (s) => {
    const listChanged = !state || JSON.stringify(state.factory) !== JSON.stringify(s.factory)
                     || JSON.stringify(state.user) !== JSON.stringify(s.user);
    state = s;
    const p = s.preset;
    status.textContent = p.kind === 'none' ? 'Choose a preset…' : `${p.name}${p.modified ? ' (modified)' : ''}`;
    if (listChanged) rebuild();
    const user = p.kind === 'user';
    save.disabled = !user || !p.modified;
    rename.disabled = remove.disabled = !user;
    if (document.activeElement !== size) size.value = String(s.sizeIndex);
  };
  return { status: render };
}
