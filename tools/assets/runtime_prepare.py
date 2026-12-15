# FRACTURE runtime asset, stage 1 of 3: prepare a bake-ready derivative of the V03-final Blender master.
#
#   blender -b <byte copy of the master>.blend --python-exit-code 1 --python tools/assets/runtime_prepare.py -- \
#           --master <master.blend> --sha <master sha256> --out <dir>
#
# Runs on a byte copy of the master, never on the master: it refuses unless the open file is a different path whose
# bytes hash to --sha, and it saves only into --out. Steps:
#   1. convert modifier stacks, text and curves to meshes, restoring object-linked material slots;
#   2. move the bake sources (the paisley relief skin, the printed legends, a copy of the enclosure) into
#      RT_BAKE_SOURCES, and delete what the runtime does not use (cutters, paisley curves, the bottom-side parts
#      the fixed top camera never sees, the live display text);
#   3. give every baked part a UV_BAKE layer: upward faces planar-projected from the top camera, the rest box-projected
#      at a quarter of the density, packed per atlas family (all projections in world metres: one scale);
#   4. write <out>/fracture_rt_prepared.blend, <out>/prepare_report.json and <out>/bake_families.json (pbr_bake.py's config).
# The panel (enclosure) is baked by runtime_panel_bake.py, the other families by guitar-gear-materials' pbr_bake.py.

import bpy, bmesh, sys, os, json, hashlib, math, argparse

ap = argparse.ArgumentParser()
ap.add_argument("--master", required=True)
ap.add_argument("--sha", required=True)
ap.add_argument("--out", required=True)
ap.add_argument("--outline-mm", type=float, help="rebuild each mode-legend dash outline at this margin around its dash "
                "(the master's is 0.12 mm); for the dash contrast at 1x (P3-ASSETS)")
args = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


here, master, out = os.path.realpath(bpy.data.filepath), os.path.realpath(args.master), os.path.realpath(args.out)
assert here != master, "refusing to run on the master itself: open a byte copy"
assert not out.startswith(os.path.dirname(master) + os.sep) and out != os.path.dirname(master), "--out is inside the master's folder"
assert sha256(master) == args.sha, "the master's hash differs from --sha"
assert sha256(here) == args.sha, "the open file is not a byte copy of the master"
os.makedirs(out, exist_ok=True)

EXCLUDE_PREFIX = ("GG_CUT_", "PAISLEY_SRC_")
UNSEEN = ("GG_PEDAL_BottomPlate", "GG_HW_RubberFoot_", "GG_HW_BaseScrew_")    # underneath: the top camera never sees them
LIVE = ("GG_DISPLAY_Text",)                                                    # drawn by the editor
SOURCE_PREFIX = ("GG_GRAPHIC_",)
SOURCE_NAMES = ("GG_PEDAL_PaisleyTop",)
NO_BAKE = ("HIT_", "GG_HW_LEDLens_", "GG_HW_LED_Die_", "GG_HW_Display")       # proxies, live LEDs, plain display materials
PANEL = ("GG_PEDAL_Enclosure",)
FAMILY_OF = (("KNOBS", ("GG_HW_Knob_", "GG_HW_KnobInsert_", "GG_HW_TrimBody_", "GG_HW_TrimIndex_")),)  # else HARDWARE
SIZES = {"KNOBS": 2048, "HARDWARE": 2048}
SIDE_SCALE = 0.25          # density of faces the top camera sees edge-on, relative to the upward faces
TOP_NZ = 0.25              # world normal z above which a face is "upward"

col = bpy.data.collections["PEDAL_FRACTURE"]
pedal = list(col.all_objects)
report = {"master": args.master, "master_sha256": args.sha, "blender": bpy.app.version_string, "converted": [], "deleted": [],
          "sources": [], "families": {}, "panel": list(PANEL), "unbaked": []}


def starts(name, prefixes):
    return name.startswith(prefixes)


def select_only(objs, active=None):
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    for o in objs:
        o.hide_set(False)
        o.select_set(True)
    bpy.context.view_layer.objects.active = active or (objs[0] if objs else None)


