// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Phase C: the GLB's own images, re-encoded as WebP by the browser that will decode them (no encoder is installed here).
//   (await import('./encode_textures.js')).encodeTextures('asset/fracture_pbr.glb', { SPUN: 2048 }, 0.9, /normal|^SPUN_/, /^SPUN_/)
// sizes: a family prefix -> its new edge in pixels (the others keep theirs). Normal maps are written lossless, and that is
// checked by decoding what was written (`lossless`: which names; `only`: which to write at all); the others at `quality`. Each is POSTed to /save/<image name>.webp.
const bitmap = (blob) => createImageBitmap(blob, { premultiplyAlpha: 'none', colorSpaceConversion: 'none' });
const pixels = (bmp, size) => { const c = new OffscreenCanvas(size, size), g = c.getContext('2d', { willReadFrequently: true, colorSpace: 'srgb' });
  g.imageSmoothingQuality = 'high'; g.drawImage(bmp, 0, 0, size, size); return { c, data: g.getImageData(0, 0, size, size).data }; };

export async function encodeTextures(glb, sizes = {}, quality = 0.9, losslessNames = /normal/i, only = /./) {
  const buf = await (await fetch(glb)).arrayBuffer(), dv = new DataView(buf), jsonLen = dv.getUint32(12, true);
  const gltf = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 20, jsonLen))), bin = 20 + jsonLen + 8, out = [];
  for (const im of gltf.images.filter((i) => only.test(i.name))) {
    const v = gltf.bufferViews[im.bufferView], src = new Blob([new Uint8Array(buf, bin + (v.byteOffset ?? 0), v.byteLength)], { type: im.mimeType });
    const bmp = await bitmap(src), family = im.name.split('_')[0], size = sizes[family] ?? bmp.width, lossless = losslessNames.test(im.name);
    const { c, data } = pixels(bmp, size); let opaque = true; for (let i = 3; i < data.length; i += 4) if (data[i] !== 255) { opaque = false; break; }
    const row = { name: im.name, from: bmp.width, to: size, bytesBefore: v.byteLength, lossless, opaque };
    if (!opaque) { out.push({ ...row, kept: 'has alpha: a 2D canvas would premultiply it' }); continue; }
    const blob = await c.convertToBlob({ type: 'image/webp', quality: lossless ? 1 : quality });
    if (blob.type !== 'image/webp') throw Error('this browser does not encode WebP');
    const back = pixels(await bitmap(blob), size).data; let max = 0, sum = 0;
    for (let i = 0; i < data.length; i++) { const d = Math.abs(data[i] - back[i]); if (d > max) max = d; sum += d; }
    if (lossless && max) throw Error(`${im.name}: quality 1 was not lossless here (max difference ${max})`);
    const res = await fetch(`/save/${im.name}.webp`, { method: 'POST', body: blob });
    out.push({ ...row, bytesAfter: blob.size, maxDifference: max, meanDifference: +(sum / data.length).toFixed(3), saved: res.ok });
  }
  await fetch('/save/encode_textures.json', { method: 'POST', body: JSON.stringify({ glb, sizes, quality, images: out }, null, 1) });
  return out;
}
