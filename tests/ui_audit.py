#!/usr/bin/env python3
import sys
from collections import Counter
from PIL import Image

SIM = sys.argv[1] if len(sys.argv) > 1 else "/tmp/sim"
BOT = 196
COL_X, COL_W, TOP_KY = 8, 240, 157
issues = []

def load(n): return Image.open("%s/%s.ppm" % (SIM, n)).convert("RGB")
def bbox(im, x0, y0, x1, y1, dist=110):
    px = im.load()
    bg = Counter(px[x, y] for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)).most_common(1)[0][0]
    xs = []; ys = []
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            p = px[x, y]
            if abs(p[0] - bg[0]) + abs(p[1] - bg[1]) + abs(p[2] - bg[2]) > dist: xs.append(x); ys.append(y)
    return (min(xs), min(ys), max(xs), max(ys)) if xs else None
def in_box(im, name, x0, y0, x1, y1, dist=110, tol=1):
    b = bbox(im, x0, y0, x1, y1, dist)
    if not b: issues.append(name + ": nothing found"); return
    l, r = b[0] - x0, x1 - b[2]
    if abs(l - r) > tol: issues.append("%s: %d px left, %d px right" % (name, l, r))
def on_centre(im, name, cx, y0, y1, half=17, dist=90):
    b = bbox(im, cx - half, y0, cx + half, y1, dist)
    if not b: issues.append(name + ": nothing found"); return
    off = (b[0] + b[2]) / 2 - cx
    if abs(off) > 0.5: issues.append("%s: %+.1f px off its knob" % (name, off))
def col_cx(cols, i): return COL_X + (COL_W * (2 * i + 1) + cols) // (2 * cols)
def knob_row(im, name, cols, n, cy):
    for i in range(n):
        c = col_cx(cols, i)
        on_centre(im, "%s value %d" % (name, i), c, cy - 23, cy - 13)
        on_centre(im, "%s label %d" % (name, i), c, cy + 12, cy + 22)

im = load("01_rack")
in_box(im, "toolbar PAT", 3, 4, 23, 17, 200); in_box(im, "toolbar SNG", 26, 4, 46, 17, 200)
in_box(im, "toolbar tempo", 110, 4, 163, 17, 30)
knob_row(im, "sampler top", 5, 5, TOP_KY)
knob_row(load("03e2_synth_top"), "synth top", 7, 7, TOP_KY)
im = load("03e_synth_twist")
knob_row(im, "synth window row 1", 7, 7, BOT + 100); knob_row(im, "synth window row 2", 7, 7, BOT + 149)
knob_row(load("08_mixer"), "mixer master", 7, 7, TOP_KY)
knob_row(load("09_mixer_insert"), "mixer insert", 5, 5, TOP_KY)

if issues:
    print("UI AUDIT: %d issue(s)" % len(issues)); [print("  " + i) for i in issues]; sys.exit(1)
print("UI AUDIT OK")
