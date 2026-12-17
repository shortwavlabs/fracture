# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Repairs one-texel-high rows of wrong values in baked maps, in place (run in Blender for its numpy and PNG codec):
#
#   blender --background --factory-startup --python repair_bake_rows.py -- MAP.png [MAP.png ...]
#
# Why: a quarter of the paisley plate's triangles are slivers under half a texel high and up to the plate's width in
# the bake's UV map (555,750 of 2,368,472; the flat field between the relief). Cycles shades a texel given to one at a
# point far along the sliver: one-texel-high dashes of another stripe's colour. Ruled out: the bake margin's type
# (EXTEND gives the same rows) and zero-area triangles (the tessellation has none). The rule here touches a texel
# only where the texels above and below agree with each other and it differs from both: such a texel takes their mean.
# The lasting fix is the tessellation of the plate's flat field, or the baker; this is recorded for the skill revision.
import bpy, numpy as np, sys

AGREE, OUTLIER = 6 / 255, 24 / 255
for path in sys.argv[sys.argv.index("--") + 1:]:
    image = bpy.data.images.load(path); image.colorspace_settings.name = "Non-Color"
    w, h = image.size; a = np.empty(w * h * 4, dtype=np.float32); image.pixels.foreach_get(a); a = a.reshape(h, w, 4)
    up, mid, down = a[2:], a[1:-1], a[:-2]; mean = (up + down) / 2
    bad = (np.abs(up - down).max(axis=2) < AGREE) & (np.abs(mid - mean).max(axis=2) > OUTLIER)
    mid[bad] = mean[bad]
    image.pixels.foreach_set(a.ravel()); image.save()
    print("REPAIRED", path.split("/")[-1], int(bad.sum()), "texels of", w * h, flush=True)
