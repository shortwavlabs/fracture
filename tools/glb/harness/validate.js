// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Phase C: one fixed sequence of states, captured under a prefix. Run it on the reference page and on the candidate page
// (?interactive=1&size=720 and ?interactive=1&size=720&candidate=1), then difference the pairs: tools/glb/validate_pairs.py.
//   (await import('./validate.js')).validate(poc, 'vr')
const KNOBS = ['density', 'time', 'size', 'shape', 'pitch', 'feedback', 'mix', 'reverb', 'timeRandom', 'sizeRandom', 'shapeRandom', 'pitchRandom'];
export async function validate(poc, p) {
  const I = poc.interactive, view = (v) => { document.getElementById('view').value = v; poc.setView(v); I.invalidate(false); }, log = {};
  for (const size of [620, 720, 840, 980]) for (const dpr of [1, 2]) await I.capture(`${p}_size${size}_${dpr}x`, { size, dpr });
  await I.capture(`${p}_default_a`, { size: 720, dpr: 2 });
  KNOBS.forEach((k, i) => I.set(k, [0.8, 0.15, 1, 0][i % 4])); for (const k of ['autoGain', 'seedMode', 'freeze']) I.set(k, 1);
  for (const m of [0, 1, 2, 3]) { I.set('quality', m / 3); await I.capture(`${p}_moved_mode${m}`, { size: 720, dpr: 2 }); }
  I.set('bypass', 1); await I.capture(`${p}_moved_bypass`, { size: 720, dpr: 2 }); I.set('bypass', 0);
  for (const v of ['POC_FRONT_PERSP', 'CAM_HERO_FRONT_34', 'CAM_HERO_OPPOSITE_34', 'QA_KNOB_ROW', 'QA_TOGGLE_CLOSE', 'QA_LED_TOP', 'QA_TRIM_CLOSE']) { view(v); await I.capture(`${p}_moved_${v}`, { size: 720, dpr: 2 }); }
  view('CAM_FRONT_ORTHO');
  await I.capture(`${p}_longname`, { size: 720, dpr: 2, name: 'AN EXTREMELY LONG PRESET NAME THAT CANNOT FIT' }); log.longName = I.fitName?.('AN EXTREMELY LONG PRESET NAME THAT CANNOT FIT');
  await I.capture(`${p}_name_degraded`, { size: 980, dpr: 2, name: 'DEGRADED MEMORY' });
  // repeated manipulation: nothing may accumulate
  const mem0 = { ...poc.renderer.info.memory }, programs0 = poc.renderer.info.programs.length, f0 = poc.stats.frames;
  for (let i = 0; i < 300; i++) { I.set(KNOBS[i % 12], (i * 0.37) % 1); if (i % 25 === 0) I.set('freeze', (i / 25) % 2); if (i % 10 === 0) await I.settle(); }
  await I.settle(); log.repeat = { before: mem0, after: { ...poc.renderer.info.memory }, programs: [programs0, poc.renderer.info.programs.length], frames: poc.stats.frames - f0 };
  I.defaults(); I.setName('FRACTURE'); await I.capture(`${p}_default_b`, { size: 720, dpr: 2 });
  const idle0 = poc.stats.frames; await new Promise((r) => setTimeout(r, 1500)); log.idleFrames = poc.stats.frames - idle0;
  log.load = { glbAndHdriMs: poc.stats.loadMs, probesMs: poc.stats.probeMs, readyMs: poc.stats.readyMs }; log.query = location.search;
  await fetch(`/save/${p}_validate.json`, { method: 'POST', body: JSON.stringify(log, null, 1) });
  return log;
}

// Presses held down, the preset buttons, and four orbit stations (low ones: where a simplified relief would show).
export async function validateMore(poc, p) {
  const I = poc.interactive, $ = (id) => document.getElementById(id), shot = (n) => I.capture(`${p}_${n}`, { size: 720, dpr: 2 });
  I.defaults(); I.setName('FRACTURE'); await I.settle();
  for (const b of ['BTN_MODE_PRESS', 'BTN_SEED_PRESS', 'BTN_BYPASS_PRESS', 'BTN_PRESET_PREV_PRESS', 'BTN_PRESET_NEXT_PRESS']) { I.press(b, true); await I.settle(); await shot(`held_${b}`); I.press(b, false); await I.settle(); }
  await shot('after_presses');
  $('orbit').checked = true; $('orbit').onchange();
  const t = poc.orbit.target, r = poc.camera.position.distanceTo(t);
  for (const [az, polar] of [[30, 60], [120, 72], [210, 50], [300, 78]]) {
    const a = az * Math.PI / 180, q = polar * Math.PI / 180;
    poc.camera.position.set(t.x + r * Math.sin(q) * Math.sin(a), t.y + r * Math.cos(q), t.z + r * Math.sin(q) * Math.cos(a)); poc.camera.lookAt(t); poc.orbit.update(); I.invalidate(false);
    await shot(`orbit_${az}_${polar}`);
  }
  $('orbit').checked = false; $('orbit').onchange(); await shot('after_orbit');
}
