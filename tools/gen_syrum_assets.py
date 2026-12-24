import math, os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "source", "syrum", "assets.h")
MONT = "/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat[wght].ttf"

# name, file, size, variation, letter spacing, baseline and line height the layout was drawn for
JOST = os.path.join(HERE, "..", "assets", "fonts") + "/"
FONTS = [
    ("LBL",   JOST + "Inter-Bold.otf", 8.5, None, 0, 8, 10),
    ("SMALL", JOST + "Inter-SemiBold.otf", 9.5, None, 0, 9, 12),
    ("BODY",  JOST + "Inter-SemiBold.otf", 10.5, None, 0, 10, 13),
    ("TITLE", JOST + "Inter-Bold.otf", 13, None, 0, 12, 15),
    ("LOGO",  MONT,                  11, "Bold", 2, 0, 0),
]
CHARS = [chr(c) for c in range(32, 127)]


def render(path, size, var, track=0, base=0, line=0):
    f = ImageFont.truetype(path, size)
    if var:
        f.set_variation_by_name(var)
    asc, desc = f.getmetrics()
    glyphs, blob = [], bytearray()
    for ch in CHARS:
        adv = round(f.getlength(ch)) + track
        if ch == " ":
            adv += 1  # at these sizes "OSC A" read as "OSCA"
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
        glyphs.append((adv, x0, y0 - asc + base if base else y0, w, h, off))
    return (base, line, glyphs, blob) if base else (asc, asc + desc, glyphs, blob)


KS = 20
R_RING = 8.9
RING_W = 1.6
R_BODY = 6.6


def knob_maps():
    c = (KS - 1) / 2.0
    ring, body, ang, rad = [], [], [], []
    SS = 4
    for y in range(KS):
        for x in range(KS):
            rc = bc = 0
            for sy in range(SS):
                for sx in range(SS):
                    px = x + (sx + 0.5) / SS - 0.5 - c
                    py = y + (sy + 0.5) / SS - 0.5 - c
                    r = math.hypot(px, py)
                    if abs(r - R_RING) <= RING_W / 2: rc += 1
                    if r <= R_BODY: bc += 1
            ring.append(round(rc * 16 / (SS * SS)))
            px, py = x - c, y - c
            if bc:
                shade = 0.5 + 0.5 * (-(px * 0.6 + py * 0.8) / R_BODY)
                body.append((round(bc * 16 / (SS * SS)), max(0, min(7, round(shade * 7)))))
            else:
                body.append((0, 0))
            a = math.degrees(math.atan2(px, -py))
            ang.append(int(round((a % 360) * 1024 / 360)) & 1023)
            rad.append(min(255, int(round(math.hypot(px, py) * 16))))
    return ring, body, ang, rad


def carr(name, typ, vals, per=24):
    out = ["static const %s %s[%d] = {" % (typ, name, len(vals))]
    for i in range(0, len(vals), per):
        out.append("    " + ", ".join(str(v) for v in vals[i:i + per]) + ",")
    out.append("};")
    return out


def value_tables():
    o = []
    ms = [round(1.07523 ** v - 1.0) for v in range(128)]
    hz = [round(20.0 * 1.05592 ** v) for v in range(128)]
    rate = [round(0.05 * 1.04832 ** v * 100) for v in range(128)]
    dtm = [int(20.0 * 1.02896 ** v) for v in range(128)]
    o += carr("k_ms", "uint16_t", ms, 16)
    o += carr("k_cut_hz", "uint16_t", hz, 16)
    o += carr("k_rate_chz", "uint16_t", rate, 16)
    o += carr("k_dly_ms", "uint16_t", dtm, 16)
    o += carr("k_pan_l", "uint16_t", [round(math.cos((i / 128) * math.pi / 2) * 32767) for i in range(129)], 16)
    o += carr("k_pan_r", "uint16_t", [round(math.sin((i / 128) * math.pi / 2) * 32767) for i in range(129)], 16)
    o += carr("k_tanh4", "int16_t", [round(math.tanh(i / 64.0) * 32767) for i in range(257)], 16)
    o += carr("k_expn", "uint16_t", [round(math.exp(-i / 32.0) * 65535) for i in range(257)], 16)
    resp = []
    for t in range(5):
        for rq in range(16):
            k = 2.0 - 1.94 * (rq * 8 + 4) / 127.0
            for i in range(321):
                wr = 2.0 ** ((i - 160) / 16.0)
                re, im = 1 - wr * wr, k * wr
                den = re * re + im * im
                mag = [1 / math.sqrt(den), 1 / den, wr * wr / math.sqrt(den), k * wr / math.sqrt(den), abs(1 - wr * wr) / math.sqrt(den)][t]
                db = max(-30.0, min(18.0, 20 * math.log10(mag + 1e-6)))
                resp.append(int(round(db * 8)))
    o.append("static const int16_t k_fresp[5][16][321] = {")
    for t in range(5):
        o.append(" {")
        for rq in range(16):
            row = resp[(t * 16 + rq) * 321:(t * 16 + rq + 1) * 321]
            o.append("  { " + ", ".join(str(v) for v in row) + " },")
        o.append(" },")
    o.append("};")
    o.append("")
    return o


def main():
    out = ["#ifndef SYRUM_ASSETS_H", "#define SYRUM_ASSETS_H", "#include <stdint.h>", "#include \"fonts.h\"", ""]
    fd = ["#ifndef SYRUM_FONTS_H", "#define SYRUM_FONTS_H", "#include \"font_data.h\"", ""]
    for name, path, size, var, track, base, line in FONTS:
        asc, hgt, glyphs, blob = render(path, size, var, track, base, line)
        fd += carr("k_syr_%s_bits" % name.lower(), "uint8_t", list(blob), 32)
        fd.append("static const FGlyph k_syr_%s_g[%d] = {" % (name.lower(), len(glyphs)))
        for g in glyphs:
            fd.append("    { %d, %d, %d, %d, %d, %d }," % g)
        fd.append("};")
        fd.append("static const FFont SYR_FONT_%s = { %d, %d, k_syr_%s_g, k_syr_%s_bits };" % (name, asc, hgt, name.lower(), name.lower()))
        fd.append("")
    for name in ("SMALL", "BODY", "TITLE", "LBL", "LOGO"):
        fd.append("#define SF_%s (&SYR_FONT_%s)" % (name, name))
    fd.append("")
    fd.append("#endif")
    open(os.path.join(HERE, "..", "source", "syrum", "fonts.h"), "w").write("\n".join(fd) + "\n")

    ring, body, ang, rad = knob_maps()
    out.append("#define KNOB_S %d" % KS)
    out += carr("k_knob_ring", "uint8_t", ring)
    out += carr("k_knob_body", "uint8_t", [a | (s << 5) for a, s in body])
    out += carr("k_knob_ang", "uint16_t", ang)
    out += carr("k_knob_rad", "uint8_t", rad)
    out.append("")
    out.append("#endif")
    vals = ["#ifndef SYRUM_VALUES_H", "#define SYRUM_VALUES_H", "#include <stdint.h>", ""]
    vals += value_tables() + ["#endif"]
    open(os.path.join(HERE, "..", "source", "syrum", "values.h"), "w").write("\n".join(vals) + "\n")
    open(OUT, "w").write("\n".join(out) + "\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
