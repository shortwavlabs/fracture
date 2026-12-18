// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Value labels and tooltips: one small label for the element under the pointer, focused from the keyboard, or being
// operated. Its text is the element's data-tip, which the page keeps current from the host's own value texts, so a
// label follows a drag, a key or the host's automation while it is shown. DOM only: it never asks the pedal for a frame.
// Pedal controls show their value at once when operated and after a short hover; header and footer items explain
// themselves after a longer hover. A label never leaves the window.

const HOVER_MS = { control: 350, chrome: 600 };
const MARGIN = 4;  // px between a label and its element, and between a label and the window's edge

export function installTips(root = document.body) {
  const tip = document.createElement('div');
  tip.className = 'tip';
  tip.setAttribute('role', 'tooltip');
  tip.setAttribute('aria-hidden', 'true');  // the elements carry their own accessible names and values
  tip.hidden = true;
  root.append(tip);
  let target = null, timer = 0, held = false;

  const place = () => {
    const r = target.getBoundingClientRect(), w = tip.offsetWidth, hgt = tip.offsetHeight;
    // A big knob: across its own lower edge, over its printed legend, clear of the next row even at 620 px (a 14 px
    // gap). Every other control: above it, over its legend. A header item: below it; a footer item: above it.
    const knob = target.classList.contains('knob'), control = target.classList.contains('control');
    const above = control ? !knob : !!target.closest('#footer');
    let y = above ? r.top - MARGIN - hgt : r.bottom - (knob ? 0.45 * hgt : -MARGIN);
    if (y + hgt > window.innerHeight - MARGIN) y = r.top - MARGIN - hgt;
    if (y < MARGIN) y = r.bottom + MARGIN;
    const x = Math.min(Math.max(MARGIN, r.left + r.width / 2 - w / 2), window.innerWidth - MARGIN - w);
    tip.style.transform = `translate(${Math.round(x)}px, ${Math.round(Math.min(Math.max(MARGIN, y), window.innerHeight - MARGIN - hgt))}px)`;
  };
  const show = (el) => {
    clearTimeout(timer);
    if (!el?.dataset.tip) return;
    target = el;
    tip.textContent = el.dataset.tip;
    tip.classList.toggle('value', el.classList.contains('control'));
    tip.hidden = false;
    place();
  };
  const hide = () => { clearTimeout(timer); timer = 0; target = null; tip.hidden = true; };
  const later = (el) => {
    clearTimeout(timer);
    timer = setTimeout(() => show(el), HOVER_MS[el.classList.contains('control') ? 'control' : 'chrome']);
  };
  const owner = (node) => node?.closest?.('[data-tip]') ?? null;

  // The label follows its element's text, and its element's place (a resize moves the controls).
  new MutationObserver(() => { if (target) { tip.textContent = target.dataset.tip; place(); } })
    .observe(root, { subtree: true, attributes: true, attributeFilter: ['data-tip'] });
  window.addEventListener('resize', () => { if (target) place(); });

  root.addEventListener('pointerover', (ev) => {
    if (held) return;
    const el = owner(ev.target);
    if (el === target) return;
    if (!el) { hide(); return; }
    if (target) show(el); else later(el);  // moving from one label to the next: no second wait
  });
  root.addEventListener('pointerout', (ev) => {
    if (held || owner(ev.relatedTarget)) return;
    hide();
  });
  root.addEventListener('pointerdown', (ev) => {
    const el = owner(ev.target);
    if (el?.classList.contains('control')) { held = true; show(el); }
    else hide();  // a field, a button, a popup or a dialog is about to open: nothing over it
  }, true);
  const release = (ev) => {
    if (!held) return;
    held = false;
    const under = owner(document.elementFromPoint(ev.clientX, ev.clientY));
    if (under !== target) hide();
  };
  window.addEventListener('pointerup', release, true);
  window.addEventListener('pointercancel', () => { held = false; hide(); }, true);
  // Focus from the keyboard shows the label at once; focus from a click does not (:focus-visible's rule, kept by hand:
  // the selector throws in matches() on the oldest WebKit this build supports, macOS 11).
  let keys = false;
  window.addEventListener('keydown', () => { keys = true; }, true);
  window.addEventListener('pointerdown', () => { keys = false; }, true);
  root.addEventListener('focusin', (ev) => { const el = owner(ev.target); if (el && keys) show(el); });
  root.addEventListener('focusout', () => { if (!held) hide(); });
  root.addEventListener('keydown', (ev) => {
    if (ev.key === 'Escape') { hide(); return; }
    const el = owner(ev.target);
    if (el && el !== target && el.classList.contains('control')) show(el);  // a key operates it: show its value
  });
  window.addEventListener('blur', () => { held = false; hide(); });
  return { hide };
}
