#!/usr/bin/env python3
"""The Syrum fonts again, drawn at the real size of the screen they are shown on: x1.41 for 480 wide (PSP) and
x2.82 for 960 wide (PS Vita), instead of small bitmaps that are enlarged afterwards."""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "source", "syrum", "fonts_hi.h")
MONT = "/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat[wght].ttf"
JOST = os.path.join(HERE, "..", "assets", "fonts") + "/"
FONTS = [
    ("LBL", JOST + "Inter-Bold.otf", 8.5, None, 0),
    ("SMALL", JOST + "Inter-SemiBold.otf", 9.5, None, 0),
    ("BODY", JOST + "Inter-SemiBold.otf", 10.5, None, 0),
    ("TITLE", JOST + "Inter-Bold.otf", 13, None, 0),
    ("LOGO", MONT, 11, "Bold", 2),
]
SCALES = [(1, 480 / 340.0), (2, 960 / 340.0)]
CHARS = [chr(c) for c in range(32, 127)]


def render(path, size, var, track):
    f = ImageFont.truetype(path, size)
    if var:
        f.set_variation_by_name(var)
    asc, desc = f.getmetrics()
    glyphs, blob = [], bytearray()
    for ch in CHARS:
        adv = round(f.getlength(ch) + track)
        if ch == " ":
            adv += round(size / 9.5)
        bbox = f.getbbox(ch)
        if ch == " " or bbox[2] <= bbox[0]:
            glyphs.append((adv, 0, 0, 0, 0, len(blob)))
            continue
        x0, y0, x1, y1 = bbox
        w, h = x1 - x0, y1 - y0
        img = Image.new("L", (w, h), 0)
        ImageDraw.Draw(img).text((-x0, -y0), ch, font=f, fill=255)
        off = len(blob)
        nib = [min(15, (p + 8) // 17) for p in img.get_flattened_data()]
        for i in range(0, len(nib), 2):
            blob.append(nib[i] | ((nib[i + 1] if i + 1 < len(nib) else 0) << 4))
        glyphs.append((adv, x0, y0, w, h, off))
    return asc, asc + desc, glyphs, blob


def main():
    o = ["#ifndef SYRUM_FONTS_HI_H", "#define SYRUM_FONTS_HI_H", '#include "font_data.h"', ""]
    for tag, sc in SCALES:
        for name, path, size, var, track in FONTS:
            asc, hgt, glyphs, blob = render(path, size * sc, var, track * sc)
            nm = "syrhi%d_%s" % (tag, name.lower())
            o.append("static const uint8_t %s_bits[%d] = {" % (nm, max(1, len(blob))))
            for i in range(0, len(blob), 32):
                o.append("    " + ",".join(str(b) for b in blob[i:i + 32]) + ",")
            o.append("};")
            o.append("static const FGlyph %s_g[%d] = {" % (nm, len(glyphs)))
            for (adv, x, y, w, h, off) in glyphs:
                o.append("    {%d,%d,%d,%d,%d,%d}," % (adv, x, y, w, h, off))
            o.append("};")
            o.append("static const FFont SYRHI%d_%s = { %d, %d, %s_g, %s_bits };" % (tag, name, asc, hgt, nm, nm))
            o.append("")
    o.append("#endif")
    open(OUT, "w").write("\n".join(o) + "\n")


main()
