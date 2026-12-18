# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# FRACTURE PBR GLB proof of concept, stage 1 of 3: a bake-ready derivative of the V03-final master.
#
#   blender -b <byte copy of the master> --python-exit-code 1 --python tools/glb/prepare.py -- \
#           --master <master.blend> --sha <sha256> --out <dir> [--display-text]
#
# Runs on a byte copy, never on the master (refuses otherwise), and saves only into --out. Nothing is reduced: every
# part keeps the master's evaluated tessellation, the paisley relief and the print stay geometry, the underside stays.
#   1. modifier stacks, text and curves become meshes (object-linked material slots restored, wear properties kept);
#   2. cutters, source curves and (unless --display-text) the display's preset text are removed: the screen is blank;
#   3. every baked part gets its own mesh and a UV_BAKE layer: the paisley skin planar from above (its relief is
#      0.18 mm high), everything else smart-projected at 66 degrees, one atlas per material family at uniform density;
#   4. writes <out>/work/prepared.blend, <out>/work/bake.json (guitar-gear-materials pbr_bake.py config),
#      <out>/work/prepare_report.json and the master's HDRI as <out>/export/studio_small_09_2k.hdr.
import bpy, sys, os, json, hashlib, math, argparse

ap = argparse.ArgumentParser()
ap.add_argument("--master", required=True)
ap.add_argument("--sha", required=True)
ap.add_argument("--out", required=True)
ap.add_argument("--display-text", action="store_true")
ap.add_argument("--samples", type=int, default=64)
args = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


here, master, out = os.path.realpath(bpy.data.filepath), os.path.realpath(args.master), os.path.realpath(args.out)
assert here != master, "refusing to run on the master itself: open a byte copy"
assert not (out + os.sep).startswith(os.path.dirname(master) + os.sep), "--out is inside the master's folder"
assert sha256(master) == args.sha and sha256(here) == args.sha, "not a byte copy of the master named by --sha"
for d in ("work", "export", "textures"):
    os.makedirs(os.path.join(out, d), exist_ok=True)

S = bpy.context.scene
O = bpy.data.objects
root = O["PEDAL_ROOT"]
DROP = ("GG_CUT_", "PAISLEY_SRC_")
pedal = [o for o in root.children_recursive if not o.name.startswith(DROP)]
report = {"master": master, "master_sha256": args.sha, "blender": bpy.app.version_string, "converted": [], "removed": [],
          "families": {}, "unbaked": [], "z_mm": {}}

# family by name prefix (first match); None = constant material, not baked
FAMILIES = (
    ("PAISLEY", ("GG_PEDAL_PaisleyTop",)),
    ("ENCLOSURE", ("GG_PEDAL_Enclosure", "GG_PEDAL_BottomPlate")),
    ("KNOBS", ("GG_HW_Knob_",)),
    ("SPUN", ("GG_HW_KnobInsert_", "GG_HW_FootswitchCap")),
    ("TRIMS", ("GG_HW_TrimBody_", "GG_HW_TrimIndex_")),
    ("PLASTIC", ("GG_HW_ButtonCap_", "GG_HW_ButtonCollar_", "GG_HW_NavCap_", "GG_HW_NavCollar_", "GG_HW_DisplayBezel", "GG_HW_DCBody",
                 "GG_HW_JackInsulator_", "GG_HW_JackDarkInterior_", "GG_HW_RubberFoot_")),
    (None, ("HIT_", "GG_GRAPHIC_", "GG_HW_NavArrow_", "GG_HW_LEDLens_", "GG_HW_LED_Die_", "GG_HW_LED_Reflector_", "GG_HW_LED_Post_",
            "GG_HW_DisplayDotGrid", "GG_HW_DisplayPanel", "GG_HW_DisplayWindow", "GG_DISPLAY_Text")),
    ("HARDWARE", ("GG_HW_",)),
)
SIZES = {"PAISLEY": 4096, "ENCLOSURE": 4096, "KNOBS": 4096, "HARDWARE": 4096, "SPUN": 2048, "TRIMS": 2048, "PLASTIC": 2048}
AO_MM = {"PAISLEY": 4, "ENCLOSURE": 4, "KNOBS": 4, "TRIMS": 4, "PLASTIC": 2, "HARDWARE": 2, "SPUN": 2}


def family(name):
    for fam, prefixes in FAMILIES:
        if name.startswith(prefixes):
            return fam
    raise AssertionError(f"no family for {name}")


def select_only(objs):
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    for o in objs:
        o.hide_set(False)
        o.hide_viewport = False
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]


# every pedal object must be reachable by operators
for c in bpy.data.collections:
    c.hide_viewport = False
def enable(lc):
    lc.exclude = False
    lc.hide_viewport = False
    for ch in lc.children:
        enable(ch)
enable(bpy.context.view_layer.layer_collection)

