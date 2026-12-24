#include "../psp/tune.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define RATE 22050
static int fails = 0;
#define CHECK(c)                                                                                                                           \
    do {                                                                                                                                   \
        if (!(c)) {                                                                                                                        \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                                            \
            fails++;                                                                                                                       \
        }                                                                                                                                  \
    } while (0)

/* a buzzy voice: harmonics shaped by two resonances, with vibrato */
static void sing(int16_t *d, int n, double hz)
{
    double ph = 0;
    for (int i = 0; i < n; i++) {
        double f = hz * pow(2.0, 0.2 / 12 * sin(i * 2 * M_PI * 5.0 / RATE)), v = 0;
        ph += f / RATE;
        for (int h = 1; h * f < 4000; h++) {
            double fr = h * f, a = exp(-pow((fr - 600) / 250, 2)) + 0.5 * exp(-pow((fr - 1500) / 300, 2)) + 0.3 / h;
            v += a * sin(2 * M_PI * h * ph);
        }
        d[i] = (int16_t)(v * 6000);
    }
}

/* pitch of one stretch, by autocorrelation */
static double pitch(const int16_t *d)
{
    static double c[400];
    int best = 0;
    double top = 0;
    for (int t = 25; t < 330; t++) {
        double s = 0, e1 = 0, e2 = 0;
        for (int i = 0; i < 2048; i++) {
            s += (double)d[i] * d[i + t];
            e1 += (double)d[i] * d[i];
            e2 += (double)d[i + t] * d[i + t];
        }
        c[t] = s / sqrt(e1 * e2 + 1);
        if (c[t] > top) top = c[t];
    }
    for (int t = 26; t < 329; t++)
        if (c[t] > 0.9 * top && c[t] >= c[t - 1] && c[t] >= c[t + 1]) {
            best = t;
            break;
        }
    double a = c[best - 1], b = c[best], e = c[best + 1];
    return RATE / (best + 0.5 * (a - e) / (a - 2 * b + e));
}

static double cents(double a, double b) { return 1200 * log2(a / b); }

/* the hard setting: at once, all of it */
static TuneOpt *opt(unsigned mask)
{
    static TuneOpt o;
    o = (TuneOpt){ 1, 0, 0, 0, 100, 0, 0, 0, 100 };
    o.mask = mask;
    return &o;
}

/* energy around one frequency */
static double band(const int16_t *d, double hz)
{
    double e = 0;
    for (double f = hz - 100; f <= hz + 100; f += 20) {
        double re = 0, im = 0;
        for (int i = 0; i < 4096; i++) {
            double w = 0.5 - 0.5 * cos(2 * M_PI * i / 4096), a = 2 * M_PI * f * i / RATE;
            re += d[i] * w * cos(a);
            im += d[i] * w * sin(a);
        }
        e += re * re + im * im;
    }
    return e;
}

