# FRACTURE runtime asset, stage 3 of 3: assign the baked maps and export the runtime GLB.
#
#   blender -b -t 1 <out>/fracture_rt_prepared.blend --python-exit-code 1 --python tools/assets/runtime_export.py -- \
#           --out <out>/export --textures <dir> --master <master.blend> --sha <master sha256>
#
# -t 1: with several threads, the exporter's tangents differ between runs in a few low-order digits (measured: 1-3 of
# ~153k floats per knob, by 1e-4), so two exports are not byte-identical. One thread made two runs identical.
#
# Each baked family gets one runtime material (base colour sRGB, ORM: R occlusion, G roughness, B metallic, tangent
# normal; all on UV_BAKE); the panel gets RT_PANEL_TOP and RT_PANEL_SIDE. The live parts keep simple placeholder
# materials with stable names that the editor replaces (LEDs, display glass, dot grid, hit proxies). Every other UV map is
# removed. Exports PEDAL_FRACTURE (and nothing else: no cameras, lights, studio or bake sources) as
# <out>/fracture_runtime.glb, with extras, modifiers already applied, and writes <out>/export_report.json. Never saves a .blend.

import bpy, sys, os, json, hashlib, argparse
import numpy as np

ap = argparse.ArgumentParser()
ap.add_argument("--out", required=True)
ap.add_argument("--textures", required=True)
ap.add_argument("--master", required=True)
ap.add_argument("--sha", required=True)
args = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])
assert os.path.realpath(bpy.data.filepath) != os.path.realpath(args.master)
tex = args.textures
prep = json.load(open(os.path.join(os.path.dirname(bpy.data.filepath), "prepare_report.json")))   # beside the prepared scene
os.makedirs(args.out, exist_ok=True)

# Placeholders for the live parts, by material name: (base colour linear RGB, roughness, metallic, alpha).
PLACEHOLDERS = {
    "MAT_LED_RED": ("RT_LED_BYPASS_LENS", (0.95, 0.035, 0.03), 0.02, 0.0, 1.0),
    "MAT_LED_RED_DIE": ("RT_LED_BYPASS_DIE", (0.35, 0.02, 0.015), 0.4, 0.0, 1.0),
    "MAT_LED_MODE_LENS_DIGITAL": ("RT_LED_MODE_LENS", (0.9, 0.9, 0.9), 0.02, 0.0, 1.0),
    "MAT_LED_MODE_DIE_DIGITAL": ("RT_LED_MODE_DIE", (0.292, 0.292, 0.35), 0.4, 0.0, 1.0),
    "MAT_DISPLAY_GLASS": ("RT_DISPLAY_GLASS", (0.8, 0.82, 0.84), 0.04, 0.0, 0.08),
    "MAT_DISPLAY_DOT_OFF": ("RT_DISPLAY_DOT_OFF", (0.02, 0.022, 0.024), 0.4, 0.0, 1.0),
    "MAT_DISPLAY_PANEL": ("RT_DISPLAY_PANEL", (0.004, 0.004, 0.005), 0.55, 0.0, 1.0),
    "HIT_INVISIBLE": ("RT_HIT", (0.8, 0.8, 0.8), 0.5, 0.0, 1.0),
}


def occlusion_group():
    g = bpy.data.node_groups.get("glTF Material Output")
    if g is None:
        g = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
        g.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    return g


def baked_material(name, prefix):
    old = bpy.data.materials.get(name)          # the prepare stage's slot carrier of that name, unused once replaced
    if old is not None:
        old.name = name + "_PREPARED"
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    uv = nodes.new("ShaderNodeUVMap")
    uv.uv_map = "UV_BAKE"

    def image(suffix, colorspace):
        n = nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(os.path.join(tex, f"{prefix}_{suffix}.png"))
        n.image.colorspace_settings.name = colorspace
        n.image.alpha_mode = "NONE"
        links.new(uv.outputs["UV"], n.inputs["Vector"])
        return n

    links.new(image("base_color", "sRGB").outputs["Color"], bsdf.inputs["Base Color"])
    sep = nodes.new("ShaderNodeSeparateColor")
    links.new(image("orm", "Non-Color").outputs["Color"], sep.inputs["Color"])
    links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    out = nodes.new("ShaderNodeGroup")
    out.node_tree = occlusion_group()
    links.new(sep.outputs["Red"], out.inputs["Occlusion"])
    nmap = nodes.new("ShaderNodeNormalMap")
    nmap.uv_map = "UV_BAKE"
    links.new(image("normal", "Non-Color").outputs["Color"], nmap.inputs["Color"])
    links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return m


def constant_material(name, rgb, rough, metal, alpha):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    p.inputs["Base Color"].default_value = (*rgb, 1.0)
    p.inputs["Roughness"].default_value, p.inputs["Metallic"].default_value = rough, metal
    p.inputs["Alpha"].default_value = alpha
    if alpha < 1.0:
        m.surface_render_method = "BLENDED"
    return m


