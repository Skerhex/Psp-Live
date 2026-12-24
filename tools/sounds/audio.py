import subprocess, struct, numpy as np

SR = 32000
NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']

def load(path, sr=SR):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 'f32le', '-ac', '2',
                          '-af', 'aresample=%d:resampler=soxr:precision=28' % sr, '-'],
                         capture_output=True).stdout
    if not raw:
        raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 'f32le', '-ac', '2', '-ar', str(sr), '-'],
                             capture_output=True).stdout
    x = np.frombuffer(raw, dtype=np.float32).reshape(-1, 2).astype(np.float64)
    if not len(x):
        return np.zeros(0)
    m = x.mean(1)
    side = max(np.sqrt((x[:, 0] ** 2).mean()), np.sqrt((x[:, 1] ** 2).mean()))
    if np.sqrt((m ** 2).mean()) < 0.5 * side:
        m = x[:, 0] if (x[:, 0] ** 2).sum() >= (x[:, 1] ** 2).sum() else x[:, 1]
    return m

def resample(x, src, dst=SR):
    if src == dst or not len(x):
        return x
    p = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'f64le', '-ar', str(src), '-ac', '1', '-i', '-',
                        '-af', 'aresample=%d:resampler=soxr:precision=28' % dst, '-f', 'f64le', '-'],
                       input=x.astype(np.float64).tobytes(), capture_output=True)
    return np.frombuffer(p.stdout, dtype=np.float64)


def fade(x, fin=0.0, fout=0.012, sr=SR):
    x = x.copy()
    n = len(x)
    if n == 0:
        return x
    if fin > 0 and abs(x[0]) > 0.003 * (np.abs(x).max() or 1):
        k = min(n, max(1, int(fin * sr)))
        x[:k] *= 0.5 - 0.5 * np.cos(np.linspace(0, np.pi, k))
    k = min(n, max(1, int(fout * sr)))
    x[n - k:] *= 0.5 + 0.5 * np.cos(np.linspace(0, np.pi, k))
    return x


_STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
         130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166,
         1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845,
         8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
_IDX = [-1, -1, -1, -1, 2, 4, 6, 8]
BLOCK = 1024
SPB = (BLOCK - 4) * 2 + 1

def to16(x):
    return np.clip(np.round(x * 32767), -32768, 32767).astype(np.int16)

ENC = None

def write_adpcm(path, x, sr=SR):
    p = subprocess.run([ENC, path, str(sr)], input=to16(x).tobytes(), capture_output=True, check=True)
    return int(p.stdout.decode().strip() or 0)

def read_adpcm(path):
    b = open(path, 'rb').read()
    n = struct.unpack('<I', b[b.find(b'fact') + 8:b.find(b'fact') + 12])[0]
    di = b.find(b'data') + 8
    data = b[di:]
    out = np.zeros(n, dtype=np.int32)
    o = 0
    for bk in range(0, len(data), BLOCK):
        blk = data[bk:bk + BLOCK]
        pred, idx = struct.unpack('<hB', blk[:3])
        if o < n: out[o] = pred; o += 1
        for byte in blk[4:]:
            for code in (byte & 15, byte >> 4):
                if o >= n: break
                step = _STEP[idx]
                delta = step >> 3
                if code & 4: delta += step
                if code & 2: delta += step >> 1
                if code & 1: delta += step >> 2
                pred = pred - delta if code & 8 else pred + delta
                pred = -32768 if pred < -32768 else 32767 if pred > 32767 else pred
                idx += _IDX[code & 7]; idx = 0 if idx < 0 else 88 if idx > 88 else idx
                out[o] = pred; o += 1
    return out[:n] / 32768.0
