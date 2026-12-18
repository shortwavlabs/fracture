// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Minimal local server for the GLB proof-of-concept viewer. No dependencies.
//   node server.mjs --root three=<three package dir> --root asset=<dir with the GLB/HDRI> [--root name=dir]… --out <shots dir> [--port 8791]
// GET /            this folder          GET /<name>/…  a file under that root (three.js, the private assets, references)
// POST /save/<name>.png|webp|json           writes a capture into --out
import { createServer } from 'node:http';
import { createReadStream, statSync, mkdirSync, writeFileSync } from 'node:fs';
import { dirname, join, normalize, extname, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const arg = (k, d) => { const i = process.argv.indexOf(k); return i > 0 ? process.argv[i + 1] : d; };
const here = dirname(fileURLToPath(import.meta.url));
const roots = Object.fromEntries(process.argv.flatMap((a, i) => a === '--root' ? [process.argv[i + 1].split('=')] : []));
const out = arg('--out'), port = +arg('--port', 8791);
const types = { '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.json': 'application/json',
  '.glb': 'model/gltf-binary', '.hdr': 'application/octet-stream', '.png': 'image/png', '.css': 'text/css' };

const resolve = (root, rel) => {            // never above its root
  const p = normalize(join(root, rel));
  return p === root || p.startsWith(root + sep) ? p : null;
};

createServer((req, res) => {
  const url = new URL(req.url, 'http://localhost'), path = decodeURIComponent(url.pathname);
  if (req.method === 'POST' && path.startsWith('/save/')) {
    const name = path.slice(6);
    if (!out || !/^[\w.-]+\.(png|webp|json)$/.test(name)) { res.writeHead(400).end('bad name'); return; }
    const chunks = [];
    req.on('data', (c) => chunks.push(c)).on('end', () => {
      mkdirSync(out, { recursive: true });
      writeFileSync(join(out, name), Buffer.concat(chunks));
      res.writeHead(200).end('saved');
    });
    return;
  }
  const [, head, ...rest] = path.split('/');
  const file = roots[head] ? resolve(roots[head], rest.join('/')) : resolve(here, path === '/' ? 'index.html' : path.slice(1));
  try {
    if (!file || !statSync(file).isFile()) throw 0;
    res.writeHead(200, { 'Content-Type': types[extname(file)] ?? 'application/octet-stream', 'Cache-Control': 'no-store' });
    createReadStream(file).pipe(res);
  } catch { res.writeHead(404).end('not found'); }
}).listen(port, '127.0.0.1', () => console.log(`viewer: http://127.0.0.1:${port}/`));
