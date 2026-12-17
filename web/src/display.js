// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// The preset display: 89 x 7 dots at 0.36 mm, 15 cells of 5 x 7 dots and a one-column
// gap (docs/design/p2-mapping-v03.json "display"). Names are drawn on the lattice
// itself: each Doto Medium glyph is sampled at its dot centres, so a lit dot always sits
// on a lattice dot, at every size. A name longer than 15 cells keeps 12 and adds "...";
// the text never shrinks.

export const CELLS = 15, COLUMNS = 89, ROWS = 7;

export function fitName(name) {
  const s = String(name ?? '').toUpperCase();
  return s.length <= CELLS ? s : `${s.slice(0, CELLS - 3)}...`;
}

let calibration = null;
const glyphs = new Map();

// Where Doto's dots fall, measured from "H" (5 x 7, full height and width) at 100 px.
function calibrate() {
  const c = document.createElement('canvas');
  c.width = 120; c.height = 140;
  const g = c.getContext('2d', { willReadFrequently: true });
  g.font = '100px Doto'; g.fillStyle = '#fff'; g.textBaseline = 'alphabetic';
  g.fillText('H', 10, 110);
  const px = g.getImageData(0, 0, c.width, c.height).data;
  let l = c.width, r = -1, t = c.height, b = -1;
  for (let y = 0; y < c.height; ++y)
    for (let x = 0; x < c.width; ++x)
      if (px[(y * c.width + x) * 4 + 3] > 127) { l = Math.min(l, x); r = Math.max(r, x); t = Math.min(t, y); b = Math.max(b, y); }
  if (r < 0) throw new Error('Doto did not load');
  const pitchX = (r - l + 1) / 4.6, pitchY = (b - t + 1) / 6.6;  // 4 (6) pitches plus a 0.6-pitch dot
  calibration = { canvas: c, g, x0: l - 10 + 0.3 * pitchX, y0: b - 110 - 0.3 * pitchY, pitchX, pitchY };
}

// The glyph as 7 rows (bottom first) of 5 booleans.
function glyph(ch) {
  if (glyphs.has(ch)) return glyphs.get(ch);
  const { canvas, g, x0, y0, pitchX, pitchY } = calibration;
  g.clearRect(0, 0, canvas.width, canvas.height);
  g.fillText(ch, 10, 110);
  const px = g.getImageData(0, 0, canvas.width, canvas.height).data;
  const dots = [];
  for (let row = 0; row < ROWS; ++row)
    dots.push(Array.from({ length: 5 }, (_, col) => {
      const x = Math.round(10 + x0 + col * pitchX), y = Math.round(110 + y0 - row * pitchY);
      return px[(y * canvas.width + x) * 4 + 3] > 127;
    }));
  glyphs.set(ch, dots);
  return dots;
}

// Lit dots of a name as [column, row], row 0 at the bottom; centred as the design
// (0-based start column 45 - 3 * length).
export function litDots(name) {
  if (!calibration) calibrate();
  const text = fitName(name), lit = [];
  const start = 45 - 3 * text.length;
  [...text].forEach((ch, i) => {
    if (ch === ' ') return;
    glyph(ch).forEach((cols, row) => cols.forEach((on, col) => on && lit.push([start + 6 * i + col, row])));
  });
  return lit;
}

export async function fontReady() {
  await document.fonts.load('100px Doto');
}

// Draws the lattice into a canvas covering `area` (mm box [x0, y0, x1, y1]) with
// `grid` (the dot lattice's mm box). Unlit dots are drawn only for the flat page.
export function drawDisplay(canvas, name, { area, grid, scale, unlit, lit = 'rgb(214, 228, 238)', glow = true }) {
  const ratio = window.devicePixelRatio || 1;
  const w = (area[2] - area[0]) * scale, h = (area[3] - area[1]) * scale;
  canvas.width = Math.round(w * ratio); canvas.height = Math.round(h * ratio);
  canvas.style.width = `${w}px`; canvas.style.height = `${h}px`;
  const g = canvas.getContext('2d');
  g.setTransform(ratio * scale, 0, 0, -ratio * scale, -area[0] * ratio * scale, area[3] * ratio * scale);  // mm, +y up
  g.clearRect(area[0], area[1], area[2] - area[0], area[3] - area[1]);
  const pitch = (grid[2] - grid[0] - 0.216) / (COLUMNS - 1), dot = 0.216;
  const x = (c) => grid[0] + dot / 2 + c * pitch, y = (r) => grid[1] + dot / 2 + r * pitch;
  if (unlit) {
    g.fillStyle = unlit;
    for (let r = 0; r < ROWS; ++r) for (let c = 0; c < COLUMNS; ++c) g.fillRect(x(c) - dot / 2, y(r) - dot / 2, dot, dot);
  }
  g.fillStyle = lit;
  if (glow) { g.shadowColor = 'rgba(190, 215, 235, 0.55)'; g.shadowBlur = 2 * ratio * scale * dot; }
  for (const [c, r] of litDots(name)) g.fillRect(x(c) - dot / 2, y(r) - dot / 2, dot, dot);
}
