# FRACTURE runtime asset, stage 2 of 2: the runtime GLB, from the stage-1 renders and the master's turning knobs.
#
#   blender -b -t 1 <byte copy of the master>.blend --python-exit-code 1 --python tools/assets/runtime_assemble.py -- \
#           --master <master.blend> --sha <master sha256> --renders <stage-1 dir> --out <dir>
#
# Keeps the master's semantic hierarchy (PEDAL_ROOT, assemblies, control, indicator and display nodes with their extras,
# the hit proxies) and, of its meshes, only the painted marks that turn with the knobs: each knob's pointer faces and
# each trim's index (material RT_KNOB_LINE, which the editor shades from its matcap). Everything else the editor shows
# is a stage-1 render on an unlit quad under PEDAL_ROOT (node extras rt_role, ...):
#   RT_BASE                       base     the whole frame
#   RT_PATCH__<group>__<state>    patch    cut to its group's box, the edge faded over FEATHER_MM
#   RT_INSERT__<control node>     insert   a spun insert
#   RT_FRAMES__<control node>     frames   the knob's (or trim's) frames in one atlas, halved (FRAME_DOWNSAMPLE)
#   RT_DISPLAY_LIT                display  the display window, every dot lit
#   RT_MATCAP__<node>__<variant>  matcap   a texture carrier under the base, never drawn
# Every texture is written to <out>/textures as PNG and embedded unchanged. Writes <out>/fracture_runtime.glb and
# <out>/export_report.json. Never saves a .blend.

import bpy, bmesh, sys, os, json, hashlib, argparse, math
import numpy as np
from mathutils import Matrix

ap = argparse.ArgumentParser()
ap.add_argument("--master", required=True)
ap.add_argument("--sha", required=True)
ap.add_argument("--renders", required=True)
ap.add_argument("--out", required=True)
args = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


here, master, out = os.path.realpath(bpy.data.filepath), os.path.realpath(args.master), os.path.realpath(args.out)
assert here != master, "refusing to run on the master itself: open a byte copy"
assert sha256(master) == args.sha and sha256(here) == args.sha, "the master or its copy differs from --sha"
manifest = json.load(open(os.path.join(args.renders, "renders.json")))
assert manifest["master_sha256"] == args.sha, "the renders come from another master"
TEX = os.path.join(out, "textures")
os.makedirs(TEX, exist_ok=True)
OB, MA = bpy.data.objects, bpy.data.materials
K = manifest["px"] / (manifest["frame_mm"][2] - manifest["frame_mm"][0])     # px per mm
FEATHER_MM = 0.5
FRAME_DOWNSAMPLE = 2           # frames at 28 px/mm become 14: the 980 px window at 2x; memory, 4x less
renders = {r["name"]: r for r in manifest["renders"]}
report = {"renders": {k: manifest[k] for k in ("px", "frame_mm", "samples", "denoiser", "view", "blender")},
          "renders_json_sha256": sha256(os.path.join(args.renders, "renders.json")), "quads": [], "seams": {}}


# ---- images: Blender reads and writes 8-bit PNG values unchanged (rows bottom up) ----
def load(name):
    img = bpy.data.images.load(os.path.join(args.renders, renders[name]["file"]), check_existing=False)
    w, h = img.size
    px = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(px)
    bpy.data.images.remove(img)
    return np.round(px.reshape(h, w, 4) * 255).astype(np.uint8)


def save(name, a):
    h, w = a.shape[:2]
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.pixels.foreach_set((a.astype(np.float32) / 255).ravel())
    path = os.path.join(TEX, name + ".png")
    img.filepath_raw, img.file_format = path, "PNG"
    img.save()
    bpy.data.images.remove(img)
    back = bpy.data.images.load(path, check_existing=False)     # the file, unmodified: the exporter embeds its bytes
    px = np.empty(w * h * 4, np.float32)
    back.pixels.foreach_get(px)
    assert np.array_equal(np.round(px.reshape(h, w, 4) * 255).astype(np.uint8), a), f"{name}: PNG round trip changed it"
    return back, path


def cut(r, rect):
    """The part of render entry r inside mm rect, on its pixel grid: (array index slices, the mm rect cut)."""
    x0, y0 = r["rect_mm"][:2]
    i0, j0 = round((rect[0] - x0) * K), round((rect[1] - y0) * K)
    i1, j1 = round((rect[2] - x0) * K), round((rect[3] - y0) * K)
    return (slice(j0, j1), slice(i0, i1)), [x0 + i0 / K, y0 + j0 / K, x0 + i1 / K, y0 + j1 / K]


def to_linear(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def to_srgb(c):
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(np.maximum(c, 0), 1 / 2.4) - 0.055)


