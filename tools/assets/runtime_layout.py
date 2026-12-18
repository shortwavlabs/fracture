# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# FRACTURE P3: the editor's control layout, read from the design (Blender, read-only).
# blender <copy of the master>.blend --background --python runtime_layout.py -- --out docs/design/p3-layout.json
# Records, in millimetres on the panel plane (camera CAM_FRONT_ORTHO, looking down -Z):
# each HIT_* target's box, the display lattice, the LEDs and the enclosure. The public
# page places its controls from this file; the 3D pedal uses the GLB's own nodes.
import argparse, json, sys

import bpy
from mathutils import Vector

a = argparse.ArgumentParser()
a.add_argument("--out", required=True)
opt = a.parse_args(sys.argv[sys.argv.index("--") + 1:])

dg = bpy.context.evaluated_depsgraph_get()


def box(name):
    o = bpy.data.objects[name].evaluated_get(dg)
    pts = [o.matrix_world @ Vector(c) for c in o.bound_box]
    return [round(min(p[i] for p in pts) * 1000, 3) for i in range(2)] + \
           [round(max(p[i] for p in pts) * 1000, 3) for i in range(2)]


def loc(name):
    return [round(v * 1000, 3) for v in bpy.data.objects[name].matrix_world.translation[:2]]


cam = bpy.data.objects["CAM_FRONT_ORTHO"]
r = {
    "source": "fracture_v03_final.blend (read-only), tools/assets/runtime_layout.py",
    "units": "mm, panel plane, +x right, +y up",
    "camera": {"name": cam.name, "type": cam.data.type, "ortho_scale_mm": round(cam.data.ortho_scale * 1000, 3),
               "centre_mm": [round(v * 1000, 3) for v in cam.matrix_world.translation[:2]]},
    "enclosure": box("GG_PEDAL_Enclosure"),
    "hits": {o.name: {"box": box(o.name), "node": o.get("control_node"), "parameter_id": o.get("parameter_id")}
             for o in sorted(bpy.data.objects, key=lambda o: o.name) if o.name.startswith("HIT_")},
    "display": {"window": box("GG_HW_DisplayWindow"), "bezel": box("GG_HW_DisplayBezel"),
                "dot_grid": box("GG_HW_DisplayDotGrid")},
    "leds": {"LED_MODE": loc("LED_MODE"), "LED_BYPASS": loc("LED_BYPASS")},
}
json.dump(r, open(opt.out, "w"), indent=1)
open(opt.out, "a").write("\n")
print("LAYOUT", len(r["hits"]), "hits ->", opt.out)
