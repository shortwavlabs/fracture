# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# FRACTURE PBR GLB proof of concept, stage 3 of 3: baked PBR materials and the GLB.
#
#   blender -b <out>/work/prepared.blend --python-exit-code 1 --python tools/glb/export.py -- \
#           --master <master.blend> --sha <sha256> --out <dir> [--name fracture_pbr]
#
# Every baked part gets its family's material (base colour, ORM, tangent normal from <out>/textures, pbr_bake.py);
# print, LED and display parts get constant materials read from the master's own values. Then the glTF export
# (an earlier project's exporter call) and, written into the GLB's JSON afterwards as that project did: the LED lenses' glass
# (KHR_materials_transmission, _ior, _volume from the master's absorption) and the spun and turned metals'
# KHR_materials_anisotropy. Nothing is joined, reduced or dropped. The .blend is not saved.
import bpy, bmesh, sys, os, json, hashlib, math, re, struct, argparse

ap = argparse.ArgumentParser()
ap.add_argument("--master", required=True)
ap.add_argument("--sha", required=True)
ap.add_argument("--out", required=True)
ap.add_argument("--name", default="fracture_pbr")
ap.add_argument("--over", help="a folder whose maps replace those of the same name in <out>/textures (a targeted re-bake)")
ap.add_argument("--repair", help="regex of object names: drop zero-area faces, weld, and shade from the geometry instead of the stored normals")
ap.add_argument("--aniso", help="regex of HARDWARE object names that carry their master material's Anisotropic (radial about the part's own axis)")
ap.add_argument("--draft", action="store_true", help="plain grey for families not baked yet (to test the export while the bake runs)")
args = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


out, master = os.path.realpath(args.out), os.path.realpath(args.master)
assert os.path.realpath(bpy.data.filepath) == os.path.join(out, "work", "prepared.blend"), "open <out>/work/prepared.blend"
assert sha256(master) == args.sha, "the master's hash differs from --sha"
TEX = os.path.join(out, "textures")
cfg = json.load(open(os.path.join(out, "work", "bake.json")))
O, M = bpy.data.objects, bpy.data.materials
root = O["PEDAL_ROOT"]
report = {"master_sha256": args.sha, "blender": bpy.app.version_string, "materials": {}, "triangles": {}}


def bsdf(mat):
    return next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")


def occlusion_group():
    g = bpy.data.node_groups.get("glTF Material Output")
    if g is None:
        g = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
        g.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
        g.nodes.new("NodeGroupInput")
    return g


def image(path, colorspace):
    img = bpy.data.images.load(path, check_existing=True)
    img.colorspace_settings.name = colorspace
    return img


