// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// The page's only link to the plug-in. Inside JUCE every parameter must have a relay:
// a missing one is an error shown on the page, never a silent fall-back to the mock.
// The mock exists for working on the page in a plain browser, and nowhere else.

function binding(state, onLocalEdit) {
  const listeners = new Set();
  const notify = () => listeners.forEach((f) => f(b.value));
  state.valueChangedEvent.addListener(notify);
  state.propertiesChangedEvent.addListener(notify);
  const b = {
    get value() { return state.getNormalisedValue(); },
    get properties() { return state.properties; },
    begin() { state.sliderDragStarted(); },
    end() { state.sliderDragEnded(); },
    // One edit; inside begin()/end() it is part of that gesture, alone it is its own.
    set(v) {
      if (!Number.isFinite(v)) return;
      state.setNormalisedValue(Math.min(1, Math.max(0, v)));
      notify();  // the plug-in does not echo the page's own edits
      onLocalEdit?.();
    },
    subscribe(f) { listeners.add(f); f(b.value); return () => listeners.delete(f); },
  };
  return b;
}

export async function connect(ids) {
  if (typeof window.__JUCE__ === 'undefined') return mock(ids);
  // Loaded only here: the module needs window.__JUCE__ as soon as it runs.
  const juce = await import('../../third_party/JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js');
  const known = window.__JUCE__.initialisationData.__juce__sliders;
  const missing = ids.filter((id) => !known.includes(id));
  if (missing.length) throw new Error(`The plug-in has no parameter ${missing.join(', ')}.`);
  const fn = (name) => juce.getNativeFunction(name);
  return {
    mock: false,
    parameters: new Map(ids.map((id) => [id, binding(juce.getSliderState(id))])),
    call: { sync: fn('fractureSync'), calibration: fn('fractureCalibration'), size: fn('fractureSize'),
            seed: fn('fractureSeed'), preset: fn('fracturePreset') },
    on: (event, f) => window.__JUCE__.backend.addEventListener(event, f),
  };
}

// --- Browser-only stand-in ---------------------------------------------------------

const MOCK_RANGES = {
  quality: { start: 0, end: 3, interval: 1 }, seedMode: { start: 0, end: 1, interval: 1 },
  freeze: { start: 0, end: 1, interval: 1 }, seed: { start: 0, end: 1, interval: 1 },
  bypass: { start: 0, end: 1, interval: 1 }, autoGain: { start: 0, end: 1, interval: 1 },
  outputTrim: { start: -24, end: 12, interval: 0.01 },
};

function mock(ids) {
  const events = new Map();
  const emit = (e, v) => (events.get(e) ?? []).forEach((f) => f(v));
  const status = { preset: { kind: 'factory', index: 0, name: 'FRACTURE', modified: false },
                   factory: ['FRACTURE', 'TAPE ECHO', 'AFTERGLOW', 'CELESTIAL', 'DISPLACEMENT', 'STUTTER',
                             'SHATTER', 'RESONANCE', 'SUSPENSION', 'DEGRADED MEMORY'],
                   user: [], calibration: 12, sizeIndex: 1, seedHeld: false };
  const parameters = new Map(ids.map((id) => {
    const range = MOCK_RANGES[id] ?? { start: 0, end: 1, interval: 0 };
    let value = id === 'outputTrim' ? 24 / 36 : range.interval ? 0 : 0.5;  // switches off; seedMode 0 = Continuous
    const listeners = new Set();
    const state = {
      properties: { ...range, skew: 1, name: id, label: '' },
      getNormalisedValue: () => value,
      setNormalisedValue: (v) => {
        const steps = range.interval > 0 ? (range.end - range.start) / range.interval : 0;
        value = steps ? Math.round(v * steps) / steps : v;
        const plain = range.start + value * (range.end - range.start);
        emit('fractureText', { [id]: `${Math.round(plain * 100) / 100}` });
      },
      sliderDragStarted() {}, sliderDragEnded() {},
      valueChangedEvent: { addListener: (f) => listeners.add(f) },
      propertiesChangedEvent: { addListener() {} },
    };
    return [id, binding(state, () => { status.preset.modified = true; emit('fractureState', status); })];
  }));
  const ok = (extra = {}) => Promise.resolve({ ok: true, error: '', name: '', state: status, ...extra });
  return {
    mock: true,
    parameters,
    call: {
      sync: () => Promise.resolve(status),
      calibration: (v) => { status.calibration = v; return Promise.resolve(status); },
      size: (i) => { status.sizeIndex = i; return Promise.resolve(status); },
      seed: (down) => Promise.resolve(down),
      preset: (op, a) => {
        if (op === 'factory') Object.assign(status.preset, { kind: 'factory', index: a, name: status.factory[a], modified: false });
        if (op === 'save') { if (!status.user.includes(a)) status.user.push(a); Object.assign(status.preset, { kind: 'user', name: a, modified: false }); }
        emit('fractureState', status);
        return ok({ name: a });
      },
    },
    on: (e, f) => events.set(e, [...(events.get(e) ?? []), f]),
  };
}
