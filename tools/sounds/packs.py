#!/usr/bin/env python3
import os, re, sys, shutil, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import audio as A
import sf2 as SF

MAX_ZONES = 16
TARGET_RMS = 0.20
PEAK = 0.95


def safe(name, n=23):
    s = re.sub(r'[\\/:*?"<>|]', '', name).strip().rstrip('.')
    s = re.sub(r'\s+', ' ', s)
    return s[:n].strip()


def env_idx(ms):
    return int(max(0, min(127, round(10 * np.log2(max(ms, 1.0))))))


def unroll(z, minlen=256):
    ls, le = z['ls'], z['le']
    L = le - ls
    if L <= 0 or L >= minlen: return z
    k = int(np.ceil(minlen / L))
    x = z['x']
    y = np.concatenate([x[:le]] + [x[ls:le]] * (k - 1) + [x[ls:ls + 4]])
    z = dict(z); z['x'] = y; z['le'] = ls + k * L
    return z


def check_zone(y, ls, le, name):
    p = []
    pk = np.abs(y).max() or 1
    if pk < 0.02: return p
    if abs(y[0]) > 0.2 * pk: p.append('hard start')
    if le > ls:
        d = np.abs(np.diff(y[max(0, ls - 64):ls + 64]))
        typ = np.median(d) + 0.02 * pk
        jump = abs(y[ls] - y[le - 1])
        step = abs(y[le - 1] - y[le - 2]) + typ
        if jump > 3 * step: p.append('loop seam %.3f' % jump)
        first = abs(y[ls] - y[ls - 1]) if ls > 0 else 0
        if ls > 0 and first > 3 * (abs(y[ls - 1] - y[ls - 2]) + typ): p.append('loop entry %.3f' % first)
    else:
        if abs(y[-1]) > 0.01: p.append('ends at %.3f' % y[-1])
    return p


