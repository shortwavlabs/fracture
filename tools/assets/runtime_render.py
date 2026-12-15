# FRACTURE runtime asset, stage 1 of 2: Cycles renders of the V03-final master for the editor's fixed front camera.
#
#   blender -b <byte copy of the master>.blend --python-exit-code 1 --python tools/assets/runtime_render.py -- \
#           --master <master.blend> --sha <master sha256> --design docs/design --out <dir> [--px 3920] [--samples N]
#           [--outline-mm 0.24] [--only base,display,patches,inserts,frames,matcaps]
#
# The editor's camera is the master's CAM_FRONT_ORTHO and never moves, so whatever Cycles computes for that view is
# rendered once, with the master's own render settings, and the editor draws the renders (P3-ASSETS):
#   base      the pedal in its default state, every turning knob part hidden from the camera only (their shadows and
#             reflections stay) and the display text removed; transparent film (the editor's page shows around it);
#   patches   each switch, button, LED and footswitch group, in each of its states, with a margin around it;
#   display   the dot lattice with every dot lit (the editor shows the lit dots of the current name from it);
#   inserts   the spun knob inserts alone: they look the same at every angle, so the editor never turns them;
#   frames    each knob and trim alone, turned through one repeat of its flutes (45 deg: 8 lobes; trims 10 deg: 36
#             flutes) in equal steps: the editor shows the two frames either side of the angle, each turned the rest
#             of the way. The knob is made exactly symmetric from the lobes away from its pointer, and its wear is
#             pinned to its rest pose (like the inserts, it does not turn), so the frames repeat exactly;
#   matcaps   per knob and trim, a sphere of its pointer paint where the knob stands, the knob removed: the editor
#             shades the pointer (and the trim's index) by its surface normal from it (exact for distant light with an
#             orthographic camera; a good approximation for a small painted mark).
# Runs on a byte copy of the master and never saves it. Writes <out>/<name>.png and <out>/renders.json.

import bpy, bmesh, sys, os, json, hashlib, math, argparse, time
from mathutils import Matrix, kdtree

ap = argparse.ArgumentParser()
ap.add_argument("--master", required=True)
ap.add_argument("--sha", required=True)
ap.add_argument("--design", required=True, help="the repository's docs/design (p2-mapping-v03.json, p3-layout.json)")
ap.add_argument("--out", required=True)
ap.add_argument("--px", type=int, default=3920, help="pixels across the camera frame (2x the largest 2x editor)")
ap.add_argument("--samples", type=int, help="override the master's samples (smoke runs only)")
ap.add_argument("--outline-mm", type=float, help="rebuild each mode-legend dash outline at this margin (master: 0.12)")
ap.add_argument("--only", default="base,display,patches,inserts,frames,matcaps")
args = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])
ONLY = set(args.only.split(","))
KIND = {"base": "base", "display": "display", "patches": "patch", "inserts": "insert", "frames": "frame", "matcaps": "matcap"}
assert ONLY <= set(KIND), f"--only: unknown {sorted(ONLY - set(KIND))}"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


here, master, out = os.path.realpath(bpy.data.filepath), os.path.realpath(args.master), os.path.realpath(args.out)
assert here != master, "refusing to run on the master itself: open a byte copy"
assert not out.startswith(os.path.dirname(master) + os.sep), "--out is inside the master's folder"
assert sha256(master) == args.sha, "the master's hash differs from --sha"
assert sha256(here) == args.sha, "the open file is not a byte copy of the master"
os.makedirs(out, exist_ok=True)

S = bpy.data.scenes["FRACTURE Studio"]
OB, MA = bpy.data.objects, bpy.data.materials
mapping = json.load(open(os.path.join(args.design, "p2-mapping-v03.json")))
layout = json.load(open(os.path.join(args.design, "p3-layout.json")))
FRAME = layout["camera"]["ortho_scale_mm"]
CX, CY = layout["camera"]["centre_mm"]
X0, Y0 = CX - FRAME / 2, CY - FRAME / 2            # the frame's lower left corner, mm
PX, K = args.px, args.px / FRAME                   # pixels across, pixels per mm
CAM = OB[layout["camera"]["name"]]
assert CAM.data.type == "ORTHO" and abs(CAM.data.ortho_scale * 1000 - FRAME) < 1e-4
assert abs(CAM.location.x * 1000 - CX) < 1e-4 and abs(CAM.location.y * 1000 - CY) < 1e-4
assert max(abs(a) for a in CAM.rotation_euler) < 1e-9 and CAM.data.shift_x == CAM.data.shift_y == 0

