#!/usr/bin/env python3
"""sheet.py <out.png> <columns> <ppm...>"""
import sys, os
from PIL import Image, ImageDraw
n = int(sys.argv[2]); im = [(os.path.basename(f)[:-4], Image.open(f)) for f in sys.argv[3:]]; w, h = im[0][1].size
s = Image.new('RGB', (w * n, (h + 12) * -(-len(im) // n))); d = ImageDraw.Draw(s)
for i, (t, p) in enumerate(im): s.paste(p, (i % n * w, i // n * (h + 12) + 12)); d.text((i % n * w + 2, i // n * (h + 12)), t, fill=(255, 255, 0))
s.save(sys.argv[1])
