/* Puts the app's two 480x192 buffers on the 480x272 PSP screen. */
#include <string.h>
#include "compose.h"
#include "gfx.h"
#include "guide.h"
#include "intro.h"
#include "plat.h"
#include "syrum/hires.h"

#define SW 256
#define SH 192
#define BG 0x8000

/* Area filter: each output pixel averages the source pixels it covers, weights in 1/32. */
typedef struct {
    int first, n;
    uint8_t w[4];
} Tap;

static void make_taps(Tap *t, int dst, int src)
{
    for (int i = 0; i < dst; i++) {
        int a = i * src, b = (i + 1) * src; /* in 1/dst source pixels */
        int p = a / dst, sum = 0, big = 0;
        t[i].first = p;
        t[i].n = 0;
        for (; p * dst < b && t[i].n < 4; p++) {
            int lo = p * dst > a ? p * dst : a, hi = (p + 1) * dst < b ? (p + 1) * dst : b;
            int w = ((hi - lo) * 32 + src / 2) / src;
            t[i].w[t[i].n] = (uint8_t)w;
            if (w > t[i].w[big]) big = t[i].n;
            sum += w;
            t[i].n++;
        }
        t[i].w[big] = (uint8_t)(t[i].w[big] + 32 - sum);
    }
}

/* Syrum is drawn small and enlarged by a fraction: an area filter makes every edge soft. This one
   mixes two neighbours only across a one pixel wide seam, so letters and lines keep their edges. */
int g_sharp;
const uint16_t *g_hiOut; /* Syrum on the Vita: the picture is 960x544 */
static void make_taps_sharp(Tap *t, int dst, int src)
{
    for (int i = 0; i < dst; i++) {
        int num = (2 * i + 1) * src - dst, den = 2 * dst;
        int p = num >= 0 ? num / den : -1;
        int f = num >= 0 ? ((num - p * den) * 32) / den : 0;
        f = (f - 16) * dst / src + 16;
        if (f < 0) f = 0;
        if (f > 32) f = 32;
        if (p < 0 || p >= src - 1) {
            t[i].first = p < 0 ? 0 : src - 1;
            t[i].n = 1;
            t[i].w[0] = 32;
            continue;
        }
        t[i].first = p;
        t[i].n = 2;
        t[i].w[0] = (uint8_t)(32 - f);
        t[i].w[1] = (uint8_t)f;
    }
}

/* 5551 pixel spread out so all three channels can be weighted in one multiply */
static inline uint32_t spread(uint16_t c) { return (c & 0x7C1Fu) | ((uint32_t)(c & 0x03E0u) << 16); }
static inline uint16_t gather(uint32_t v) { return (uint16_t)((v & 0x7C1Fu) | ((v >> 16) & 0x03E0u) | 0x8000u); }
#define ROUND (16u | (16u << 10) | (16u << 21))

static void scale(uint16_t *out, Box d, const uint16_t *src, int sw)
{
    static Tap tx[SCR_W], ty[SCR_H];
    static uint16_t row[SH][SCR_W];
    if (g_sharp) {
        make_taps_sharp(tx, d.w, sw);
        make_taps_sharp(ty, d.h, SH);
    } else {
        make_taps(tx, d.w, sw);
        make_taps(ty, d.h, SH);
    }
    for (int y = 0; y < SH; y++) {
        const uint16_t *s = src + y * SCR_W;
        for (int x = 0; x < d.w; x++) {
            uint32_t v = ROUND;
            for (int k = 0; k < tx[x].n; k++) v += spread(s[tx[x].first + k]) * tx[x].w[k];
            row[y][x] = gather(v >> 5);
        }
    }
    for (int y = 0; y < d.h; y++) {
        uint16_t *o = out + (d.y + y) * SCR_W + d.x;
        for (int x = 0; x < d.w; x++) {
            uint32_t v = ROUND;
            for (int k = 0; k < ty[y].n; k++) v += spread(row[ty[y].first + k][x]) * ty[y].w[k];
            o[x] = gather(v >> 5);
        }
    }
}

/* The pointer and the outlines are drawn on whatever the picture is: 480x272, or the 960x544 of Syrum on the Vita (k = 2). */
static int s_k = 1, s_ow = SCR_W, s_oh = SCR_H;