# 1. Convert. Object-linked slots are dropped by conversion: record and restore them.
for o in pedal:
    if starts(o.name, EXCLUDE_PREFIX) or o.name in LIVE:
        continue
    if o.type in ("FONT", "CURVE") or (o.type == "MESH" and len(o.modifiers)):
        slots = [(s.link, s.material) for s in o.material_slots]
        select_only([o])
        bpy.ops.object.convert(target="MESH")
        for i, (link, mat) in enumerate(slots):
            if i < len(o.material_slots):
                o.material_slots[i].link = link
                o.material_slots[i].material = mat
        used = {p.material_index for p in o.data.polygons}
        for i in reversed(range(len(slots), len(o.material_slots))):   # empty slots conversion added (a cutter's)
            if i not in used and o.material_slots[i].material is None:
                o.data.materials.pop(index=i)
        report["converted"].append(o.name)

# 2. Bake sources and deletions.
src = bpy.data.collections.new("RT_BAKE_SOURCES")
bpy.context.scene.collection.children.link(src)


def move_to_sources(o):
    for c in list(o.users_collection):
        c.objects.unlink(o)
    src.objects.link(o)
    o.hide_render = False
    report["sources"].append(o.name)


def widen_outline(outline, dash, margin_mm):
    """The outline rectangle, rebuilt around its dash's world bounds plus margin_mm on every side (same plane)."""
    D = [dash.matrix_world @ v.co for v in dash.data.vertices]
    x0, x1 = min(p.x for p in D), max(p.x for p in D)
    y0, y1 = min(p.y for p in D), max(p.y for p in D)
    cx, cy, m = (x0 + x1) / 2, (y0 + y1) / 2, margin_mm / 1000
    Mi = outline.matrix_world.inverted()
    for v in outline.data.vertices:
        w = outline.matrix_world @ v.co
        w.x = x1 + m if w.x > cx else x0 - m
        w.y = y1 + m if w.y > cy else y0 - m
        v.co = Mi @ w
    report.setdefault("outlines", {})[outline.name] = round(margin_mm, 3)


if args.outline_mm is not None:
    outlines = [o for o in pedal if o.name.endswith("_dash_outline")]
    assert len(outlines) == 4 and all(len(o.data.vertices) == 4 for o in outlines), "expected four 4-vertex dash outlines"
    for o in outlines:
        widen_outline(o, bpy.data.objects[o.name.removesuffix("_outline")], args.outline_mm)

for o in pedal:
    if o.name in SOURCE_NAMES or starts(o.name, SOURCE_PREFIX):
        move_to_sources(o)
enc = bpy.data.objects[PANEL[0]]
enc_src = enc.copy()
enc_src.data = enc.data.copy()
enc_src.name = enc.name + "_SRC"
enc_src.parent = None
enc_src.matrix_world = enc.matrix_world.copy()
src.objects.link(enc_src)
report["sources"].append(enc_src.name)

doomed = [o for o in pedal if starts(o.name, EXCLUDE_PREFIX) or starts(o.name, UNSEEN) or o.name in LIVE]
for o in doomed:
    report["deleted"].append(o.name)
    bpy.data.objects.remove(o, do_unlink=True)


# 3. UVs.
def needs_bake(o):
    for s in o.material_slots:
        m = s.material
        if m is None or not m.use_nodes:
            continue
        p = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if p and any(p.inputs[k].is_linked for k in ("Base Color", "Roughness", "Metallic", "Normal")):
            return True
    return False


def family(name):
    for fam, prefixes in FAMILY_OF:
        if starts(name, prefixes):
            return fam
    return "HARDWARE"


def upward(o, f):
    return (o.matrix_world.to_3x3() @ f.normal).normalized().z > TOP_NZ


