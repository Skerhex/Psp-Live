#include <math.h>
#include <string.h>

#include "perf.h"

const char *const k_perfName[PF_N] = { "REP 1/4", "REP 1/8", "REP 1/16", "REVERSE", "SLOW", "FAST", "LPF", "HPF", "CRUSH", "DIST", "DELAY",
    "REVERB" };

#define RING 131072 /* about 2.7 s at 48 kHz */
#define RMASK (RING - 1)
#define DLY (1 << 17)
#define DMASK (DLY - 1)
#define PWIN 2048 /* window of the pitch shifter */

static volatile int s_fx = -1;
void perf_hold(int fx) { s_fx = fx; }
int perf_held(void) { return s_fx; }

static int16_t s_ring[RING][2]; /* the dry mix, always recording */
static uint32_t s_w;
static float s_dly[DLY][2]; /* delay line */
static uint32_t s_dw;
static int s_dlyLive; /* frames the delay may still sound after it was let go */

/* what the held effect is doing */
static int s_cur = -1;
static uint32_t s_segStart, s_segLen, s_segPos;
static float s_mix; /* 0..1, eases in and out so nothing clicks */
static float s_pph; /* pitch shifter phase */
static float s_lpS[2][2], s_cut, s_g, s_a1; /* filter state, sweep and coefficients */
static float s_holdS[2]; /* sample and hold of the crusher */
static int s_holdN;

/* a small reverb: four combs and two all-passes, a stereo pair of them */
#define NC 4
#define NA 2
static const int k_comb[2][NC] = { { 1557, 1617, 1491, 1422 }, { 1580, 1640, 1514, 1445 } };
static const int k_ap[2][NA] = { { 556, 441 }, { 579, 464 } };
static float s_cb[2][NC][2048], s_ab[2][NA][1024];
static int s_ci[2][NC], s_ai[2][NA];
static float s_cf[2][NC];
static int s_vLive;

static inline float clipf(float x) { return x > 32767.f ? 32767.f : x < -32768.f ? -32768.f : x; }

static float reverb(int ch, float in)
{
    float sum = 0;
    for (int c = 0; c < NC; c++) {
        int n = k_comb[ch][c], i = s_ci[ch][c];
        float y = s_cb[ch][c][i];
        s_cf[ch][c] = y * 0.5f + s_cf[ch][c] * 0.5f; /* damping */
        s_cb[ch][c][i] = in + s_cf[ch][c] * 0.84f;
        s_ci[ch][c] = i + 1 >= n ? 0 : i + 1;
        sum += y;
    }
    sum *= 0.25f;
    for (int a = 0; a < NA; a++) {
        int n = k_ap[ch][a], i = s_ai[ch][a];
        float b = s_ab[ch][a][i], y = -sum + b;
        s_ab[ch][a][i] = sum + b * 0.5f;
        s_ai[ch][a] = i + 1 >= n ? 0 : i + 1;
        sum = y;
    }
    return sum;
}