static void dot_k(uint16_t *out, int x, int y, uint16_t c)
{
    for (int j = 0; j < s_k; j++)
        for (int i = 0; i < s_k; i++) {
            int px = x * s_k + i, py = y * s_k + j;
            if (px >= 0 && px < s_ow && py >= 0 && py < s_oh) out[py * s_ow + px] = c;
        }
}

static void pointer(uint16_t *out, int x, int y)
{
    static const char *art[] = { "X.........", "XX........", "XoX.......", "XooX......", "XoooX.....", "XooooX....", "XoooooX...",
        "XooooooX..", "XoooXXXXX.", "XoXoX.....", "XX.XoX....", "X...XoX...", ".....XX..." };
    for (int j = 0; j < 13; j++)
        for (int i = 0; art[j][i]; i++) {
            if (art[j][i] == '.') continue;
            dot_k(out, x + i, y + j, art[j][i] == 'X' ? 0x8000 : 0xFFFF);
        }
}

static void frame(uint16_t *out, int x, int y, int w, int h, uint16_t c)
{
    for (int i = x; i < x + w; i++) {
        dot_k(out, i, y, c);
        dot_k(out, i, y + h - 1, c);
    }
    for (int j = y; j < y + h; j++) {
        dot_k(out, x, j, c);
        dot_k(out, x + w - 1, j, c);
    }
}

/* what the arrows are on: an orange outline with a dark edge */
static void outline(uint16_t *out, Box r)
{
    const uint16_t orange = 0x8000 | (3 << 10) | (21 << 5) | 31;
    frame(out, r.x - 2, r.y - 2, r.w + 4, r.h + 4, 0x8000);
    frame(out, r.x - 1, r.y - 1, r.w + 2, r.h + 2, orange);
    frame(out, r.x, r.y, r.w, r.h, orange);
}

/* a place on the timeline: one line, at the start of the bar */
static void marker(uint16_t *out, int x, int y0, int y1)
{
    const uint16_t orange = 0x8000 | (3 << 10) | (21 << 5) | 31;
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < SCR_H; y++)
        for (int i = -1; i <= 2; i++) dot_k(out, x + i, y, i < 0 || i > 1 ? 0x8000 : orange);
}

#ifdef HITEXT
/* The 480x272 picture doubled, with the smooth text of gfx.c laid over it: one source row of a screen buffer
   (k: 0 bottom, 1 top) becomes two rows of the 960x544 picture. */
static void hi_rows(uint16_t *hi, int y, const uint16_t *src, int sy, int h, int k)
{
    const uint16_t *tc = gfx_tl_col(k);
    const uint8_t *ta = gfx_tl_alpha(k);
    for (int r = 0; r < h; r++)
        for (int sub = 0; sub < 2; sub++) {
            const uint16_t *s = src + (sy + r) * SCR_W;
            int t = ((sy + r) * 2 + sub) * SCR_W * 2;
            uint16_t *o = hi + ((y + r) * 2 + sub) * SCR_W * 2;
            for (int x = 0; x < SCR_W; x++) {
                uint16_t c = s[x] & 0x7FFF;
                if (!(x & 1)) {
                    uint32_t four;
                    memcpy(&four, ta + t + 2 * x, 4);
                    if (!four) { /* no text over these two pixels */
                        uint16_t c1 = s[x + 1] & 0x7FFF;
                        o[2 * x] = o[2 * x + 1] = c | 0x8000;
                        o[2 * x + 2] = o[2 * x + 3] = c1 | 0x8000;
                        x++;
                        continue;
                    }
                }
                for (int q = 0; q < 2; q++) {
                    int a = ta[t + 2 * x + q];
                    if (!a) o[2 * x + q] = c | 0x8000;
                    else {
                        uint16_t d = tc[t + 2 * x + q];
                        int r0 = c & 31, g0 = (c >> 5) & 31, b0 = (c >> 10) & 31;
                        int r1 = d & 31, g1 = (d >> 5) & 31, b1 = (d >> 10) & 31;
                        o[2 * x + q] = (uint16_t)((r0 + (((r1 - r0) * a + 8) >> 4)) | ((g0 + (((g1 - g0) * a + 8) >> 4)) << 5) |
                                                  ((b0 + (((b1 - b0) * a + 8) >> 4)) << 10) | 0x8000);
                    }
                }
            }
        }
}
#endif

