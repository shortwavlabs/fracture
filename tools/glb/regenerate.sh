#!/bin/zsh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Regenerates the pedal's PBR GLB (before optimization) and its two light maps from the editable Blender source, by the
# steps that made the approved asset (docs/ASSET-SOURCE.md). Blender 5.2.1; Cycles on the GPU where Blender finds one.
#
#   tools/glb/regenerate.sh <fracture_pedal.blend> <out dir> [blender executable]
#
# <out> receives work/ (a byte copy of the source, the prepared scene, the bake configurations), textures*/ (the
# bakes) and export/ (fracture_pbr.glb, ground_ao.png, plate_light.png, studio_small_09_2k.hdr). The source is
# never opened for writing. Then: optimize_fracture.sh and resize_maps.py turn fracture_pbr.glb into the runtime GLB.
# Bakes are GPU path tracing: expect the same pictures, not the same bytes (docs/ASSET-SOURCE.md, Reproducibility).
set -eu
M=${1:a}; OUT=${2:a}; BL=${3:-/Applications/Blender.app/Contents/MacOS/Blender}; HERE=${0:a:h}
run() { "$BL" -b --factory-startup --disable-autoexec --python-exit-code 1 "$@"; }
mkdir -p $OUT/work $OUT/export
cp "$M" $OUT/work/master_copy.blend
SHA=$(shasum -a 256 "$M" | cut -d' ' -f1)
P=$OUT/work/prepared.blend
run $OUT/work/master_copy.blend --python $HERE/prepare.py -- --master "$M" --sha $SHA --out $OUT    # scene, bake.json, HDRI
run $P --python $HERE/bake_configs.py -- $OUT/work
run $P --python $HERE/pbr_bake.py -- --config $OUT/work/bake.json --out $OUT/textures                       # 7 families
run $P --python $HERE/pbr_bake.py -- --config $OUT/work/bake_spun_4096.json --out $OUT/textures_spun_4096
run $P --python $HERE/pbr_bake.py -- --config $OUT/work/bake_paisley_ao.json --out $OUT/textures_paisley_ao
run $P --python $HERE/pbr_bake.py -- --config $OUT/work/bake_pass3_ao.json --out $OUT/textures_pass3_raw
cp $OUT/textures_spun_4096/SPUN_*.png $OUT/textures/
cp $OUT/textures_paisley_ao/PAISLEY_orm.png $OUT/textures_paisley_ao/PAISLEY_ao_raw.png $OUT/textures_paisley_ao/PAISLEY_rm_raw.png $OUT/textures/
run --python $HERE/repair_bake_rows.py -- $OUT/textures/PAISLEY_base_color.png $OUT/textures/PAISLEY_orm.png
run --python $HERE/merge_ao.py -- $OUT/textures $OUT/textures_pass3_raw $OUT/textures_pass3b
run $P --python $HERE/export.py -- --master "$M" --sha $SHA --out $OUT --over $OUT/textures_pass3b \
    --repair '^GG_HW_Toggle(Bushing|Thread[0-2]|Washer)_'
run $P --python $HERE/bake_ground_ao.py -- $OUT/export/ground_ao.png
run $P --python $HERE/bake_ground_ao.py -- $OUT/export/plate_light.png plate
