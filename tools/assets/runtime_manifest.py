#!/usr/bin/env python3
"""Assemble the private runtime asset manifest from the stage reports (docs/P3-ASSETS.md, Manifest).

    python3 tools/assets/runtime_manifest.py --out <OUT> --master <master.blend> --sha <master sha256> \
            [--contract <contract result json>]

Reads <OUT>/renders/renders.json (stage 1) and <OUT>/export/export_report.json (stage 2); hashes every delivered file
(the renders, the GLB and the textures it embeds); re-hashes the master and refuses if it changed; records the commit
of the scripts and whether tools/assets/ was clean. Writes <OUT>/export/asset_manifest.json and prints its sha256.
Paths are recorded relative to <OUT>.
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


master = sha256(a.master)
if master != a.sha:
    sys.exit(f"the master changed: {master}")
renders = json.load(open(os.path.join(a.out, "renders", "renders.json")))
export = json.load(open(os.path.join(a.out, "export", "export_report.json")))
if renders["master_sha256"] != master:
    sys.exit("the renders come from another master")
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
git = lambda *args: subprocess.run(["git", "-C", repo, *args], capture_output=True, text=True, check=True).stdout.strip()

files = {}
for folder in ("renders", "export"):
    for root, _, names in os.walk(os.path.join(a.out, folder)):
        for name in sorted(names):
            path = os.path.join(root, name)
            rel = os.path.relpath(path, a.out)
            if rel != os.path.join("export", "asset_manifest.json"):
                files[rel] = {"sha256": sha256(path), "bytes": os.path.getsize(path)}
missing = sorted(r["file"] for r in renders["renders"] if os.path.join("renders", r["file"]) not in files)
if missing:
    sys.exit(f"renders.json lists files that are not there: {missing[:5]}")

manifest = {
    "kind": "fracture-runtime-assets",
    "master": {"file": os.path.basename(a.master), "sha256": master, "verified_after_build": True},
    "scripts": {"commit": git("rev-parse", "HEAD"), "tools_assets_clean": git("status", "--porcelain", "--", "tools/assets") == ""},
    "blender": renders["blender"],
    "renders": {k: renders.get(k) for k in ("px", "frame_mm", "samples", "adaptive_threshold", "denoiser", "view", "outline_mm")}
               | {"count": len(renders["renders"]), "seconds": round(sum(r["seconds"] for r in renders["renders"]), 1)},
    "export": export,
    "contract": json.load(open(a.contract)) if a.contract else None,
    "files": files,
}
path = os.path.join(a.out, "export", "asset_manifest.json")
json.dump(manifest, open(path, "w"), indent=1, sort_keys=True)
print("MANIFEST", path, sha256(path))
