# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Puts a targeted occlusion re-bake into copies of the ORM maps (nothing is saved to the .blend, textures/ is not written):
#
#   blender --background --python merge_ao.py -- TEXTURES REBAKE OUT
#
# REBAKE holds pbr_bake.py's {FAMILY}_ao_raw.png for a few objects of a family (white elsewhere), baked with longer rays.
# HARDWARE, PLASTIC: R = the lesser of the old and the new (longer rays only add occlusion; untouched islands read 1).
# ENCLOSURE: the new bake is a mask only. Rays of 0.3 m find the inside of the closed enclosure (under 0.08: the far wall
# is always there). R = 0 where they do and the old, short-ray value called the texel open (over 0.5); the old value
# everywhere else, byte for byte. A texel that was already occluded keeps its value: the seam between the walls and the
# bottom plate is one, and zeroing it drew a hard black line where Cycles has a soft one.
import bpy, numpy as np, os, sys

tex, rebake, out = sys.argv[sys.argv.index("--") + 1:]
INSIDE, OPEN = 0.08, 0.5


def load(path):
    img = bpy.data.images.load(path); img.colorspace_settings.name = "Non-Color"
    a = np.empty(img.size[0] * img.size[1] * 4, dtype=np.float32); img.pixels.foreach_get(a)
    return img, a.reshape(-1, 4)


os.makedirs(out, exist_ok=True)
for fam in ("HARDWARE", "PLASTIC", "ENCLOSURE"):
    orm_img, orm = load(os.path.join(tex, f"{fam}_orm.png"))
    _, new = load(os.path.join(rebake, f"{fam}_ao_raw.png"))
    assert orm.shape == new.shape, fam
    before = orm.copy(); old = before[:, 0]
    orm[:, 0] = np.where((new[:, 0] < INSIDE) & (old > OPEN), 0.0, old) if fam == "ENCLOSURE" else np.minimum(old, new[:, 0])
    if fam == "ENCLOSURE":
        kept = (new[:, 0] < INSIDE) & (old <= OPEN) & (old > 0.5 / 255)
        print(f"MERGE_AO ENCLOSURE closed but already occluded, kept: {int(kept.sum())} texels, mean {old[kept].mean():.3f}", flush=True)
    changed = np.abs(orm[:, 0] - old) > 0.5 / 255
    assert np.array_equal(orm[:, 1:], before[:, 1:]), f"{fam}: roughness, metalness or alpha changed"
    print(f"MERGE_AO {fam} texels changed {int(changed.sum())} of {len(old)} ({100 * changed.mean():.2f} %), "
          f"mean occlusion of those {old[changed].mean():.3f} -> {orm[changed, 0].mean():.3f}", flush=True)
    orm_img.pixels.foreach_set(orm.ravel()); orm_img.filepath_raw = os.path.join(out, f"{fam}_orm.png"); orm_img.file_format = "PNG"; orm_img.save()