def lay_out(o):
    """UV_BAKE: upward faces planar from above, the rest box-projected on their dominant world axis (a handful of islands
    per part, so packing margins stay small). World metres; the active render UV is left alone."""
    me = o.data
    keep = me.uv_layers.active_render.name if me.uv_layers else None
    uv = me.uv_layers.new(name="UV_BAKE")
    me.uv_layers.active = uv
    if keep:
        me.uv_layers[keep].active_render = True
    bm = bmesh.new()
    bm.from_mesh(me)
    lay = bm.loops.layers.uv["UV_BAKE"]
    M, R = o.matrix_world, o.matrix_world.to_3x3()
    for f in bm.faces:
        n = (R @ f.normal).normalized()
        if n.z > TOP_NZ:
            axes, off = (0, 1), 0.0
        else:
            a = max(range(3), key=lambda i: abs(n[i]))
            axes = {0: (1, 2), 1: (0, 2), 2: (0, 1)}[a]
            off = 1.0 + 2.0 * a + (1.0 if n[a] < 0 else 0.0)   # separate the six directions before packing
        for l in f.loops:
            w = M @ l.vert.co
            l[lay].uv = (w[axes[0]] + off, w[axes[1]])
    bm.to_mesh(me)
    bm.free()


def scale_sides(o, k):
    bm = bmesh.new()
    bm.from_mesh(o.data)
    lay = bm.loops.layers.uv["UV_BAKE"]
    for f in bm.faces:
        if not upward(o, f):
            for l in f.loops:
                l[lay].uv *= k
    bm.to_mesh(o.data)
    bm.free()


def pack(objs, margin):
    bpy.context.scene.tool_settings.use_uv_select_sync = True   # mesh selection = UV selection (no UV editor here)
    select_only(objs)
    for o in objs:
        scale_sides(o, SIDE_SCALE)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, margin_method="FRACTION", margin=margin)
    bpy.ops.object.mode_set(mode="OBJECT")
    for o in objs:   # every UV must now lie in the atlas
        us = [c for d in o.data.uv_layers["UV_BAKE"].data for c in d.uv]
        assert us and min(us) >= -1e-4 and max(us) <= 1 + 1e-4, f"{o.name}: UVs not packed ({min(us):.3f}..{max(us):.3f})"


def lay_out_panel(o, margin):
    """The enclosure: two runtime materials. RT_PANEL_TOP's chart is the top-camera projection of every upward face,
    scaled to fill its atlas (the recess floor sits in the top frame's opening, so they tile); RT_PANEL_SIDE takes the
    edge-on faces, box-projected and packed in their own atlas."""
    lay_out(o)
    me = o.data
    top_mat, side_mat = bpy.data.materials.new("RT_PANEL_TOP"), bpy.data.materials.new("RT_PANEL_SIDE")
    for i, m in enumerate((top_mat, side_mat)):
        if i < len(o.material_slots):
            o.material_slots[i].link = "OBJECT"
            o.material_slots[i].material = m
        else:
            o.data.materials.append(None)
            o.material_slots[i].link = "OBJECT"
            o.material_slots[i].material = m
    bm = bmesh.new()
    bm.from_mesh(me)
    lay = bm.loops.layers.uv["UV_BAKE"]
    up = [f for f in bm.faces if upward(o, f)]
    xs = [l[lay].uv.x for f in up for l in f.loops]
    ys = [l[lay].uv.y for f in up for l in f.loops]
    x0, y0, span = min(xs), min(ys), max(max(xs) - min(xs), max(ys) - min(ys))
    k = (1.0 - 2 * margin) / span
    for f in bm.faces:
        f.material_index = 0 if f in up else 1
        f.select_set(f not in up)
        if f in up:
            for l in f.loops:
                l[lay].uv = (margin + (l[lay].uv.x - x0) * k, margin + (l[lay].uv.y - y0) * k)
    bm.to_mesh(me)
    bm.free()
    uvs = me.uv_layers["UV_BAKE"].data
    top = {li: tuple(uvs[li].uv) for p in me.polygons if p.material_index == 0 for li in p.loop_indices}
    bpy.context.scene.tool_settings.use_uv_select_sync = True
    select_only([o])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.pack_islands(rotate=True, margin_method="FRACTION", margin=8.0 / 1024.0)   # meant for the side faces
    bpy.ops.object.mode_set(mode="OBJECT")
    # Selection flushed from vertices also packs upward faces whose every vertex a side face shares (the recess floor):
    # put the top chart back, so the floor and the frame keep the one projection and tile without overlapping.
    uvs = me.uv_layers["UV_BAKE"].data
    for li, uv in top.items():
        uvs[li].uv = uv
    assert all(tuple(uvs[li].uv) == uv for li, uv in top.items())
    return k / 1000.0 * 2048   # texels per mm on the top chart