# 1. convert; conversion drops object-linked slots, so record and restore them
for o in pedal:
    if o.type in ("FONT", "CURVE") or (o.type == "MESH" and len(o.modifiers)):
        if o.name == "GG_DISPLAY_Text" and not args.display_text:
            continue
        slots = [(s.link, s.material) for s in o.material_slots]
        props = {k: o[k] for k in o.keys()}
        select_only([o])
        bpy.ops.object.convert(target="MESH")
        for i, (link, mat) in enumerate(slots):
            if i < len(o.material_slots):
                o.material_slots[i].link = link
                o.material_slots[i].material = mat
        used = {p.material_index for p in o.data.polygons}
        for i in reversed(range(len(slots), len(o.material_slots))):
            if i not in used:
                o.data.materials.pop(index=i)
        assert {k: o[k] for k in o.keys()} == props, f"{o.name}: properties changed by conversion"
        report["converted"].append(o.name)

# 2. removals
doomed = [o for o in root.children_recursive if o.name.startswith(DROP)]
doomed += [o for o in O if o.name.startswith(DROP) and o not in doomed]
if not args.display_text:
    doomed.append(O["GG_DISPLAY_Text"])
for o in doomed:
    report["removed"].append(o.name)
    bpy.data.objects.remove(o, do_unlink=True)
pedal = [o for o in root.children_recursive]

# 3. UVs
fams = {}
for o in pedal:
    if o.type != "MESH":
        continue
    fam = family(o.name)
    zs = [(o.matrix_world @ v.co).z for v in o.data.vertices]
    report["z_mm"][o.name] = [round(min(zs) * 1000, 4), round(max(zs) * 1000, 4)]
    if fam is None:
        report["unbaked"].append(o.name)
        continue
    if o.data.users > 1:
        o.data = o.data.copy()                      # per-part wear needs per-part texels
    while o.data.uv_layers:
        o.data.uv_layers.remove(o.data.uv_layers[0])
    o.data.uv_layers.new(name="UV_BAKE")
    fams.setdefault(fam, []).append(o)

for fam, objs in fams.items():
    if fam == "PAISLEY":
        o = objs[0]
        M = o.matrix_world
        P = [M @ v.co for v in o.data.vertices]
        x0, x1 = min(p.x for p in P), max(p.x for p in P)
        y0, y1 = min(p.y for p in P), max(p.y for p in P)
        w = max(x1 - x0, y1 - y0) / 0.99
        ox, oy = (x0 + x1) / 2 - w / 2, (y0 + y1) / 2 - w / 2
        uv = o.data.uv_layers["UV_BAKE"].data
        for l in o.data.loops:
            p = P[l.vertex_index]
            uv[l.index].uv = ((p.x - ox) / w, (p.y - oy) / w)
        report["families"][fam] = {"objects": [o.name], "planar_mm": round(w * 1000, 3), "texels_per_mm": round(SIZES[fam] / (w * 1000), 2)}
        continue
    for o in objs:                                   # per object: Blender's smart project works on one mesh's own scale
        select_only([o])
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.0, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode="OBJECT")
    select_only(objs)                                # the family: one density, one atlas
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(udim_source="CLOSEST_UDIM", rotate=True, margin_method="ADD", margin=6.0 / SIZES[fam], shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    area3d = sum(p.area * abs(o.matrix_world.determinant()) ** (2 / 3) for o in objs for p in o.data.polygons)
    areauv = 0.0
    for o in objs:
        uv = o.data.uv_layers["UV_BAKE"].data
        for p in o.data.polygons:
            pts = [uv[i].uv for i in p.loop_indices]
            areauv += abs(sum(pts[i].x * pts[(i + 1) % len(pts)].y - pts[(i + 1) % len(pts)].x * pts[i].y for i in range(len(pts)))) / 2
    report["families"][fam] = {"objects": [o.name for o in objs], "fill": round(areauv, 3), "area_mm2": round(area3d * 1e6),
                               "texels_per_mm": round(math.sqrt(areauv * SIZES[fam] ** 2 / (area3d * 1e6)), 2)}

# 4. outputs
hdri = next(i for i in bpy.data.images if i.name.startswith("HDRI_studio_small_09"))
hdr_path = os.path.join(out, "export", "studio_small_09_2k.hdr")
hdri.save(filepath=hdr_path)
report["hdri"] = {"file": hdr_path, "sha256": sha256(hdr_path), "size": list(hdri.size)}

cfg = {"maps": ["base_color", "orm", "normal"], "samples": args.samples, "seed": 12, "margin_px": 8, "ao_samples": args.samples, "device": "GPU",
       "threads": 0, "color_mode": "RGBA", "uv_layer": "UV_BAKE", "hide_during_ao": ["Studio_Ground"], "repair_margin_overlap": True,
       "families": {f: {"objects": [o.name for o in objs], "sizes": {m: [SIZES[f]] * 2 for m in ("base_color", "orm", "normal")},
                        "ao_distance_m": AO_MM[f] / 1000} for f, objs in fams.items()}}
json.dump(cfg, open(os.path.join(out, "work", "bake.json"), "w"), indent=1)
json.dump(report, open(os.path.join(out, "work", "prepare_report.json"), "w"), indent=1)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, "work", "prepared.blend"), compress=True, copy=True)
assert sha256(master) == args.sha, "the master changed"
print("PREPARED", {f: (len(v["objects"]), v.get("texels_per_mm"), v.get("fill")) for f, v in report["families"].items()},
      "converted", len(report["converted"]), "removed", len(report["removed"]), flush=True)