def write_pack(bankdir, name, group, zones, env, report):
    folder = safe(name)
    d = os.path.join(bankdir, folder)
    if os.path.isdir(d): shutil.rmtree(d)
    os.makedirs(d)
    mid = min(zones, key=lambda z: abs(z['root'] - 60))
    a0 = min(len(mid['x']) - 1, int(0.01 * mid['rate']))
    win = mid['x'][a0:a0 + int(0.5 * mid['rate'])]
    rms = float(np.sqrt(np.mean(win ** 2))) if len(win) else 0
    g = TARGET_RMS / (rms + 1e-6)
    pk = max(float(np.abs(z['x']).max()) for z in zones)
    if pk * g > PEAK: g = PEAK / pk
    lines = ['# file root lo hi loopStart loopEnd  (DS-FL %s: %s)' % (os.path.basename(bankdir), name)]
    total, probs = 0, []
    zones = [unroll(z) for z in zones]
    for i, z in enumerate(zones):
        fn = 'z%d.wav' % (i + 1)
        path = os.path.join(d, fn)
        total += A.write_adpcm(path, z['x'] * g, z['rate'])
        y = A.read_adpcm(path)
        probs += ['%s %s' % (fn, q) for q in check_zone(y, z['ls'], z['le'], name)]
        lines.append('%s %d %d %d %d %d' % (fn, z['root'], z['lo'], z['hi'], z['ls'], z['le']))
    open(os.path.join(d, 'zones.txt'), 'w').write('\n'.join(lines) + '\n')
    report.append('%-24s %-7s %2d zones %5d KB %s' % (folder, group, len(zones), total // 1024, ', '.join(probs) or 'clean'))
    return '%s|%s|%d|%d|%d|%d|%d' % (folder, group[:7], env[0], env[1], env[2], env[3], env[4]), total, probs


def write_bank(bankdir, lines, title):
    open(os.path.join(bankdir, 'bank.txt'), 'w').write(
        '# DS-FL bank: %s\n# folder|group|attack|decay|sustain|release|tone\n' % title + '\n'.join(lines) + '\n')


def conform(x, rate, cents, ls, le, looped, maxlen):
    r_eff = rate * 2.0 ** (cents / 1200.0)
    if looped:
        L = le - ls
        if r_eff <= 33000:
            y = np.concatenate([x[:le], x[ls:ls + 4]])
            return y, int(round(r_eff)), ls, le
        N = max(8, int(round(L * 32000.0 / r_eff)))
        R = int(round(N * r_eff / L))
        ratio = R / r_eff
        reps = max(3, int(np.ceil(4096 / L)))
        ext = np.concatenate([x[:le]] + [x[ls:le]] * reps)
        from scipy.signal import resample
        y = resample(ext, int(round(len(ext) * ratio)))
        a = int(np.ceil((ls + 64) * ratio))
        y = np.concatenate([y[:a + N], y[a:a + 4]])
        f = min(32, a)
        if f > 1: y[:f] *= np.linspace(0, 1, f)
        return y, R, a, a + N
    y = x
    if r_eff > 33000:
        y = A.resample(x, int(round(rate)), 32000)
        r_eff = 32000 * 2.0 ** (cents / 1200.0)
    n = min(len(y), int(maxlen * r_eff))
    y = y[:n].copy()
    if n < len(x): y = A.fade(y, 0, 0.3, sr=int(r_eff))
    else:          y = A.fade(y, 0, 0.004, sr=int(r_eff))
    return y, int(round(r_eff)), 0, 0


def _est_bytes(sf, z, maxlen):
    h = sf.shdr[z[53]]
    r = min(h['rate'], 32000) / h['rate']
    n = h['end'] - h['start']
    if (z.get(54, 0) & 1) and h['le'] > h['ls']:
        a = h['ls'] - h['start']
        n = (h['le'] - h['ls'] + 0.01 * h['rate']) if a > 2.0 * h['rate'] and h['le'] - h['ls'] > h['rate'] else h['le'] - h['start']
    else:
        n = min(n, maxlen * h['rate'])
    return 2 * n * r


def sf2_preset_zones(sf, zones, maxlen=6.0, stereo_mix=True, ram_cap=1.5e6):
    vz = [z for z in zones if z[44][0] <= 100 <= z[44][1]] or zones
    cand = []
    for z in vz:
        h = sf.shdr[z[53]]
        if h['type'] & 2 and any(sf.shdr[q[53]]['type'] & 4 and q[43] == z[43] for q in vz):
            continue
        partner = None
        if stereo_mix and h['type'] & 4:
            for q in vz:
                hq = sf.shdr[q[53]]
                if hq['type'] & 2 and q[43] == z[43] and q is not z:
                    partner = q; break
        cand.append((z, partner))
    def root_of(z):
        r = z.get(58, -1)
        return r if 0 <= r <= 127 else sf.shdr[z[53]]['pitch']
    owner = []
    for k in range(128):
        hit = [i for i, (z, _) in enumerate(cand) if z[43][0] <= k <= z[43][1]]
        owner.append(hit[0] if hit else min(range(len(cand)), key=lambda i: abs(root_of(cand[i][0]) - k)))
    runs = []
    for k in range(128):
        if runs and runs[-1][0] == owner[k]: runs[-1][2] = k
        else: runs.append([owner[k], k, k])
    while len(runs) > MAX_ZONES:
        i = min(range(len(runs) - 1), key=lambda i: runs[i + 1][2] - runs[i][1])
        a, b = runs[i], runs[i + 1]
        mid = (a[1] + b[2]) / 2
        keep = a if abs(root_of(cand[a[0]][0]) - mid) <= abs(root_of(cand[b[0]][0]) - mid) else b
        runs[i:i + 2] = [[keep[0], a[1], b[2]]]
    while len(runs) > 4 and sum(_est_bytes(sf, cand[i][0], maxlen) for i in set(r[0] for r in runs)) > ram_cap:
        i = min(range(len(runs) - 1), key=lambda i: runs[i + 1][2] - runs[i][1])
        a, b = runs[i], runs[i + 1]
        mid = (a[1] + b[2]) / 2
        keep = a if abs(root_of(cand[a[0]][0]) - mid) <= abs(root_of(cand[b[0]][0]) - mid) else b
        runs[i:i + 2] = [[keep[0], a[1], b[2]]]
    out, cache = [], {}
    for ci, lo, hi in runs:
        z, partner = cand[ci]
        if ci not in cache:
            x, rate, root, cents, ls, le, looped = sf.sample(z)
            if partner is not None:
                x2, r2, _, _, ls2, le2, lp2 = sf.sample(partner)
                if len(x2) == len(x) and r2 == rate: x = (x + x2) * 0.5
            if looped and ls > 2.0 * rate and le - ls > 1.0 * rate:
                pre = int(0.01 * rate)
                x = x[ls - pre:le + 8].copy(); x[:pre] *= np.linspace(0, 1, pre)
                le, ls = le - ls + pre, pre
            semis = int(round(cents / 100.0)); root -= semis; cents -= semis * 100
            att = 10 ** (-max(0, z.get(48, 0)) / 200.0 * 0.4)
            x = x * att
            k = int(0.001 * rate) + 1
            if len(x) and abs(x[0]) > 0.02:
                if looped and ls <= k:
                    L = le - ls
                    pre = x[ls + (np.arange(-k, 0) % L)] * np.linspace(0, 1, k, endpoint=False)
                    x = np.concatenate([pre, x]); ls += k; le += k
                else:
                    x = A.fade(x, 0.001, 0, sr=rate)
            y, R, ls2, le2 = conform(x, rate, cents, ls, le, looped, maxlen)
            if le2 > ls2: y = heal_seam(y, ls2, le2)
            cache[ci] = dict(x=y, rate=R, root=int(root), ls=ls2, le=le2)
        c = dict(cache[ci]); c['lo'], c['hi'] = lo, hi
        out.append(c)
    return out


def heal_seam(y, ls, le):
    if le - ls < 64 or ls < 16: return y
    j = np.abs(np.diff(np.concatenate([y[le - 8:le], y[ls:ls + 8]]), 2)).max()
    ref = np.percentile(np.abs(np.diff(y[ls:le], 2)), 99.5) + 1e-6
    if j <= 2.0 * ref: return y
    xf = int(min(ls, (le - ls) // 3, 4096))
    t = (np.arange(xf) + 1) / xf
    y = y.copy()
    y[le - xf:le] = y[le - xf:le] * np.cos(t * np.pi / 2) + y[ls - xf:ls] * np.sin(t * np.pi / 2)
    y[le:le + 4] = y[ls:ls + 4]
    return y


def sf2_env(z, looped):
    atk = env_idx(SF.tc_ms(z.get(34, -12000)))
    dec = env_idx(SF.tc_ms(z.get(36, -12000)) * 0.6)
    sus_cb = max(0, min(1000, z.get(37, 0)))
    sus = int(round(127 * 10 ** (-sus_cb / 200.0)))
    if not looped: sus, dec = 127, 127
    if dec < 20: dec = 20
    rel = max(env_idx(SF.tc_ms(z.get(38, -12000))), 45 if looped else 70)
    return (atk, dec, sus, rel, 127)


def sf2_bank(path, bankdir, pick=None, name_fn=None, group_fn=None, report=None, maxlen=6.0, ram_cap=1.5e6, one_loop_rule=False):
    sf = SF.SF2(path)
    lines, total = [], 0
    for name, bank, prog, zones in sf.presets():
        if not zones: continue
        if pick and not pick(name, bank, prog): continue
        dz = sf2_preset_zones(sf, zones, maxlen, ram_cap=ram_cap)
        mz = min(zones, key=lambda z: abs(((z[43][0] + z[43][1]) // 2) - 60))
        nl = sum(1 for z in dz if z['le'] > z['ls'])
        if one_loop_rule and 0 < nl < len(dz):
            for z in dz: z['ls'] = z['le'] = 0
        looped = any(z['le'] > z['ls'] for z in dz)
        nm = name_fn(name, bank, prog) if name_fn else name
        grp = group_fn(name, bank, prog) if group_fn else 'Keys'
        line, sz, _ = write_pack(bankdir, nm, grp, dz, sf2_env(mz, looped), report)
        lines.append(line); total += sz
    return lines, total
