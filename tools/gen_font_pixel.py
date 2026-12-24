#!/usr/bin/env python3
"""Pixel lettering for the Better theme, from Pixelify Sans (SIL Open Font License): crisp, no smoothing.
Writes source/font_pixel.h. Needs font_data.h first (it has the FGlyph and FFont types)."""
import os
from PIL import Image, ImageDraw, ImageFont

DIR = os.path.join(os.path.dirname(__file__), "..", "assets", "fonts")
FONTS = [
    ("small", "Inter-Medium.otf", 10, 9, 12),
    ("body", "Inter-Medium.otf", 11, 10, 13),
    ("title", "Inter-SemiBold.otf", 13, 12, 16),
]
CHARS = [chr(c) for c in range(32, 127)]
OUT = os.path.join(os.path.dirname(__file__), "..", "source", "font_pixel.h")


def render(path, size, base, height):
    f = ImageFont.truetype(path, size)
    asc, desc = f.getmetrics()
    glyphs, blob = [], bytearray()
    for ch in CHARS:
        adv = max(1, round(f.getlength(ch)))
        if ch != " " and False: adv -= 1
        bbox = f.getbbox(ch)
        if ch == " " or bbox[2] <= bbox[0]:
            glyphs.append((adv, 0, 0, 0, 0, len(blob)))
            continue
        x0, y0, x1, y1 = bbox
        w, h = x1 - x0, y1 - y0
        img = Image.new("L", (w, h), 0)
        d = ImageDraw.Draw(img)
        d.fontmode = "1"
        d.text((-x0, -y0), ch, font=f, fill=255)
        off = len(blob)
        nib = [15 if p > 127 else 0 for p in img.getdata()]
        for i in range(0, len(nib), 2):
            a = nib[i]
            b = nib[i + 1] if i + 1 < len(nib) else 0
            blob.append(a | (b << 4))
        glyphs.append((adv, x0, y0 - asc + base, w, h, off))
    return base, height, glyphs, blob


def main():
    out = ["#ifndef DSFL_FONT_PIXEL_H", "#define DSFL_FONT_PIXEL_H", "/* made by tools/gen_font_pixel.py from Pixelify Sans (SIL OFL) */", ""]
    for name, file, size, base, line in FONTS:
        asc, height, glyphs, blob = render(os.path.join(DIR, file), size, base, line)
        out.append(f"static const uint8_t kp_{name}_bits[{max(1, len(blob))}] = {{")
        for i in range(0, len(blob), 24):
            out.append("    " + ",".join(str(b) for b in blob[i:i + 24]) + ",")
        if not blob:
            out.append("    0,")
        out.append("};")
        out.append(f"static const FGlyph kp_{name}_glyphs[{len(glyphs)}] = {{")
        for (adv, x, y, w, h, off) in glyphs:
            out.append(f"    {{{adv},{x},{y},{w},{h},{off}}},")
        out.append("};")
        out.append(f"static const FFont FONTP_{name.upper()} = {{ {asc}, {height}, kp_{name}_glyphs, kp_{name}_bits }};")
        out.append("")
    out.append("#endif")
    open(OUT, "w").write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
