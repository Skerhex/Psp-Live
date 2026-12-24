import math, os
from PIL import Image, ImageDraw, ImageFont, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

ORANGE = (247, 148, 29)
ORANGE_DK = (214, 104, 18)
RIND_HI = (255, 190, 92)
PITH = (255, 238, 205)
SEG_A = (255, 168, 52)
SEG_B = (255, 186, 74)
LEAF = (126, 200, 72)
LEAF_DK = (78, 150, 46)
STEM = (96, 70, 40)


def fruit(size):
    S = size * 4
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    cx, cy = S * 0.48, S * 0.58
    rx, ry = S * 0.39, S * 0.35

    sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(sh).ellipse([cx - rx + S * 0.02, cy - ry + S * 0.05, cx + rx + S * 0.02, cy + ry + S * 0.05], fill=(0, 0, 0, 120))
    im = Image.alpha_composite(im, sh.filter(ImageFilter.GaussianBlur(S * 0.03)))

    body = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    px = body.load()
    lx, ly = cx - rx * 0.35, cy - ry * 0.45
    for y in range(int(cy - ry) - 2, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 2, int(cx + rx) + 2):
            dx, dy = (x - cx) / rx, (y - cy) / ry
            d = dx * dx + dy * dy
            dimple = 0.10 * math.exp(-((dx * 3.2) ** 2)) if dy < 0 else 0.0
            if d > 1.0 - dimple * (1 + dy):
                continue
            l = math.hypot((x - lx) / rx, (y - ly) / ry)
            t = min(1.0, l / 1.45)
            col = [int(RIND_HI[i] + (ORANGE_DK[i] - RIND_HI[i]) * t ** 1.3) for i in range(3)]
            px[x, y] = tuple(col) + (255,)
    im = Image.alpha_composite(im, body)
    d = ImageDraw.Draw(im)

    import random
    rnd = random.Random(7)
    for _ in range(0):
        a = rnd.random() * 2 * math.pi
        r = math.sqrt(rnd.random()) * 0.9
        x, y = cx + math.cos(a) * rx * r, cy + math.sin(a) * ry * r
        d.ellipse([x - S * 0.004, y - S * 0.004, x + S * 0.004, y + S * 0.004], fill=(226, 120, 26, 45))

    gl = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(gl).ellipse([cx - rx * 0.62, cy - ry * 0.78, cx - rx * 0.12, cy - ry * 0.38], fill=(255, 255, 255, 120))
    im = Image.alpha_composite(im, gl.filter(ImageFilter.GaussianBlur(S * 0.02)))
    d = ImageDraw.Draw(im)

    sx, sy = cx + rx * 0.02, cy - ry * 0.93
    d.line([(sx, sy + S * 0.02), (sx + S * 0.03, sy - S * 0.07)], fill=STEM, width=int(S * 0.035))

    def leaf(bx, by, ang, ln, wd, col, vein):
        pts = []
        for t in range(31):
            u = t / 30
            pts.append((u * ln, -math.sin(math.pi * u) ** 0.9 * wd))
        for t in range(30, -1, -1):
            u = t / 30
            pts.append((u * ln, math.sin(math.pi * u) ** 1.1 * wd * 0.8))
        ca, sa = math.cos(ang), math.sin(ang)
        d.polygon([(bx + x * ca - y * sa, by + x * sa + y * ca) for x, y in pts], fill=col)
        d.line([(bx, by), (bx + ln * 0.85 * ca, by + ln * 0.85 * sa)], fill=vein, width=max(1, int(S * 0.008)))

    leaf(sx + S * 0.03, sy - S * 0.05, math.radians(-20), S * 0.30, S * 0.085, LEAF, LEAF_DK)
    return im.resize((size, size), Image.LANCZOS)


FONTS = os.environ.get("INTER_DIR", "/usr/share/fonts/opentype/inter")
W, H = 256, 192
BG, LINE = (0xEE, 0xF1, 0xF4), None
WII_BLUE = (0x34, 0xBE, 0xED)
INK, INK_SOFT, INK_DIM = (0x3C, 0x46, 0x4D), (0x7D, 0x88, 0x91), (0x6F, 0x7A, 0x83)
K = 4

PX, PY, PW, PH, PR = 14, 10, 228, 152, 12
FRUIT = 66
FRUIT_X, FRUIT_Y = 128 - FRUIT // 2, PY + 10
BTN_W, BTN_H, BTN_GAP, BTN_Y = 100, 34, 16, 79
ROW_X, ROW_Y, ROW_W, ROW_H = 8, BTN_Y - 6, 240, BTN_H + 12


def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


LINE = mix(BG, (0x96, 0xA5, 0xB4), 2 / 16)


def font(w, px):
    return ImageFont.truetype(os.path.join(FONTS, "Inter-%s.otf" % w), px)


