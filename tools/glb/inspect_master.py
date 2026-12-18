# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Read-only inventory of the V03-final master (run on a byte copy): objects, materials, lights, cameras, world,
# render settings. Writes JSON; saves nothing.
#   blender -b <copy>.blend --python tools/glb/inspect_master.py -- <out.json>
import bpy, sys, json

out = sys.argv[sys.argv.index("--") + 1]
dg = bpy.context.evaluated_depsgraph_get()
r3 = lambda v: [round(x, 5) for x in v]


def principled(m):
    if not m or not m.use_nodes:
        return None
    p = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    info = {"nodes": len(m.node_tree.nodes), "groups": sorted({n.node_tree.name for n in m.node_tree.nodes if n.type == "GROUP" and n.node_tree}),
            "types": sorted({n.type for n in m.node_tree.nodes})}
    if p:
        for k in ("Base Color", "Metallic", "Roughness", "IOR", "Alpha", "Normal", "Anisotropic", "Anisotropic Rotation", "Tangent",
                  "Transmission Weight", "Coat Weight", "Coat Roughness", "Sheen Weight", "Emission Color", "Emission Strength",
                  "Specular IOR Level", "Subsurface Weight"):
            s = p.inputs.get(k)
            if s is None:
                continue
            if s.is_linked:
                info[k] = "linked:" + s.links[0].from_node.type
            else:
                v = s.default_value
                info[k] = r3(v) if hasattr(v, "__len__") else round(v, 5)
    return info


objs = []
for o in bpy.data.objects:
    e = {"name": o.name, "type": o.type, "parent": o.parent.name if o.parent else None,
         "collections": [c.name for c in o.users_collection], "loc": r3(o.matrix_world.translation), "dims": r3(o.dimensions),
         "hide_render": o.hide_render, "hide_viewport": o.hide_get() if o.name in bpy.context.view_layer.objects else None,
         "modifiers": [m.type for m in o.modifiers] if hasattr(o, "modifiers") else [],
         "materials": [(s.material.name if s.material else None, s.link) for s in o.material_slots],
         "props": {k: (v if isinstance(v, (int, float, str)) else str(v)) for k, v in o.items() if not k.startswith("_")}}
    if o.type == "MESH":
        ev = o.evaluated_get(dg)
        me = ev.to_mesh()
        me.calc_loop_triangles()
        e["verts"], e["tris"], e["uv"] = len(me.vertices), len(me.loop_triangles), [u.name for u in o.data.uv_layers]
        ev.to_mesh_clear()
    if o.type == "LIGHT":
        L = o.data
        e["light"] = {"type": L.type, "energy": L.energy, "color": r3(L.color), "shape": getattr(L, "shape", None),
                      "size": getattr(L, "size", None), "size_y": getattr(L, "size_y", None), "spread": getattr(L, "spread", None),
                      "rot": r3(o.matrix_world.to_euler()), "dir": r3(o.matrix_world.to_3x3() @ __import__("mathutils").Vector((0, 0, -1)))}
    if o.type == "CAMERA":
        c = o.data
        e["camera"] = {"type": c.type, "lens": c.lens, "ortho_scale": c.ortho_scale, "sensor": c.sensor_width, "clip": [c.clip_start, c.clip_end],
                       "rot": r3(o.matrix_world.to_euler()), "shift": [c.shift_x, c.shift_y],
                       "fwd": r3(o.matrix_world.to_3x3() @ __import__("mathutils").Vector((0, 0, -1))),
                       "up": r3(o.matrix_world.to_3x3() @ __import__("mathutils").Vector((0, 1, 0)))}
    objs.append(e)

s = bpy.context.scene
w = s.world
world = {"name": w.name if w else None, "nodes": [], "links": []}
if w and w.use_nodes:
    for n in w.node_tree.nodes:
        d = {"type": n.type, "name": n.name}
        if n.type == "TEX_ENVIRONMENT" and n.image:
            d["image"] = [n.image.name, n.image.filepath, list(n.image.size), n.image.packed_file is not None]
        for i in n.inputs:
            if not i.is_linked and hasattr(i, "default_value"):
                v = i.default_value
                d[i.name] = r3(v) if hasattr(v, "__len__") else v
        world["nodes"].append(d)
    world["links"] = [f"{l.from_node.name}.{l.from_socket.name}->{l.to_node.name}.{l.to_socket.name}" for l in w.node_tree.links]

cy = s.cycles
render = {"engine": s.render.engine, "res": [s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage],
          "samples": cy.samples, "adaptive": [cy.use_adaptive_sampling, cy.adaptive_threshold], "denoise": [cy.use_denoising, cy.denoiser],
          "view_transform": s.view_settings.view_transform, "look": s.view_settings.look, "exposure": s.view_settings.exposure,
          "gamma": s.view_settings.gamma, "display": s.display_settings.display_device, "film_transparent": s.render.film_transparent,
          "camera": s.camera.name if s.camera else None, "unit_scale": s.unit_settings.scale_length,
          "filter_glossy": cy.blur_glossy, "max_bounces": cy.max_bounces, "caustics": [cy.caustics_reflective, cy.caustics_refractive]}

data = {"file": bpy.data.filepath, "blender": bpy.app.version_string, "render": render, "world": world, "objects": objs,
        "materials": {m.name: principled(m) for m in bpy.data.materials},
        "images": [[i.name, i.filepath, list(i.size), i.colorspace_settings.name, i.packed_file is not None] for i in bpy.data.images],
        "collections": {c.name: [o.name for o in c.objects] for c in bpy.data.collections}}
json.dump(data, open(out, "w"), indent=1)
print("INVENTORY", len(objs), "objects", len(bpy.data.materials), "materials ->", out)
