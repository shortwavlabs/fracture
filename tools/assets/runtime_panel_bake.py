# FRACTURE runtime asset, stage 2a: bake the enclosure panel (top chart 2048, edge-on faces 1024).
#
#   blender -b <out>/fracture_rt_prepared.blend --python-exit-code 1 --python tools/assets/runtime_panel_bake.py -- \
#           --out <dir> --master <master.blend> --sha <master sha256> [--samples 16] [--normal-samples 64]
#
# Two passes per channel (base colour, roughness/metallic, ambient occlusion, tangent normal):
#   1. in place: the enclosure from copies of its own material, every texel (margin 8 px);
#   2. selected-to-active from the bake sources (the paisley relief skin and the printed legends, dashes and outlines,
#      1 um above it): only texels whose ray hits a source are written (alpha 1), then laid over pass 1.
# Pass 2 has no copy of the enclosure among its sources, so ambient occlusion never sees a coincident surface.
# Moving parts (toggle levers, button and nav caps, the footswitch cap and plunger) are hidden from both AO bakes;
# knob bodies stay: they are round, so their occlusion does not change as they turn.
# Uses guitar-gear-materials' pbr_bake.py helpers (emission routing, Cycles set-up, ORM packing). Writes
# panel_top_{base_color,orm,normal}.png, panel_side_{...}.png and panel_bake.json into --out. Never saves a .blend.

import bpy, sys, os, json, hashlib, argparse
import numpy as np
from array import array
from pathlib import Path

SKILL = Path.home() / ".claude/skills/guitar-gear-materials/scripts"
sys.path.insert(0, str(SKILL))
import pbr_bake as pb  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("--out", required=True)
ap.add_argument("--master", required=True)
ap.add_argument("--sha", required=True)
ap.add_argument("--samples", type=int, default=16)
ap.add_argument("--normal-samples", type=int, default=64)
args = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])
out = Path(args.out)
assert os.path.realpath(bpy.data.filepath) != os.path.realpath(args.master)

MOVING = ("GG_HW_ToggleBat_", "GG_HW_ToggleBall_", "GG_HW_ButtonCap_", "GG_HW_NavCap_", "GG_HW_NavArrow_",
          "GG_HW_FootswitchCap", "GG_HW_FootswitchPlunger")
CAGE, RAY = 0.0012, 0.0030      # m: from above the highest relief / print down through the recess floor
AO_DISTANCE = 0.004

S = bpy.context.scene
device = pb.configure(S, {"samples": args.samples, "seed": 12, "threads": 1, "device": "GPU"})
target = bpy.data.objects["GG_PEDAL_Enclosure"]
sources = list(bpy.data.collections["RT_BAKE_SOURCES"].objects)
enc_copy = bpy.data.objects["GG_PEDAL_Enclosure_SRC"]       # coincident with the target: hidden in every pass
sources = [o for o in sources if o is not enc_copy]
orig = enc_copy.material_slots[0].material
moving = [o for o in bpy.data.objects if o.name.startswith(MOVING)]
uv_name = "UV_BAKE"

# The target's two slots get copies of its original material (one image node each: top and side atlases differ).
copies = []
for i, label in enumerate(("TOP", "SIDE")):
    m = orig.copy()
    m.name = f"RT_BAKE_PANEL_{label}"
    target.material_slots[i].link = "OBJECT"
    target.material_slots[i].material = m
    copies.append(m)
source_mats = list(dict.fromkeys(s.material for o in sources for s in o.material_slots if s.material))


def new_image(name, size, channel, alpha_fill=None):
    _, colorspace, fill = pb.CHANNELS[channel]
    img = bpy.data.images.new(name, size, size, alpha=True, float_buffer=False)
    img.generated_color = alpha_fill if alpha_fill is not None else fill
    img.colorspace_settings.name = colorspace
    return img


class TargetImages:
    """An active image node in each target slot material; removed afterwards."""
    def __init__(self, images):
        self.images = images

    def __enter__(self):
        self.nodes = []
        for m, img in zip(copies, self.images):
            n = m.node_tree.nodes.new("ShaderNodeTexImage")
            n.image = img
            m.node_tree.nodes.active = n
            self.nodes.append((m, n))

    def __exit__(self, *exc):
        for m, n in self.nodes:
            m.node_tree.nodes.remove(n)


