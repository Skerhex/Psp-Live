#ifndef LIBOUT_H
#define LIBOUT_H
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include "adpcm.h"

#define LIB_BLOCK 1024
#define LIB_SPB ((LIB_BLOCK - 4) * 2 + 1)

static void lib_mkdirs(const char *path)
{
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0777);
            *p = '/';
        }
    mkdir(tmp, 0777);
}

static void w16(FILE *f, int v)
{
    fputc(v & 255, f);
    fputc((v >> 8) & 255, f);
}
static void w32(FILE *f, uint32_t v)
{
    w16(f, (int)(v & 0xFFFF));
    w16(f, (int)(v >> 16));
}

static uint32_t lib_write_adpcm(const char *path, const int16_t *d, uint32_t n, uint32_t rate)
{
    uint32_t blocks = (n + LIB_SPB - 1) / LIB_SPB, data = blocks * LIB_BLOCK;
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "can't write %s\n", path);
        exit(1);
    }
    fwrite("RIFF", 1, 4, f);
    w32(f, 4 + 8 + 20 + 8 + 4 + 8 + data);
    fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f);
    w32(f, 20);
    w16(f, 0x11);
    w16(f, 1);
    w32(f, rate);
    w32(f, rate * LIB_BLOCK / LIB_SPB);
    w16(f, LIB_BLOCK);
    w16(f, 4);
    w16(f, 2);
    w16(f, LIB_SPB);
    fwrite("fact", 1, 4, f);
    w32(f, 4);
    w32(f, n);
    fwrite("data", 1, 4, f);
    w32(f, data);
    ImaState st = { 0, 0 };
    if (n) {
        st.pred = d[0];
        for (uint32_t i = 1; i < n && i < 24; i++) ima_encode(&st, d[i]);
    }
    uint8_t blk[LIB_BLOCK];
    for (uint32_t b = 0; b < blocks; b++) {
        uint32_t i0 = b * LIB_SPB;
        int16_t first = i0 < n ? d[i0] : 0;
        st.pred = first;
        blk[0] = (uint8_t)first;
        blk[1] = (uint8_t)(first >> 8);
        blk[2] = (uint8_t)st.idx;
        blk[3] = 0;
        for (int k = 0; k < LIB_BLOCK - 4; k++) {
            uint32_t a = i0 + 1 + 2 * k, c = a + 1;
            int lo = ima_encode(&st, a < n ? d[a] : 0), hi = ima_encode(&st, c < n ? d[c] : 0);
            blk[4 + k] = (uint8_t)(lo | (hi << 4));
        }
        fwrite(blk, 1, LIB_BLOCK, f);
    }
    fclose(f);
    return 44 + 12 + data;
}

static void lib_to16(const float *x, int16_t *o, uint32_t n, float gain)
{
    for (uint32_t i = 0; i < n; i++) {
        float v = x[i] * gain * 32767.0f;
        o[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}

static float lib_peak(const float *x, uint32_t n)
{
    float p = 0;
    for (uint32_t i = 0; i < n; i++) {
        float a = fabsf(x[i]);
        if (a > p) p = a;
    }
    return p;
}
static float lib_rms(const float *x, uint32_t n)
{
    double s = 0;
    for (uint32_t i = 0; i < n; i++) s += (double)x[i] * x[i];
    return n ? (float)sqrt(s / n) : 0;
}

static uint32_t s_rng = 12345;
static float lib_noise(void)
{
    s_rng = s_rng * 1664525u + 1013904223u;
    return (float)((int32_t)s_rng >> 8) / 8388608.0f;
}

#endif
