// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Phase C: the accepted GLB -> an optimized GLB, one named step at a time. Node, no packages of its own: the mesh
// simplifier is the one three.js ships (examples/jsm/libs). The source GLB is read, never written.
//   node optimize.mjs IN.glb OUT.glb --three <three package dir> [steps…] [--report report.json]
//   --flat NODE[:MM]       replace NODE's relief mesh by a cap of the same outline and planar UVs, every normal straight up: its shading comes
//                          whole from the map bake_normal.js writes. Without MM the cap is flat, at the relief's top. With MM the relief's
//                          shape is kept to within MM millimetres (the walls still hide and foreshorten at a slant; a flat cap's cannot)
//   --image NAME=FILE      replace the image called NAME by FILE's bytes (png, jpg or webp)
//   --simplify PREFIX:MM   every mesh whose node name starts with PREFIX, simplified to within MM millimetres of its own surface. Only existing
//                          vertices are kept, each with its own normal, tangent and UV, and attribute seams and open borders stay where they are
//   --dedup                share identical vertex and index data between meshes
// Steps run in the order given. Node names, extras, pivots and materials are never touched.
import { readFileSync, writeFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { join, extname } from 'node:path';

const [IN, OUT, ...rest] = process.argv.slice(2);
const opt = (k) => { const i = rest.indexOf(k); return i >= 0 ? rest[i + 1] : null; };
const steps = rest.flatMap((a, i) => ['--flat', '--image', '--simplify'].includes(a) ? [[a, rest[i + 1]]] : a === '--dedup' ? [[a]] : []);

// ---- GLB in ----
const file = readFileSync(IN), jsonLen = file.readUInt32LE(12);
const gltf = JSON.parse(file.subarray(20, 20 + jsonLen).toString('utf8')), bin = file.subarray(20 + jsonLen + 8);
const COMP = { 5120: Int8Array, 5121: Uint8Array, 5122: Int16Array, 5123: Uint16Array, 5125: Uint32Array, 5126: Float32Array };
const WIDTH = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 };
// every accessor and image becomes its own chunk of bytes; the buffer is rebuilt from what is still referenced
const chunks = [];      // { bytes: Buffer, target? }
const chunkOf = (bv) => { const v = gltf.bufferViews[bv]; if (v.byteStride) throw Error('interleaved buffer views are not handled'); return v; };
for (const a of gltf.accessors) {
  const v = chunkOf(a.bufferView), T = COMP[a.componentType], n = a.count * WIDTH[a.type];
  const off = (v.byteOffset ?? 0) + (a.byteOffset ?? 0);
  a._data = new T(bin.buffer.slice(bin.byteOffset + off, bin.byteOffset + off + n * T.BYTES_PER_ELEMENT)); a._target = v.target;
  delete a.bufferView; delete a.byteOffset;
}
for (const im of gltf.images) { const v = gltf.bufferViews[im.bufferView]; im._bytes = Buffer.from(bin.subarray(v.byteOffset ?? 0, (v.byteOffset ?? 0) + v.byteLength)); delete im.bufferView; }
const newAccessor = (data, type, componentType, target, extra = {}) => { gltf.accessors.push({ componentType, count: data.length / WIDTH[type], type, _data: data, _target: target, ...extra }); return gltf.accessors.length - 1; };
const minmax = (data, w) => { const min = Array(w).fill(Infinity), max = Array(w).fill(-Infinity); for (let i = 0; i < data.length; i++) { const k = i % w; if (data[i] < min[k]) min[k] = data[i]; if (data[i] > max[k]) max[k] = data[i]; } return { min, max }; };
const triangles = () => gltf.meshes.reduce((s, m) => s + m.primitives.reduce((t, p) => t + gltf.accessors[p.indices].count / 3, 0), 0);
const report = { source: IN, sourceSha256: createHash('sha256').update(file).digest('hex'), sourceBytes: file.length, trianglesBefore: triangles(), steps: [] };