prefs = bpy.context.preferences.addons["cycles"].preferences
prefs.compute_device_type = "METAL"
prefs.refresh_devices()
for d in prefs.devices:
    d.use = True
S.cycles.device = "GPU"
if args.samples:
    S.cycles.samples = args.samples
R = S.render
R.image_settings.file_format, R.image_settings.color_mode, R.image_settings.color_depth = "PNG", "RGBA", "8"
R.film_transparent = True
R.use_persistent_data = True
R.resolution_percentage = 100
R.use_border = False
OB["Studio_Ground"].visible_camera = False        # the ground still lights and is reflected; the page shows around

report = {"master": args.master, "master_sha256": args.sha, "blender": bpy.app.version_string, "px": PX,
          "frame_mm": [X0, Y0, X0 + FRAME, Y0 + FRAME], "samples": S.cycles.samples,
          "adaptive_threshold": S.cycles.adaptive_threshold, "denoiser": S.cycles.denoiser if S.cycles.use_denoising else None,
          "view": [S.view_settings.view_transform, S.view_settings.look, S.view_settings.exposure], "renders": []}
manifest = os.path.join(out, "renders.json")
if os.path.exists(manifest) and ONLY != set(ap.get_default("only").split(",")):
    report["renders"] = [r for r in json.load(open(manifest))["renders"] if r["kind"] not in {KIND[k] for k in ONLY}]


def widen_outline(outline, dash, margin_mm):
    """The outline rectangle, rebuilt around its dash's world bounds plus margin_mm on every side (same plane)."""
    D = [dash.matrix_world @ v.co for v in dash.data.vertices]
    x0, x1 = min(p.x for p in D), max(p.x for p in D)
    y0, y1 = min(p.y for p in D), max(p.y for p in D)
    cx, cy, m = (x0 + x1) / 2, (y0 + y1) / 2, margin_mm / 1000
    Mi = outline.matrix_world.inverted()
    for v in outline.data.vertices:
        w = outline.matrix_world @ v.co
        w.x = x1 + m if w.x > cx else x0 - m
        w.y = y1 + m if w.y > cy else y0 - m
        v.co = Mi @ w


if args.outline_mm is not None:
    outlines = [o for o in S.objects if o.name.endswith("_dash_outline")]
    assert len(outlines) == 4 and all(len(o.data.vertices) == 4 for o in outlines), "expected four 4-vertex dash outlines"
    for o in outlines:
        widen_outline(o, OB[o.name.removesuffix("_outline")], args.outline_mm)
    report["outline_mm"] = args.outline_mm


def meshes_under(o):
    found = []
    for c in o.children:
        found += ([c] if c.type == "MESH" else []) + meshes_under(c)
    return found


TURNING = [c for c in mapping["controls"] if c["kind"] in ("knob", "trim")]
TURNING_MESHES = {c["node"]: meshes_under(OB[c["node"]]) for c in TURNING}
for ms in TURNING_MESHES.values():
    for m in ms:
        m.visible_camera = False                   # drawn by the editor; their shadows and reflections stay
OB["GG_DISPLAY_Text"].hide_render = True           # the editor draws the name

# A second orthographic camera, looking down like CAM_FRONT_ORTHO, framing one region on the same pixel grid.
cam = OB.new("RT_REGION_CAM", bpy.data.cameras.new("RT_REGION_CAM"))
S.collection.objects.link(cam)
cam.data.type = "ORTHO"
cam.data.clip_start, cam.data.clip_end = CAM.data.clip_start, CAM.data.clip_end
cam.data.sensor_fit = "AUTO"
cam.location.z = CAM.location.z


