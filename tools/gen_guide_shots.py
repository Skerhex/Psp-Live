#!/usr/bin/env python3
"""psp/guide_shots.h (360x204, for the PSP) and psp/guide_shots_hi.h (720x408, for the Vita): the screenshots of the guide, from the
960x544 PPM files of the host build (playlist_hi.ppm ...), as a 256 colour palette and runs of (count, colour).
usage: gen_guide_shots.py DIR"""
import sys, os
from PIL import Image

NAMES = ["playlist", "rack", "piano", "pads", "mixer", "browser", "voice", "live", "menu"]
src = sys.argv[1]
for size, fname in (((360, 204), "guide_shots.h"), ((720, 408), "guide_shots_hi.h")):
    out = ["/* Screenshots of this version for the guide, made by the host build: %dx%d, 256 colours, runs of (count, colour). */" % size,
           "#include <stdint.h>", ""]
    for n in NAMES:
        im = Image.open(os.path.join(src, n + "_hi.ppm")).convert("RGB").resize(size, Image.Resampling.LANCZOS)
        q = im.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        pal = q.getpalette()[:768]
        pal += [0] * (768 - len(pal))
        cols = []
        for i in range(256):
            r, g, b = pal[3 * i:3 * i + 3]
            cols.append(0x8000 | (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10))
        px = list(q.getdata())
        rle = []
        i = 0
        while i < len(px):
            j = i
            while j < len(px) and px[j] == px[i] and j - i < 255:
                j += 1
            rle += [j - i, px[i]]
            i = j
        out.append("static const uint16_t k_pal_%s[256] = {" % n)
        for i in range(0, 256, 16):
            out.append("    " + ",".join(str(c) for c in cols[i:i + 16]) + ",")
        out.append("};")
        out.append("static const uint8_t k_rle_%s[%d] = {" % (n, len(rle)))
        for i in range(0, len(rle), 32):
            out.append("    " + ",".join(str(v) for v in rle[i:i + 32]) + ",")
        out.append("};")
        out.append("")
    open(os.path.join(os.path.dirname(__file__), "..", "psp", fname), "w").write("\n".join(out))