// ---- steps ----
async function flat(spec) {
  const [nodeName, mm] = spec.split(':');
  const { MeshoptSimplifier } = await import(join(opt('--three'), 'examples/jsm/libs/meshopt_simplifier.module.js')); await MeshoptSimplifier.ready;
  const node = gltf.nodes.find((n) => n.name === nodeName); if (!node) throw Error(`no node ${nodeName}`);
  const prims = gltf.meshes[node.mesh].primitives; if (prims.length !== 1) throw Error(`${nodeName}: one primitive expected`);
  const p = prims[0], P = gltf.accessors[p.attributes.POSITION]._data, N = gltf.accessors[p.attributes.NORMAL]._data, U = gltf.accessors[p.attributes.TEXCOORD_0]._data, I = gltf.accessors[p.indices]._data;
  if (p.attributes.TANGENT !== undefined) throw Error(`${nodeName} has tangents: the baked map assumes none`);
  let top = -Infinity, low = Infinity, down = 0; for (let i = 1; i < P.length; i += 3) { if (P[i] > top) top = P[i]; if (P[i] < low) low = P[i]; if (N[i] < 0.2) down++; }
  if (down) throw Error(`${nodeName}: ${down} normals face sideways or down: not a relief on a plane`);
  // the UVs must be one planar map of x and z, or a cap cannot carry the relief's textures: fit and check
  const n = P.length / 3; let su = 0, sx = 0, sxx = 0, sxu = 0, sv = 0, sz = 0, szz = 0, szv = 0;
  for (let i = 0; i < n; i++) { const x = P[i * 3], z = P[i * 3 + 2], u = U[i * 2], v = U[i * 2 + 1]; su += u; sx += x; sxx += x * x; sxu += x * u; sv += v; sz += z; szz += z * z; szv += z * v; }
  const au = (n * sxu - sx * su) / (n * sxx - sx * sx), bu = (su - au * sx) / n, av = (n * szv - sz * sv) / (n * szz - sz * sz), bv = (sv - av * sz) / n;
  let uvErr = 0; for (let i = 0; i < n; i++) uvErr = Math.max(uvErr, Math.abs(au * P[i * 3] + bu - U[i * 2]), Math.abs(av * P[i * 3 + 2] + bv - U[i * 2 + 1]));
  if (uvErr > 1e-5) throw Error(`${nodeName}: UVs are not a planar map of x and z (error ${uvErr})`);
  if (au <= 0 || av <= 0) throw Error(`${nodeName}: mirrored UVs: the baked map's frame (u along +x, v along +z) does not hold`);
  const flatP = new Float32Array(P); for (let i = 1; i < flatP.length; i += 3) flatP[i] = top;
  if (mm) flatP.set(P);
  const [idx, err] = MeshoptSimplifier.simplify(new Uint32Array(I), flatP, 3, 0, mm ? mm / 1000 : 1, mm ? ['LockBorder', 'ErrorAbsolute'] : ['LockBorder']);
  const remap = new Map(), pos = [], uv = [];
  const out = Uint32Array.from(idx, (v) => { if (!remap.has(v)) { remap.set(v, pos.length / 3); pos.push(flatP[v * 3], flatP[v * 3 + 1], flatP[v * 3 + 2]); uv.push(U[v * 2], U[v * 2 + 1]); } return remap.get(v); });
  const count = pos.length / 3, nrm = new Float32Array(count * 3); for (let i = 1; i < nrm.length; i += 3) nrm[i] = 1;
  let area0 = 0, area1 = 0;      // the outline is kept if the plan area is
  const plan = (ix, q) => { let a = 0; for (let t = 0; t < ix.length; t += 3) { const [i, j, k] = [ix[t] * 3, ix[t + 1] * 3, ix[t + 2] * 3]; a += Math.abs((q[j] - q[i]) * (q[k + 2] - q[i + 2]) - (q[k] - q[i]) * (q[j + 2] - q[i + 2])) / 2; } return a; };
  area0 = plan(I, P); area1 = plan(out, pos);
  const posData = new Float32Array(pos);
  p.attributes = { POSITION: newAccessor(posData, 'VEC3', 5126, 34962, minmax(posData, 3)), NORMAL: newAccessor(nrm, 'VEC3', 5126, 34962), TEXCOORD_0: newAccessor(new Float32Array(uv), 'VEC2', 5126, 34962) };
  p.indices = newAccessor(count < 65536 ? Uint16Array.from(out) : out, 'SCALAR', count < 65536 ? 5123 : 5125, 34963);
  return { step: 'flat', node: nodeName, keptReliefToMm: mm ? +mm : null, trianglesBefore: I.length / 3, trianglesAfter: out.length / 3, vertices: count, reliefDepthMm: +((top - low) * 1000).toFixed(3), capHeightLocalMm: +(top * 1000).toFixed(3),
    simplifierError: err, planAreaMm2: [+(area0 * 1e6).toFixed(2), +(area1 * 1e6).toFixed(2)], uvFit: { uPerMetre: au, vPerMetre: av, maxError: uvErr } };
}
function image(spec) {
  const [name, path] = spec.split('='), im = gltf.images.find((i) => i.name === name); if (!im) throw Error(`no image ${name}`);
  const before = im._bytes.length; im._bytes = readFileSync(path); im.mimeType = { '.png': 'image/png', '.jpg': 'image/jpeg', '.webp': 'image/webp' }[extname(path)];
  if (im.mimeType === 'image/webp') { (gltf.extensionsUsed ??= []).includes('EXT_texture_webp') || gltf.extensionsUsed.push('EXT_texture_webp');
    (gltf.extensionsRequired ??= []).includes('EXT_texture_webp') || gltf.extensionsRequired.push('EXT_texture_webp');      // no PNG fallback is carried
    for (const t of gltf.textures) if (gltf.images[t.source] === im) { t.extensions = { ...(t.extensions ?? {}), EXT_texture_webp: { source: t.source } }; delete t.source; } }
  return { step: 'image', name, file: path, bytesBefore: before, bytesAfter: im._bytes.length, sha256: createHash('sha256').update(im._bytes).digest('hex') };
}

