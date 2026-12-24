#!/usr/bin/env python3
import struct, numpy as np

GEN = dict(startAddrsOffset=0, endAddrsOffset=1, startloopAddrsOffset=2, endloopAddrsOffset=3,
           startAddrsCoarseOffset=4, initialFilterFc=8, endAddrsCoarseOffset=12, pan=17,
           delayVolEnv=33, attackVolEnv=34, holdVolEnv=35, decayVolEnv=36, sustainVolEnv=37, releaseVolEnv=38,
           instrument=41, keyRange=43, velRange=44, startloopAddrsCoarseOffset=45, initialAttenuation=48,
           endloopAddrsCoarseOffset=50, coarseTune=51, fineTune=52, sampleID=53, sampleModes=54,
           exclusiveClass=57, overridingRootKey=58)
ADDITIVE = {33, 34, 35, 36, 37, 38, 48, 51, 52, 8, 17}
ENV_DEFAULT = {33: -12000, 34: -12000, 35: -12000, 36: -12000, 37: 0, 38: -12000}


def _chunks(b, off, end):
    while off + 8 <= end:
        cid = b[off:off + 4].decode('latin1'); n = struct.unpack_from('<I', b, off + 4)[0]
        yield cid, off + 8, n
        off += 8 + n + (n & 1)


def _cstr(raw):
    return raw.split(b'\0')[0].decode('latin1', 'replace').strip()


class SF2:
    def __init__(self, path):
        b = open(path, 'rb').read()
        assert b[:4] == b'RIFF' and b[8:12] == b'sfbk', 'not a SoundFont'
        self.smpl = None; pd = {}
        for cid, off, n in _chunks(b, 12, len(b)):
            if cid != 'LIST': continue
            kind = b[off:off + 4]
            for c2, o2, n2 in _chunks(b, off + 4, off + n):
                if kind == b'sdta' and c2 == 'smpl':
                    self.smpl = np.frombuffer(b, '<i2', n2 // 2, o2).astype(np.float32) / 32768.0
                elif kind == b'pdta':
                    pd[c2] = b[o2:o2 + n2]
        self.phdr = [(_cstr(r[:20]),) + struct.unpack('<HHH', r[20:26]) for r in self._recs(pd['phdr'], 38)]
        self.pbag = [struct.unpack('<HH', r) for r in self._recs(pd['pbag'], 4)]
        self.pgen = [struct.unpack('<Hh', r) for r in self._recs(pd['pgen'], 4)]
        self.inst = [(_cstr(r[:20]), struct.unpack('<H', r[20:22])[0]) for r in self._recs(pd['inst'], 22)]
        self.ibag = [struct.unpack('<HH', r) for r in self._recs(pd['ibag'], 4)]
        self.igen = [struct.unpack('<Hh', r) for r in self._recs(pd['igen'], 4)]
        self.shdr = []
        for r in self._recs(pd['shdr'], 46):
            nm = _cstr(r[:20]); s, e, ls, le, rate = struct.unpack('<IIIII', r[20:40])
            op, pc = struct.unpack('<Bb', r[40:42]); link, typ = struct.unpack('<HH', r[42:46])
            self.shdr.append(dict(name=nm, start=s, end=e, ls=ls, le=le, rate=rate, pitch=op, corr=pc, link=link, type=typ))

    @staticmethod
    def _recs(raw, size):
        return [raw[i:i + size] for i in range(0, len(raw) - size + 1, size)]

    def _zones(self, bags, gens, a, b, term):
        out = []
        for i in range(a, b):
            g0, g1 = bags[i][0], bags[i + 1][0]
            d = {}
            for gi in range(g0, g1):
                op, amt = gens[gi]
                if op in (43, 44):
                    lo, hi = amt & 0xFF, (amt >> 8) & 0xFF
                    d[op] = (lo, hi)
                else:
                    d[op] = amt
            out.append(d)
        glob = {}
        if out and term not in out[0]:
            glob = out.pop(0)
        return glob, [z for z in out if term in z]

    def presets(self):
        res = []
        for pi in range(len(self.phdr) - 1):
            name, prog, bank, bag0 = self.phdr[pi]
            bag1 = self.phdr[pi + 1][3]
            pglob, pzones = self._zones(self.pbag, self.pgen, bag0, bag1, 41)
            zones = []
            for pz in pzones:
                pg = dict(pglob); pg.update(pz)
                ii = pg[41]
                if ii >= len(self.inst) - 1: continue
                ib0, ib1 = self.inst[ii][1], self.inst[ii + 1][1]
                iglob, izones = self._zones(self.ibag, self.igen, ib0, ib1, 53)
                for iz in izones:
                    g = dict(iglob); g.update(iz)
                    for op, v in pg.items():
                        if op in ADDITIVE: g[op] = g.get(op, ENV_DEFAULT.get(op, 0)) + v
                    kr = _isect(g.get(43, (0, 127)), pg.get(43, (0, 127)))
                    vr = _isect(g.get(44, (0, 127)), pg.get(44, (0, 127)))
                    if kr is None or vr is None: continue
                    g[43], g[44] = kr, vr
                    if g[53] >= len(self.shdr) - 1: continue
                    zones.append(g)
            res.append((name, bank, prog, zones))
        return res

    def sample(self, z):
        h = self.shdr[z[53]]
        s = h['start'] + z.get(0, 0) + 32768 * z.get(4, 0)
        e = h['end'] + z.get(1, 0) + 32768 * z.get(12, 0)
        ls = h['ls'] + z.get(2, 0) + 32768 * z.get(45, 0)
        le = h['le'] + z.get(3, 0) + 32768 * z.get(50, 0)
        x = self.smpl[s:e].copy()
        root = z.get(58, -1)
        if root < 0 or root > 127: root = h['pitch'] if h['pitch'] <= 127 else 60
        cents = h['corr'] + z.get(52, 0) + 100 * z.get(51, 0)
        looped = (z.get(54, 0) & 1) == 1 and s <= ls < le <= e and le - ls >= 8
        return x, h['rate'], root, cents, ls - s, le - s, looped


def _isect(a, b):
    lo, hi = max(a[0], b[0]), min(a[1], b[1])
    return (lo, hi) if lo <= hi else None


def tc_ms(tc):
    return 1000.0 * 2.0 ** (tc / 1200.0)