def baked(name, fam, anisotropic=None):
    mat = M.new(name); mat.use_nodes = True
    nt, b = mat.node_tree, bsdf(mat)
    report["materials"][name] = {"family": fam, "anisotropic": anisotropic}
    if not os.path.exists(os.path.join(TEX, f"{fam}_orm.png")):          # pbr_bake.py writes the ORM last
        assert args.draft, f"{fam} is not baked"
        report["materials"][name]["draft"] = True
        return mat
    def tex(suffix, cs, x):
        over = args.over and os.path.join(os.path.realpath(args.over), f"{fam}_{suffix}.png")
        path = over if over and os.path.exists(over) else os.path.join(TEX, f"{fam}_{suffix}.png")
        report["materials"][name][suffix] = {"file": path, "sha256": sha256(path)}
        n = nt.nodes.new("ShaderNodeTexImage"); n.image = image(path, cs); n.location = (x, 0); return n
    nt.links.new(tex("base_color", "sRGB", -900).outputs["Color"], b.inputs["Base Color"])
    orm = tex("orm", "Non-Color", -900)
    sep = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], b.inputs["Roughness"]); nt.links.new(sep.outputs["Blue"], b.inputs["Metallic"])
    occ = nt.nodes.new("ShaderNodeGroup"); occ.node_tree = occlusion_group(); nt.links.new(sep.outputs["Red"], occ.inputs["Occlusion"])
    nm = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(tex("normal", "Non-Color", -900).outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    return mat


COPY = ("Base Color", "Metallic", "Roughness", "IOR", "Transmission Weight", "Emission Color", "Emission Strength")
def constant(name, source, **override):
    """A plain Principled material holding the master material's own unlinked values."""
    if name in M:
        return M[name]
    src = bsdf(M[source]); mat = M.new(name); mat.use_nodes = True; b = bsdf(mat); vals = {}
    for k in COPY:
        assert k in override or not src.inputs[k].is_linked, f"{source}.{k} is linked: bake it"
        v = override.get(k, src.inputs[k].default_value)
        b.inputs[k].default_value = v
        vals[k] = [round(x, 5) for x in v] if hasattr(v, "__len__") else round(v, 5)
    report["materials"][name] = {"from": source, **vals}
    return mat


def volume(source):
    a = next(n for n in M[source].node_tree.nodes if n.type == "VOLUME_ABSORPTION")
    return {"colour": [round(v, 5) for v in a.inputs["Color"].default_value][:3], "density": a.inputs["Density"].default_value}


# the master's own values, read before any slot changes
cap_aniso = bsdf(M["MAT_FSW_CAP_TURNED__V03_FOOT"]).inputs["Anisotropic"].default_value
# The insert's Anisotropic is a node chain: 0.88 (+- 0.02 of noise), less at the centre (r < 1.4 mm) and on the rim's
# bevel. The runtime carries the plain 0.88.
SPUN_ANISO = 0.88
LENS = {"LED_MODE_Lens": volume("MAT_LED_MODE_LENS_DIGITAL"), "LED_BYPASS_Lens": volume("MAT_LED_RED")}
report["led"] = {"lens_volume": LENS, "mode_states": {
    s: {"die_emission": [round(v, 5) for v in bsdf(M[f"MAT_LED_MODE_DIE_{s}"]).inputs["Emission Color"].default_value][:3],
        "die_strength": bsdf(M[f"MAT_LED_MODE_DIE_{s}"]).inputs["Emission Strength"].default_value,
        "lens_emission_strength": bsdf(M[f"MAT_LED_MODE_LENS_{s}"]).inputs["Emission Strength"].default_value,
        "lens_volume": volume(f"MAT_LED_MODE_LENS_{s}")} for s in ("DIGITAL", "VINTAGE_DIGITAL", "CLEAN_TAPE", "DIRTY_TAPE")}}

# the turned hardware's own Anisotropic (0.55 machined nickel, 0.4 threaded, 0.35 washers and chrome), read as above
HW_ANISO = {n: round(bsdf(O[n].material_slots[0].material).inputs["Anisotropic"].default_value, 2)
            for n in cfg["families"]["HARDWARE"]["objects"] if args.aniso and re.search(args.aniso, n)}
report["hardware_anisotropic"] = HW_ANISO

# baked families
FAMILY_MATERIAL = {}
for fam, f in cfg["families"].items():
    for n in f["objects"]:
        if fam == "SPUN":
            name, an = ("PBR_Turned", cap_aniso) if n == "GG_HW_FootswitchCap" else ("PBR_Spun", SPUN_ANISO)
        elif HW_ANISO.get(n):
            name, an = f"PBR_Hardware_A{round(HW_ANISO[n] * 100):03d}", HW_ANISO[n]       # the rig reads the prefix
        else:
            name, an = f"PBR_{fam.capitalize()}", None
        mat = M.get(name) or baked(name, fam, an)
        o = O[n]
        o.data.materials.clear(); o.data.materials.append(mat)
        o.material_slots[0].link = "DATA"; o.material_slots[0].material = mat
        for p in o.data.polygons:
            p.material_index = 0
        for uv in [u for u in o.data.uv_layers if u.name != "UV_BAKE"]:      # the runtime reads one set
            o.data.uv_layers.remove(uv)
        o.data.uv_layers["UV_BAKE"].active_render = True

# constant parts
def led(o, key):
    part = o.name.split("_")[3] if o.name.startswith("GG_HW_LED_") else "Lens"      # Die / Reflector / Post / Lens
    src = o.material_slots[0].material.name
    if part == "Lens":
        return constant(f"LED_{key}_Lens", src, **{"Base Color": (1, 1, 1, 1), "Emission Strength": 0.0, "Emission Color": (1, 1, 1, 1)})
    if part == "Die":
        return constant(f"LED_{key}_Die", src)
    return constant(f"LED_{key}_Cup", src, Roughness=0.12)   # the master's nickel; its noise-driven roughness as the reference's cup polish


unbaked = {}
for o in root.children_recursive:
    if o.type != "MESH" or o.name in {n for f in cfg["families"].values() for n in f["objects"]}:
        continue
    if o.name.startswith("HIT_"):
        continue
    src = o.material_slots[0].material.name
    if o.name.startswith(("GG_HW_LEDLens_", "GG_HW_LED_")):
        mat = led(o, o.name.rsplit("_", 1)[1].upper())
    elif src.startswith("MAT_PRINT_"):
        mat = constant("PBR_Print_" + src[len("MAT_PRINT_"):].title().replace("_", ""), src)
    elif src.startswith("MAT_DISPLAY_"):
        mat = constant("DISPLAY_" + src[len("MAT_DISPLAY_"):].title().replace("_", ""), src)
    else:
        raise AssertionError(f"{o.name}: no runtime material for {src}")
    if o.data.users > 1:
        o.data = o.data.copy()
    o.data.materials.clear(); o.data.materials.append(mat)
    o.material_slots[0].link = "DATA"; o.material_slots[0].material = mat
    unbaked[o.name] = mat.name
report["constant_parts"] = unbaked

# the master's light linking: its reflection scrim lights only these parts
receivers = bpy.data.collections["GG_REFLECTION_RECEIVERS"].objects
report["scrim_receivers"] = sorted(o.name for o in receivers)
assert report["scrim_receivers"], "no scrim receivers"
for o in receivers:
    o["scrim"] = 1
O["LED_MODE"]["mode_led_states"] = json.dumps(report["led"]["mode_states"])

# extras: the rig's metadata stays; wear inputs and build notes do not belong in the runtime
for o in root.children_recursive:
    for k in [k for k in o.keys() if k.startswith(("gg_", "_"))]:
        del o[k]
    if o.data:
        for k in list(o.data.keys()):
            del o.data[k]

# Geometry the master carries that a rasteriser shows and a path tracer does not: zero-area faces, and stored normals
# up to 63 degrees off a flat face (the toggle bushings). UVs and the bake are per face corner and stay.
report["repaired"] = {}
for o in root.children_recursive:
    if not (args.repair and o.type == "MESH" and re.search(args.repair, o.name)):
        continue
    assert o.data.users == 1, o.name
    me = o.data; bm = bmesh.new(); bm.from_mesh(me); before = (len(bm.verts), len(bm.faces))
    bmesh.ops.dissolve_degenerate(bm, dist=1e-7, edges=bm.edges[:])
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-7)
    for f in bm.faces:
        f.smooth = True
    bm.to_mesh(me); bm.free()
    if "custom_normal" in me.attributes:
        me.attributes.remove(me.attributes["custom_normal"])
    me.set_sharp_from_angle(angle=math.radians(30)); me.update()
    assert not me.has_custom_normals and "UV_BAKE" in me.uv_layers, o.name
    report["repaired"][o.name] = {"verts": [before[0], len(me.vertices)], "faces": [before[1], len(me.polygons)]}

