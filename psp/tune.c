/*
 * Pitch is found every 256 samples (YIN on a half-rate copy), snapped to the
 * scale, and the voice is rebuilt one period at a time (TD-PSOLA), so it keeps
 * its length and its character while the note changes.
 */
#include "tune.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define HOP 256
#define WIN 512 /* half-rate samples */
#define PI_F 3.14159265f

/*
 * The pitch is looked for in a filtered copy: without the offset and rumble of the microphone, and
 * without the upper harmonics, where a vowel's resonances can be louder than the note itself.
 */
typedef struct {
    float k, b0, a1, a2; /* coefficients, set once for the rate */
    float x1, hp, z1, z2;
} Filter;

/* high-pass near 60 Hz, then a second order low-pass at 1400 Hz */
static Filter filter_for(int rate)
{
    float w = 2.f * PI_F * 1400.f / rate, cs = cosf(w), al = sinf(w) * 0.7071f, a0 = 1.f + al;
    Filter f = { 0 };
    f.k = 1.f - 2.f * PI_F * 60.f / rate;
    f.b0 = (1.f - cs) * 0.5f / a0;
    f.a1 = -2.f * cs / a0;
    f.a2 = (1.f - al) / a0;
    return f;
}

static float clean(Filter *f, float x)
{
    f->hp = f->k * f->hp + x - f->x1;
    f->x1 = x;
    float y = f->b0 * f->hp + f->z1;
    f->z1 = 2.f * f->b0 * f->hp - f->a1 * y + f->z2;
    f->z2 = f->b0 * f->hp - f->a2 * y;
    return y;
}

static float dip(const float *d, int t)
{
    float a = d[t - 1], b = d[t], c = d[t + 1], den = a - 2.f * b + c;
    return t + (den > 1e-9f ? 0.5f * (a - c) / den : 0.f);
}

/* YIN; prev is the period found just before (0 = none), which settles doubtful cases */
static float yin(const float *x, int win, int minLag, int maxLag, float prev)
{
    float d[200], sum = 0.f;
    d[0] = 1.f;
    for (int t = 1; t <= maxLag; t++) {
        float e = 0.f;
        for (int j = 0; j < win; j++) {
            float v = x[j] - x[j + t];
            e += v * v;
        }
        sum += e;
        d[t] = sum > 0.f ? e * t / sum : 1.f;
    }
    int best = 0;
    for (int t = minLag; t < maxLag; t++)
        if (d[t] < 0.15f) {
            while (t + 1 < maxLag && d[t + 1] < d[t]) t++;
            best = t;
            break;
        }
    int sure = best != 0;
    if (!best) {
        best = minLag;
        for (int t = minLag + 1; t < maxLag; t++)
            if (d[t] < d[best]) best = t;
    }
    if (prev > 0.f) {
        int lo = (int)(prev * 0.85f), hi = (int)(prev * 1.18f) + 1, near = 0;
        for (int t = lo < minLag ? minLag : lo; t <= hi && t < maxLag; t++)
            if (!near || d[t] < d[near]) near = t;
        /* stay with the voice unless something else is clearly better */
        if (near && d[near] < 0.45f && d[near] < d[best] + 0.12f) return dip(d, near);
    }
    if (!sure && d[best] > 0.35f) return 0.f; /* no clear pitch: breath, consonant, noise */
    return dip(d, best);
}

static float median5(const float *v, int n, int i)
{
    float s[5];
    int k = 0;
    for (int j = i - 2; j <= i + 2; j++) {
        float x = v[j < 0 ? 0 : j >= n ? n - 1 : j];
        int p = k++;
        while (p > 0 && s[p - 1] > x) {
            s[p] = s[p - 1];
            p--;
        }
        s[p] = x;
    }
    return s[2];
}

static int nearest_note(float midi, int root, unsigned mask)
{
    int best = (int)(midi + 0.5f);
    float bd = 99.f;
    for (int m = (int)midi - 12; m <= (int)midi + 12; m++)
        if (mask >> ((m - root + 120) % 12) & 1) {
            float d = fabsf(midi - m);
            if (d < bd) {
                bd = d;
                best = m;
            }
        }
    return best;
}

typedef struct {
    int pos, period;
} Mark;

#define SHORT 8 /* frames, about 90 ms: anything shorter is a way into a note, not a note */

static float middle(float *v, int n) /* median; reorders v */
{
    for (int i = 1; i < n; i++) {
        float x = v[i];
        int p = i;
        while (p > 0 && v[p - 1] > x) {
            v[p] = v[p - 1];
            p--;
        }
        v[p] = x;
    }
    return n ? v[n / 2] : 0.f;
}

/*
 * With the whole take at hand the note does not have to be guessed frame by frame: each sung note is
 * found first, then tuned as one, by the pitch it mostly has. So a scoop into it, a vibrato or a
 * wobble near the border between two notes no longer make it jump to the neighbour.
 */