def pixel_rect(rect):
    """A mm rect grown to whole pixels of the frame's grid: (mm rect, pixel rect from the frame's lower left)."""
    bx0, by0 = math.floor((rect[0] - X0) * K + 1e-6), math.floor((rect[1] - Y0) * K + 1e-6)
    bx1, by1 = math.ceil((rect[2] - X0) * K - 1e-6), math.ceil((rect[3] - Y0) * K - 1e-6)
    bx0, by0, bx1, by1 = max(bx0, 0), max(by0, 0), min(bx1, PX), min(by1, PX)
    return [X0 + bx0 / K, Y0 + by0 / K, X0 + bx1 / K, Y0 + by1 / K], [bx0, by0, bx1, by1]


def render(name, kind, rect=None, centre_mm=None, span_mm=None, res=None, **info):
    """Renders the whole frame (rect None), a frame region on the frame's pixel grid, or a square view of span_mm."""
    if rect is None and centre_mm is None:
        S.camera, (w, h), mm = CAM, (PX, PX), [X0, Y0, X0 + FRAME, Y0 + FRAME]
    else:
        if rect is not None:
            mm, px = pixel_rect(rect)
            w, h = px[2] - px[0], px[3] - px[1]
            centre_mm, span_mm = ((mm[0] + mm[2]) / 2, (mm[1] + mm[3]) / 2), max(w, h) / K
        else:
            w = h = res
            mm = [centre_mm[0] - span_mm / 2, centre_mm[1] - span_mm / 2, centre_mm[0] + span_mm / 2, centre_mm[1] + span_mm / 2]
        cam.location.x, cam.location.y = centre_mm[0] / 1000, centre_mm[1] / 1000
        cam.data.ortho_scale = span_mm / 1000
        S.camera = cam
    R.resolution_x, R.resolution_y = w, h
    R.filepath = os.path.join(out, name + ".png")
    bpy.context.view_layer.update()
    t0 = time.time()
    bpy.ops.render.render(write_still=True, scene=S.name)
    img = bpy.data.images.load(R.filepath, check_existing=False)
    size = tuple(img.size)
    bpy.data.images.remove(img)
    assert size == (w, h), f"{name}: rendered {size}, expected {(w, h)}"
    entry = dict(name=name, kind=kind, file=name + ".png", rect_mm=[round(v, 6) for v in mm], px=[w, h],
                 seconds=round(time.time() - t0, 1), **info)
    report["renders"] = [r for r in report["renders"] if r["name"] != name] + [entry]
    json.dump(report, open(manifest, "w"), indent=1)
    print(f"RENDERED {name} {w}x{h} {entry['seconds']}s", flush=True)


# ---- states, as the master's render script sets them (render_v03.py) ----
def set_toggle(node, i):
    OB[node].rotation_euler.y = math.radians(OB[node]["state_angles"][i])


REST_Z = {o.name: o.location.z for o in OB if "press_offset" in o}


def press(node, on):
    OB[node].location.z = REST_Z[node] + (OB[node]["press_offset"] if on else 0.0)


MODE_MATS = json.loads(OB["LED_MODE"]["state_materials"])
MODE_TARGETS = json.loads(OB["LED_MODE"]["material_targets"])
BYPASS_MATS = json.loads(OB["LED_BYPASS"]["state_materials"])


def mode_led(state):
    for target, mat in zip(MODE_TARGETS, MODE_MATS[state]):
        OB[target].material_slots[0].material = MA[mat]


def bypass_led(on):
    OB[OB["LED_BYPASS"]["material_target"]].material_slots[0].material = MA[BYPASS_MATS["ON" if on else "OFF"]]


def defaults():
    for c in mapping["controls"]:
        if c["kind"] == "toggle":
            set_toggle(c["node"], OB[c["node"]]["default_state"])
        elif "press_offset_mm" in c:
            press(c["node"], False)
    mode_led(OB["LED_MODE"]["default_state"])
    bypass_led(OB["LED_BYPASS"]["default_state"] == "ON")


# ---- patch groups: hit boxes grown by 1 mm; controls that share light (a button and its LED) share a group ----
def grow(r, m):
    return [r[0] - m, r[1] - m, r[2] + m, r[3] + m]


def union(a, b):
    return [min(a[0], b[0]), min(a[1], b[1]), max(a[2], b[2]), max(a[3], b[3])]


def hit(c):
    return grow(layout["hits"][c["hit"]]["box"], 1.0)


