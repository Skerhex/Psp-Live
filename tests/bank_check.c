#include "engine.h"
#include "mixer.h"
#include "project.h"
#include "wav.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dirent.h>

#define RATE 32768
static Mixer M;
static Project P;
static int fails, checked, warns;

static int seam_bad(const MixZone *z)
{
    uint32_t ls = z->loopStart, le = z->loopEnd;
    if (le <= ls + 16 || le > z->frames) return 0;
    const int16_t *d = z->data;
    int W = 4;
    float jmax = 0, ref = 0;
    for (int k = -W; k < W; k++) {
        int i0 = k - 1, i1 = k, i2 = k + 1;
#define AT(i) ((i) < 0 ? d[le + (i)] : d[ls + (i)])
        float v = fabsf((float)AT(i2) - 2.0f * AT(i1) + AT(i0));
#undef AT
        if (v > jmax) jmax = v;
    }
    enum { NS = 4000 };
    static float buf[NS];
    int n = 0;
    uint32_t step = (le - ls) / NS + 1;
    for (uint32_t i = ls + 1; i + 1 < le && n < NS; i += step) buf[n++] = fabsf((float)d[i + 1] - 2.0f * d[i] + d[i - 1]);
    for (int a = 1; a < n; a++)
        for (int b = a; b > 0 && buf[b - 1] > buf[b]; b--) {
            float t = buf[b];
            buf[b] = buf[b - 1];
            buf[b - 1] = t;
        }
    ref = n ? buf[(int)(n * 0.995) < n ? (int)(n * 0.995) : n - 1] : 0;
    return jmax > 2.0f * ref + 1.0f && jmax > 650;
}

static int load_zones(const char *dir, MixZone *z)
{
    char p[1800], line[256];
    snprintf(p, sizeof(p), "%s/zones.txt", dir);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    int n = 0;
    while (fgets(line, sizeof(line), f) && n < MIX_ZONES) {
        char file[64];
        unsigned root, lo, hi;
        unsigned long ls, le;
        if (line[0] == '#' || sscanf(line, "%63s %u %u %u %lu %lu", file, &root, &lo, &hi, &ls, &le) != 6) continue;
        snprintf(p, sizeof(p), "%s/%s", dir, file);
        WavSample w;
        if (wav_load(p, 8u << 20, &w) != WAV_OK) {
            printf("  cannot load %s\n", p);
            continue;
        }
        MixZone *q = &z[n++];
        q->data = w.data;
        q->frames = w.frames;
        q->rate = w.rate;
        q->root = (uint8_t)root;
        q->lo = (uint8_t)lo;
        q->hi = (uint8_t)hi;
        q->loopStart = (uint32_t)ls;
        q->loopEnd = (uint32_t)(le <= w.frames ? le : 0);
    }
    fclose(f);
    return n;
}

static void write_wav(const char *path, const int16_t *st, uint32_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint32_t bytes = n * 4, v;
    fwrite("RIFF", 1, 4, f);
    v = 36 + bytes;
    fwrite(&v, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f);
    v = 16;
    fwrite(&v, 4, 1, f);
    uint16_t h[2] = { 1, 2 };
    fwrite(h, 2, 2, f);
    v = RATE;
    fwrite(&v, 4, 1, f);
    v = RATE * 4;
    fwrite(&v, 4, 1, f);
    uint16_t b[2] = { 4, 16 };
    fwrite(b, 2, 2, f);
    fwrite("data", 1, 4, f);
    fwrite(&bytes, 4, 1, f);
    fwrite(st, 4, n, f);
    fclose(f);
}