def bake(channel, selected_to_active, margin, images):
    for m, img in zip(copies, images):   # the target's active image node is the one meant to receive the bake
        assert m.node_tree.nodes.active.image is img, f"{m.name}: active image {m.node_tree.nodes.active.image.name}"
    kw = dict(type="NORMAL" if channel == "normal" else "EMIT", use_clear=False, margin=margin,
              normal_space="TANGENT", uv_layer=uv_name, use_selected_to_active=selected_to_active)
    if selected_to_active:
        pb.select(sources + [target], target)
        bpy.ops.object.bake(**kw, cage_extrusion=CAGE, max_ray_distance=RAY)
    else:
        pb.select([target], target)
        bpy.ops.object.bake(**kw)


def pixels(img):
    buf = array("f", bytes(16 * img.size[0] * img.size[1]))
    img.pixels.foreach_get(buf)
    return buf


results = {"top": {}, "side": {}}
dummy = bpy.data.images.new("rt_dummy", 8, 8, alpha=True)
for channel in ("base_color", "rm_raw", "ao_raw", "normal"):
    S.cycles.samples = args.normal_samples if channel == "normal" else args.samples
    hide = moving if channel == "ao_raw" else []
    top1, side1 = new_image(f"p1_top_{channel}", 2048, channel), new_image(f"p1_side_{channel}", 1024, channel)
    # bake_target first: it makes its own image node active, and TargetImages must have the last word.
    with pb.shown([target]), pb.hidden(sources + hide + [enc_copy]), \
            pb.bake_target(copies, dummy, channel, AO_DISTANCE, 16), TargetImages([top1, side1]):
        bake(channel, False, 8, [top1, side1])
    top2 = new_image(f"p2_top_{channel}", 2048, channel, alpha_fill=(0.0, 0.0, 0.0, 0.0))
    with pb.shown([target] + sources), pb.hidden(hide + [enc_copy]), TargetImages([top2, dummy]), \
            pb.bake_target(source_mats, dummy, channel, AO_DISTANCE, 16):
        bake(channel, True, 0, [top2, dummy])
    a = np.frombuffer(pixels(top1), dtype=np.float32).reshape(-1, 4).copy()
    b = np.frombuffer(pixels(top2), dtype=np.float32).reshape(-1, 4)
    hit = b[:, 3] > 0.5
    a[hit, :3] = b[hit, :3]
    hits = int(hit.sum())
    top1.pixels.foreach_set(a.ravel())
    top1.update()
    results["top"][channel], results["side"][channel] = top1, side1
    pb.log("panel", channel, f"pass 2 wrote {hits / len(a):.1%} of the top chart")
    bpy.data.images.remove(top2)

manifest = {"device": device, "samples": args.samples, "normal_samples": args.normal_samples, "cage_m": CAGE,
            "max_ray_m": RAY, "ao_distance_m": AO_DISTANCE, "sources": sorted(o.name for o in sources),
            "hidden_during_ao": sorted(o.name for o in moving), "blender": bpy.app.version_string, "files": {}}
for part, imgs in results.items():
    manifest["files"][f"panel_{part}_base_color.png"] = pb.save_png(imgs["base_color"], out / f"panel_{part}_base_color.png")
    manifest["files"][f"panel_{part}_normal.png"] = pb.save_png(imgs["normal"], out / f"panel_{part}_normal.png")
    orm = bpy.data.images.new(f"panel_{part}_orm", *imgs["rm_raw"].size, alpha=True)
    orm.colorspace_settings.name = "Non-Color"
    orm.pixels.foreach_set(pb.pack_orm(pixels(imgs["ao_raw"]), pixels(imgs["rm_raw"])))
    orm.update()
    manifest["files"][f"panel_{part}_orm.png"] = pb.save_png(orm, out / f"panel_{part}_orm.png")
json.dump(manifest, open(out / "panel_bake.json", "w"), indent=1)


def sha256(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


assert sha256(args.master) == args.sha, "the master changed during the run"
print("PANEL BAKED", device, sorted(manifest["files"]))
