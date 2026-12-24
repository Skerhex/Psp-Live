#!/usr/bin/env python3
"""Smooth lettering at twice the size, for the Vita (960x544): the UI is laid out on 480x272, the text is drawn on the real screen.
Writes source/font_hitext.h (needs font_data.h for FGlyph/FFont)."""
import os
from PIL import Image, ImageDraw, ImageFont

DIR = os.path.join(os.path.dirname(__file__), "..", "assets", "fonts")
# (name, file, size, baseline, line): the sizes are twice the ones of font_data.h / font_pixel.h
FONTS = [
    ("std_small", "Inter-SemiBold.otf", 19, 18, 24),
    ("std_body", "Inter-SemiBold.otf", 21, 20, 26),
    ("std_title", "Inter-Bold.otf", 26, 26, 34),
    ("pix_small", "Inter-Medium.otf", 20, 18, 24),
    ("pix_body", "Inter-Medium.otf", 22, 20, 26),
    ("pix_title", "Inter-SemiBold.otf", 26, 24, 32),
]
CHARS = [chr(c) for c in range(32, 127)]
OUT = os.path.join(os.path.dirname(__file__), "..", "source", "font_hitext.h")


def render(path, size, base, height):
    f = ImageFont.truetype(path, size)
    asc, desc = f.getmetrics()
    glyphs, blob = [], bytearray()
    for ch in CHARS:
        adv = round(f.getlength(ch))
        bbox = f.getbbox(ch)
        if ch == " " or bbox[2] <= bbox[0]:
            glyphs.append((adv, 0, 0, 0, 0, len(blob)))
            continue
        x0, y0, x1, y1 = bbox
        w, h = x1 - x0, y1 - y0
        img = Image.new("L", (w, h), 0)
        ImageDraw.Draw(img).text((-x0, -y0), ch, font=f, fill=255)
        off = len(blob)
        nib = [min(15, (p + 8) // 17) for p in img.getdata()]
        for i in range(0, len(nib), 2):
            a = nib[i]
            b = nib[i + 1] if i + 1 < len(nib) else 0
            blob.append(a | (b << 4))
        glyphs.append((adv, x0, y0 - asc + base, w, h, off))
    assert len(blob) < 65536
    return base, height, glyphs, blob


def main():
    out = ["#ifndef DSFL_FONT_HITEXT_H", "#define DSFL_FONT_HITEXT_H", "/* made by tools/gen_font_hitext.py (Inter, SIL OFL) */", ""]
    for name, file, size, base, line in FONTS:
        asc, height, glyphs, blob = render(os.path.join(DIR, file), size, base, line)
        out.append(f"static const uint8_t kh_{name}_bits[{max(1, len(blob))}] = {{")
        for i in range(0, len(blob), 24):
            out.append("    " + ",".join(str(b) for b in blob[i:i + 24]) + ",")
        out.append("};")
        out.append(f"static const FGlyph kh_{name}_glyphs[{len(glyphs)}] = {{")
        for (adv, x, y, w, h, off) in glyphs:
            out.append(f"    {{{adv},{x},{y},{w},{h},{off}}},")
        out.append("};")
        out.append(f"static const FFont FH_{name.upper()} = {{ {asc}, {height}, kh_{name}_glyphs, kh_{name}_bits }};")
        out.append("")
    out.append("#endif")
    open(OUT, "w").write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
