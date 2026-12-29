#!/usr/bin/env python3
"""Put screenshots of the GBA version above the same ones of the original.

  python3 gba/test/compare.py OUT.png COLUMNS GBA_PREFIX GBC_PREFIX
"""
import glob
import sys

from PIL import Image

out, cols = sys.argv[1], int(sys.argv[2])
a, b = (sorted(glob.glob(p + "_*.ppm")) for p in sys.argv[3:5])
sheet = Image.new("RGB", (cols * 164, (len(a) + cols - 1) // cols * 296), (60, 0, 60))
for files, y in ((a, 0), (b, 146)):
    for i, f in enumerate(files):
        im = Image.open(f)
        if im.width == 240:
            im = im.crop((40, 8, 200, 152))
        sheet.paste(im, (i % cols * 164, i // cols * 296 + y))
sheet.save(out)