def downsample(a, k):
    """A k x k box average in linear light with premultiplied alpha (the editor's footprint filter, done once)."""
    h, w = a.shape[:2]
    assert h % k == 0 and w % k == 0
    f = a.astype(np.float64) / 255
    al = f[..., 3:4]
    pre = np.concatenate([to_linear(f[..., :3]) * al, al], -1).reshape(h // k, k, w // k, k, 4).mean((1, 3))
    rgb = np.where(pre[..., 3:4] > 0, pre[..., :3] / np.maximum(pre[..., 3:4], 1e-12), 0)
    return np.round(np.clip(np.concatenate([to_srgb(rgb), pre[..., 3:4]], -1), 0, 1) * 255).astype(np.uint8)


def feather(a):
    h, w = a.shape[:2]
    f = FEATHER_MM * K
    ramp = lambda n: np.clip(np.minimum(np.arange(n) + 0.5, n - np.arange(n) - 0.5) / f, 0, 1)
    a = a.copy()
    a[..., 3] = np.round(a[..., 3] * np.minimum(ramp(h)[:, None], ramp(w)[None, :])).astype(np.uint8)
    return a


# ---- the export set: the semantic hierarchy, the hit proxies, the turning parts ----
root = OB["PEDAL_ROOT"]
pedal = bpy.data.collections["PEDAL_FRACTURE"]


def under(o):
    return [c for c in o.children] + [d for c in o.children for d in under(c)]


TURNING = ("GG_HW_Knob_", "GG_HW_TrimBody_", "GG_HW_TrimIndex_")
keep = {root} | {o for o in under(root) if o.type == "EMPTY" or o.name.startswith(("HIT_",) + TURNING)}
assert all(o.parent in keep for o in keep if o is not root), "a kept part hangs from a removed one"
for o in list(bpy.data.objects):
    if o not in keep:
        bpy.data.objects.remove(o, do_unlink=True)


def unlit(name, image=None, rgb=None, alpha=False):
    """KHR_materials_unlit as the glTF exporter reads it: [alpha mix with Transparent] of a camera-ray emission."""
    m = MA.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    o, em, lp = nt.nodes.new("ShaderNodeOutputMaterial"), nt.nodes.new("ShaderNodeEmission"), nt.nodes.new("ShaderNodeLightPath")
    cam_mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lp.outputs["Is Camera Ray"], cam_mix.inputs[0])
    nt.links.new(nt.nodes.new("ShaderNodeBsdfTransparent").outputs[0], cam_mix.inputs[1])
    nt.links.new(em.outputs[0], cam_mix.inputs[2])
    shader = cam_mix.outputs[0]
    if image is not None:
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image, t.interpolation, t.extension = image, "Linear", "EXTEND"
        nt.links.new(t.outputs["Color"], em.inputs["Color"])
        if alpha:
            a_mix = nt.nodes.new("ShaderNodeMixShader")
            nt.links.new(t.outputs["Alpha"], a_mix.inputs[0])
            nt.links.new(nt.nodes.new("ShaderNodeBsdfTransparent").outputs[0], a_mix.inputs[1])
            nt.links.new(shader, a_mix.inputs[2])
            shader = a_mix.outputs[0]
            m.surface_render_method = "BLENDED"
    else:
        em.inputs["Color"].default_value = (*rgb, 1.0)
    nt.links.new(shader, o.inputs["Surface"])
    return m


