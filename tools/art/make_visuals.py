#!/usr/bin/env python3
"""data/SPS/visuals: carpet.bin (the carpet video as 8-bit frames) and disc.bin (the shattered disc, 5551).
Run: python3 tools/art/make_visuals.py carpet.mp4   (needs ffmpeg, numpy, Pillow)"""
import os, struct, subprocess, sys
import numpy as np
from PIL import Image, ImageEnhance
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
OUT = os.path.join(ROOT, "data", "SPS", "visuals"); os.makedirs(OUT, exist_ok=True)
W, H, FPS = 240, 136, 8


def rgb5(a): v = np.round(a / 255 * 31).astype(np.uint16); return v[..., 0] | v[..., 1] << 5 | v[..., 2] << 10


raw = subprocess.run(["ffmpeg", "-v", "error", "-i", sys.argv[1], "-vf", f"fps={FPS},scale={W}:{H}:force_original_aspect_ratio=increase:flags=area,crop={W}:{H}",
                      "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE, check=True).stdout
f = np.frombuffer(raw, np.uint8).reshape(-1, W, 3); n = len(f) // H
q = Image.fromarray(f).quantize(256, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
pal = np.array(q.getpalette()[:768] + [0] * (768 - len(q.getpalette()[:768])), np.uint8).reshape(256, 3)
with open(os.path.join(OUT, "carpet.bin"), "wb") as o:
    o.write(b"SPSV" + struct.pack("<HHHBB", W, H, n, FPS, 0)); o.write(rgb5(pal.astype(float)).astype("<u2").tobytes()); o.write(np.asarray(q).astype(np.uint8).tobytes())
d = Image.open(os.path.join(ROOT, "assets", "brand", "disc.png")).convert("RGBA"); d = d.crop(d.getbbox()).resize((192, 192), Image.LANCZOS)
bg = Image.new("RGBA", d.size, (12, 6, 9, 255)); bg.alpha_composite(d)
with open(os.path.join(OUT, "disc.bin"), "wb") as o:
    o.write(b"SPSD" + struct.pack("<HH", 192, 0)); o.write(rgb5(np.asarray(ImageEnhance.Brightness(bg.convert("RGB")).enhance(1.25)).astype(float)).astype("<u2").tobytes())
print(n, "carpet frames")
