#!/usr/bin/env python3
import os
from PIL import Image, ImageDraw, ImageFont

# Inter (SIL Open Font License), drawn for small screen text; the start screen keeps Jost. The line metrics (ascent, height) stay the ones the layout was
# drawn for; the glyphs are placed on that baseline.
DIR = os.path.join(os.path.dirname(__file__), "..", "assets", "fonts")
FONTS = [
    ("small", "Inter-SemiBold.otf", 9.5, 9, 12),
    ("body", "Inter-SemiBold.otf", 10.5, 10, 13),
    ("title", "Inter-Bold.otf", 13, 13, 17),
]
CHARS = [chr(c) for c in range(32, 127)]
OUT = os.path.join(os.path.dirname(__file__), "..", "source", "font_data.h")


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
        px = list(img.getdata())
        nib = [min(15, (p + 8) // 17) for p in px]
        for i in range(0, len(nib), 2):
            a = nib[i]
            b = nib[i + 1] if i + 1 < len(nib) else 0
            blob.append(a | (b << 4))
        glyphs.append((adv, x0, y0 - asc + base, w, h, off))
    return base, height, glyphs, blob


def main():
    out = [
           "#ifndef DSFL_FONT_DATA_H", "#define DSFL_FONT_DATA_H", "#include <stdint.h>", "",
           "typedef struct { uint8_t adv; int8_t x, y; uint8_t w, h; uint16_t off; } FGlyph;",
           "typedef struct { uint8_t ascent, height; const FGlyph *g; const uint8_t *bits; } FFont;", ""]
    for name, file, size, base, line in FONTS:
        asc, height, glyphs, blob = render(os.path.join(DIR, file), size, base, line)
        out.append(f"static const uint8_t k_{name}_bits[{max(1, len(blob))}] = {{")
        for i in range(0, len(blob), 24):
            out.append("    " + ",".join(str(b) for b in blob[i:i + 24]) + ",")
        if not blob:
            out.append("    0,")
        out.append("};")
        out.append(f"static const FGlyph k_{name}_glyphs[{len(glyphs)}] = {{")
        for (adv, x, y, w, h, off) in glyphs:
            out.append(f"    {{{adv},{x},{y},{w},{h},{off}}},")
        out.append("};")
        out.append(f"static const FFont FONT_{name.upper()} = {{ {asc}, {height}, k_{name}_glyphs, k_{name}_bits }};")
        out.append("")
        print(f"{name}: {size}px ascent {asc} height {height} bitmap {len(blob)} bytes")
    out.append("#endif")
    open(OUT, "w").write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()


def title():
    """The name on the start screen: one big picture of the word, as coverage 0..16."""
    f = ImageFont.truetype(os.path.join(DIR, "Jost-600.ttf"), 80)
    x0, y0, x1, y1 = f.getbbox("PSP-Live")
    w, h = x1 - x0, y1 - y0
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((-x0, -y0), "PSP-Live", font=f, fill=255)
    a = [(v * 16 + 127) // 255 for v in im.tobytes()]
    with open(os.path.join(os.path.dirname(__file__), "..", "psp", "title_data.h"), "w") as o:
        o.write("/* made by tools/gen_font.py from Jost (SIL Open Font License) */\n#include <stdint.h>\n")
        o.write("#define TITLE_W %d\n#define TITLE_H_PX %d\n" % (w, h))
        o.write("static const uint8_t k_title[TITLE_W * TITLE_H_PX] = {\n")
        for i in range(0, len(a), 40):
            o.write("    " + ",".join(map(str, a[i:i + 40])) + ",\n")
        o.write("};\n")
        # the signature under it: larger than any interface font, but not as heavy as a title
        f = ImageFont.truetype(os.path.join(DIR, "Inter-Medium.otf"), 17)
        x0, y0, x1, y1 = f.getbbox("by @skerhex")
        bw, bh = x1 - x0, y1 - y0
        im = Image.new("L", (bw, bh), 0)
        ImageDraw.Draw(im).text((-x0, -y0), "by @skerhex", font=f, fill=255)
        a = [(v * 16 + 127) // 255 for v in im.tobytes()]
        o.write("#define BY_W %d\n#define BY_H %d\n" % (bw, bh))
        o.write("static const uint8_t k_by[BY_W * BY_H] = {\n")
        for i in range(0, len(a), 40):
            o.write("    " + ",".join(map(str, a[i:i + 40])) + ",\n")
        o.write("};\n")
    print("title", w, h)


title()
