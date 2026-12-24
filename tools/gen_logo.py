#!/usr/bin/env python3
import os, struct
import sys
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from gen_splash_ds import fruit as smooth_fruit


def rgb555(c): return (c[0] >> 3) | ((c[1] >> 3) << 5) | ((c[2] >> 3) << 10) | 0x8000

def arr(fh, name, data, per=16, fmt="0x%04X", typ="uint16_t"):
    fh.write("static const %s %s[%d] = {\n" % (typ, name, len(data)))
    for i in range(0, len(data), per): fh.write("    " + ", ".join(fmt % v for v in data[i:i + per]) + ",\n")
    fh.write("};\n")

def title_icon():
    f = smooth_fruit(64)
    f = f.crop(f.getbbox()).resize((13, 13), Image.LANCZOS)
    return [rgb555(p) if p[3] > 120 else 0 for p in f.get_flattened_data()]


def write_header():
    out = os.path.join(ROOT, "source", "logo_data.h")
    with open(out, "w") as fh:
        fh.write("#ifndef LOGO_DATA_H\n#define LOGO_DATA_H\n#include <stdint.h>\n\n")
        fh.write("#define ICON_W 13\n#define ICON_H 13\n")
        arr(fh, "k_icon", title_icon(), 13)
        fh.write("#endif\n")

def write_icon_bmp():
    K = 8
    big = Image.new("RGBA", (32 * K, 32 * K), (0xEE, 0xF1, 0xF4, 255))
    d = ImageDraw.Draw(big)
    d.rounded_rectangle([1 * K, 1 * K, 31 * K - 1, 31 * K - 1], radius=7 * K, fill=(0xC3, 0xCC, 0xD3, 255))
    d.rounded_rectangle([2 * K, 2 * K, 30 * K - 1, 30 * K - 1], radius=6 * K, fill=(255, 255, 255, 255))
    tile = big.resize((32, 32), Image.LANCZOS)
    f = smooth_fruit(112); f = f.crop(f.getbbox()); f = f.resize((24, 24 * f.height // f.width), Image.LANCZOS)
    tile.alpha_composite(f, ((32 - f.width) // 2, (32 - f.height) // 2 + 1))
    rgb = tile.convert("RGB")
    fixed = [(0xEE, 0xF1, 0xF4), (255, 255, 255), (0xC3, 0xCC, 0xD3), (0xDA, 0xE0, 0xE5), (126, 200, 72), (78, 150, 46), (96, 70, 40)]
    peel = [p for p in rgb.get_flattened_data() if p[0] > p[1] + 40]
    pq = Image.new("RGB", (len(peel), 1)); pq.putdata(peel)
    pp = pq.quantize(colors=8, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).getpalette()[:24]
    pal_img = Image.new("P", (1, 1))
    pal_img.putpalette(sum((list(c) for c in fixed), []) + pp + [0] * (768 - 3 * len(fixed) - 24))
    q = rgb.quantize(palette=pal_img, dither=Image.Dither.NONE)
    pal = q.getpalette()[:48]; pal += [0] * (48 - len(pal))
    px = list(q.get_flattened_data())
    rows = []
    for y in range(31, -1, -1):
        row = bytearray()
        for x in range(0, 32, 2): row.append((px[y * 32 + x] << 4) | px[y * 32 + x + 1])
        rows.append(bytes(row))
    pixels = b"".join(rows); header_size = 14 + 40 + 16 * 4
    bmp = b"BM" + struct.pack("<IHHI", header_size + len(pixels), 0, 0, header_size)
    bmp += struct.pack("<IiiHHIIiiII", 40, 32, 32, 1, 4, 0, len(pixels), 2835, 2835, 16, 16)
    for i in range(16):
        r, g, b = pal[i * 3:i * 3 + 3]; bmp += bytes([b, g, r, 0])
    with open(os.path.join(ROOT, "icon.bmp"), "wb") as fh: fh.write(bmp + pixels)
    return tile

def main():
    write_header()
    tile = write_icon_bmp()
    if os.path.isdir("/tmp"):
        tile.resize((128, 128), Image.NEAREST).save("/tmp/icon_preview.png")
    print("wrote source/logo_data.h, icon.bmp")

if __name__ == "__main__":
    main()