async function simplify(spec) {
  const { MeshoptSimplifier } = await import(join(opt('--three'), 'examples/jsm/libs/meshopt_simplifier.module.js')); await MeshoptSimplifier.ready;
  const [prefix, mm] = spec.split(':'), nodes = gltf.nodes.filter((n) => n.mesh !== undefined && n.name.startsWith(prefix)); if (!nodes.length) throw Error(`no mesh node starts with ${prefix}`);
  const done = new Map(), rows = [];
  for (const node of nodes) for (const p of gltf.meshes[node.mesh].primitives) {
    if (done.has(p)) continue; done.set(p, 1);
    const P = gltf.accessors[p.attributes.POSITION], I = gltf.accessors[p.indices]._data, scale = Math.cbrt(Math.abs((node.scale ?? [1, 1, 1]).reduce((a, b) => a * b, 1)));
    // the normals count as much as the positions: a collapse that would bend the shading of a curved, glossy surface is refused
    const [idx, err] = MeshoptSimplifier.simplifyWithAttributes(new Uint32Array(I), P._data, 3, gltf.accessors[p.attributes.NORMAL]._data, 3, [1, 1, 1], null, 0, mm / 1000 / scale, ['ErrorAbsolute']);
    const remap = new Map(), keep = []; const out = Uint32Array.from(idx, (v) => { if (!remap.has(v)) { remap.set(v, keep.length); keep.push(v); } return remap.get(v); });
    for (const [k, ai] of Object.entries(p.attributes)) { const a = gltf.accessors[ai], w = WIDTH[a.type], d = new a._data.constructor(keep.length * w);
      keep.forEach((v, i) => { for (let c = 0; c < w; c++) d[i * w + c] = a._data[v * w + c]; });
      p.attributes[k] = newAccessor(d, a.type, a.componentType, a._target, k === 'POSITION' ? minmax(d, 3) : a.normalized ? { normalized: true } : {}); }
    p.indices = newAccessor(keep.length < 65536 ? Uint16Array.from(out) : out, 'SCALAR', keep.length < 65536 ? 5123 : 5125, 34963);
    rows.push({ node: node.name, trianglesBefore: I.length / 3, trianglesAfter: out.length / 3, vertices: keep.length, errorMm: +(err * scale * 1000).toFixed(4) });
  }
  return { step: 'simplify', prefix, withinMm: +mm, meshes: rows };
}
// identical vertex or index data is stored once; primitives that then name the same accessors share one geometry in three.js
function dedup() {
  const seen = new Map(), to = gltf.accessors.map((a, i) => { const k = [a.type, a.componentType, a.count, a.normalized ? 1 : 0, createHash('sha256').update(Buffer.from(a._data.buffer, a._data.byteOffset, a._data.byteLength)).digest('hex')].join(':');
    if (!seen.has(k)) seen.set(k, i); return seen.get(k); });
  let bytes = 0, shared = 0; to.forEach((t, i) => { if (t !== i) { bytes += gltf.accessors[i]._data.byteLength; shared++; } });
  for (const m of gltf.meshes) for (const p of m.primitives) { p.indices = to[p.indices]; for (const k of Object.keys(p.attributes)) p.attributes[k] = to[p.attributes[k]]; }
  const key = (m) => JSON.stringify(m.primitives), groups = new Map(); for (const n of gltf.nodes) if (n.mesh !== undefined) { const k = key(gltf.meshes[n.mesh]); groups.set(k, [...(groups.get(k) ?? []), n.name]); }
  return { step: 'dedup', accessorsShared: shared, bytesSaved: bytes, nodesWithIdenticalGeometry: [...groups.values()].filter((g) => g.length > 1) };
}
for (const [k, v] of steps) report.steps.push(await ({ '--flat': flat, '--image': image, '--simplify': simplify, '--dedup': dedup })[k](v));

