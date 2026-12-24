/* 2x upscaler for the Vita screen. The app draws 480x272; the Vita shows 960x544. Plain pixel
   doubling leaves text and round shapes blocky. Here every source pixel becomes 2x2 pixels read
   from a smooth Catmull-Rom curve through its neighbours, then clamped to the range of the nearby
   source pixels so edges do not get halos. Flat areas (most of the screen) are simply copied. */
#ifndef UPSCALE_H
#define UPSCALE_H
#include <stdint.h>

#define UP_PAD 2

/* src: (w + 4) x (h + 4) pixels, ABGR, the picture with a 2 pixel border that repeats its edge.
   dst: 2w x 2h with row pitch dpitch (in pixels). Only source rows y0..y1-1 are done. */
static inline void upscale_smooth(const uint32_t *src, int w, int h, uint32_t *dst, int dpitch, int y0, int y1)
{
    const int sp = w + 2 * UP_PAD;
    /* Catmull-Rom at 1/4 and 3/4 between two pixels, in 1/256 */
    static const int wo[4] = { -18, 222, 58, -6 }; /* output nearer the left/top source pixel */
    static const int we[4] = { -6, 58, 222, -18 }; /* output nearer the right/bottom one */
    (void)h;
    for (int y = y0; y < y1; y++) {
        const uint32_t *r = src + (y + UP_PAD) * sp + UP_PAD;
        uint32_t *o0 = dst + (2 * y) * dpitch;
        uint32_t *o1 = o0 + dpitch;
        for (int x = 0; x < w; x++) {
            const uint32_t *c = r + x;
            uint32_t p = c[0];
            if (c[-1] == p && c[1] == p && c[-sp] == p && c[sp] == p && c[-sp - 1] == p && c[-sp + 1] == p && c[sp - 1] == p &&
                    c[sp + 1] == p) {
                o0[2 * x] = o0[2 * x + 1] = o1[2 * x] = o1[2 * x + 1] = p;
                continue;
            }
            uint32_t res[4] = { 0, 0, 0, 0 }; /* top-left, top-right, bottom-left, bottom-right */
            for (int sh = 0; sh <= 16; sh += 8) {
                int v[5][5], mn = 255, mx = 0;
                for (int j = 0; j < 5; j++)
                    for (int i = 0; i < 5; i++) v[j][i] = (int)((c[(j - 2) * sp + (i - 2)] >> sh) & 255);
                for (int j = 1; j < 4; j++)
                    for (int i = 1; i < 4; i++) {
                        if (v[j][i] < mn) mn = v[j][i];
                        if (v[j][i] > mx) mx = v[j][i];
                    }
                /* horizontal: the left output reads x-2..x+1, the right one x-1..x+2 */
                int hl[5], hr[5];
                for (int j = 0; j < 5; j++) {
                    hl[j] = v[j][0] * we[0] + v[j][1] * we[1] + v[j][2] * we[2] + v[j][3] * we[3];
                    hr[j] = v[j][1] * wo[0] + v[j][2] * wo[1] + v[j][3] * wo[2] + v[j][4] * wo[3];
                }
                int out[4];
                out[0] = (hl[0] * we[0] + hl[1] * we[1] + hl[2] * we[2] + hl[3] * we[3]) >> 16;
                out[1] = (hr[0] * we[0] + hr[1] * we[1] + hr[2] * we[2] + hr[3] * we[3]) >> 16;
                out[2] = (hl[1] * wo[0] + hl[2] * wo[1] + hl[3] * wo[2] + hl[4] * wo[3]) >> 16;
                out[3] = (hr[1] * wo[0] + hr[2] * wo[1] + hr[3] * wo[2] + hr[4] * wo[3]) >> 16;
                for (int k = 0; k < 4; k++) {
                    int q = out[k] < mn ? mn : out[k] > mx ? mx : out[k];
                    res[k] |= (uint32_t)q << sh;
                }
            }
            o0[2 * x] = res[0];
            o0[2 * x + 1] = res[1];
            o1[2 * x] = res[2];
            o1[2 * x + 1] = res[3];
        }
    }
}

/* the cheap version: every pixel shown 2x2 */
static inline void upscale_double(const uint32_t *src, int w, uint32_t *dst, int dpitch, int y0, int y1)
{
    const int sp = w + 2 * UP_PAD;
    for (int y = y0; y < y1; y++) {
        const uint32_t *r = src + (y + UP_PAD) * sp + UP_PAD;
        uint32_t *o0 = dst + (2 * y) * dpitch;
        for (int x = 0; x < w; x++) o0[2 * x] = o0[2 * x + 1] = r[x];
        for (int x = 0; x < 2 * w; x++) o0[dpitch + x] = o0[x];
    }
}
#endif
