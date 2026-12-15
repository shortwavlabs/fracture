// Builds FRACTURE's editor page into one flat folder that CMake embeds in the plug-in.
//   node build.mjs [--out DIR] [--assets DIR]
// --assets names the private folder holding fracture_runtime.glb (docs/P3-ASSETS.md).
// Without it the page is the public one: every control, no 3D pedal.
import { build } from 'esbuild';
import { copyFileSync, existsSync, mkdirSync, rmSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const option = (name) => {
  const i = process.argv.indexOf(name);
  return i > 0 ? process.argv[i + 1] : undefined;
};
const out = resolve(option('--out') ?? join(here, 'dist'));
const assets = option('--assets');

rmSync(out, { recursive: true, force: true });
mkdirSync(out, { recursive: true });

await build({
  entryPoints: [join(here, 'src/main.js')],
  bundle: true,
  format: 'esm',
  target: ['es2020', 'safari14.1'],  // WKWebView: macOS 11 with its Safari 14.1 update; WebKitGTK 4.1; WebView2
  minify: true,
  legalComments: 'eof',
  define: { FRACTURE_HAS_PEDAL: assets ? 'true' : 'false' },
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
  const glb = join(resolve(assets), 'fracture_runtime.glb');
  if (!existsSync(glb)) throw new Error(`--assets: no fracture_runtime.glb in ${assets}`);
  copyFileSync(glb, join(out, 'fracture_runtime.glb'));
  const hdr = join(resolve(assets), 'studio_env.hdr');      // the master's studio environment (docs/P3-ASSETS.md)
  if (!existsSync(hdr)) throw new Error(`--assets: no studio_env.hdr in ${assets}`);
  copyFileSync(hdr, join(out, 'studio_env.hdr'));
}
