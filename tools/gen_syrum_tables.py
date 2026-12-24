import os
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "source", "syrum", "tables_data.h")
N = 4096
H = 127
NF = 8
t = np.arange(N) / N


def spec_to_wave(amp, ph):
    x = np.zeros(N)
    for h in range(1, H + 1):
        if amp[h]:
            x += amp[h] * np.sin(2 * np.pi * h * t + ph[h])
    return x


def harm(x):
    X = np.fft.rfft(x)
    re = 2 * X.real[1:H + 1] / N
    im = -2 * X.imag[1:H + 1] / N
    y = np.zeros(N)
    for h in range(H):
        y += re[h] * np.cos(2 * np.pi * (h + 1) * t) + im[h] * np.sin(2 * np.pi * (h + 1) * t)
    pk = np.abs(y).max() or 1
    return re / pk, im / pk


def saw():  return 2 * ((t + 0.5) % 1.0) - 1
def sq():   return np.where(t < 0.5, 1.0, -1.0)
def tri():  return 1 - 4 * np.abs(((t + 0.25) % 1.0) - 0.5)
def sine(): return np.sin(2 * np.pi * t)
def pulse(w): return np.where(t < w, 1.0, -1.0) - (2 * w - 1)


def basic():
    s, tr, sw, sqr = sine(), tri(), saw(), sq()
    return [s, 0.5 * s + 0.5 * tr, tr, 0.5 * tr + 0.5 * sw, sw, 0.5 * sw + 0.5 * sqr, sqr, pulse(0.25)]


def pwm():
    return [pulse(w) for w in np.linspace(0.5, 0.06, NF)]


VOW = {"a": (730, 1090, 2440), "e": (530, 1840, 2480), "i": (270, 2290, 3010),
       "o": (570, 840, 2410), "u": (300, 870, 2240)}


def formant():
    f0 = 130.0
    seq = ["a", ("a", "e"), "e", "i", ("i", "o"), "o", "u", ("u", "a")]
    out = []
    rng = np.random.default_rng(7)
    ph = rng.uniform(0, 2 * np.pi, H + 1) * 0.15
    for v in seq:
        fs = np.array(VOW[v]) if isinstance(v, str) else 0.5 * (np.array(VOW[v[0]]) + np.array(VOW[v[1]]))
        amp = np.zeros(H + 1)
        for h in range(1, H + 1):
            f = f0 * h
            g = 0.04
            for k, F in enumerate(fs):
                bw = 70 + 40 * k
                g += [1.0, 0.6, 0.35][k] * np.exp(-0.5 * ((f - F) / bw) ** 2)
            amp[h] = g / h ** 0.35
        out.append(spec_to_wave(amp, ph))
    return out


def sweep():
    out = []
    for k in range(NF):
        c = 2 ** (k * 0.82)
        amp = np.zeros(H + 1)
        ph = np.zeros(H + 1)
        for h in range(1, H + 1):
            amp[h] = (1.0 / h ** 0.8) * (0.35 + 5 * np.exp(-0.5 * ((np.log2(h) - np.log2(c)) / 0.28) ** 2))
        out.append(spec_to_wave(amp, ph))
    return out


def bell():
    out = []
    parts = [1, 2, 3, 5, 7, 9, 12, 15, 19, 24, 31, 40]
    for k in range(NF):
        amp = np.zeros(H + 1)
        ph = np.zeros(H + 1)
        for i, p in enumerate(parts):
            if p <= H:
                amp[p] = (1.0 / (1 + i)) * (1.0 if i < 2 else min(1.0, k / 3.0 + 0.15)) * (0.92 ** (i * (7 - k) / 3))
        hi = 8 + 6 * k
        for h in range(hi, min(H, hi + 6) + 1):
            amp[h] += 0.12 * k / NF
        out.append(spec_to_wave(amp, ph))
    return out


def monster():
    rng = np.random.default_rng(1337)
    anchors = [rng.uniform(0, 1, H + 1) for _ in range(3)]
    phs = [rng.uniform(0, 2 * np.pi, H + 1) for _ in range(3)]
    out = []
    for k in range(NF):
        u = k / (NF - 1) * 2
        i = min(1, int(u)); f = u - i
        a = (1 - f) * anchors[i] + f * anchors[i + 1]
        p = (1 - f) * phs[i] + f * phs[i + 1]
        h = np.arange(H + 1)
        amp = a / np.maximum(h, 1) ** (0.9 - 0.05 * k)
        amp[0] = 0
        amp[1] = 1.0
        out.append(spec_to_wave(amp, p))
    return out


def sync():
    return [2 * ((t * r) % 1.0) - 1 for r in np.linspace(1.0, 4.9, NF)]


def fold():
    return [np.sin(g * np.sin(2 * np.pi * t)) for g in np.linspace(1.0, 9.0, NF)]


def bitstep():
    out = []
    for steps in [32, 16, 11, 8, 6, 5, 4, 3]:
        s = np.sin(2 * np.pi * t)
        out.append(np.round(s * steps / 2) / (steps / 2))
    return out


def chip():
    def steps(x, n): return np.round(x * n / 2) / (n / 2)
    sw = saw()
    return [steps(sw, 32), steps(sw, 16), steps(sw, 8), steps(sw, 4), sq(), pulse(0.25), pulse(0.125),
            steps(tri(), 16)]


TABLES = [("Basic Shapes", basic), ("PWM", pwm), ("Formant", formant), ("Sweep", sweep),
          ("Glass Bell", bell), ("Monster", monster), ("Sync", sync), ("Fold", fold), ("Bitstep", bitstep), ("8-Bit", chip)]


def main():
    lines = ["#ifndef SYRUM_TABLES_DATA_H", "#define SYRUM_TABLES_DATA_H", "#include <stdint.h>",
             "#define STOCK_TABLES %d" % len(TABLES), ""]
    lines.append("static const char *const k_table_names[STOCK_TABLES] = { %s };" % ", ".join('"%s"' % n for n, _ in TABLES))
    lines.append("static const int16_t k_tables[STOCK_TABLES][8][2][127] = {")
    for name, fn in TABLES:
        frames = fn()
        assert len(frames) == NF
        lines.append("  {")
        for x in frames:
            re, im = harm(np.asarray(x, dtype=float))
            q = lambda a: ", ".join(str(int(round(v * 16384))) for v in a)
            lines.append("    { { %s },\n      { %s } }," % (q(re), q(im)))
        lines.append("  },")
    lines.append("};")
    lines.append("#endif")
    open(OUT, "w").write("\n".join(lines) + "\n")
    print("wrote", OUT, os.path.getsize(OUT))


if __name__ == "__main__":
    main()