def pinstripes(w, h, y0=0):
    im = Image.new("RGB", (w, h), BG)
    d = ImageDraw.Draw(im)
    for y in range(h):
        if (y + y0) % 4 == 0:
            d.line([(0, y), (w, y)], fill=LINE)
    return im


def text_c(im, cx, y, t, f, col):
    d = ImageDraw.Draw(im)
    l, tp, r, b = d.textbbox((0, 0), t, font=f)
    d.text((cx - (l + r) / 2, y - tp), t, font=f, fill=col)


def rrect(d, box, r, fill):
    d.rounded_rectangle(box, radius=r, fill=fill)


def top_screen():
    im = pinstripes(W, H)
    big = Image.new("RGBA", (W * K, H * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    s = lambda v: v * K
    rrect(d, [s(PX), s(PY + 3), s(PX + PW), s(PY + PH + 3)], s(PR), (0xDC, 0xE2, 0xE7, 255))
    rrect(d, [s(PX), s(PY), s(PX + PW), s(PY + PH)], s(PR), (0xC3, 0xCC, 0xD3, 255))
    rrect(d, [s(PX) + 4, s(PY) + 4, s(PX + PW) - 4, s(PY + PH) - 4], s(PR) - 4, (255, 255, 255, 255))
    im.paste(big.resize((W, H), Image.LANCZOS), (0, 0), big.resize((W, H), Image.LANCZOS))
    bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
    px = im.load()
    for dy in range(70):
        y = PY + 1 + dy
        t = 0.17 * (1 - dy / 70) ** 1.3
        for x in range(PX + 1, PX + PW):
            if px[x, y] != (255, 255, 255):
                continue
            thr = (bayer[y & 3][x & 3] + 0.5) / 16
            c = []
            for i in range(3):
                v = (255 + (WII_BLUE[i] - 255) * t) / 8.0
                lo = int(v)
                c.append(min(255, (lo + (1 if v - lo > thr else 0)) * 8 + 4))
            px[x, y] = tuple(c)
    text_c(im, 128, PY + 86, "PSP-FL", font("Bold", 30), INK)
    text_c(im, 128, PY + 122, "make beats on your PSP", font("Medium", 11), INK_SOFT)
    text_c(im, 128, PY + PH + 10, "by @skerhex", font("Medium", 10), INK_DIM)
    return im


def fruit_sprite():
    f = fruit(FRUIT)
    return f


def note(kind, col):
    pair = kind in (1, 3)
    uw, uh = (30, 32) if pair else (20, 32)
    ph = 16 if kind < 2 else 11
    pw = max(4, round(ph * uw / uh))
    S = 16
    big = Image.new("L", (uw * S, uh * S), 0)
    d = ImageDraw.Draw(big)
    def e(x, y, rx, ry): d.ellipse([(x - rx) * S, (y - ry) * S, (x + rx) * S, (y + ry) * S], fill=255)
    def r(x0, y0, x1, y1): d.rectangle([x0 * S, y0 * S, x1 * S, y1 * S], fill=255)
    if not pair:
        e(7, 26, 5.5, 4.2); r(10.3, 3, 12.6, 25.5)
        d.polygon([(10.3 * S, 2.5 * S), (19 * S, 7.5 * S), (19 * S, 12.5 * S), (12.6 * S, 9 * S)], fill=255)
    else:
        e(6.5, 26, 5.2, 4); e(22.5, 23, 5.2, 4)
        r(9.4, 6.5, 11.6, 25.5); r(25.4, 3.5, 27.6, 22.5)
        d.polygon([(9.4 * S, 6.5 * S), (27.6 * S, 2 * S), (27.6 * S, 7.5 * S), (9.4 * S, 12 * S)], fill=255)
    return big.resize((pw, ph), Image.LANCZOS), col


NOTES = [note(0, WII_BLUE), note(1, (0x9E, 0xD9, 0xF0)), note(2, (0xF7, 0xA0, 0x40)), note(3, WII_BLUE)]


def pill(d, x, y, w, h, label, on, f):
    s = lambda v: v * K
    if on:
        rrect(d, [s(x - 3), s(y - 3), s(x + w + 3), s(y + h + 3)], s(h / 2 + 3), mix(BG, WII_BLUE, 4 / 16) + (255,))
        rrect(d, [s(x), s(y), s(x + w), s(y + h)], s(h / 2), WII_BLUE + (255,))
        rrect(d, [s(x + 2), s(y + 2), s(x + w - 2), s(y + h - 2)], s(h / 2 - 2), (255, 255, 255, 255))
    else:
        rrect(d, [s(x), s(y), s(x + w), s(y + h)], s(h / 2), (0xB9, 0xC3, 0xCB, 255))
        rrect(d, [s(x + 1), s(y + 1), s(x + w - 1), s(y + h - 1)], s(h / 2 - 1), (255, 255, 255, 255))


def bottom_row(focus):
    im = pinstripes(ROW_W, ROW_H, ROW_Y)
    if focus < 0:
        text_c(im, ROW_W / 2, 12, "Loading instruments...", font("Medium", 12), INK_SOFT)
        d = ImageDraw.Draw(im)
        return im
    big = Image.new("RGBA", (ROW_W * K, ROW_H * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    x0 = ROW_W // 2 - BTN_GAP // 2 - BTN_W
    x1 = ROW_W // 2 + BTN_GAP // 2
    pill(d, x0, 6, BTN_W, BTN_H, "Settings", focus == 0, None)
    pill(d, x1, 6, BTN_W, BTN_H, "Start", focus == 1, None)
    sm = big.resize((ROW_W, ROW_H), Image.LANCZOS)
    im.paste(sm, (0, 0), sm)
    f = font("SemiBold", 13)
    d = ImageDraw.Draw(im)
    cap = d.textbbox((0, 0), "S", font=f, anchor="ls")[1]
    base = 6 + BTN_H / 2 - cap / 2
    for x, t in ((x0, "Settings"), (x1, "Start")):
        l, _, r, _ = d.textbbox((0, 0), t, font=f, anchor="ls")
        d.text((x + BTN_W / 2 - (l + r) / 2, base), t, font=f, fill=INK, anchor="ls")
    return im


def rgb555(c):
    r, g, b = c[:3]
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10) | 0x8000


def dump(fh, name, vals, per=16, fmt="0x%04X"):
    fh.write("static const %s %s[%d] = {\n" % ("uint16_t" if fmt == "0x%04X" else "uint8_t", name, len(vals)))
    for i in range(0, len(vals), per):
        fh.write("    " + ", ".join(fmt % v for v in vals[i:i + per]) + ",\n")
    fh.write("};\n")


def main():
    top = top_screen()
    fr = fruit_sprite()
    rows = [bottom_row(0), bottom_row(1), bottom_row(-1)]
    out = os.path.join(ROOT, "source", "splash_ds.h")
    with open(out, "w") as fh:
        fh.write("#ifndef SPLASH_DS_H\n#define SPLASH_DS_H\n#include <stdint.h>\n\n")
        for k, v in dict(SPL_PX=PX, SPL_PY=PY, SPL_PW=PW, SPL_PH=PH, SPL_FRUIT=FRUIT, SPL_FRUIT_X=FRUIT_X, SPL_FRUIT_Y=FRUIT_Y,
                         SPL_BTN_W=BTN_W, SPL_BTN_H=BTN_H, SPL_BTN_GAP=BTN_GAP, SPL_BTN_Y=BTN_Y,
                         SPL_ROW_X=ROW_X, SPL_ROW_Y=ROW_Y, SPL_ROW_W=ROW_W, SPL_ROW_H=ROW_H).items():
            fh.write("#define %-14s %d\n" % (k, v))
        fh.write("#define SPL_BG_RGB     0x%06X\n#define SPL_LINE_RGB   0x%06X\n\n" % (
            BG[0] << 16 | BG[1] << 8 | BG[2], LINE[0] << 16 | LINE[1] << 8 | LINE[2]))
        dump(fh, "k_splTop", [rgb555(top.getpixel((x, y))) for y in range(H) for x in range(W)])
        dump(fh, "k_splFruit", [rgb555(fr.getpixel((x, y))) for y in range(FRUIT) for x in range(FRUIT)])
        dump(fh, "k_splFruitA", [(fr.getpixel((x, y))[3] * 16 + 127) // 255 for y in range(FRUIT) for x in range(FRUIT)], 32, "%d")
        for i, (a, col) in enumerate(NOTES):
            fh.write("#define SPL_NOTE%d_W %d\n#define SPL_NOTE%d_H %d\n#define SPL_NOTE%d_RGB 0x%06X\n" % (
                i, a.width, i, a.height, i, col[0] << 16 | col[1] << 8 | col[2]))
            dump(fh, "k_splNote%d" % i, [(a.getpixel((x, y)) * 16 + 127) // 255 for y in range(a.height) for x in range(a.width)], 32, "%d")
        for name, im in zip(("k_splRowSettings", "k_splRowStart", "k_splRowLoading"), rows):
            dump(fh, name, [rgb555(im.getpixel((x, y))) for y in range(ROW_H) for x in range(ROW_W)])
        fh.write("\n#endif\n")
    prev = Image.new("RGB", (W, H * 2 + 4), (0, 0, 0))
    t = top.copy(); t.paste(fr, (FRUIT_X, FRUIT_Y), fr); prev.paste(t, (0, 0))
    b = pinstripes(W, H); b.paste(rows[1], (ROW_X, ROW_Y)); prev.paste(b, (0, H + 4))
    prev.resize((W * 2, (H * 2 + 4) * 2), Image.NEAREST).save(os.environ.get("SPLASH_PREVIEW", "/tmp/splash_ds_preview.png"))
    print("wrote", out)


if __name__ == "__main__":
    main()