def led_box(name):
    x, y = layout["leds"][name]
    return [x - 5, y - 5, x + 5, y + 5]


BY = {c.get("parameter_id") or c.get("action"): c for c in mapping["controls"]}
PRESSES = ("RELEASED", "PRESSED")
GROUPS = []
for c in mapping["controls"]:
    if c["kind"] == "toggle":
        GROUPS.append(dict(group=f"TOGGLE_{c['parameter_id']}", rect=hit(c), states={
            s: (lambda n=c["node"], i=i: set_toggle(n, i)) for i, s in enumerate(c["states"])}))
for key, c in (("SEED", BY["seed"]), ("PRESET_PREV", BY["preset_prev"]), ("PRESET_NEXT", BY["preset_next"])):
    GROUPS.append(dict(group=key, rect=hit(c), states={p: (lambda n=c["node"], on=p == "PRESSED": press(n, on)) for p in PRESSES}))
mode = BY["quality"]
GROUPS.append(dict(group="MODE", rect=union(hit(mode), led_box("LED_MODE")), states={
    f"{p}.{s}": (lambda n=mode["node"], on=p == "PRESSED", s=s: (press(n, on), mode_led(s)))
    for p in PRESSES for s in MODE_MATS}))
foot = BY["bypass"]
GROUPS.append(dict(group="BYPASS", rect=union(hit(foot), led_box("LED_BYPASS")), states={
    f"{p}.{led}": (lambda n=foot["node"], on=p == "PRESSED", lit=led == "ON": (press(n, on), bypass_led(lit)))
    for p in PRESSES for led in ("ON", "OFF")}))
for a in GROUPS:
    for b in GROUPS:
        if a is not b:
            ra, rb = a["rect"], b["rect"]
            assert ra[2] <= rb[0] or rb[2] <= ra[0] or ra[3] <= rb[1] or rb[3] <= ra[1], f"{a['group']} overlaps {b['group']}"
CONTEXT_MM = 2.0          # rendered around each patch so the denoiser sees the same surroundings; cut off by stage 2

defaults()
if "base" in ONLY:
    render("base", "base")

if "display" in ONLY:
    grid = OB[mapping["display"]["grid"]["object"]]
    unlit = grid.material_slots[0].material
    grid.material_slots[0].material = MA["MAT_DISPLAY_TEXT"]      # every dot lit, as the name's dots are
    w = layout["display"]["window"]
    render("display_lit", "display", rect=grow(w, CONTEXT_MM), visible_mm=w, grid_mm=layout["display"]["dot_grid"],
           columns=mapping["display"]["grid"]["columns"], rows=mapping["display"]["grid"]["rows"])
    grid.material_slots[0].material = unlit

if "patches" in ONLY:
    for g in GROUPS:
        for state, setup in g["states"].items():
            defaults()
            setup()
            render(f"patch__{g['group']}__{state}".replace(" ", "_"), "patch", rect=grow(g["rect"], CONTEXT_MM), visible_mm=g["rect"],
                   group=g["group"], state=state)
    defaults()

if "inserts" in ONLY:
    shown = {o: o.visible_camera for o in S.objects if o.type in ("MESH", "CURVE", "FONT")}
    for o in shown:
        o.visible_camera = False
    for c in TURNING:
        for m in TURNING_MESHES[c["node"]]:
            if m.name.startswith("GG_HW_KnobInsert_"):
                m.visible_camera = True
                x, y = (v * 1000 for v in OB[c["node"]].matrix_world.translation[:2])
                r = max(((m.matrix_world @ v.co).xy - OB[c["node"]].matrix_world.translation.xy).length for v in m.data.vertices) * 1000
                render(f"insert__{c['node']}", "insert", rect=[x - r - 0.4, y - r - 0.4, x + r + 0.4, y + r + 0.4],
                       node=c["node"], axis_mm=[round(x, 4), round(y, 4)], radius_mm=round(r, 4))
                m.visible_camera = False
    for o, v in shown.items():
        o.visible_camera = v

FRAMES = {"knob": (8, 30), "trim": (36, 8)}       # kind: (flutes, frames over one repeat): steps of 1.5 and 1.25 deg
FRAME_MARGIN_MM = 0.5