static void choose_notes(const float *midi, int *note, int from, int to, int root, unsigned mask)
{
    float tmp[64];
    int start = from, cur = -1000;
    for (int f = from; f <= to; f++) {
        int next = cur;
        if (f < to) {
            int k = 0;
            for (int j = f - 4; j <= f + 4; j++)
                if (j >= from && j < to) tmp[k++] = midi[j];
            float m = middle(tmp, k);
            int n = nearest_note(m, root, mask);
            if (cur < 0) next = n;
            else if (n != cur && fabsf(m - cur) > fabsf(m - n) + 0.35f) next = n;
            if (cur < 0) cur = next;
        }
        if (f < to && next == cur) continue;
        /* a note ends here */
        int len = f - start;
        if (len >= SHORT || (f == to && start == from)) {
            float all[64];
            int k = 0, skip = len > 2 * SHORT ? SHORT / 2 : 0;
            for (int j = start + skip; j < f && k < 64; j += 1 + (len - skip) / 64) all[k++] = midi[j];
            int n = nearest_note(middle(all, k), root, mask);
            for (int j = start; j < f; j++) note[j] = n;
            /* what was too short to be a note belongs to the one that follows it */
            for (int j = start - 1; j >= from && note[j] < 0; j--) note[j] = n;
        } else if (f == to) {
            for (int j = start; j < f; j++) note[j] = start > from ? note[start - 1] : cur;
            for (int j = start - 1; j >= from && note[j] < 0; j--) note[j] = cur;
        }
        start = f;
        cur = next;
    }
}