// ---- GLB out: only what is referenced ----
const used = new Set(); for (const m of gltf.meshes) for (const p of m.primitives) { used.add(p.indices); for (const a of Object.values(p.attributes)) used.add(a); }
const map = new Map(); gltf.accessors = gltf.accessors.filter((a, i) => used.has(i) && map.set(i, map.size));
for (const m of gltf.meshes) for (const p of m.primitives) { p.indices = map.get(p.indices); for (const k of Object.keys(p.attributes)) p.attributes[k] = map.get(p.attributes[k]); }
gltf.bufferViews = []; const parts = []; let length = 0;
const push = (bytes, target) => { const pad = (4 - length % 4) % 4; if (pad) { parts.push(Buffer.alloc(pad)); length += pad; } gltf.bufferViews.push({ buffer: 0, byteOffset: length, byteLength: bytes.length, ...(target ? { target } : {}) }); parts.push(bytes); length += bytes.length; return gltf.bufferViews.length - 1; };
for (const a of gltf.accessors) { a.bufferView = push(Buffer.from(a._data.buffer, a._data.byteOffset, a._data.byteLength), a._target); delete a._data; delete a._target; }
for (const im of gltf.images) { im.bufferView = push(im._bytes); delete im._bytes; }
const pad = (4 - length % 4) % 4; if (pad) { parts.push(Buffer.alloc(pad)); length += pad; }
gltf.buffers = [{ byteLength: length }];
let json = Buffer.from(JSON.stringify(gltf), 'utf8'); if (json.length % 4) json = Buffer.concat([json, Buffer.alloc(4 - json.length % 4, 0x20)]);
const head = Buffer.alloc(20); head.writeUInt32LE(0x46546c67, 0); head.writeUInt32LE(2, 4); head.writeUInt32LE(28 + json.length + length, 8); head.writeUInt32LE(json.length, 12); head.writeUInt32LE(0x4e4f534a, 16);
const binHead = Buffer.alloc(8); binHead.writeUInt32LE(length, 0); binHead.writeUInt32LE(0x004e4942, 4);
const outFile = Buffer.concat([head, json, binHead, ...parts]); writeFileSync(OUT, outFile);
Object.assign(report, { out: OUT, outBytes: outFile.length, outSha256: createHash('sha256').update(outFile).digest('hex'), trianglesAfter: triangles(),
  imageBytes: gltf.bufferViews.slice(gltf.accessors.length).reduce((s, v) => s + v.byteLength, 0) });
if (opt('--report')) writeFileSync(opt('--report'), JSON.stringify(report, null, 1));
console.log(JSON.stringify(report, null, 1));