objs = [root] + list(root.children_recursive)
for o in bpy.context.view_layer.objects:
    o.select_set(False)
for o in objs:
    o.hide_set(False); o.hide_viewport = False; o.select_set(True)
bpy.context.view_layer.objects.active = root
GLB = os.path.join(out, "export", args.name + ".glb")
bpy.ops.export_scene.gltf(filepath=GLB, export_format="GLB", use_selection=True, use_active_scene=True, export_animations=False, export_cameras=False,
                          export_lights=False, export_extras=True, export_yup=True, export_texcoords=True, export_normals=True, export_tangents=True,
                          export_materials="EXPORT", export_apply=False)

# glass and anisotropy, written into the GLB's JSON (Blender's exporter does not write the master's volume absorption)
data = bytearray(open(GLB, "rb").read()); n = struct.unpack_from("<I", data, 12)[0]; g = json.loads(data[20:20 + n]); rest = data[20 + n:]
used = set(g.get("extensionsUsed", []))
for m in g["materials"]:
    ext = m.setdefault("extensions", {})
    if m["name"] in LENS:
        v = LENS[m["name"]]; d = 0.001
        ext["KHR_materials_transmission"] = {"transmissionFactor": 1.0}
        ext["KHR_materials_ior"] = {"ior": 1.52}
        ext["KHR_materials_volume"] = {"thicknessFactor": 0.003, "attenuationDistance": d,
                                       "attenuationColor": [round(math.exp(-v["density"] * (1 - c) * d), 5) for c in v["colour"]]}
        m["pbrMetallicRoughness"]["baseColorFactor"] = [1, 1, 1, 1]
        used |= {"KHR_materials_transmission", "KHR_materials_ior", "KHR_materials_volume"}
    an = report["materials"].get(m["name"], {}).get("anisotropic")
    if an:
        # Cycles: alpha_t = r^2 / k, alpha_b = r^2 k, k = sqrt(1 - 0.9 a). glTF: alpha_t = mix(r^2, 1, s^2), alpha_b = r^2.
        # The strength written is the glTF s that gives Cycles' alpha_t at a nominal roughness of 0.25, for stock viewers;
        # the harness reads the master's own a from extras and converts per pixel from the baked roughness.
        k, r2 = math.sqrt(1 - 0.9 * an), 0.25 ** 2
        ext["KHR_materials_anisotropy"] = {"anisotropyStrength": round(math.sqrt((r2 / k - r2 * k) / (1 - r2 * k)), 4), "anisotropyRotation": 0.0}
        m.setdefault("extras", {})["cycles_anisotropic"] = round(an, 4)
        used.add("KHR_materials_anisotropy")
    if not ext:
        del m["extensions"]
g["extensionsUsed"] = sorted(used)
j = json.dumps(g, separators=(",", ":")).encode(); j += b" " * (-len(j) % 4)
blob = bytearray(data[:12]) + struct.pack("<I", len(j)) + data[16:20] + j + rest; struct.pack_into("<I", blob, 8, len(blob))
open(GLB, "wb").write(blob)

for o in objs:
    if o.type == "MESH":
        o.data.calc_loop_triangles(); report["triangles"][o.name] = len(o.data.loop_triangles)
report.update(glb=GLB, glb_bytes=os.path.getsize(GLB), glb_sha256=sha256(GLB), nodes=len(g["nodes"]), meshes=len(g["meshes"]),
              gltf_materials=[m["name"] for m in g["materials"]], images=len(g.get("images", [])), extensions=g["extensionsUsed"],
              triangles_total=sum(v for k, v in report["triangles"].items() if not k.startswith("HIT_")))
json.dump(report, open(os.path.join(out, "work", "export_report.json"), "w"), indent=1)
assert sha256(master) == args.sha, "the master changed"
print("EXPORTED", GLB, report["glb_bytes"], "bytes", report["triangles_total"], "triangles", report["gltf_materials"], flush=True)