def open_edges(bm):
    return sum(1 for e in bm.edges if len(e.link_faces) < 2)


def symmetric_copy(o, n):
    """o's mesh made n-fold symmetric about its object Z axis, from the sector opposite its pointer (the LINE faces)."""
    line = {i for i, s in enumerate(o.material_slots) if "LINE" in s.material.name}
    bm = bmesh.new()
    bm.from_mesh(o.data)
    before = open_edges(bm)
    centres = [f.calc_center_median() for f in bm.faces if f.material_index in line]
    pointer = math.atan2(sum(c.y for c in centres), sum(c.x for c in centres))
    half = math.pi / n
    wrap = lambda a: (a + math.pi) % (2 * math.pi) - math.pi
    rel = lambda f: wrap(math.atan2(f.calc_center_median().y, f.calc_center_median().x) - pointer - math.pi)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if not -half <= rel(f) < half], context="FACES")
    sector = list(bm.faces)
    assert sector and not any(f.material_index in line for f in sector), f"{o.name}: no clean sector"
    for k in range(1, n):
        geom = sector + list({e for f in sector for e in f.edges}) + list({v for f in sector for v in f.verts})
        dup = bmesh.ops.duplicate(bm, geom=geom)["geom"]
        bmesh.ops.rotate(bm, verts=[g for g in dup if isinstance(g, bmesh.types.BMVert)], cent=(0, 0, 0),
                         matrix=Matrix.Rotation(2 * math.pi * k / n, 3, "Z"))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-7)
    after = open_edges(bm)
    assert after <= before, f"{o.name}: the symmetric copy has {after} open edges, the original {before}"
    me = bpy.data.meshes.new(o.data.name + "_RT_SYMMETRIC")
    bm.to_mesh(me)
    bm.free()
    for m in o.data.materials:
        me.materials.append(m)
    # Away from the pointer's sector, the copy is the original: every vertex within 1 um of one of the original's.
    kd = kdtree.KDTree(len(o.data.vertices))
    for i, v in enumerate(o.data.vertices):
        kd.insert(v.co, i)
    kd.balance()
    far = [v.co for v in me.vertices if abs(wrap(math.atan2(v.co.y, v.co.x) - pointer)) > half]
    worst = max(kd.find(p)[2] for p in far)
    assert worst < 1e-6, f"{o.name}: the symmetric copy departs from the original by {worst * 1e6:.2f} um"
    return me, {"flutes": n, "pointer_deg": round(math.degrees(pointer), 3), "worst_um": round(worst * 1e6, 4),
                "faces": [len(o.data.polygons), len(me.polygons)]}


def pin_wear(materials, rest):
    """Points the materials' object texture coordinates at the empty `rest`: the wear stays where the rest pose has it."""
    pinned, seen = [], set()

    def walk(nt):
        if nt in seen:
            return
        seen.add(nt)
        for n in nt.nodes:
            if n.type == "TEX_COORD" and n.object is None and n.outputs["Object"].is_linked:
                n.object = rest
                pinned.append(n)
            elif n.type == "GROUP" and n.node_tree:
                walk(n.node_tree)
    for m in materials:
        walk(m.node_tree)
    return pinned