static void check_inst(const char *bank, const char *dir, const char *name, const int *env, int sustained, const char *aud)
{
    MixZone z[MIX_ZONES];
    int nz = load_zones(dir, z);
    checked++;
    if (!nz) {
        printf("FAIL %s/%s: no zones\n", bank, name);
        fails++;
        return;
    }
    int seams = 0;
    for (int k = 0; k < nz; k++) seams += seam_bad(&z[k]);
    engine_default_project(&P);
    P.noteCount = 0;
    for (int i = 0; i < DSFL_PATTERNS; i++) memset(P.pat[i].steps, 0, sizeof(P.pat[i].steps));
    for (int c = 0; c < DSFL_CHANNELS; c++) {
        P.ch[c].vol = 127;
        P.ch[c].mixTrack = 0;
        P.ch[c].flags = 0;
    }
    Channel *c = &P.ch[0];
    c->type = CH_ROMPLER;
    c->pan = 0;
    c->pitch = 0;
    c->prm[SP_ATK] = (uint8_t)env[0];
    c->prm[SP_DEC] = (uint8_t)env[1];
    c->prm[SP_SUS] = (uint8_t)env[2];
    c->prm[SP_REL] = (uint8_t)env[3];
    c->prm[SP_CUT] = (uint8_t)env[4];
    P.bpm = 120;
    P.curPat = 1;
    static const int keys[4] = { 36, 55, 67, 84 };
    int tpb = DSFL_TICKS_PER_BAR;
    for (int i = 0; i < 4; i++) {
        Note n = { (uint16_t)(i * tpb), (uint16_t)(tpb * 3 / 4), (uint8_t)keys[i], 110, 0, 1, 0, { 0, 0, 0 } };
        engine_note_add(&P, &n);
    }
    P.pat[1].lenSteps = 64;
    engine_rebuild_cache(&P);
    mixer_free(&M);
    mixer_init(&M, RATE);
    M.masterQ8 = 256;
    mixer_set_clipper(&M, 100, 100);
    mixer_set_zones(&M, 0, z, nz);
    Transport t;
    transport_start(&t);
    mixer_start_transport(&M);
    uint32_t noteLen = (uint32_t)(2.0 * RATE), n = noteLen * 4 - 64;
    int16_t *buf = calloc(n, 4);
    mixer_render(&M, &P, &t, buf, n);
    float *m = malloc(n * sizeof(float));
    for (uint32_t i = 0; i < n; i++) m[i] = (buf[2 * i] + buf[2 * i + 1]) * 0.5f;
    int clicks = 0, quiet = 0, loud = 0, died = 0;
    uint32_t firstClick = 0;
    for (int k = 0; k < 4; k++) {
        uint32_t s0 = (uint32_t)(k * 2.0 * RATE), held = (uint32_t)(1.5 * RATE);
        double e = 0, pk = 0;
        for (uint32_t i = s0; i < s0 + RATE / 4 && i < n; i++) {
            e += m[i] * m[i];
            if (fabs(m[i]) > pk) pk = fabs(m[i]);
        }
        e = sqrt(e / (RATE / 4));
        if (e < 150) quiet++;
        if (pk > 32000) loud++;
        if (sustained) {
            double l = 0;
            for (uint32_t i = s0 + held - RATE / 10; i < s0 + held; i++) l += m[i] * m[i];
            if (sqrt(l / (RATE / 10)) < e * 0.03 && e > 150) died++;
        }
        enum { FR = 1024, HOP = 512, NB = 8 };
        uint32_t a = s0 + RATE / 20, b = s0 + noteLen;
        if (b > n - 2) b = n - 2;
        int nf = (int)((b - a) / HOP) - 1;
        if (nf > 2 * NB + 1) {
            double *E = malloc(nf * sizeof(double));
            for (int f = 0; f < nf; f++) {
                double e2 = 0;
                uint32_t i0 = a + f * HOP;
                for (uint32_t i = i0; i < i0 + FR; i++) {
                    float d2 = m[i + 1] - 2 * m[i] + m[i - 1];
                    e2 += d2 * d2;
                }
                E[f] = e2 / FR;
            }
            for (int f = NB; f < nf - NB; f++) {
                double nb[2 * NB];
                int k2 = 0;
                for (int g = f - NB; g <= f + NB; g++)
                    if (g < f - 1 || g > f + 1) nb[k2++] = E[g];
                for (int x = 1; x < k2; x++)
                    for (int y = x; y > 0 && nb[y - 1] > nb[y]; y--) {
                        double t2 = nb[y];
                        nb[y] = nb[y - 1];
                        nb[y - 1] = t2;
                    }
                double med = nb[k2 / 2];
                if (E[f] > 4.0 * med && sqrt(E[f]) > 60) {
                    if (!clicks) firstClick = a + f * HOP;
                    clicks++;
                    f += 2;
                }
            }
            free(E);
        }
    }
    const char *why = seams ? "loop seam jumps" : quiet >= 3 ? "silent" : loud ? "overloads" : died ? "stops while held" : NULL;
    if (why) {
        printf("FAIL %s/%s: %s (seams %d, quiet %d, loud %d, died %d)\n", bank, name, why, seams, quiet, loud, died);
        fails++;
    } else if (clicks) {
        printf("  note %s/%s: %d bursts, first @%.2fs\n", bank, name, clicks, firstClick / (double)RATE);
        warns++;
    }
    if (aud) {
        char p[1400];
        snprintf(p, sizeof(p), "%s/%s - %s.wav", aud, bank, name);
        write_wav(p, buf, n);
    }
    free(buf);
    free(m);
    for (int k = 0; k < nz; k++) free((void *)z[k].data);
}

int main(int argc, char **argv)
{
    const char *lib = argc > 1 ? argv[1] : "library";
    const char *aud = argc > 2 ? argv[2] : NULL;
    char root[1024];
    snprintf(root, sizeof(root), "%s/rompler", lib);
    DIR *d = opendir(root);
    if (!d) {
        printf("no %s\n", root);
        return 1;
    }
    struct dirent *de;
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.') continue;
        char bf[1300], line[256];
        snprintf(bf, sizeof(bf), "%s/%s/bank.txt", root, de->d_name);
        FILE *f = fopen(bf, "r");
        if (!f) continue;
        int n = 0;
        while (fgets(line, sizeof(line), f)) {
            char folder[64], group[16];
            int e[5];
            if (line[0] == '#' || sscanf(line, "%63[^|]|%15[^|]|%d|%d|%d|%d|%d", folder, group, &e[0], &e[1], &e[2], &e[3], &e[4]) != 7)
                continue;
            char dir[1500];
            snprintf(dir, sizeof(dir), "%s/%s/%s", root, de->d_name, folder);
            char zf[1600];
            snprintf(zf, sizeof(zf), "%s/zones.txt", dir);
            FILE *q = fopen(zf, "r");
            int looped = 0;
            char l2[256];
            if (q) {
                while (fgets(l2, sizeof(l2), q)) {
                    unsigned long a, b;
                    char fn[64];
                    unsigned r, lo, hi;
                    if (l2[0] != '#' && sscanf(l2, "%63s %u %u %u %lu %lu", fn, &r, &lo, &hi, &a, &b) == 6 && b > a) looped = 1;
                }
                fclose(q);
            }
            check_inst(de->d_name, dir, folder, e, looped && e[2] > 60, aud);
            n++;
        }
        fclose(f);
        printf("%s: %d instruments\n", de->d_name, n);
    }
    closedir(d);
    printf("%d instruments checked, %d failed, %d with bursts of their own\n", checked, fails, warns);
    return fails ? 1 : 0;
}
