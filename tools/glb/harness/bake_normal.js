// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// Phase C: a relief mesh's shading normal, baked into its own UV space for a flat cap of the same outline.
//   ?bakeNormal=GG_PEDAL_PaisleyTop[&bakeSize=4096]   ->  POST /save/<node>_relief_normal.png
// A material texture, not a picture of the object: each texel holds the normal three.js shades the relief with at that
// UV (the mesh's interpolated normal, perturbed by its own normal map through the same derivative tangent frame), written
// in the tangent frame of a flat cap whose UVs are the same planar map (u along +x, v along +z, normal +y).
// GLTFLoader negates normalScale.y for a mesh without tangents; the cap has none either, so the map is written for that.
import * as THREE from 'three';

export async function bakeNormal(poc, name, size = 4096) {
  const { renderer, pedal } = poc, mesh = pedal.getObjectByName(name), src = mesh.material.userData.probeOf ?? mesh.material;
  if (mesh.geometry.attributes.tangent) throw Error(`${name} has tangents: this bake assumes three.js's derivative frame`);
  const target = new THREE.WebGLRenderTarget(size, size, { depthBuffer: false, magFilter: THREE.NearestFilter, minFilter: THREE.NearestFilter });
  const material = new THREE.ShaderMaterial({
    side: THREE.DoubleSide, depthTest: false,
    uniforms: { map: { value: src.normalMap }, scale: { value: src.normalScale.clone() }, hasMap: { value: !!src.normalMap } },
    vertexShader: `varying vec3 vP, vN; varying vec2 vUv;
      void main() { vP = ( modelMatrix * vec4( position, 1.0 ) ).xyz; vN = normalize( mat3( modelMatrix ) * normal ); vUv = uv; gl_Position = vec4( uv * 2.0 - 1.0, 0.0, 1.0 ); }`,
    fragmentShader: `varying vec3 vP, vN; varying vec2 vUv; uniform sampler2D map; uniform vec2 scale; uniform bool hasMap;
      void main() {
        vec3 n = normalize( vN );
        if ( hasMap ) {      // three.js normal_pars_fragment getTangentFrame, in world space
          vec3 q0 = dFdx( vP ), q1 = dFdy( vP ); vec2 st0 = dFdx( vUv ), st1 = dFdy( vUv );
          vec3 q1perp = cross( q1, n ), q0perp = cross( n, q0 );
          vec3 T = q1perp * st0.x + q0perp * st1.x, B = q1perp * st0.y + q0perp * st1.y;
          float det = max( dot( T, T ), dot( B, B ) ), s = det == 0.0 ? 0.0 : inversesqrt( det );
          vec3 m = texture2D( map, vUv ).xyz * 2.0 - 1.0; m.xy *= scale;
          n = normalize( mat3( T * s, B * s, n ) * m );
        }
        // the cap's frame: T = +x, B = +z, N = +y, and its loader-negated y:  n = T mx - B my + N mz
        gl_FragColor = vec4( vec3( n.x, - n.z, n.y ) * 0.5 + 0.5, 1.0 );
      }`,
  });
  const scene = new THREE.Scene(), cam = new THREE.Camera(), twin = new THREE.Mesh(mesh.geometry, material);
  mesh.updateWorldMatrix(true, false); twin.matrixAutoUpdate = false; twin.matrix.copy(mesh.matrixWorld); twin.frustumCulled = false; scene.add(twin);
  const saved = { target: renderer.getRenderTarget(), clear: renderer.getClearColor(new THREE.Color()), alpha: renderer.getClearAlpha(), tone: renderer.toneMapping };
  renderer.toneMapping = THREE.NoToneMapping; target.texture.colorSpace = THREE.NoColorSpace; renderer.setRenderTarget(target);
  renderer.setClearColor(new THREE.Color(0.5, 0.5, 1), 1); renderer.clear();      // working-space values, written as they are: a flat normal
  renderer.render(scene, cam);
  const px = new Uint8Array(size * size * 4); renderer.readRenderTargetPixels(target, 0, 0, size, size, px);
  renderer.setRenderTarget(saved.target); renderer.setClearColor(saved.clear, saved.alpha); renderer.toneMapping = saved.tone; target.dispose(); material.dispose();
  // rows: the target's row 0 is v = 0, and a glTF image's first row is v = 0 too (flipY false): no flip
  const c = Object.assign(document.createElement('canvas'), { width: size, height: size }), g = c.getContext('2d');
  g.putImageData(new ImageData(new Uint8ClampedArray(px.buffer), size, size), 0, 0);
  let covered = 0, flat = 0; for (let i = 0; i < px.length; i += 4) { if (px[i] !== 128 || px[i + 1] !== 128 || px[i + 2] !== 255) covered++; else flat++; }
  const res = await fetch(`/save/${name}_relief_normal.png`, { method: 'POST', body: await new Promise((r) => c.toBlob(r, 'image/png')) });
  return { name, size, saved: res.ok, texelsNotFlat: covered, texelsFlat: flat, hadNormalMap: !!src.normalMap, normalScale: src.normalScale.toArray() };
}
