# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# The master's studio measured in Cycles, from a byte copy (nothing is saved): what a mirror ball and a white matte
# card see at the pedal's place, the pedal hidden. Linear values: view transform Standard, exposure -4 EV, so a
# PNG code c means radiance 16 x srgb_to_linear(c / 255). The harness renders the same two probes (?probe=ball|card)
# and the pair calibrates light radiance, HDRI orientation and the direct light's strength.
#   blender -b <out>/work/master_copy.blend --python tools/glb/cycles_studio_probe.py -- <out dir>
import bpy, sys, os
out = sys.argv[sys.argv.index("--") + 1]
assert os.path.basename(bpy.data.filepath) == "master_copy.blend", "run on the working copy"
S, D = bpy.context.scene, bpy.data
for o in [D.objects["PEDAL_ROOT"]] + list(D.objects["PEDAL_ROOT"].children_recursive):
    o.hide_render = True


def material(name, **v):
    m = D.materials.new(name); m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    for k, x in v.items():
        b.inputs[k].default_value = x
    return m


bpy.ops.mesh.primitive_uv_sphere_add(segments=128, ring_count=64, radius=0.02, location=(0, 0, 0.054))
ball = bpy.context.object; bpy.ops.object.shade_smooth()
ball.data.materials.append(material("PROBE_MIRROR", **{"Base Color": (1, 1, 1, 1), "Metallic": 1.0, "Roughness": 0.0}))
bpy.ops.mesh.primitive_circle_add(vertices=64, radius=0.02, fill_type="NGON", location=(0, 0, 0.034))
card = bpy.context.object
card.data.materials.append(material("PROBE_WHITE", **{"Base Color": (0.8, 0.8, 0.8, 1), "Roughness": 1.0, "Specular IOR Level": 0.0}))

cd = D.cameras.new("PROBE_CAM"); cd.type = "ORTHO"; cd.ortho_scale = 0.044; cd.clip_start = 0.005; cd.clip_end = 5
cam = D.objects.new("PROBE_CAM", cd); S.collection.objects.link(cam); cam.location = (0, 0, 0.3); S.camera = cam
S.render.resolution_x = S.render.resolution_y = 512; S.render.resolution_percentage = 100
S.view_settings.view_transform = "Standard"; S.view_settings.look = "None"; S.view_settings.exposure = -4.0
S.render.image_settings.file_format = "PNG"; S.render.image_settings.color_depth = "16"
S.cycles.samples = 256; S.cycles.use_denoising = False
for name, show in (("cycles_ball", ball), ("cycles_card", card)):
    ball.hide_render = show is not ball; card.hide_render = show is not card
    S.render.filepath = os.path.join(out, name + ".png"); bpy.ops.render.render(write_still=True)
    print("RENDERED", S.render.filepath, flush=True)