def flatten(mat):
    """A plain-material copy for an unbaked part whose material has procedural inputs: their defaults stay."""
    c = mat.copy()
    c.name = "RT_" + mat.name.removeprefix("MAT_")
    p = next(n for n in c.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    for s in p.inputs:
        for l in list(s.links):
            c.node_tree.links.remove(l)
    return c


def set_only(o, mat):
    me = o.data
    me.materials.clear()
    me.materials.append(mat)
    for s in o.material_slots:
        s.link = "DATA"
    for p in me.polygons:
        p.material_index = 0


def keep_uv(o, name):
    me = o.data
    for layer in [l for l in me.uv_layers if l.name != name]:
        me.uv_layers.remove(layer)
    if name and name in me.uv_layers:
        me.uv_layers[name].active = me.uv_layers[name].active_render = True


# Bake sources and the studio leave; the pedal collection is all that is exported.
for o in list(bpy.data.collections["RT_BAKE_SOURCES"].objects):
    bpy.data.objects.remove(o, do_unlink=True)
pedal = bpy.data.collections["PEDAL_FRACTURE"]
objs = list(pedal.all_objects)

report = {"materials": {}, "placeholders": {}, "flattened": []}
fam_mats = {f: baked_material(f"RT_{f}", f) for f in prep["families"] if f != "PANEL"}
panel = bpy.data.objects[prep["panel"][0]]
top, side = baked_material("RT_PANEL_TOP", "panel_top"), baked_material("RT_PANEL_SIDE", "panel_side")
for i, m in enumerate((top, side)):
    panel.material_slots[i].material = m
keep_uv(panel, "UV_BAKE")
for f, fam in prep["families"].items():
    if f == "PANEL":
        continue
    for n in fam["objects"]:
        o = bpy.data.objects[n]
        set_only(o, fam_mats[f])
        keep_uv(o, "UV_BAKE")
    report["materials"][f"RT_{f}"] = len(fam["objects"])

placeholders = {}
for o in objs:
    if o.type != "MESH" or o.name in prep["panel"] or any(o.name in f["objects"] for f in prep["families"].values()):
        continue
    keep_uv(o, None)
    for s in o.material_slots:
        m = s.material
        if m is None:
            continue
        if m.name in PLACEHOLDERS:
            name, *spec = PLACEHOLDERS[m.name]
            placeholders.setdefault(name, constant_material(name, *spec))
            s.material = placeholders[name]
            report["placeholders"][o.name] = name
        else:
            p = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
            if p is not None and any(i.is_linked for i in p.inputs):
                s.material = flatten(m)
                report["flattened"].append(o.name)

for o in objs:
    if o.type == "MESH":
        o.data.name = o.name           # copies made single-user carry .001 names

for o in bpy.context.view_layer.objects:
    o.select_set(o in objs)
glb = os.path.join(args.out, "fracture_runtime.glb")
bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False, export_extras=True,
                          export_cameras=False, export_lights=False, export_yup=True, export_animations=False,
                          export_skins=False, export_morph=False, export_tangents=True, export_image_format="AUTO")


def sha256(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


# The studio environment the editor lights the pedal with: the world's HDRI, halved by a 2x2 box average (1024 x 512).
world_hdr = next(n.image for n in bpy.context.scene.world.node_tree.nodes if n.bl_idname == "ShaderNodeTexEnvironment")
w, h = world_hdr.size
src_px = np.empty(w * h * 4, np.float32)
world_hdr.pixels.foreach_get(src_px)
half = src_px.reshape(h // 2, 2, w // 2, 2, 4).mean(axis=(1, 3)).astype(np.float32)
env_img = bpy.data.images.new("studio_env", w // 2, h // 2, alpha=False, float_buffer=True)
env_img.pixels.foreach_set(half.ravel())
env_path = os.path.join(args.out, "studio_env.hdr")
env_img.filepath_raw, env_img.file_format = env_path, "HDR"
env_img.save()
report["environment"] = {"file": "studio_env.hdr", "sha256": sha256(env_path), "size": [w // 2, h // 2],
                         "source": world_hdr.name, "source_sha256": hashlib.sha256(world_hdr.packed_file.data).hexdigest()
                         if world_hdr.packed_file else None}


report.update(glb=os.path.basename(glb), glb_sha256=sha256(glb), glb_bytes=os.path.getsize(glb),
              blender=bpy.app.version_string, objects=len(objs))
json.dump(report, open(os.path.join(args.out, "export_report.json"), "w"), indent=1)
assert sha256(args.master) == args.sha, "the master changed during the run"
print("EXPORTED", glb, report["glb_bytes"], "placeholders", sorted(set(report["placeholders"].values())),
      "flattened", report["flattened"])
