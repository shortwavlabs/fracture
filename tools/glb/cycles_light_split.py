# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# The master's light split in Cycles, from a byte copy (never the master; nothing is saved): the same view rendered
# with every lamp, with the key softbox alone (no world, no other lamp) and with everything but the key.
# Linear: view transform Standard at the master's -0.4 EV, so a PNG code c is radiance 2^-0.4 x srgb_to_linear(c / 255)
# and key + nokey = full. The harness renders the same three with look.linear (see the private P3 GLB recovery record).
#   blender -b <out>/work/master_copy.blend --python tools/glb/cycles_light_split.py -- <out dir> [camera] [size] [samples]
import bpy, sys, os, time

argv = sys.argv[sys.argv.index("--") + 1:]
out, cam = argv[0], argv[1] if len(argv) > 1 else "CAM_FRONT_ORTHO"
size, samples = int(argv[2]) if len(argv) > 2 else 1440, int(argv[3]) if len(argv) > 3 else 256
assert os.path.basename(bpy.data.filepath) == "master_copy.blend", "run on the working copy"
S, OB = bpy.context.scene, bpy.data.objects
lamps = [o for o in S.objects if o.type == "LIGHT"]
key = [o for o in lamps if "key" in o.name.lower()]
assert len(key) == 1, f"exactly one key light expected: {[o.name for o in lamps]}"
worlds = [n.inputs["Strength"] for n in S.world.node_tree.nodes if n.type == "BACKGROUND"]      # the HDRI and the backdrop
assert worlds and not any(w.is_linked for w in worlds), "the world's strengths must be plain values"
world0 = [w.default_value for w in worlds]
print("SPLIT lamps", [(o.name, o.data.energy, o.data.shape, round(o.data.size, 4), round(o.data.size_y, 4), o.data.spread) for o in lamps],
      "world", world0, "scene samples", S.cycles.samples, "denoise", S.cycles.use_denoising, flush=True)
OB["GG_DISPLAY_Text"].hide_render = True          # Phase A's blank display
S.camera = OB[cam]
S.render.resolution_x = S.render.resolution_y = size; S.render.resolution_percentage = 100
S.view_settings.view_transform = "Standard"; S.view_settings.look = "None"; S.view_settings.exposure = -0.4
S.render.image_settings.file_format = "PNG"; S.render.image_settings.color_depth = "16"
S.cycles.samples = samples
for name, key_on, rest_on in (("key", True, False), ("nokey", False, True), ("full", True, True)):
    for o in lamps:
        o.hide_render = not (key_on if o in key else rest_on)
    for w, v in zip(worlds, world0): w.default_value = v if rest_on else 0.0
    t = time.time(); S.render.filepath = os.path.join(out, f"{cam}_{name}.png"); bpy.ops.render.render(write_still=True)
    print("RENDERED", S.render.filepath, round(time.time() - t), "s", flush=True)
