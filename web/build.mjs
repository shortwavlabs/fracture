// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Builds FRACTURE's editor page into one flat folder that CMake embeds in the plug-in.
//   node build.mjs [--out DIR] [--assets DIR]
// --assets names the private folder holding the pedal's files, PEDAL_FILES below (docs/P3-ASSETS.md).
// Without it the page is the public one: every control, no 3D pedal.
import { build } from 'esbuild';
import { copyFileSync, existsSync, mkdirSync, readFileSync, rmSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const option = (name) => {
  const i = process.argv.indexOf(name);
  return i > 0 ? process.argv[i + 1] : undefined;
};
const out = resolve(option('--out') ?? join(here, 'dist'));
const assets = option('--assets');
// The PBR GLB and what lights it (web/src/scene.js ASSETS; CMakeLists.txt lists the same four).
const PEDAL_FILES = ['fracture_pbr_opt.glb', 'studio_small_09_2k.hdr', 'plate_light.png', 'ground_ao.png'];

rmSync(out, { recursive: true, force: true });
mkdirSync(out, { recursive: true });

// Experiments only (Phase D.1): FRACTURE_X_TRANSMISSION_SAMPLES=n builds three.js with n samples in its transmission
// target instead of max(4, the canvas's). Unset, three.js is bundled as published.
const xSamples = process.env.FRACTURE_X_TRANSMISSION_SAMPLES;
const experiments = !xSamples ? [] : [{
  name: 'x-transmission-samples',
  setup(b) {
    b.onLoad({ filter: /three\.module\.js$/ }, (a) => {
      const from = 'samples: Math.max( 4, capabilities.samples )', code = readFileSync(a.path, 'utf8');
      if (code.split(from).length !== 2) throw new Error('three.js transmission target changed: the experiment needs a new patch');
      return { contents: code.replace(from, `samples: ${Number(xSamples)}`), loader: 'js' };
    });
  },
}];

await build({
  plugins: experiments,
  entryPoints: [join(here, 'src/main.js')],
  bundle: true,
  format: 'esm',
  target: ['es2020', 'safari14.1'],  // WKWebView: macOS 11 with its Safari 14.1 update; WebKitGTK 4.1; WebView2
  minify: true,
  legalComments: 'eof',
  define: { FRACTURE_HAS_PEDAL: assets ? 'true' : 'false' },
  loader: { '.svg': 'text' },  // inlined: no extra file to embed, nothing for the CSP to allow
  outfile: join(out, 'main.js'),
  logLevel: 'warning',
});

for (const [from, to] of [
  ['index.html', 'index.html'],
  ['style.css', 'style.css'],
  ['fonts/Doto-Medium.ttf', 'Doto-Medium.ttf'],
  ['fonts/Doto-OFL.txt', 'Doto-OFL.txt'],
])
  copyFileSync(join(here, from), join(out, to));

if (assets) {
  for (const f of PEDAL_FILES) {
    if (!existsSync(join(resolve(assets), f))) throw new Error(`--assets: no ${f} in ${assets}`);
    copyFileSync(join(resolve(assets), f), join(out, f));
  }
}
