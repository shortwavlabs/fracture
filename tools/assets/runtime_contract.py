#!/usr/bin/env python3
"""Write the runtime GLB's validation contract from the approved control mapping, and validate a GLB against it.

    python3 tools/assets/runtime_contract.py --mapping docs/design/p2-mapping-v03.json --out contract.json \
            [--validate fracture_runtime.glb --validator <guitar-gear-modeling>/scripts/glb_validate.py
             [--report report.json] [--compare repeat.glb]]

Every expected value comes from the mapping (the approved design) and the JUCE parameter contract written out below,
never from an export: a value read back from the GLB under test would validate nothing.
"""
import argparse, json, subprocess, sys

# The JUCE parameter contract (src/plugin/PluginProcessor.cpp): id -> type, choices. Bool parameters are two-state choices.
PARAMETERS = {
    **{p: {"type": "continuous"} for p in ("density", "time", "size", "shape", "pitch", "feedback", "mix", "reverb",
                                           "timeRandom", "sizeRandom", "shapeRandom", "pitchRandom")},
    "quality": {"type": "choice", "choices": ["Digital", "Vintage Digital", "Clean Tape", "Dirty Tape"]},
    "seedMode": {"type": "choice", "choices": ["Continuous", "Gated"]},
    **{p: {"type": "choice", "choices": ["Off", "On"]} for p in ("autoGain", "freeze", "seed", "bypass")},
    "": {"type": "continuous"},   # the preset buttons: an action, no parameter
}
UI_TYPE = {"knob": "knob", "trim": "trim", "toggle": "toggle", "momentary": "momentary", "footswitch": "footswitch",
           "action": "action_button"}
# The render quads (P3-ASSETS): the base and the display carry fixed names; the patches, inserts, frames and matcaps
# are named after their group, state or knob. RT_KNOB_LINE: the knobs' painted marks; RT_HIT: the hit proxies.
RUNTIME_MATERIALS = ["RT_BASE", "RT_DISPLAY_LIT", "RT_KNOB_LINE", "RT_HIT"]


def contract(mapping):
    nodes, hits = [], []
    for c in mapping["controls"]:
        n = {"name": c["node"], "parent": c["assembly"], "ui_type": UI_TYPE[c["kind"]], "hit_target": c["hit"]}
        if c["kind"] in ("knob", "trim"):
            n.update(parameter_id=c["parameter_id"], min_angle=c["range_deg"][0], max_angle=c["range_deg"][1],
                     default_value=c["default"], rest_angle=c["rest_angle_deg"])
        elif c["kind"] == "action":
            n.update(action=c["action"], press_offset=c["press_offset_mm"] / 1000.0)
        else:
            n["parameter_id"] = c["parameter_id"]
            if "press_offset_mm" in c:
                n["press_offset"] = c["press_offset_mm"] / 1000.0
        nodes.append(n)
        hits.append({"name": c["hit"], "parent": "PEDAL_ROOT", "ui_type": "hit_target", "control_node": c["node"]})
    for i in mapping["indicators"]:
        nodes.append({"name": i["node"], "parent": "PEDAL_ROOT", "ui_type": "indicator", "parameter_id": i["parameter_id"]})
    d = mapping["display"]
    nodes.append({"name": d["node"], "parent": "PEDAL_ROOT", "ui_type": "text_display", "max_chars": d["grid"]["cells"],
                  "default_text": d["default_text"]})
    return {
        "root": "PEDAL_ROOT",
        "nodes": nodes,
        "hit_targets": hits,
        "extras_types": {"knob": {"parameter_id": "string", "min_angle": "number", "max_angle": "number", "rest_angle": "number"},
                         "trim": {"parameter_id": "string", "min_angle": "number", "max_angle": "number", "rest_angle": "number"}},
        "parameters": PARAMETERS,
        "materials": {"required": RUNTIME_MATERIALS, "forbidden": [r"\.\d{3}$", "^MAT_", "^HIT_INVISIBLE$"]},
        # KHR_materials_unlit: the renders are shown as rendered; never required (the editor replaces every material).
        "extensions": {"used": ["KHR_materials_unlit"], "required": []},
        # The renders keep their own sizes (the frame is 3920 px across): WebGL 2 samples them without mipmaps.
        "images": {"power_of_two": False, "mime_types": ["image/png"]},
    }


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--mapping", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--validate")
    ap.add_argument("--validator")
    ap.add_argument("--report", help="the validator's JSON report")
    ap.add_argument("--compare", help="a repeat export that must be identical")
    a = ap.parse_args()
    json.dump(contract(json.load(open(a.mapping))), open(a.out, "w"), indent=1)
    if a.validate:
        extra = (["--json", a.report] if a.report else []) + (["--compare", a.compare] if a.compare else [])
        sys.exit(subprocess.call([sys.executable, a.validator, a.validate, "--contract", a.out, *extra]))
