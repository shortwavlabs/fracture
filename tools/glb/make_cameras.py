# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# The master's cameras as data for the viewer (no cameras in the GLB): the saved CAM_* cameras and the QA_* look
# cameras of v03/render_v03.py, in the glTF frame (Blender x, y, z -> x, z, -y; metres).
#   python3 make_cameras.py <master_inventory.json> <out cameras.json>
import json, math, sys

inv = json.load(open(sys.argv[1]))
OB = {o["name"]: o for o in inv["objects"]}
g = lambda v: [round(v[0], 6), round(v[2], 6), round(-v[1], 6)]
fov = lambda lens: round(math.degrees(2 * math.atan(18.0 / lens)), 4)      # 36 mm sensor, square frame


def at(name, dz=0.0):
    p = OB[name]["loc"]
    return (p[0], p[1], p[2] + dz)


def look(target, az, el, dist, lens=85.0, ortho=None):
    a, e = math.radians(az), math.radians(el)
    d = (math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e))
    pos = [target[i] + d[i] * dist for i in range(3)]
    up = (0, 1, 0) if el >= 89.9 else (0, 0, 1)
    c = {"position": g(pos), "target": g(target), "up": g(up)}
    c.update({"type": "ortho", "ortho_scale": ortho} if ortho else {"type": "persp", "fov": fov(lens)})
    return c


cams = {}
for o in inv["objects"]:
    if o["type"] != "CAMERA":
        continue
    c, p = o["camera"], o["loc"]
    t = [p[i] + c["fwd"][i] * (p[2] - 0.034) / max(1e-6, -c["fwd"][2]) for i in range(3)]   # where it meets the top plane
    e = {"position": g(p), "target": g(t), "up": g(c["up"])}
    e.update({"type": "ortho", "ortho_scale": c["ortho_scale"]} if c["type"] == "ORTHO" else {"type": "persp", "fov": fov(c["lens"])})
    cams[o["name"]] = e

QA = {
    "QA_TRIM_CLOSE": look(at("GG_ASSEMBLY_Trim_TimeRandom", 0.004), -20, 50, 0.06),
    "QA_BUTTON_CLOSE": look(at("GG_ASSEMBLY_Button_SeedTap", 0.003), -24, 50, 0.055),
    "QA_BUTTON_MACRO": look(at("GG_ASSEMBLY_Button_SeedTap", 0.0022), -25, 18, 0.042, lens=100),
    "QA_BUTTON_TOP": look(at("GG_ASSEMBLY_Button_SeedTap", 0.006), 0, 90, 0.2, ortho=0.016),
    "QA_MODE_CLOSE": look((0.009, -0.0166, 0.035), -10, 62, 0.075),
    "QA_TOGGLE_CLOSE": look(at("GG_ASSEMBLY_Toggle_SeedMode", 0.002), -18, 30, 0.07),
    "QA_WEAR_KNOB": look(at("GG_ASSEMBLY_Knob_Density", 0.016), -12, 58, 0.065),
    "QA_WEAR_INSERT": look(at("GG_ASSEMBLY_Knob_Density", 0.017), -10, 72, 0.05, lens=100),
    "QA_WEAR_FOOTSWITCH": look(at("GG_ASSEMBLY_Footswitch_Bypass", 0.006), 12, 42, 0.075),
    "QA_WEAR_PLASTIC": look((0.006, -0.026, 0.036), 28, 45, 0.075),
    "QA_WEAR_NAV": look(at("GG_ASSEMBLY_Nav_PresetNext", 0.002), -30, 55, 0.05, lens=100),
    "QA_WEAR_CORNER_FR": look((0.057, -0.053, 0.026), 38, 24, 0.085),
    "QA_WEAR_TOP_FSW": look((0.036, -0.045, 0.034), -25, 58, 0.085),
    "QA_JACK_INPUT": look((0.061, 0.009, 0.020), 72, 14, 0.10),
    "QA_REAR_DC": look((0.0, 0.056, 0.020), 180, 18, 0.16),
    "QA_KNOB_ROW": look((-0.004, 0.019, 0.05), 0, 90, 0.4, ortho=0.105),
    # not a master view: straight down on the Mode LED, as tools/glb/cycles_led_states.py renders it in Cycles
    "QA_LED_TOP": look((0.0096, -0.0166, 0.036), 0, 90, 0.2, ortho=0.016),
    # not a master view: the same framing as CAM_FRONT_ORTHO through a long lens, for the ortho / perspective A/B
    "POC_FRONT_PERSP": look((0.0, 0.0, 0.034), 0, 90, 1.2),
}
QA["POC_FRONT_PERSP"]["fov"] = round(math.degrees(2 * math.atan(0.07 / 1.2)), 4)
cams.update(QA)
json.dump(cams, open(sys.argv[2], "w"), indent=1)
print(len(cams), "cameras ->", sys.argv[2])