void perf_process(int16_t *io, uint32_t frames, uint32_t rate, int bpm)
{
    int fx = s_fx;
    if (bpm < 40) bpm = 120;
    uint32_t beat = (uint32_t)((uint64_t)rate * 60 / (uint32_t)bpm);
    if (beat > RING / 2) beat = RING / 2;
    static float k_rest;
    (void)k_rest;
    if (fx != s_cur) { /* a button went down, or came up */
        s_cur = fx;
        if (fx == PF_REP4 || fx == PF_REP8 || fx == PF_REP16 || fx == PF_REV) {
            s_segLen = fx == PF_REP4 ? beat : fx == PF_REP8 ? beat / 2 : fx == PF_REP16 ? beat / 4 : beat / 2;
            if (s_segLen < 256) s_segLen = 256;
            s_segStart = s_w - s_segLen;
            s_segPos = 0;
        }
        if (fx == PF_LP || fx == PF_HP) {
            s_cut = 0.f;
            memset(s_lpS, 0, sizeof(s_lpS));
        }
        if (fx == PF_SLOW || fx == PF_FAST) s_pph = 0;
    }
    float target = fx >= 0 ? 1.f : 0.f, ease = 1.f / (rate * 0.006f);
    uint32_t dlen = (uint32_t)(beat / 2); /* an eighth note */
    if (dlen < 64) dlen = 64;
    int act = s_cur; /* what is sounding while its mix eases out */
    static int s_last = -1;
    if (fx >= 0) s_last = fx;
    else act = s_last;
    for (uint32_t i = 0; i < frames; i++) {
        float dry[2] = { io[2 * i], io[2 * i + 1] }, wet[2] = { dry[0], dry[1] };
        s_ring[s_w & RMASK][0] = io[2 * i];
        s_ring[s_w & RMASK][1] = io[2 * i + 1];
        s_w++;
        if (s_mix < target) s_mix = fminf(target, s_mix + ease);
        else if (s_mix > target) s_mix = fmaxf(target, s_mix - ease);

        int heldDelay = fx == PF_DELAY, heldVerb = fx == PF_VERB;
        if (s_mix > 0.f && act >= 0) {
            switch (act) {
            case PF_REP4:
            case PF_REP8:
            case PF_REP16:
            case PF_REV: {
                uint32_t p = s_segPos, L = s_segLen, rd = act == PF_REV ? L - 1 - p : p;
                float g = 1.f;
                if (p < 48) g = (float)p / 48.f; /* a short fade at both ends of the slice */
                else if (p + 48 > L) g = (float)(L - p) / 48.f;
                const int16_t *r = s_ring[(s_segStart + rd) & RMASK];
                /* the end of the slice runs into its start: blend the two so the loop does not click */
                wet[0] = r[0] * g;
                wet[1] = r[1] * g;
                s_segPos = p + 1 >= L ? 0 : p + 1;
                break;
            }
            case PF_SLOW:
            case PF_FAST: {
                float ratio = act == PF_FAST ? 2.f : 0.5f, d = (1.f - ratio);
                s_pph += d / (float)PWIN;
                s_pph -= floorf(s_pph);
                float ph[2] = { s_pph, s_pph + 0.5f > 1.f ? s_pph - 0.5f : s_pph + 0.5f };
                float out[2] = { 0, 0 };
                for (int t = 0; t < 2; t++) {
                    float delay = ph[t] * PWIN + 4.f, win = sinf(3.14159265f * ph[t]);
                    uint32_t di = (uint32_t)delay;
                    float f = delay - (float)di; /* the read goes back from the newest sample, so a later sample is the one nearer to it */
                    uint32_t i0 = (s_w - 1 - di) & RMASK, i1 = (i0 - 1) & RMASK;
                    for (int ch = 0; ch < 2; ch++) out[ch] += (s_ring[i0][ch] * (1.f - f) + s_ring[i1][ch] * f) * win * win;
                }
                wet[0] = out[0];
                wet[1] = out[1];
                break;
            }
            case PF_LP:
            case PF_HP: {
                /* a state variable filter (trapezoidal) whose cut-off sweeps while the button is down */
                s_cut = fminf(1.f, s_cut + 1.f / ((float)rate * 0.45f));
                if ((i & 31) == 0) {
                    float fc = act == PF_LP ? 18000.f * powf(220.f / 18000.f, s_cut) : 30.f * powf(3500.f / 30.f, s_cut);
                    if (fc > (float)rate * 0.4f) fc = (float)rate * 0.4f;
                    s_g = tanf(3.14159265f * fc / (float)rate);
                    s_a1 = 1.f / (1.f + s_g * (s_g + 1.2f));
                }
                for (int ch = 0; ch < 2; ch++) {
                    float x = dry[ch], v3 = x - s_lpS[ch][1];
                    float v1 = s_a1 * s_lpS[ch][0] + s_a1 * s_g * v3;
                    float v2 = s_lpS[ch][1] + s_g * v1;
                    s_lpS[ch][0] = 2.f * v1 - s_lpS[ch][0];
                    s_lpS[ch][1] = 2.f * v2 - s_lpS[ch][1];
                    wet[ch] = act == PF_LP ? v2 : x - 1.2f * v1 - v2;
                }
                break;
            }
            case PF_CRUSH: {
                if (s_holdN-- <= 0) {
                    s_holdN = 5;
                    for (int ch = 0; ch < 2; ch++) s_holdS[ch] = floorf(dry[ch] / 1024.f + 0.5f) * 1024.f; /* about 6 bits */
                }
                wet[0] = s_holdS[0];
                wet[1] = s_holdS[1];
                break;
            }
            case PF_DIST:
                for (int ch = 0; ch < 2; ch++) {
                    float x = dry[ch] / 32768.f * 7.f;
                    wet[ch] = (x / (1.f + fabsf(x))) * 24000.f;
                }
                break;
            default: break;
            }
            /* the filters, the crusher and the shifter blend in and out; the repeats replace the sound */
        }
        /* delay and reverb throws: what is held goes in, the tails ring on after */
        float d0 = 0, d1 = 0;
        if (heldDelay) s_dlyLive = (int)(rate * 6);
        if (heldVerb) s_vLive = (int)(rate * 5);
        if (s_dlyLive > 0) {
            s_dlyLive--;
            uint32_t rd = (s_dw - dlen) & DMASK;
            d0 = s_dly[rd][0];
            d1 = s_dly[rd][1];
            float in0 = heldDelay ? dry[0] * 0.6f : 0.f, in1 = heldDelay ? dry[1] * 0.6f : 0.f;
            /* ping-pong the repeats */
            s_dly[s_dw & DMASK][0] = in0 + d1 * 0.5f;
            s_dly[s_dw & DMASK][1] = in1 + d0 * 0.5f;
            s_dw++;
        }
        float v0 = 0, v1 = 0;
        if (s_vLive > 0) {
            s_vLive--;
            float in = heldVerb ? (dry[0] + dry[1]) * 0.15f : 0.f;
            v0 = reverb(0, in);
            v1 = reverb(1, in);
        }
        float o0, o1;
        int blend = act == PF_LP || act == PF_HP || act == PF_CRUSH || act == PF_DIST || act == PF_SLOW || act == PF_FAST;
        float m = s_mix;
        if (act >= PF_REP4 && act <= PF_REV) m = s_mix >= 0.999f ? 1.f : s_mix; /* the repeats and the reverse take over */
        (void)blend;
        if (s_mix > 0.f && act >= 0 && act <= PF_DIST) {
            o0 = dry[0] + (wet[0] - dry[0]) * m;
            o1 = dry[1] + (wet[1] - dry[1]) * m;
        } else {
            o0 = dry[0];
            o1 = dry[1];
        }
        o0 += d0 * 0.7f + v0 * 1.1f;
        o1 += d1 * 0.7f + v1 * 1.1f;
        io[2 * i] = (int16_t)clipf(o0);
        io[2 * i + 1] = (int16_t)clipf(o1);
    }
    if (s_mix <= 0.f) s_last = -1;
}
