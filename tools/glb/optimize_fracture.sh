#!/bin/zsh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Phase C: the accepted GLB -> the optimized candidate, with the steps that were measured and retained (the private P3 GLB recovery record, section 14).
#   1. harness page ?bakeNormal=GG_PEDAL_PaisleyTop  -> <capture folder>/GG_PEDAL_PaisleyTop_relief_normal.png; copy it to textures_phaseC/PAISLEY_relief_normal.png
#   2. optimize_fracture.sh <p3_glb> <three> stage1  -> export/fracture_pbr_opt.glb: the relief plate carrying the baked PNG (the encoder's input)
#   3. harness console: encodeTextures('asset/fracture_pbr_opt.glb', {}, 0.9, /normal|^SPUN_/)  -> move <capture folder>/*.webp to textures_phaseC/webp/
#      (the variant: encodeTextures(..., { SPUN: 2048 }, 0.9, /normal|^SPUN_/, /^SPUN_/) -> textures_phaseC/webp_spun2048/)
#   4. optimize_fracture.sh <p3_glb> <three> [report name] [output file] [extra texture folder]
# Everything it reads and writes is private and outside Git.
set -eu
G=$1; THREE=$2; HERE=${0:a:h}; STEPS=(--flat GG_PEDAL_PaisleyTop:0.02)
if [[ ${3:-} == stage1 ]]; then
  node $HERE/optimize.mjs $G/export/fracture_pbr.glb $G/export/fracture_pbr_opt.glb --three $THREE $STEPS --image PAISLEY_normal=$G/textures_phaseC/PAISLEY_relief_normal.png
  exit
fi
IMG=(); for f in $G/textures_phaseC/webp/*.webp ${5:+$G/textures_phaseC/$5/*.webp}; do IMG+=(--image ${f:t:r}=$f); done
node $HERE/optimize.mjs $G/export/fracture_pbr.glb ${4:-$G/export/fracture_pbr_opt.glb} --three $THREE \
  $STEPS --simplify GG_HW_Knob_:0.005 $IMG --dedup --report $G/work/phaseC/${3:-optimize}.json