int tune_voice(const int16_t *in, int16_t *out, int n, int rate, const TuneOpt *o)
{
    memcpy(out, in, (size_t)n * sizeof(int16_t));
    if (n < WIN * 4 || o->mix <= 0 || (!o->on && !o->shift && !o->formant)) return 1;
    int nf = n / HOP + 1, nh = n / 2, maxMarks = n / 24 + 8;
    float *half = malloc((size_t)(nh + WIN + 220) * sizeof(float)), *midi = malloc((size_t)nf * sizeof(float));
    int *note = malloc((size_t)nf * sizeof(int));
    float *raw = malloc((size_t)nf * sizeof(float)), *period = malloc((size_t)nf * sizeof(float));
    float *ratio = malloc((size_t)nf * sizeof(float));
    float *acc = calloc((size_t)n, sizeof(float)), *wgt = calloc((size_t)n, sizeof(float));
    Mark *mk = malloc((size_t)maxMarks * sizeof(Mark));
    int ok = half && midi && note && raw && period && ratio && acc && wgt && mk;
    if (ok) {
        int hr = rate / 2, minLag = hr / 700, maxLag = hr / 70;
        if (maxLag > 198) maxLag = 198;
        /* filtered forwards, then backwards: nothing moves in time */
        Filter fl = filter_for(rate);
        for (int i = 0; i < nh + WIN + 220; i++) {
            float a = i < nh ? clean(&fl, in[2 * i]) : 0.f;
            float b = i < nh ? clean(&fl, in[2 * i + 1]) : 0.f;
            half[i] = (a + b) * 0.5f;
        }
        Filter back = filter_for(rate / 2);
        for (int i = nh - 1; i >= 0; i--) half[i] = clean(&back, half[i]);

        for (int f = 0; f < nf; f++) {
            int at = f * HOP / 2 - WIN / 2;
            at = at < 0 ? 0 : at >= nh ? nh - 1 : at;
            float e = 0.f;
            for (int j = 0; j < WIN; j++) e += half[at + j] * half[at + j];
            float prev = f && raw[f - 1] > 0.f ? raw[f - 1] * 0.5f : 0.f;
            raw[f] = e / WIN > 25.f * 25.f ? yin(half + at, WIN, minLag, maxLag, prev) * 2.f : 0.f;
        }

        for (int f = 0; f < nf; f++) {
            period[f] = median5(raw, nf, f); /* drops single octave jumps */
            midi[f] = period[f] > 0.f ? 69.f + 12.f * log2f(rate / period[f] / 440.f) : 0.f;
            note[f] = -1;
        }
        if (o->on)
            for (int f = 0, from = -1; f <= nf; f++) {
                int voiced = f < nf && period[f] > 0.f;
                if (voiced && from < 0) from = f;
                if (!voiced && from >= 0) {
                    choose_notes(midi, note, from, f, o->root, o->mask);
                    from = -1;
                }
            }

        int held = -1;
        float corr = 0.f, slow = 0.f, hopMs = HOP * 1000.f / rate;
        float follow = o->speedMs > 0 ? 1.f - expf(-hopMs / o->speedMs) : 1.f, slowly = 1.f - expf(-hopMs / 120.f);
        for (int f = 0; f < nf; f++) {
            ratio[f] = 1.f;
            if (period[f] <= 0.f) {
                held = -1;
                continue;
            }
            float m = midi[f], semis = 0.f;
            if (o->on) {
                int to = note[f];
                /* a new note starts afresh, not from where the last one was drifting */
                if (held < 0 || fabsf(m - slow) > 1.5f) slow = m;
                if (held < 0) corr = o->speedMs > 0 ? 0.f : to - m; /* a slow retune glides in from the sung pitch */
                held = to;
                slow += (m - slow) * slowly;
                corr += ((to - slow) - corr) * follow;
                /* at once and not human: every wobble is flattened */
                float wobble = m - slow, keep = o->human / 100.f;
                semis = (corr - wobble * (1.f - keep) * (o->speedMs > 0 ? follow : 1.f)) * o->amount / 100.f;
            }
            float r = powf(2.f, (semis + o->shift) / 12.f);
            ratio[f] = r < 0.4f ? 0.4f : r > 2.5f ? 2.5f : r;
        }

        /* one mark per period, each lined up with the one before */
        int nm = 0, pos = 0;
        while (pos < n && nm < maxMarks) {
            int f = pos / HOP, P = period[f] > 0.f ? (int)(period[f] + 0.5f) : HOP;
            mk[nm].pos = pos;
            mk[nm].period = P;
            nm++;
            int next = pos + P;
            if (period[f] > 0.f && next + P + P / 5 < n) {
                int bestOff = 0;
                float bestC = -1e30f;
                for (int off = -P / 5; off <= P / 5; off++) {
                    float c = 0.f;
                    for (int j = 0; j < P; j += 2) c += (float)in[pos + j] * in[next + off + j];
                    if (c > bestC) {
                        bestC = c;
                        bestOff = off;
                    }
                }
                next += bestOff;
            }
            pos = next;
        }

        float ts = 0.f, ff = powf(2.f, o->formant / 12.f);
        int i = 0;
        while (ts < n) {
            while (i + 1 < nm && fabsf(mk[i + 1].pos - ts) <= fabsf(mk[i].pos - ts)) i++;
            int P = mk[i].period, c = mk[i].pos, at = (int)(ts + 0.5f), f = at / HOP < nf ? at / HOP : nf - 1;
            /* reading the grain faster or slower moves the formants without moving the note */
            float g = period[f] > 0.f ? ff : 1.f;
            int L = (int)(P / g);
            if (L < 8) L = 8;
            /* Hann window, stepped with a rotation instead of a cosine per sample */
            float cs = cosf(PI_F / L), sn = sinf(PI_F / L), wc = -1.f, ws = 0.f;
            for (int j = -L; j < L; j++) {
                float w = 0.5f + 0.5f * wc, t = wc * cs - ws * sn;
                ws = ws * cs + wc * sn;
                wc = t;
                float src = c + j * g;
                int k = (int)src, d = at + j;
                if (src < 0.f || k >= n - 1 || d < 0 || d >= n) continue;
                acc[d] += (in[k] + (in[k + 1] - in[k]) * (src - k)) * w;
                wgt[d] += w;
            }
            float step = period[f] > 0.f ? P / ratio[f] : (float)P;
            ts += step < 16.f ? 16.f : step;
        }
        float wet = o->mix >= 100 ? 1.f : o->mix / 100.f;
        for (int k = 0; k < n; k++) {
            float v = acc[k] / (wgt[k] < 0.35f ? 0.35f : wgt[k]);
            v = in[k] + (v - in[k]) * wet;
            out[k] = (int16_t)(v > 32767.f ? 32767 : v < -32768.f ? -32768 : v);
        }
    }
    free(half);
    free(midi);
    free(note);
    free(raw);
    free(period);
    free(ratio);
    free(acc);
    free(wgt);
    free(mk);
    return ok;
}

/* ---------------------------------------------------------------- live */

/*
 * For the headphones the voice cannot wait for the whole take. It goes through a
 * short delay line read faster or slower, and when the reader drifts too near or
 * too far it jumps by exactly one period of the voice, which cannot be heard.
 */
#define L_RING 4096
#define L_WIN 256 /* half-rate samples: short, so the note is known soon after it changes */
#define L_LAG 158

static struct {
    TuneOpt o;
    int rate, held, fill, fade, fadeLen;
    unsigned wp;
    float ratio, period, corr, slow, delay, old;
    Filter fl;
    int16_t ring[L_RING], flt[L_RING]; /* flt: the filtered copy the pitch is found in */
} s_l;

void tune_live_set(const TuneOpt *o) { s_l.o = *o; }