def texel_density(objs, size):
    """Texels per mm on upward faces: sqrt(UV area x size^2 / world area), area-weighted."""
    uva = wa = 0.0
    for o in objs:
        me = o.data
        uvl = me.uv_layers["UV_BAKE"].data
        M = o.matrix_world
        for p in me.polygons:
            if not upward(o, p):
                continue
            pts = [M @ me.vertices[v].co for v in p.vertices]
            uvs = [uvl[li].uv for li in p.loop_indices]
            a3 = sum(((pts[i] - pts[0]).cross(pts[i + 1] - pts[0])).length for i in range(1, len(pts) - 1)) / 2
            a2 = abs(sum(uvs[i].x * uvs[(i + 1) % len(uvs)].y - uvs[(i + 1) % len(uvs)].x * uvs[i].y for i in range(len(uvs)))) / 2
            uva += a2
            wa += a3
    return math.sqrt(uva * size * size / (wa * 1e6)) if wa else 0.0


runtime = [o for o in col.all_objects if o.type == "MESH"]
fams = {}
for o in runtime:
    if starts(o.name, NO_BAKE) or not needs_bake(o):
        report["unbaked"].append(o.name)
        continue
    fams.setdefault("PANEL" if o.name in PANEL else family(o.name), []).append(o)
for name, objs in fams.items():
    for o in objs:
        if o.data.users > 1:            # linked duplicates (knobs, bezels): each part gets its own atlas region
            o.data = o.data.copy()
    if name == "PANEL":
        density = lay_out_panel(objs[0], 8.0 / 2048.0)
        report["families"][name] = {"objects": [objs[0].name], "size": 2048, "side_size": 1024,
                                    "top_texels_per_mm": round(density, 2)}
        continue
    for o in objs:
        lay_out(o)
    pack(objs, 8.0 / 2048.0)
    report["families"][name] = {"objects": sorted(o.name for o in objs), "size": SIZES[name],
                                "top_texels_per_mm": round(texel_density(objs, SIZES[name]), 2)}

def uv_digest(objs):
    h = hashlib.sha256()
    for o in sorted(objs, key=lambda o: o.name):
        h.update(o.name.encode())
        for d in o.data.uv_layers["UV_BAKE"].data:
            h.update(b"%.6f,%.6f;" % tuple(d.uv))
    return h.hexdigest()


for name, objs in fams.items():
    report["families"][name]["uv_sha256"] = uv_digest(objs)

# 4. Outputs.
cfg = {"maps": ["base_color", "orm", "normal"], "samples": 16, "seed": 12, "margin_px": 8, "ao_samples": 16, "device": "GPU",
       "threads": 1, "color_mode": "RGBA", "uv_layer": "UV_BAKE", "hide_during_ao": [], "repair_margin_overlap": True,
       "families": {n: {"objects": f["objects"], "sizes": {m: [f["size"], f["size"]] for m in ("base_color", "orm", "normal")},
                        "ao_distance_m": 0.004 if n == "KNOBS" else 0.002}
                    for n, f in report["families"].items() if n != "PANEL"}}
json.dump(cfg, open(os.path.join(out, "bake_families.json"), "w"), indent=1)
json.dump(report, open(os.path.join(out, "prepare_report.json"), "w"), indent=1)
dst = os.path.join(out, "fracture_rt_prepared.blend")
assert os.path.realpath(dst) != master
bpy.ops.wm.save_as_mainfile(filepath=dst, copy=True)
assert sha256(master) == args.sha, "the master changed during the run"
print("PREPARED", {n: (len(f["objects"]), f["top_texels_per_mm"]) for n, f in report["families"].items()},
      "deleted", len(report["deleted"]), "unbaked", len(report["unbaked"]))
