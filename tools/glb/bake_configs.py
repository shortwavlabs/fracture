# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# The four targeted bakes that followed the main one when the approved asset (0.4.2-p3-glb) was made, as pbr_bake.py
# configurations derived from prepare.py's bake.json (run in Blender, on prepared.blend: it reads the scene's object names):
#
#   blender -b <out>/work/prepared.blend --python bake_configs.py -- <out>/work
#
#   bake_spun_4096.json   SPUN family again at 4096 px (the main bake's 2048 px was too soft on the spun caps)
#   bake_paisley_ao.json  PAISLEY occlusion only, with the enclosure, the print and the hit proxies hidden from the rays:
#                         present, they bake the pocket's outline and every label into the plate's occlusion
#   bake_pass3_ao.json    HARDWARE, PLASTIC (0.025 m) and ENCLOSURE (0.3 m) occlusion with longer rays, 4 px margin,
#                         merged into the main ORM maps by merge_ao.py
# regenerate.sh runs them in order. The values are the ones recorded for the approved bakes; nothing here is tuned.
import bpy, json, os, sys, copy
work = sys.argv[sys.argv.index('--') + 1]
base = json.load(open(os.path.join(work, 'bake.json')))
def derive(families, **over):
    c = copy.deepcopy(base); c['families'] = {k: copy.deepcopy(base['families'][k]) for k in families}; c.update(over); return c
spun = derive(['SPUN']); spun['families']['SPUN']['sizes'] = {m: [4096, 4096] for m in ('base_color', 'orm', 'normal')}
hidden = ['Studio_Ground', 'GG_PEDAL_Enclosure'] + sorted(o.name for o in bpy.data.objects if o.name.startswith(('GG_GRAPHIC_', 'HIT_')))
paisley = derive(['PAISLEY'], maps=['orm'], hide_during_ao=hidden)
pass3 = derive(['HARDWARE', 'PLASTIC', 'ENCLOSURE'], maps=['orm'], margin_px=4)
for fam, dist in (('HARDWARE', 0.025), ('PLASTIC', 0.025), ('ENCLOSURE', 0.3)): pass3['families'][fam]['ao_distance_m'] = dist
for name, c in (('bake_spun_4096', spun), ('bake_paisley_ao', paisley), ('bake_pass3_ao', pass3)):
    json.dump(c, open(os.path.join(work, name + '.json'), 'w'), indent=1); print('BAKE_CONFIG', name, list(c['families']))
