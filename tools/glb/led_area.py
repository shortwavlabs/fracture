# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# The lit area of an LED in top-down orthographic captures (QA_LED_TOP: the LED at the image centre, 16 mm across).
# For each image: the share of a disc around the LED whose brightest channel reaches a threshold, as an equivalent
# diameter in mm, the outer diameter of the lit part (the widest ring of which half reaches 0.6), and the mean luminance
# of the disc. Display values (sRGB code / 255), so it measures what is seen.
#   python3 led_area.py [--span-mm 16] [--radius-mm 2.6] IMAGE...
import argparse, math, subprocess

ap = argparse.ArgumentParser()
ap.add_argument("images", nargs="+")
ap.add_argument("--span-mm", type=float, default=16.0)      # the view's width
ap.add_argument("--radius-mm", type=float, default=2.5)     # the disc measured: the lens inside the bezel's lip (5.0 mm at most)
a = ap.parse_args()
N, T = 700, (0.6, 0.8, 0.95)
print("image".ljust(44), "peak ", "  ".join(f"d(>={t}) mm" for t in T), "  outer mm  mean Y")
for path in a.images:
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-vf", f"scale={N}:{N}", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         capture_output=True, check=True).stdout
    mm = a.span_mm / N; r2 = (a.radius_mm / mm) ** 2; c = (N - 1) / 2
    count = [0] * len(T); peak = 0; inside = 0; lum = 0.0; ring = {}
    for y in range(N):
        for x in range(N):
            if (x - c) ** 2 + (y - c) ** 2 > r2: continue
            i = (y * N + x) * 3; r, g, b = raw[i], raw[i + 1], raw[i + 2]; m = max(r, g, b) / 255
            inside += 1; peak = max(peak, m); lum += (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255
            for k, t in enumerate(T):
                if m >= t: count[k] += 1
            q = ring.setdefault(round(math.hypot(x - c, y - c)), [0, 0]); q[0] += 1; q[1] += m >= T[0]
    d = [2 * math.sqrt(n * mm * mm / math.pi) for n in count]
    outer = 2 * mm * max((k for k, (n, lit) in ring.items() if lit * 2 >= n), default=0)
    print(path.split("/")[-1].ljust(44), f"{peak:.2f} ", "  ".join(f"{v:10.2f}" for v in d), f"  {outer:8.2f}  {lum / inside:.3f}")
