#!/usr/bin/env python3
"""psp/title_hi_data.h: the name and the signature of the start screen at twice the size, for the Vita's 960x544 screen
(the same fonts and sizes as tools/gen_font.py title(), doubled). Run: python3 tools/gen_title_hi.py"""
import os
from PIL import Image, ImageDraw, ImageFont

DIR = os.path.join(os.path.dirname(__file__), "fonts")


def bitmap(font, size, text):
    f = ImageFont.truetype(os.path.join(DIR, font), size)
    x0, y0, x1, y1 = f.getbbox(text)
    w, h = x1 - x0, y1 - y0
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((-x0, -y0), text, font=f, fill=255)
    return w, h, [(v * 16 + 127) // 255 for v in im.tobytes()]


with open(os.path.join(os.path.dirname(__file__), "..", "psp", "title_hi_data.h"), "w") as o:
    o.write("/* made by tools/gen_title_hi.py from Jost and Inter (SIL Open Font License) */\n#include <stdint.h>\n")
    for tag, font, size, text, var in (("TITLEH", "Jost-600.ttf", 160, "PSP-Live", "k_title_hi"),
                                       ("BYH", "Inter-Medium.otf", 34, "by @skerhex", "k_by_hi")):
        w, h, a = bitmap(font, size, text)
        o.write("#define %s_W %d\n#define %s_H %d\n" % (tag, w, tag, h))
        o.write("static const uint8_t %s[%s_W * %s_H] = {\n" % (var, tag, tag))
        for i in range(0, len(a), 40):
            o.write("    " + ",".join(map(str, a[i:i + 40])) + ",\n")
        o.write("};\n")
        print(tag, w, h)
