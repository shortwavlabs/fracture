#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""The visual gate's captures and sheets: every approved V03 view beside its Three.js capture.

  gate.py url                      the harness query string that captures every gate view (append to http://host:port/?)
  gate.py sheets REFS SHOTS OUT [MASTER_LED] [BEFORE]
                                   side-by-sides (approved Cycles left, Three.js right), LED and editor-size rows;
                                   with MASTER_LED (cycles_led_states.py's output), the master's four states as rows too;
                                   with BEFORE (an earlier gate's captures), each sheet is Cycles | before | now
"""
import os, subprocess, sys

PREFIX = "gate_"
# deliverable -> [(approved render, camera)], captured at 1400 px (the QA renders' size); the front at 1440 for the score
PAIRS = {
    "1_front": [("PLUGIN_FRONT_1440", "CAM_FRONT_ORTHO")],
    "2_three_quarter": [("CAM_HERO_FRONT_34", "CAM_HERO_FRONT_34"), ("CAM_HERO_OPPOSITE_34", "CAM_HERO_OPPOSITE_34"),
                        ("CAM_REAR_34", "CAM_REAR_34"), ("CAM_CATALOG_TOP", "CAM_CATALOG_TOP")],
    "3_knobs_inserts": [("QA_WEAR_KNOB", "QA_WEAR_KNOB"), ("QA_WEAR_INSERT", "QA_WEAR_INSERT")],
    "4_trims_buttons": [("QA_TRIM_CLOSE", "QA_TRIM_CLOSE"), ("QA_BUTTON_CLOSE", "QA_BUTTON_CLOSE"), ("QA_BUTTON_MACRO", "QA_BUTTON_MACRO"),
                        ("QA_BUTTON_TOP", "QA_BUTTON_TOP"), ("QA_WEAR_PLASTIC", "QA_WEAR_PLASTIC"), ("QA_WEAR_NAV", "QA_WEAR_NAV")],
    "7_hardware_wear": [("QA_MODE_CLOSE", "QA_MODE_CLOSE"), ("QA_TOGGLE_CLOSE", "QA_TOGGLE_CLOSE"), ("QA_WEAR_FOOTSWITCH", "QA_WEAR_FOOTSWITCH"),
                        ("QA_WEAR_CORNER_FR", "QA_WEAR_CORNER_FR"), ("QA_WEAR_TOP_FSW", "QA_WEAR_TOP_FSW"),
                        ("QA_JACK_INPUT", "QA_JACK_INPUT"), ("QA_REAR_DC", "QA_REAR_DC")],
}
MODES = ["Digital", "Vintage Digital", "Clean Tape", "Dirty Tape"]
SIZES = [620, 720, 840, 980]
tag = lambda m: m.upper().replace(" ", "_")

def shots():
    s = [f"{PREFIX}{cam}:{cam}:{1440 if ref.startswith('PLUGIN') else 1400}" for pairs in PAIRS.values() for ref, cam in pairs]
    s += [f"{PREFIX}front_{n}:CAM_FRONT_ORTHO:{n}" for n in SIZES]
    # last: a capture keeps the mode of the one before it, and everything above is the default state (Digital)
    s += [f"{PREFIX}led_{view}_{tag(m)}:{cam}:700:{m}" for view, cam in (("top", "QA_LED_TOP"), ("close", "QA_MODE_CLOSE")) for m in MODES]
    return s

if sys.argv[1] == "url":
    print("size=1440&shots=" + ",".join(shots()).replace(" ", "%20"))
else:
    refs, got, out = sys.argv[2:5]
    sheet = [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "sheets.py")]
    os.makedirs(out, exist_ok=True)
    run = lambda *a: subprocess.run(sheet + list(a), check=True)
    before = sys.argv[6] if len(sys.argv) > 6 else None
    for group, pairs in PAIRS.items():
        for ref, cam in pairs:
            if before: run("row", f"{out}/{group}_{cam}.png", f"{refs}/{ref}.png", f"{before}/{PREFIX}{cam}.png", f"{got}/{PREFIX}{cam}.png", "--size", "1000")
            else: run("pair", f"{refs}/{ref}.png", f"{got}/{PREFIX}{cam}.png", f"{out}/{group}_{cam}.png")
    for view in ("top", "close"):
        run("row", f"{out}/5_led_{view}_threejs.png", *[f"{got}/{PREFIX}led_{view}_{tag(m)}.png" for m in MODES], "--size", "700")
        if before: run("row", f"{out}/5_led_{view}_threejs_before.png", *[f"{before}/{PREFIX}led_{view}_{tag(m)}.png" for m in MODES], "--size", "700")
        if len(sys.argv) > 5 and sys.argv[5] != "-":
            cam = {"top": "QA_LED_TOP", "close": "QA_MODE_CLOSE"}[view]
            run("row", f"{out}/5_led_{view}_master_cycles.png", *[f"{sys.argv[5]}/{cam}_{tag(m)}.png" for m in MODES], "--size", "700")
    run("row", f"{out}/6_editor_sizes.png", *[f"{got}/{PREFIX}front_{n}.png" for n in SIZES], "--size", "980")
    if before: run("row", f"{out}/6_editor_sizes_before.png", *[f"{before}/{PREFIX}front_{n}.png" for n in SIZES], "--size", "980")
    print(len(os.listdir(out)), "sheets in", out)