/* rows of a buffer, 1:1 */
static void band(uint16_t *out, int y, const uint16_t *src, int sy, int h)
{
    memcpy(out + y * SCR_W, src + sy * SCR_W, (size_t)h * SCR_W * 2);
}

void compose(uint16_t *out, const uint16_t *bot, const uint16_t *top, const PspInput *in)
{
    if (in->mode == PSP_GUIDE) {
        guide_draw(out, in->page);
        g_hiOut = guide_hi(); /* NULL where the screen is the PSP's: the Vita would else go on showing the app's last big picture */
        return;
    }
    g_sharp = 0;
    g_hiOut = NULL;
    uint16_t *dst = out;
    s_k = 1;
    s_ow = SCR_W;
    s_oh = SCR_H;
    if (in->mode == PSP_SYRUM && SYR_HI) {
        /* Syrum is drawn at the size of the screen; the Vita's screen is twice the PSP's */
        const uint16_t *pg = syr_hi_page(g_syrView);
        if (SYR_HW == SCR_W) memcpy(out, pg, sizeof(uint16_t) * SCR_W * SCR_H);
        else {
            static uint16_t hi[SYR_HW * SYR_HH];
            memcpy(hi, pg, sizeof(hi));
            for (int y = 0; y < SCR_H; y++)
                for (int x = 0; x < SCR_W; x++) out[y * SCR_W + x] = pg[(2 * y) * SYR_HW + 2 * x];
            g_hiOut = dst = hi;
            s_k = SYR_HW / SCR_W;
            s_ow = SYR_HW;
            s_oh = SYR_HH;
        }
    } else if (in->mode == PSP_SYRUM) {
        g_sharp = 1;
        scale(out, (Box){ 0, 0, SCR_W, SCR_H }, g_syrView ? bot : top, SYR_W);
    } else if (in->mode == PSP_CLASSIC) {
        for (int i = 0; i < SCR_W * SCR_H; i++) out[i] = BG;
        scale(out, (Box){ 0, SYR_Y, SCR_W / 2, SYR_H }, top, SW);
        scale(out, (Box){ SCR_W / 2, SYR_Y, SCR_W / 2, SYR_H }, bot, SW);
    } else if (in->mode == PSP_SPLASH) {
        intro_draw(out, in->introFrame, in->introFocus);
        g_hiOut = dst = (uint16_t *)intro_hi();
        if (dst) s_k = 2, s_ow = SCR_W * 2, s_oh = SCR_H * 2;
        else dst = out;
    } else {
        band(out, 0, top, 0, BAR_H);
        band(out, BAR_H, bot, 0, DOCK_TOP);
        band(out, BAR_H + DOCK_TOP, top, STRIP_TOP, STRIP_H);
        band(out, SCR_H - (SH - DOCK_TOP), bot, DOCK_TOP, SH - DOCK_TOP);
#ifdef HITEXT
        {
            static uint16_t hi[SCR_W * 2 * SCR_H * 2];
            hi_rows(hi, 0, top, 0, BAR_H, 1);
            hi_rows(hi, BAR_H, bot, 0, DOCK_TOP, 0);
            hi_rows(hi, BAR_H + DOCK_TOP, top, STRIP_TOP, STRIP_H, 1);
            hi_rows(hi, SCR_H - (SH - DOCK_TOP), bot, DOCK_TOP, SH - DOCK_TOP, 0);
            g_hiOut = dst = hi;
            s_k = 2;
            s_ow = SCR_W * 2;
            s_oh = SCR_H * 2;
        }
#endif
    }
#ifdef SHOT_NOPTR
    return; /* the host build, for pictures without the pointer */
#endif
    if (!in->cursor) return;
    if (!in->fromPad) {
        pointer(dst, in->cx, in->cy);
        return;
    }
    /* the arrows never show the pointer, not even over nothing */
    Box r = in->ring.w ? in->ring : in->focus;
    if (!in->focus.w) outline(dst, (Box){ in->cx - 3, in->cy - 3, 7, 7 });
    else if (in->line) marker(dst, r.x + r.w / 2, r.y, in->lineEnd);
    else outline(dst, r);
}