if "frames" in ONLY:
    shown = {o: o.visible_camera for o in S.objects if o.type in ("MESH", "CURVE", "FONT")}
    for c in TURNING:
        node = OB[c["node"]]
        body = [m for m in TURNING_MESHES[c["node"]] if m.name.startswith(("GG_HW_Knob_", "GG_HW_TrimBody_"))]
        assert len(body) == 1, f"{c['node']}: {len(body)} bodies"
        body = body[0]
        assert node.rotation_mode == "XYZ" and max(abs(node.rotation_euler.x), abs(node.rotation_euler.y)) < 1e-9
        flutes, count = FRAMES[c["kind"]]
        for o in shown:
            o.visible_camera = False
        body.visible_camera = True
        # A part that turns but is not symmetric (the trim's index) would cast its shadow at the frame's angle: gone.
        marks = [m for m in TURNING_MESHES[c["node"]] if m.name.startswith("GG_HW_TrimIndex_")]
        for m in marks:
            m.hide_render = True
        rest = OB.new("RT_REST", None)
        S.collection.objects.link(rest)
        rest.matrix_world = body.matrix_world.copy()
        pinned = pin_wear([s.material for s in body.material_slots], rest)
        assert pinned, f"{body.name}: no object texture coordinates to pin"
        original, info = body.data, {}
        if c["kind"] == "knob":
            body.data, info = symmetric_copy(body, flutes)
        axis = node.matrix_world.translation.copy()
        r = max(((body.matrix_world @ v.co).xy - axis.xy).length for v in body.data.vertices) * 1000
        res = 2 * math.ceil((r + FRAME_MARGIN_MM) * K)             # even: stage 2 halves it
        rz, period = node.rotation_euler.z, 360 / flutes
        for i in range(count):
            node.rotation_euler.z = rz + math.radians(i * period / count)
            render(f"frame__{c['node']}__{i:02d}", "frame", centre_mm=(axis.x * 1000, axis.y * 1000), span_mm=res / K,
                   res=res, node=c["node"], index=i, count=count, period_deg=period, step_deg=period / count,
                   axis_mm=[round(axis.x * 1000, 4), round(axis.y * 1000, 4)], radius_mm=round(r, 4), symmetric=info)
        node.rotation_euler.z = rz
        if body.data is not original:
            sym, body.data = body.data, original
            bpy.data.meshes.remove(sym)
        for n in pinned:
            n.object = None
        for m in marks:
            m.hide_render = False
        OB.remove(rest)
    for o, v in shown.items():
        o.visible_camera = v

if "matcaps" in ONLY:
    def principled(name, base, rough, spec):
        m = MA.new(name)
        m.use_nodes = True
        p = m.node_tree.nodes["Principled BSDF"]
        p.inputs["Base Color"].default_value = (*base, 1.0)
        p.inputs["Roughness"].default_value = rough
        p.inputs["IOR"].default_value = 1.5
        p.inputs["Specular IOR Level"].default_value = spec
        return m
    # The pointer paint (MAT_KNOB_LINE_WHITE): its base colour, mean roughness and specular level.
    VARIANTS = {"LINE": principled("RT_MATCAP_LINE", (0.791, 0.768, 0.701), 0.51, 0.5)}
    MATCAP_PX, MATCAP_PAD = 640, 1.02
    for c in TURNING:
        body = [m for m in TURNING_MESHES[c["node"]] if m.name.startswith(("GG_HW_Knob_", "GG_HW_TrimBody_"))][0]
        pts = [body.matrix_world @ v.co for v in body.data.vertices]
        axis = OB[c["node"]].matrix_world.translation
        rmax = max((p.xy - axis.xy).length for p in pts)
        z0, z1 = min(p.z for p in pts), max(p.z for p in pts)
        radius, cz = min(rmax, (z1 - z0) / 2), (z0 + z1) / 2
        for m in TURNING_MESHES[c["node"]]:
            m.hide_render = True
        me = bpy.data.meshes.new("RT_MATCAP_SPHERE")
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=192, v_segments=96, radius=radius)
        bm.to_mesh(me)
        bm.free()
        for f in me.polygons:
            f.use_smooth = True
        sphere = OB.new("RT_MATCAP_SPHERE", me)
        S.collection.objects.link(sphere)
        sphere.location = (axis.x, axis.y, cz)
        me.materials.append(VARIANTS["LINE"])
        x, y = axis.x * 1000, axis.y * 1000
        for variant, mat in VARIANTS.items():
            me.materials[0] = mat
            render(f"matcap__{c['node']}__{variant}", "matcap", centre_mm=(x, y), span_mm=2 * radius * 1000 * MATCAP_PAD,
                   res=MATCAP_PX, node=c["node"], variant=variant, sphere_radius_mm=round(radius * 1000, 4),
                   sphere_centre_mm=[round(x, 4), round(y, 4), round(cz * 1000, 4)], pad=MATCAP_PAD)
        OB.remove(sphere)
        bpy.data.meshes.remove(me)
        for m in TURNING_MESHES[c["node"]]:
            m.hide_render = False

print("RUNTIME_RENDER_DONE", len(report["renders"]), flush=True)
