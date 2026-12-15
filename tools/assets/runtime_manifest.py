#!/usr/bin/env python3
"""Assemble the private runtime asset manifest from the stage reports (docs/P3-ASSETS.md, Manifest).

    python3 tools/assets/runtime_manifest.py --out <OUT> --master <master.blend> --sha <master sha256> \
            [--contract <contract result json>]

Reads <OUT>/prepare_report.json, <OUT>/bake_families.json, <OUT>/textures/{panel_bake,bake_provenance}.json and
<OUT>/export/export_report.json; hashes every delivered file (the GLB and the textures it embeds); re-hashes the master
and refuses if it changed; records the commit of the scripts and whether tools/assets/ was clean. Writes
<OUT>/export/asset_manifest.json and prints its sha256. Paths are recorded relative to <OUT>.
"""
import argparse, hashlib, json, os, subprocess, sys

ap = argparse.ArgumentParser()
ap.add_argument("--out", required=True)
ap.add_argument("--master", required=True)
ap.add_argument("--sha", required=True)
ap.add_argument("--contract")
a = ap.parse_args()


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def load(*parts):
    return json.load(open(os.path.join(a.out, *parts)))


master = sha256(a.master)
if master != a.sha:
    sys.exit(f"the master changed: {master}")
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
git = lambda *args: subprocess.run(["git", "-C", repo, *args], capture_output=True, text=True, check=True).stdout.strip()

files = {}
for folder in ("export", "textures"):
    for name in sorted(os.listdir(os.path.join(a.out, folder))):
        path = os.path.join(a.out, folder, name)
        if os.path.isfile(path) and name != "asset_manifest.json":
            files[f"{folder}/{name}"] = {"sha256": sha256(path), "bytes": os.path.getsize(path)}

prep = load("prepare_report.json")
manifest = {
    "kind": "fracture-runtime-assets",
    "master": {"file": os.path.basename(a.master), "sha256": master, "verified_after_build": True},
    "prepared": {"file": "fracture_rt_prepared.blend", "sha256": sha256(os.path.join(a.out, "fracture_rt_prepared.blend"))},
    "scripts": {"commit": git("rev-parse", "HEAD"), "tools_assets_clean": git("status", "--porcelain", "--", "tools/assets") == ""},
    "blender": prep["blender"],
    "bake": {"families": load("bake_families.json"), "panel": load("textures", "panel_bake.json"),
             "provenance": load("textures", "bake_provenance.json")},
    "export": load("export", "export_report.json"),
    "contract": json.load(open(a.contract)) if a.contract else None,
    "files": files,
}
path = os.path.join(a.out, "export", "asset_manifest.json")
json.dump(manifest, open(path, "w"), indent=1, sort_keys=True)
print("MANIFEST", path, sha256(path))
