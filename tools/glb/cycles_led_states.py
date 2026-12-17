# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# The four Mode LED states in Cycles, from a byte copy of the master (never the master; nothing is saved).
# Evidence for the LED defect at its source: the same camera, light and exposure, only the state's die and lens
# materials swapped as v03/render_v03.py's set_mode_led does.
#   blender -b <out>/work/master_copy.blend --python tools/glb/cycles_led_states.py -- <out dir> [size] [states]
# The extra state DIGITAL_LENS_OFF is Digital with its lens's own emission (0.35 in the master) set to 0 in memory:
# what the master's white state looks like when its lens behaves like the other three.
import bpy, sys, os, math
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
out, size = argv[0], int(argv[1]) if len(argv) > 1 else 700
states = argv[2].split(",") if len(argv) > 2 else ["DIGITAL", "VINTAGE_DIGITAL", "CLEAN_TAPE", "DIRTY_TAPE"]
assert os.path.basename(bpy.data.filepath) == "master_copy.blend", "run on the working copy"
S, OB, MA = bpy.context.scene, bpy.data.objects, bpy.data.materials


def look_cam(name, target, az, el, dist, lens=85.0, ortho=None):      # v03/render_v03.py's look_cam
    cd = bpy.data.cameras.new(name); cd.lens = lens; cd.sensor_width = 36.0; cd.clip_start = 0.005; cd.clip_end = 5.0
    if ortho: cd.type = "ORTHO"; cd.ortho_scale = ortho
    ob = bpy.data.objects.new(name, cd); S.collection.objects.link(ob)
    a, e = math.radians(az), math.radians(el)
    d = Vector((math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)))
    ob.location = Vector(target) + d * dist
    ob.rotation_euler = (0, 0, 0) if el >= 89.9 else (-d).to_track_quat("-Z", "Y").to_euler()
    return ob


led = OB["GG_HW_LEDLens_Mode"].matrix_world.translation
print("LEDPOS", [round(v, 6) for v in led], flush=True)
cams = {"QA_MODE_CLOSE": look_cam("QA_MODE_CLOSE", (0.009, -0.0166, 0.035), -10, 62, 0.075),
        "QA_LED_TOP": look_cam("QA_LED_TOP", (led.x, led.y, 0.036), 0, 90, 0.2, ortho=0.016)}
OB["GG_DISPLAY_Text"].hide_render = True
S.render.resolution_x = S.render.resolution_y = size; S.render.resolution_percentage = 100
S.render.image_settings.file_format = "PNG"
for state in states:
    source = state.removesuffix("_LENS_OFF")
    for o, kind in ((OB["GG_HW_LED_Die_Mode"], "DIE"), (OB["GG_HW_LEDLens_Mode"], "LENS")):
        o.material_slots[0].material = MA[f"MAT_LED_MODE_{kind}_{source}"]
    if state != source:
        bsdf = next(n for n in MA[f"MAT_LED_MODE_LENS_{source}"].node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        print("LENS EMISSION", bsdf.inputs["Emission Strength"].default_value, "-> 0", flush=True)
        bsdf.inputs["Emission Strength"].default_value = 0.0
    for name, cam in cams.items():
        S.camera = cam; S.render.filepath = os.path.join(out, f"{name}_{state}.png")
        bpy.ops.render.render(write_still=True)
        print("RENDERED", S.render.filepath, flush=True)