void tune_live_reset(int rate)
{
    TuneOpt o = s_l.o;
    memset(&s_l, 0, sizeof(s_l));
    s_l.o = o;
    s_l.rate = rate;
    s_l.fl = filter_for(rate);
    s_l.held = -1;
    s_l.ratio = 1.f;
    s_l.period = 0.f;
    s_l.delay = 100.f;
}

static void live_pitch(void)
{
    static float half[L_WIN + L_LAG + 2];
    int need = (L_WIN + L_LAG + 1) * 2;
    unsigned from = s_l.wp - (unsigned)need;
    float e = 0.f;
    for (int i = 0; i < L_WIN + L_LAG + 1; i++) half[i] = (s_l.flt[(from + 2 * i) % L_RING] + s_l.flt[(from + 2 * i + 1) % L_RING]) * 0.5f;
    for (int i = L_LAG; i < L_WIN + L_LAG; i++) e += half[i] * half[i];
    int hr = s_l.rate / 2;
    float prev = s_l.period > 0.f ? s_l.period * 0.5f : 0.f;
    float P = e / L_WIN > 25.f * 25.f ? yin(half, L_WIN, hr / 700, L_LAG - 1, prev) * 2.f : 0.f;
    const TuneOpt *o = &s_l.o;
    float hopMs = HOP * 1000.f / s_l.rate;
    s_l.period = P;
    if (P <= 0.f) {
        s_l.held = -1;
        s_l.ratio = 1.f;
        return;
    }
    float midi = 69.f + 12.f * log2f(s_l.rate / P / 440.f), semis = 0.f;
    if (o->on) {
        int note = nearest_note(midi, o->root, o->mask);
        if (s_l.held >= 0 && fabsf(midi - s_l.held) < fabsf(midi - note) + 0.3f) note = s_l.held; /* no flutter between two notes */
        if (s_l.held < 0 || fabsf(midi - s_l.slow) > 1.5f) s_l.slow = midi;
        if (s_l.held < 0) { s_l.corr = o->speedMs > 0 ? 0.f : note - midi; }
        s_l.held = note;
        float follow = o->speedMs > 0 ? 1.f - expf(-hopMs / o->speedMs) : 1.f;
        s_l.slow += (midi - s_l.slow) * (1.f - expf(-hopMs / 120.f));
        s_l.corr += ((note - s_l.slow) - s_l.corr) * follow;
        float wobble = midi - s_l.slow, keep = o->human / 100.f;
        semis = (s_l.corr - wobble * (1.f - keep) * (o->speedMs > 0 ? follow : 1.f)) * o->amount / 100.f;
    }
    float r = powf(2.f, (semis + o->shift) / 12.f);
    s_l.ratio = r < 0.5f ? 0.5f : r > 2.f ? 2.f : r;
}

static inline float live_read(float delay)
{
    float d = delay < 1.f ? 1.f : delay > L_RING - 8 ? L_RING - 8 : delay;
    int whole = (int)d;
    float f = d - whole;
    int16_t a = s_l.ring[(s_l.wp - 1 - whole) % L_RING], b = s_l.ring[(s_l.wp - 2 - whole) % L_RING];
    return a + (b - a) * f;
}

void tune_live_run(int16_t *buf, int n)
{
    const TuneOpt *o = &s_l.o;
    if (!o->on && !o->shift) return;
    float wet = o->mix >= 100 ? 1.f : o->mix < 0 ? 0.f : o->mix / 100.f;
    for (int i = 0; i < n; i++) {
        float dry = buf[i];
        float low = clean(&s_l.fl, dry);
        s_l.flt[s_l.wp % L_RING] = (int16_t)(low > 32767.f ? 32767 : low < -32768.f ? -32768 : low);
        s_l.ring[s_l.wp++ % L_RING] = buf[i];
        if (++s_l.fill >= HOP) {
            s_l.fill = 0;
            live_pitch();
        }
        float P = s_l.period > 0.f ? s_l.period : 200.f;
        int x = (int)(P / 2);
        if (x > 96) x = 96;
        float near = x + 4.f;
        if (!s_l.fade) {
            if (s_l.delay < near) {
                s_l.old = s_l.delay;
                s_l.delay += P;
                s_l.fade = s_l.fadeLen = x;
            } else if (s_l.delay > near + 1.25f * P + x) {
                s_l.old = s_l.delay;
                s_l.delay -= P;
                s_l.fade = s_l.fadeLen = x;
            }
        }
        float v = live_read(s_l.delay);
        if (s_l.fade) {
            float g = (float)s_l.fade / s_l.fadeLen;
            v += (live_read(s_l.old) - v) * g;
            s_l.old += 1.f - s_l.ratio;
            s_l.fade--;
        }
        s_l.delay += 1.f - s_l.ratio;
        v = dry + (v - dry) * wet;
        buf[i] = (int16_t)(v > 32767.f ? 32767 : v < -32768.f ? -32768 : v);
    }
}
