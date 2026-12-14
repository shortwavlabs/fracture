# FRACTURE runtime asset, stage 2b: bake the KNOBS and HARDWARE families without the panel's bake sources.
#
#   blender -b <out>/fracture_rt_prepared.blend --python-exit-code 1 --python tools/assets/runtime_drop_sources.py \
#           --python <guitar-gear-materials>/scripts/pbr_bake.py -- --config <out>/bake_families.json --out <dir>
#
# The bake sources (paisley relief skin, printed legends, a copy of the enclosure) exist for the panel's
# selected-to-active pass only. Removed in memory before pbr_bake.py runs, so the families' rays and ambient occlusion
# see the runtime geometry alone, and each per-object bake does not trace them. Never saves a .blend.
import bpy

sources = bpy.data.collections["RT_BAKE_SOURCES"]
removed = len(sources.objects)
for o in list(sources.objects):
    bpy.data.objects.remove(o, do_unlink=True)
print("RT_DROP_SOURCES removed", removed, "objects")