int main(void)
{
    static int16_t in[RATE * 15], out[RATE * 15];
    const unsigned major = 1 | 4 | 16 | 32 | 128 | 512 | 2048, chrom = 0xFFF;
    static const struct {
        double sung, want;
        int chromatic;
    } k[] = {
        { 228.0, 220.00, 0 }, { 213.0, 220.00, 0 }, { 135.0, 130.81, 0 }, { 342.0, 349.23, 0 },
        { 450.0, 440.00, 0 }, { 236.0, 233.08, 1 }, { 101.0, 98.00, 0 },
    };
    for (unsigned i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        sing(in, RATE * 2, k[i].sung);
        CHECK(tune_voice(in, out, RATE * 2, RATE, opt(k[i].chromatic ? chrom : major)));
        double worst = 0, ein = 0, eout = 0;
        for (int at = RATE / 4; at + 2600 < RATE * 2 - RATE / 4; at += 2205) {
            double d = fabs(cents(pitch(out + at), k[i].want));
            if (d > worst) worst = d;
        }
        for (int s = 0; s < RATE * 2; s++) {
            ein += (double)in[s] * in[s];
            eout += (double)out[s] * out[s];
        }
        printf("  sung %.0f Hz -> %.1f Hz (want %.1f), worst %.0f cents, level x%.2f\n", k[i].sung, pitch(out + RATE), k[i].want,
                worst, sqrt(eout / ein));
        CHECK(worst < 25);
        CHECK(sqrt(eout / ein) > 0.6 && sqrt(eout / ein) < 1.5);
    }
    /* the other knobs, on a voice sung at 228 Hz */
    sing(in, RATE * 2, 228);
    TuneOpt *o = opt(major);
    o->on = 0;
    CHECK(tune_voice(in, out, RATE * 2, RATE, o) && !memcmp(in, out, RATE * 4)); /* off = untouched */
    o = opt(major), o->mix = 0;
    CHECK(tune_voice(in, out, RATE * 2, RATE, o) && !memcmp(in, out, RATE * 4));
    o = opt(major), o->amount = 0;
    tune_voice(in, out, RATE * 2, RATE, o);
    CHECK(fabs(cents(pitch(out + RATE), pitch(in + RATE))) < 30);
    o = opt(major), o->shift = 12;
    tune_voice(in, out, RATE * 2, RATE, o);
    printf("  +12: %.1f Hz\n", pitch(out + RATE));
    CHECK(fabs(cents(pitch(out + RATE), 440)) < 30);
    o = opt(major), o->shift = -5;
    tune_voice(in, out, RATE * 2, RATE, o);
    CHECK(fabs(cents(pitch(out + RATE), 220 * pow(2, -5 / 12.0))) < 30);
    double base, up;
    tune_voice(in, out, RATE * 2, RATE, opt(major));
    base = band(out + RATE, 900) / band(out + RATE, 600);
    o = opt(major), o->formant = 7;
    tune_voice(in, out, RATE * 2, RATE, o);
    up = band(out + RATE, 900) / band(out + RATE, 600);
    printf("  formant +7: 900/600 Hz energy %.2f -> %.2f, pitch %.1f\n", base, up, pitch(out + RATE));
    CHECK(up > base * 3 && fabs(cents(pitch(out + RATE), 220)) < 30);
    /* human keeps the vibrato that the hard setting removes */
    double spread[2];
    for (int h = 0; h < 2; h++) {
        o = opt(major), o->human = h * 100;
        tune_voice(in, out, RATE * 2, RATE, o);
        double lo = 1e9, hi = 0;
        for (int at = RATE / 2; at < RATE + RATE / 2; at += 735) {
            double f = pitch(out + at);
            lo = f < lo ? f : lo;
            hi = f > hi ? f : hi;
        }
        spread[h] = cents(hi, lo);
    }
    printf("  vibrato left: %.0f cents hard, %.0f human\n", spread[0], spread[1]);
    CHECK(spread[1] > spread[0] + 8);
    o = opt(major), o->speedMs = 300;
    tune_voice(in, out, RATE * 2, RATE, o);
    CHECK(fabs(cents(pitch(out + RATE), 220)) < 40);

    /* silence, noise and very short takes must come through unharmed */
    for (int i = 0; i < RATE; i++) in[i] = 0;
    CHECK(tune_voice(in, out, RATE, RATE, opt(chrom)) && out[RATE / 2] == 0);
    for (int i = 0; i < RATE; i++) in[i] = (int16_t)(rand() % 20000 - 10000);
    CHECK(tune_voice(in, out, RATE, RATE, opt(chrom)));
    for (int n = 0; n < 3000; n += 97) CHECK(tune_voice(in, out, n, RATE, opt(major)));
    sing(in, RATE * 15, 200);
    clock_t t = clock();
    CHECK(tune_voice(in, out, RATE * 15, RATE, opt(major)));
    printf("  15 s take: %.2f s on this PC\n", (double)(clock() - t) / CLOCKS_PER_SEC);
    printf(fails ? "\n%d FAILURES\n" : "\nALL TUNE TESTS PASSED\n", fails);
    return fails != 0;
}