def quad(name, rect_mm, z_mm, a, alpha=True, **extras):
    image, path = save(name, a)
    x0, y0, x1, y1 = (v / 1000 for v in rect_mm)
    z = z_mm / 1000
    me = bpy.data.meshes.new(name)
    me.from_pydata([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new(name="UVMap")
    for loop, (u, v) in zip(uv.data, ((0, 0), (1, 0), (1, 1), (0, 1))):
        loop.uv = (u, v)
    me.materials.append(unlit(name, image, alpha=alpha))
    o = OB.new(name, me)
    pedal.objects.link(o)
    o.parent, o.matrix_parent_inverse = root, root.matrix_world.inverted()
    for k, v in extras.items():
        o[k] = v
    keep.add(o)
    report["quads"].append(dict(name=name, rect_mm=[round(v, 6) for v in rect_mm], z_mm=z_mm, px=list(a.shape[1::-1]),
                                sha256=sha256(path), **extras))
    return o


PX_PER_MM = round(K, 6)
base = load("base")
quad("RT_BASE", manifest["frame_mm"], 0.0, base, rt_role="base", rt_px_per_mm=PX_PER_MM)

# Patches: each group's states, cut to its box; the default state is compared with the base (the seam).
patches = [r for r in manifest["renders"] if r["kind"] == "patch"]
for group in sorted({r["group"] for r in patches}):
    states = [r for r in patches if r["group"] == group]
    imgs = {}
    for r in states:
        sl, rect = cut(r, r["visible_mm"])
        imgs[r["state"]] = (load(r["name"])[sl], rect)
    rect = imgs[states[0]["state"]][1]
    bsl, _ = cut(renders["base"], rect)
    seam = min((np.abs(a.astype(int) - base[bsl].astype(int))[..., :3].mean(), s) for s, (a, _) in imgs.items())
    report["seams"][group] = {"closest_state": seam[1], "mean_abs_levels": round(float(seam[0]), 3)}
    for s, (a, rect) in imgs.items():
        quad(f"RT_PATCH__{group}__{s}".replace(" ", "_"), rect, 0.1, feather(a), rt_role="patch", rt_group=group, rt_state=s,
             rt_px_per_mm=PX_PER_MM)

for r in manifest["renders"]:
    if r["kind"] == "insert":
        quad(f"RT_INSERT__{r['node']}", r["rect_mm"], 52.0, load(r["name"]), rt_role="insert", rt_node=r["node"],
             rt_px_per_mm=PX_PER_MM)
    elif r["kind"] == "frame" and r["index"] == 0:
        frames = sorted((f for f in manifest["renders"] if f["kind"] == "frame" and f["node"] == r["node"]), key=lambda f: f["index"])
        count = r["count"]
        assert [f["index"] for f in frames] == list(range(count)), f"{r['node']}: frames missing"
        cells = [downsample(load(f["name"]), FRAME_DOWNSAMPLE) for f in frames]
        c = cells[0].shape[0]
        cols = math.ceil(math.sqrt(count))
        rows = math.ceil(count / cols)
        atlas = np.zeros((rows * c, cols * c, 4), np.uint8)          # rows bottom up, as Blender's pixels
        for i, cell in enumerate(cells):
            row, col = divmod(i, cols)                                  # row from the top
            atlas[(rows - 1 - row) * c:(rows - row) * c, col * c:(col + 1) * c] = cell
        x, y = r["axis_mm"]
        span = r["rect_mm"][2] - r["rect_mm"][0]
        quad(f"RT_FRAMES__{r['node']}", [x - span / 2, y - span / 2, x + span / 2, y + span / 2], 51.0, atlas,
             rt_role="frames", rt_node=r["node"], rt_count=count, rt_cols=cols, rt_rows=rows, rt_step_deg=r["step_deg"],
             rt_axis_mm=r["axis_mm"], rt_span_mm=round(span, 6), rt_cell_px=c)
    elif r["kind"] == "display":
        sl, rect = cut(r, r["visible_mm"])
        quad("RT_DISPLAY_LIT", rect, 0.2, load(r["name"])[sl], rt_role="display_lit", rt_grid_mm=r["grid_mm"],
             rt_columns=r["columns"], rt_rows=r["rows"], rt_px_per_mm=PX_PER_MM)
    elif r["kind"] == "matcap":
        quad(f"RT_MATCAP__{r['node']}__{r['variant']}", r["rect_mm"], -10.0, load(r["name"]), alpha=False, rt_role="matcap",
             rt_node=r["node"], rt_variant=r["variant"], rt_pad=r["pad"], rt_sphere_radius_mm=r["sphere_radius_mm"])

# The turning marks: of each knob and trim, only the painted faces (the editor draws the rest from the frames and
# shades these from their matcap; this placeholder names it).
line = unlit("RT_KNOB_LINE", rgb=(0.791, 0.768, 0.701))
for o in keep:
    if o.type == "MESH" and o.name.startswith(TURNING):
        o.data = o.data.copy()
        painted = {i for i, s in enumerate(o.material_slots) if "LINE" in s.material.name}
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index not in painted], context="FACES")
        bm.to_mesh(o.data)
        bm.free()
        for i, s in enumerate(o.material_slots):
            if i in painted:
                s.material = line
        o.data.name = o.name
        for layer in list(o.data.uv_layers):
            o.data.uv_layers.remove(layer)
    elif o.type == "MESH" and o.name.startswith("HIT_"):
        for s in o.material_slots:
            s.material = MA.get("RT_HIT") or unlit("RT_HIT", rgb=(0.8, 0.8, 0.8))
        o.data.name = o.name

S = bpy.data.scenes["FRACTURE Studio"]
VL = S.view_layers[0]
VL.update()
for o in bpy.data.objects:
    o.select_set(o in keep, view_layer=VL)
assert {o.name for o in keep} <= {o.name for o in VL.objects}, "a kept part is not in the studio scene's view layer"
glb = os.path.join(out, "fracture_runtime.glb")
with bpy.context.temp_override(scene=S, view_layer=VL):
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=True,
                              export_extras=True, export_cameras=False, export_lights=False, export_yup=True,
                              export_animations=False,
                              export_skins=False, export_morph=False, export_tangents=False,
                              export_image_format="AUTO")
report.update(glb=os.path.basename(glb), glb_sha256=sha256(glb), glb_bytes=os.path.getsize(glb),
              blender=bpy.app.version_string, objects=len(keep), feather_mm=FEATHER_MM)
json.dump(report, open(os.path.join(out, "export_report.json"), "w"), indent=1)
assert sha256(args.master) == args.sha, "the master changed during the run"
print("ASSEMBLED", glb, report["glb_bytes"], "quads", len(report["quads"]), "seams",
      {g: s["mean_abs_levels"] for g, s in report["seams"].items()}, flush=True)
