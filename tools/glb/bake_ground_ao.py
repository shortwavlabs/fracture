# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Bakes how much of the studio's shadowless light the pedal takes from the ground around it (nothing is saved to the
# .blend):
#
#   blender --background prepared.blend --python bake_ground_ao.py -- OUT.png
#   blender --background prepared.blend --python bake_ground_ao.py -- OUT.png plate
#
# The harness lights its ground from the environment (HDRI, fill, rear), which casts no shadow; only the key has shadow
# maps. Next to the pedal the ground came out up to 35 codes lighter than Cycles in the front view. The map is the
# ground's diffuse light without the key, with the pedal over without it: the ground plane's aoMap, which three.js
# applies to environment light only. 0.4 m square, centred. A plain ambient-occlusion bake was tried first and is wrong
# here: it darkens the ground behind the pedal, which the low rear strip lights unhindered (-24 codes there).
import bpy, numpy as np, sys

# "plate": the same for the pedal's top, on a plane at the paint's height (the enclosure's 120 x 112 mm top). There the
# plate, the enclosure and the print are left out (the plane stands for them; the plate's own relief stays in its baked
# occlusion), and so are the toggle bats, which move. The harness takes the lesser of this and the baked occlusion.
import re
argv = sys.argv[sys.argv.index("--") + 1:]
out, plate = argv[0], argv[1:] == ["plate"]
SIZE, HALF, GROUND_Z = 1024, ((0.06, 0.056) if plate else (0.2, 0.2)), (0.03382 if plate else -0.001)
LEFT_OUT = re.compile(r"^(Studio_Ground$|HIT_|GG_PEDAL_|GG_GRAPHIC_)|Toggle(Bat|Ball)" if plate else r"^(Studio_Ground$|HIT_)")
scene = bpy.context.scene; scene.render.engine = "CYCLES"; scene.cycles.samples = 512
lights = [o for o in scene.objects if o.type == "LIGHT"]
key = [o for o in lights if "key" in o.name.lower()]
print("GROUND_LIGHT lights", [o.name for o in lights], "key", [o.name for o in key], flush=True)
assert len(key) == 1, "exactly one key light expected"
key[0].hide_render = True
product = [o for o in scene.objects if o.type not in {"LIGHT", "CAMERA"} and not o.hide_render]
left_out = [o for o in scene.objects if LEFT_OUT.search(o.name)]
print("GROUND_LIGHT left out", len(left_out), sorted({o.name.split("_")[1] if "_" in o.name else o.name for o in left_out}), flush=True)
for o in left_out: o.hide_render = True
bpy.ops.mesh.primitive_plane_add(size=2, location=(0, 0, GROUND_Z))
plane = bpy.context.active_object; plane.scale = (HALF[0], HALF[1], 1)
material = bpy.data.materials.new("GroundLight"); material.use_nodes = True
nodes = material.node_tree.nodes; nodes.clear()
diffuse, output, texture = nodes.new("ShaderNodeBsdfDiffuse"), nodes.new("ShaderNodeOutputMaterial"), nodes.new("ShaderNodeTexImage")
diffuse.inputs["Color"].default_value = (1, 1, 1, 1); material.node_tree.links.new(diffuse.outputs[0], output.inputs["Surface"])
plane.data.materials.append(material); nodes.active = texture
bpy.ops.object.select_all(action="DESELECT"); plane.select_set(True); bpy.context.view_layer.objects.active = plane


def bake(name):
    image = texture.image = bpy.data.images.new(name, SIZE, SIZE, alpha=False, float_buffer=True)
    bpy.ops.object.bake(type="DIFFUSE", pass_filter={"DIRECT", "INDIRECT"}, margin=0)
    a = np.empty(SIZE * SIZE * 4, dtype=np.float32); image.pixels.foreach_get(a)
    return a.reshape(SIZE, SIZE, 4)[:, :, :3].mean(axis=2)


with_pedal = bake("with")
for o in product: o.hide_render = True
without = bake("without")
ratio = np.clip(with_pedal / np.maximum(without, 1e-6), 0, 1)
edge = np.concatenate([ratio[0], ratio[-1], ratio[:, 0], ratio[:, -1]])
print("GROUND_LIGHT open ground", round(float(without.mean()), 4), "edge ratio min", round(float(edge.min()), 3),
      "mean", round(float(edge.mean()), 3), "under the pedal", round(float(ratio[SIZE // 2, SIZE // 2]), 3), flush=True)
if not plate:
    # The rear strip's long shadow still reads 0.92 at the border, and the harness clamps the border over the rest of its
    # 2 m ground: fade the map to 1 over its outer fifth, so nothing is smeared outwards.
    axis = np.abs(np.linspace(-1, 1, SIZE)); far = np.maximum(axis[:, None], axis[None, :])
    ratio = 1 - (1 - ratio) * np.clip((1 - far) / 0.2, 0, 1)
    assert ratio[0].min() == ratio[-1].min() == ratio[:, 0].min() == ratio[:, -1].min() == 1, "the border must be unoccluded"
result = bpy.data.images.new("ground_ao", SIZE, SIZE, alpha=False); result.colorspace_settings.name = "Non-Color"
result.pixels.foreach_set(np.dstack([ratio, ratio, ratio, np.ones_like(ratio)]).astype(np.float32).ravel())
result.filepath_raw = out; result.file_format = "PNG"; result.save()
