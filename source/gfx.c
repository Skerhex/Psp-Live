#ifdef DSFL_PSP
#include <math.h>
#include "pspscreen.h"
#endif
#include "gfx.h"
#include "theme.h"
#include "sinetab.h"
#include <string.h>
#include <stdint.h>
#if defined(__arm__) && !defined(DSFL_SIM) && !defined(DSFL_VITA)
#if __has_include(<nds/ndstypes.h>)
#include <nds/ndstypes.h>
#endif
#pragma GCC target("arm")
#define HOT
#else
#define HOT
#endif

#ifdef DSFL_PSP
int g_gw = STRIDE, g_wide = 1, g_syrView;

void psp_layout(void)
{
    g_gw = g_wide ? STRIDE : 256;
    psp_mode(g_wide ? PSP_NORMAL : PSP_CLASSIC);
}
#endif

#ifdef DSFL_PSP
int g_flat = 1;
#else
int g_flat = 0;
#endif

#include "font_pixel.h"
#ifdef HITEXT
#include "font_hitext.h"
extern Surf g_bot, g_top;
/* The text layer: a 2x2 grid of smooth text pixels over each pixel of the two screen buffers. Text is drawn only here
   (not into the buffer) so that it stays sharp on the 960x544 screen; whatever is drawn over it later clears it. */
#define TLW (STRIDE * 2)
#define TLH (GH * 2)
static uint16_t s_tlc[2][TLW * TLH];
static uint8_t s_tla[2][TLW * TLH];
static uint16_t s_clc[2][TLW * TLH];
static uint8_t s_cla[2][TLW * TLH];
const uint16_t *gfx_tl_col(int k) { return s_tlc[k]; }
const uint8_t *gfx_tl_alpha(int k) { return s_tla[k]; }
void gfx_tl_reset(void) { memset(s_tla, 0, sizeof(s_tla)); }

/* which buffer a surface is a window into (0 bottom, 1 top), and where its corner is */
static int tl_find(const Surf *s, int *ox, int *oy)
{
    uintptr_t p = (uintptr_t)s->px, b = (uintptr_t)g_bot.px, t = (uintptr_t)g_top.px, n = STRIDE * GH * sizeof(Col);
    int k;
    if (p >= b && p < b + n) k = 0, p -= b;
    else if (p >= t && p < t + n) k = 1, p -= t;
    else return -1;
    int off = (int)(p / sizeof(Col));
    *ox = off % STRIDE;
    *oy = off / STRIDE;
    return k;
}

void gfx_tl_clear(const Surf *s, int x, int y, int w, int h)
{
    int ox, oy, k = tl_find(s, &ox, &oy);
    if (k < 0) return;
    int x0 = (ox + x) * 2, x1 = (ox + x + w) * 2, y0 = (oy + y) * 2, y1 = (oy + y + h) * 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > TLW) x1 = TLW;
    if (y1 > TLH) y1 = TLH;
    for (int j = y0; j < y1; j++)
        if (x1 > x0) memset(&s_tla[k][j * TLW + x0], 0, (size_t)(x1 - x0));
}

void gfx_tl_save(int idx, const Surf *s)
{
    int ox, oy, k = tl_find(s, &ox, &oy);
    if (k < 0) return;
    memcpy(s_clc[idx], s_tlc[k], sizeof(s_clc[0]));
    memcpy(s_cla[idx], s_tla[k], sizeof(s_cla[0]));
}

void gfx_tl_restore(int idx, const Surf *s, int x, int y, int w, int h)
{
    int ox, oy, k = tl_find(s, &ox, &oy);
    if (k < 0) return;
    int x0 = (ox + x) * 2, x1 = (ox + x + w) * 2, y0 = (oy + y) * 2, y1 = (oy + y + h) * 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > TLW) x1 = TLW;
    if (y1 > TLH) y1 = TLH;
    for (int j = y0; j < y1 && x1 > x0; j++) {
        memcpy(&s_tlc[k][j * TLW + x0], &s_clc[idx][j * TLW + x0], (size_t)(x1 - x0) * 2);
        memcpy(&s_tla[k][j * TLW + x0], &s_cla[idx][j * TLW + x0], (size_t)(x1 - x0));
    }
}
#endif
const FFont *F_SMALL = &FONT_SMALL;
const FFont *F_BODY = &FONT_BODY;
const FFont *F_TITLE = &FONT_TITLE;

/* the Better theme draws its lettering in a pixel font */
void gfx_set_pixel_font(int on)
{
    F_SMALL = on ? &FONTP_SMALL : &FONT_SMALL;
    F_BODY = on ? &FONTP_BODY : &FONT_BODY;
    F_TITLE = on ? &FONTP_TITLE : &FONT_TITLE;
}

static inline int clip(int *x, int *y, int *w, int *h)
{
    if (*x < 0) {
        *w += *x;
        *x = 0;
    }
    if (*y < 0) {
        *h += *y;
        *y = 0;
    }
    if (*x + *w > GW) *w = GW - *x;
    if (*y + *h > GH) *h = GH - *y;
    return *w > 0 && *h > 0;
}

#ifdef DSFL_SIM
extern void sim_text_clear(const Surf *s, int x, int y, int w, int h);
extern void sim_text_add(const Surf *s, int x, int y, int w, int h, const char *t);
extern void sim_obj_add(const Surf *s, int x, int y, int w, int h, const char *what);
#endif
void gfx_fill(Surf *s, int x, int y, int w, int h, Col c)
{
#ifdef DSFL_SIM
    sim_text_clear(s, x, y, w, h);
#endif
    if (!clip(&x, &y, &w, &h)) return;
#ifdef HITEXT
    gfx_tl_clear(s, x, y, w, h);
#endif
    uint32_t c2 = (uint32_t)c | ((uint32_t)c << 16);
    for (int j = 0; j < h; j++) {
        Col *p = s->px + (y + j) * STRIDE + x;
        int n = w;
        if (((uintptr_t)p & 2) && n) {
            *p++ = c;
            n--;
        }
        uint32_t *q = (uint32_t *)p;
        for (int i = 0; i < (n >> 1); i++) q[i] = c2;
        if (n & 1) p[n - 1] = c;
    }
}

void gfx_hline(Surf *s, int x, int y, int w, Col c) { gfx_fill(s, x, y, w, 1, c); }
void gfx_vline(Surf *s, int x, int y, int h, Col c) { gfx_fill(s, x, y, 1, h, c); }

void gfx_rect(Surf *s, int x, int y, int w, int h, Col c)
{
    gfx_hline(s, x, y, w, c);
    gfx_hline(s, x, y + h - 1, w, c);
    gfx_vline(s, x, y, h, c);
    gfx_vline(s, x + w - 1, y, h, c);
}

void gfx_round(Surf *s, int x, int y, int w, int h, Col c)
{
    if (g_flat || w < 3 || h < 3) {
        gfx_fill(s, x, y, w, h, c);
        return;
    }
    gfx_fill(s, x + 1, y, w - 2, 1, c);
    gfx_fill(s, x, y + 1, w, h - 2, c);
    gfx_fill(s, x + 1, y + h - 1, w - 2, 1, c);
}

void gfx_round_rect(Surf *s, int x, int y, int w, int h, Col c)
{
    if (g_flat) {
        gfx_rect(s, x, y, w, h, c);
        return;
    }
    gfx_hline(s, x + 1, y, w - 2, c);
    gfx_hline(s, x + 1, y + h - 1, w - 2, c);
    gfx_vline(s, x, y + 1, h - 2, c);
    gfx_vline(s, x + w - 1, y + 1, h - 2, c);
}

Col gfx_mix(Col a, Col b, int a16)
{
    if (a16 <= 0) return a;
    if (a16 >= 16) return b;
    int ar = a & 31, ag = (a >> 5) & 31, ab = (a >> 10) & 31;
    int br = b & 31, bg = (b >> 5) & 31, bb = (b >> 10) & 31;
    int r = ar + (((br - ar) * a16) >> 4);
    int g = ag + (((bg - ag) * a16) >> 4);
    int bl = ab + (((bb - ab) * a16) >> 4);
    return (Col)(r | (g << 5) | (bl << 10) | 0x8000);
}

static inline Col mix_pre(Col a, int br, int bg, int bb, int a16)
{
    int ar = a & 31, ag = (a >> 5) & 31, ab = (a >> 10) & 31;
    return (Col)((ar + (((br - ar) * a16) >> 4)) | ((ag + (((bg - ag) * a16) >> 4)) << 5) | ((ab + (((bb - ab) * a16) >> 4)) << 10) |
                 0x8000);
}

#ifdef HITEXT
/* a blend over text: the text under it is blended too, and covered when the blend is opaque */
static void tl_blend(const Surf *s, int x, int y, int w, int h, Col c, int a16)
{
    int ox, oy, k = tl_find(s, &ox, &oy);
    if (k < 0) return;
    int br = c & 31, bg = (c >> 5) & 31, bb = (c >> 10) & 31;
    int x0 = (ox + x) * 2, x1 = (ox + x + w) * 2, y0 = (oy + y) * 2, y1 = (oy + y + h) * 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > TLW) x1 = TLW;
    if (y1 > TLH) y1 = TLH;
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++) {
            int n = j * TLW + i;
            if (!s_tla[k][n]) continue;
            if (a16 >= 16) s_tla[k][n] = 0;
            else s_tlc[k][n] = (Col)(mix_pre(s_tlc[k][n], br, bg, bb, a16) & 0x7FFF);
        }
}
#endif

void gfx_pixel_blend(Surf *s, int x, int y, Col c, int a16)
{
    if ((unsigned)x >= GW || (unsigned)y >= GH || a16 <= 0) return;
#ifdef HITEXT
    tl_blend(s, x, y, 1, 1, c, a16);
#endif
    Col *p = s->px + y * STRIDE + x;
    *p = a16 >= 16 ? c : mix_pre(*p, c & 31, (c >> 5) & 31, (c >> 10) & 31, a16);
}

void gfx_blend(Surf *s, int x, int y, int w, int h, Col c, int a16)
{
    if (!clip(&x, &y, &w, &h)) return;
#ifdef HITEXT
    tl_blend(s, x, y, w, h, c, a16);
#endif
    int br = c & 31, bg = (c >> 5) & 31, bb = (c >> 10) & 31;
    for (int j = 0; j < h; j++) {
        Col *p = s->px + (y + j) * STRIDE + x;
        for (int i = 0; i < w; i++) p[i] = mix_pre(p[i], br, bg, bb, a16);
    }
}

void gfx_grad(Surf *s, int x, int y, int w, int h, Col top, Col bot)
{
#ifdef DSFL_SIM
    sim_text_clear(s, x, y, w, h);
#endif
    if (g_flat) {
        gfx_fill(s, x, y, w, h, gfx_mix(top, bot, 8));
        return;
    }
    for (int j = 0; j < h; j++) {
        int a = h > 1 ? (j * 16 + (h - 1) / 2) / (h - 1) : 0;
        gfx_fill(s, x, y + j, w, 1, gfx_mix(top, bot, a));
    }
}

static const FGlyph *glyph(const FFont *f, char ch)
{
    unsigned c = (unsigned char)ch;
    if (c < 32 || c > 126) c = '?';
    return &f->g[c - 32];
}

int gfx_text_w(const FFont *f, const char *t)
{
    int w = 0;
    for (; *t; t++) w += glyph(f, *t)->adv;
    return w;
}

static const uint8_t k_nibA[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 16 };

static int s_crisp;
void gfx_set_crisp(int on) { s_crisp = on; }
static Col (*s_textMap)(Col), (*s_dstMap)(Col);
void gfx_set_dst_map(Col (*map)(Col)) { s_dstMap = map; }
void gfx_set_text_map(Col (*map)(Col)) { s_textMap = map; }

static void draw_glyph(Surf *s, const FFont *f, const FGlyph *g, int x, int y, Col c)
{
    const uint8_t *bits = f->bits + g->off;
    int gx = x + g->x, gy = y + g->y, br = c & 31, bgc = (c >> 5) & 31, bb = (c >> 10) & 31;
    int inside = gx >= 0 && gy >= 0 && gx + g->w <= GW && gy + g->h <= GH;
    int n = 0;
    int thr = (f == &FONT_SMALL && g == glyph(f, '8')) ? 10 : 7;
    if (s_textMap && !s_crisp) {
        Col fm = s_textMap(c);
        int fr = fm & 31, fg = (fm >> 5) & 31, fb = (fm >> 10) & 31;
        for (int j = 0; j < g->h; j++)
            for (int i = 0; i < g->w; i++, n++) {
                int nib = (bits[n >> 1] >> ((n & 1) * 4)) & 15;
                int px = gx + i, py = gy + j;
                if (!nib || (unsigned)px >= GW || (unsigned)py >= GH) continue;
                Col *d = s->px + py * STRIDE + px;
                *d = (Col)((nib == 15 ? fm : mix_pre((s_dstMap ? s_dstMap : s_textMap)(*d), fr, fg, fb, k_nibA[nib])) & 0x7FFF);
            }
        return;
    }
    for (int j = 0; j < g->h; j++) {
        Col *row = s->px + (gy + j) * STRIDE + gx;
        for (int i = 0; i < g->w; i++, n++) {
            int nib = (bits[n >> 1] >> ((n & 1) * 4)) & 15;
            if (!nib) continue;
            if (s_crisp) {
                if (nib < thr) continue;
                nib = 15;
            }
            if (inside) row[i] = nib == 15 ? c : mix_pre(row[i], br, bgc, bb, k_nibA[nib]);
            else gfx_pixel_blend(s, gx + i, gy + j, c, k_nibA[nib]);
        }
    }
}

#ifdef HITEXT
static const FFont *hi_font(const FFont *f)
{
    if (f == &FONT_SMALL) return &FH_STD_SMALL;
    if (f == &FONT_BODY) return &FH_STD_BODY;
    if (f == &FONT_TITLE) return &FH_STD_TITLE;
    if (f == &FONTP_SMALL) return &FH_PIX_SMALL;
    if (f == &FONTP_BODY) return &FH_PIX_BODY;
    if (f == &FONTP_TITLE) return &FH_PIX_TITLE;
    return NULL;
}

/* the letters keep the places the layout gives them; each is drawn smooth, at twice the size, on the text layer */
static int text_hi(Surf *s, const FFont *f, const FFont *hf, int k, int ox, int oy, int x, int y, const char *t, Col c)
{
    int x0 = x;
    Col col = (Col)(((s_textMap && !s_crisp) ? s_textMap(c) : c) & 0x7FFF);
    int cr = col & 31, cg = (col >> 5) & 31, cb = (col >> 10) & 31;
    for (; *t; t++) {
        const FGlyph *lg = glyph(f, *t), *hg = glyph(hf, *t);
        if (hg->w) {
            const uint8_t *bits = hf->bits + hg->off;
            int gx = x * 2 + hg->x, gy = y * 2 + hg->y, n = 0;
            for (int j = 0; j < hg->h; j++)
                for (int i = 0; i < hg->w; i++, n++) {
                    int nib = (bits[n >> 1] >> ((n & 1) * 4)) & 15;
                    int px = gx + i, py = gy + j;
                    if (!nib || px < 0 || py < 0 || px >= GW * 2 || py >= GH * 2) continue;
                    int tx = ox * 2 + px, ty = oy * 2 + py;
                    if (tx >= TLW || ty >= TLH) continue;
                    int a = k_nibA[nib], q = ty * TLW + tx, old = s_tla[k][q];
                    if (!old || a >= 16) {
                        s_tla[k][q] = (uint8_t)a;
                        s_tlc[k][q] = col;
                    } else if (a > old) {
                        s_tla[k][q] = (uint8_t)a;
                        s_tlc[k][q] = (Col)(mix_pre(s_tlc[k][q], cr, cg, cb, 16 * (a - old) / (16 - old)) & 0x7FFF);
                    } else s_tlc[k][q] = (Col)(mix_pre(s_tlc[k][q], cr, cg, cb, a) & 0x7FFF);
                }
        }
        x += lg->adv;
    }
    return x - x0;
}
#endif

int gfx_text(Surf *s, const FFont *f, int x, int y, const char *t, Col c)
{
#ifdef DSFL_SIM
    sim_text_add(s, x, y + 2, gfx_text_w(f, t), f->height - 3, t);
#endif
#ifdef HITEXT
    if (WIDE) {
        const FFont *hf = hi_font(f);
        int ox, oy, k = hf ? tl_find(s, &ox, &oy) : -1;
        if (k >= 0) return text_hi(s, f, hf, k, ox, oy, x, y, t, c);
    }
#endif
    int x0 = x;
    for (; *t; t++) {
        const FGlyph *g = glyph(f, *t);
        if (g->w) draw_glyph(s, f, g, x, y, c);
        x += g->adv;
    }
    return x - x0;
}

static void glyph_cols(const FFont *f, const FGlyph *g, int *c0, int *c1)
{
    const uint8_t *bits = f->bits + g->off;
    int lo = g->w, hi = 0, n = 0;
    for (int j = 0; j < g->h; j++)
        for (int i = 0; i < g->w; i++, n++)
            if (((bits[n >> 1] >> ((n & 1) * 4)) & 15) >= 4) {
                if (i < lo) lo = i;
                if (i + 1 > hi) hi = i + 1;
            }
    *c0 = lo;
    *c1 = hi;
}

static void ink_span(const FFont *f, const char *t, int *l, int *r)
{
    int pen = 0, lo = 1 << 20, hi = -(1 << 20);
    for (; *t; t++) {
        const FGlyph *g = glyph(f, *t);
        int c0, c1;
        glyph_cols(f, g, &c0, &c1);
        if (c1 > c0) {
            if (pen + g->x + c0 < lo) lo = pen + g->x + c0;
            if (pen + g->x + c1 > hi) hi = pen + g->x + c1;
        }
        pen += g->adv;
    }
    if (hi < lo) {
        lo = 0;
        hi = pen;
    }
    *l = lo;
    *r = hi;
}

void gfx_text_ink(const FFont *f, const char *t, int *l, int *r) { ink_span(f, t, l, r); }

void gfx_text_c(Surf *s, const FFont *f, int x, int w, int y, const char *t, Col c)
{
    int l, r;
    ink_span(f, t, &l, &r);
    gfx_text(s, f, x + (w - (r - l)) / 2 - l, y, t, c);
}

void gfx_text_r(Surf *s, const FFont *f, int xr, int y, const char *t, Col c)
{
    int l, r;
    ink_span(f, t, &l, &r);
    gfx_text(s, f, xr - r, y, t, c);
}

int gfx_text_fit(Surf *s, const FFont *f, int x, int y, int maxw, const char *t, Col c)
{
    if (gfx_text_w(f, t) <= maxw) return gfx_text(s, f, x, y, t, c);
#ifdef DSFL_SIM
    {
        extern void sim_log_cut(const char *t, int w, int maxw);
        sim_log_cut(t, gfx_text_w(f, t), maxw);
    }
#endif
#ifdef HITEXT
    const FFont *hf = WIDE ? hi_font(f) : NULL;
    int hk = -1, hox = 0, hoy = 0;
    if (hf) hk = tl_find(s, &hox, &hoy);
#define PUT_CH(ch)                                                                                                                         \
    do {                                                                                                                                   \
        if (hk >= 0) {                                                                                                                     \
            char one[2] = { (ch), 0 };                                                                                                     \
            text_hi(s, f, hf, hk, hox, hoy, x, y, one, c);                                                                                 \
        } else if (g->w) draw_glyph(s, f, g, x, y, c);                                                                                     \
    } while (0)
#else
#define PUT_CH(ch)                                                                                                                         \
    do {                                                                                                                                   \
        if (g->w) draw_glyph(s, f, g, x, y, c);                                                                                            \
    } while (0)
#endif
    /* a little too long: close the letters up by a pixel here and there, rather than lose the end */
    int len = (int)strlen(t), over = gfx_text_w(f, t) - maxw;
    if (over <= (len + 1) / 2 && len > 1) {
        int x0 = x, done = 0;
        for (int i = 0; i < len; i++) {
            const FGlyph *g = glyph(f, t[i]);
            PUT_CH(t[i]);
            int cut = (i + 1) * over / (len - 1) > done ? 1 : 0;
            done += cut;
            x += g->adv - cut;
        }
        return x - x0;
    }
    int dots = gfx_text_w(f, "..");
    int w = 0, x0 = x;
    for (; *t; t++) {
        const FGlyph *g = glyph(f, *t);
        if (w + g->adv + dots > maxw) break;
        PUT_CH(*t);
        x += g->adv;
        w += g->adv;
    }
    x += gfx_text(s, f, x, y, "..", c);
    return x - x0;
}

static int cover(int px, int py, int cx4, int cy4, int r4in2, int r4out2)
{
    int n = 0;
    for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
            int dx = px * 4 + sx * 1 + 0 - cx4 + 0, dy = py * 4 + sy - cy4;
            dx = dx * 2 + 1;
            dy = dy * 2 + 1;
            int d2 = dx * dx + dy * dy;
            if (d2 <= r4out2 && d2 >= r4in2) n++;
        }
    return n;
}

#define MASK_RMAX 16
static uint8_t *s_discMask[MASK_RMAX + 1], *s_ringMask[MASK_RMAX + 1];
static uint8_t s_maskBuf[2][MASK_RMAX + 1][(2 * MASK_RMAX + 3) * (2 * MASK_RMAX + 3)];

static const uint8_t *mask_for(int r, int ring)
{
    if (r < 0 || r > MASK_RMAX) return NULL;
    uint8_t **slot = ring ? &s_ringMask[r] : &s_discMask[r];
    if (*slot) return *slot;
    uint8_t *m = s_maskBuf[ring][r];
    int d = 2 * r + 3, cx4 = (r + 1) * 4 + 2, cy4 = cx4;
    int ro = (r * 4 + 2) * 2;
    ro *= ro;
    int ri = (r * 4 - 2) * 2;
    ri = ring ? ri * ri : -1;
    for (int y = 0; y < d; y++)
        for (int x = 0; x < d; x++) m[y * d + x] = (uint8_t)cover(x, y, cx4, cy4, ri, ro);
    *slot = m;
    return m;
}

static void draw_mask(Surf *s, int cx, int cy, int r, Col c, int ring)
{
    const uint8_t *m = mask_for(r, ring);
    if (!m) return;
    int d = 2 * r + 3, x0 = cx - r - 1, y0 = cy - r - 1;
    int br = c & 31, bg = (c >> 5) & 31, bb = (c >> 10) & 31;
    int inside = x0 >= 0 && y0 >= 0 && x0 + d <= GW && y0 + d <= GH;
    for (int y = 0; y < d; y++) {
        Col *row = s->px + (y0 + y) * STRIDE + x0;
        for (int x = 0; x < d; x++) {
            int a = m[y * d + x];
            if (!a) continue;
            if (inside) {
#ifdef HITEXT
                tl_blend(s, x0 + x, y0 + y, 1, 1, c, a);
#endif
                row[x] = a >= 16 ? c : mix_pre(row[x], br, bg, bb, a);
            } else gfx_pixel_blend(s, x0 + x, y0 + y, c, a);
        }
    }
}

void gfx_disc(Surf *s, int cx, int cy, int r, Col c) { draw_mask(s, cx, cy, r, c, 0); }
void gfx_ring(Surf *s, int cx, int cy, int r, Col c) { draw_mask(s, cx, cy, r, c, 1); }

void gfx_line(Surf *s, int x0, int y0, int x1, int y1, Col c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    if (adx == 0 && ady == 0) {
        gfx_pixel_blend(s, x0, y0, c, 16);
        return;
    }
    if (adx >= ady) {
        if (x1 < x0) {
            int t = x0;
            x0 = x1;
            x1 = t;
            t = y0;
            y0 = y1;
            y1 = t;
            dy = -dy;
        }
        int grad = (dy * 256) / adx, y = y0 * 256 + 128;
        for (int x = x0; x <= x1; x++, y += grad) {
            int yi = y >> 8, fr = (y & 255) >> 4;
            gfx_pixel_blend(s, x, yi, c, 16 - fr);
            gfx_pixel_blend(s, x, yi + 1, c, fr);
        }
    } else {
        if (y1 < y0) {
            int t = x0;
            x0 = x1;
            x1 = t;
            t = y0;
            y0 = y1;
            y1 = t;
            dx = -dx;
        }
        int grad = (dx * 256) / ady, x = x0 * 256 + 128;
        for (int y = y0; y <= y1; y++, x += grad) {
            int xi = x >> 8, fr = (x & 255) >> 4;
            gfx_pixel_blend(s, xi, y, c, 16 - fr);
            gfx_pixel_blend(s, xi + 1, y, c, fr);
        }
    }
}

static void polar(int cx, int cy, int r16, int ang256, int *x, int *y)
{
    int sn = g_sine256[ang256 & 255], cs = g_sine256[(ang256 + 64) & 255];
    *x = cx * 16 + ((sn * r16) >> 15);
    *y = cy * 16 - ((cs * r16) >> 15);
}

/* for the guide: the plain (not pixel) fonts, and text blended into any 15-bit buffer of width bw */
const FFont *gfx_font_std(int which, int hi)
{
#ifdef HITEXT
    if (hi) return which == 0 ? &FH_STD_SMALL : which == 1 ? &FH_STD_BODY : &FH_STD_TITLE;
#endif
    (void)hi;
    return which == 0 ? &FONT_SMALL : which == 1 ? &FONT_BODY : &FONT_TITLE;
}

int gfx_font_w(const FFont *f, const char *t)
{
    int w = 0;
    for (; *t; t++) w += glyph(f, *t)->adv;
    return w;
}

void gfx_font_put(uint16_t *buf, int bw, int bh, const FFont *f, int x, int y, const char *t, Col c)
{
    int br = c & 31, bg = (c >> 5) & 31, bb = (c >> 10) & 31;
    for (; *t; t++) {
        const FGlyph *g = glyph(f, *t);
        if (g->w) {
            const uint8_t *bits = f->bits + g->off;
            int gx = x + g->x, gy = y + g->y, n = 0;
            for (int j = 0; j < g->h; j++)
                for (int i = 0; i < g->w; i++, n++) {
                    int nib = (bits[n >> 1] >> ((n & 1) * 4)) & 15, px = gx + i, py = gy + j;
                    if (!nib || px < 0 || py < 0 || px >= bw || py >= bh) continue;
                    uint16_t *d = buf + py * bw + px;
                    *d = (uint16_t)((nib == 15 ? c : mix_pre(*d, br, bg, bb, k_nibA[nib])) | 0x8000);
                }
        }
        x += g->adv;
    }
}

/* Clean vector shapes: round-capped strokes with exact coverage. On a 960x544 screen they go on the smooth layer at twice
   the resolution; elsewhere they are blended into the buffer. All shapes of one call are merged first, so joints don't darken. */
#define VM_MAX 112
static uint8_t s_vm[VM_MAX * VM_MAX];
static int s_vx0, s_vy0, s_vw, s_vh, s_vsc, s_vk, s_vox, s_voy, s_vraw; /* s_vraw: the colour is used as it is, not mapped by the theme */

static void vm_begin(Surf *s, float cx, float cy, float rad)
{
    s_vsc = 1;
    s_vk = -1;
    s_vox = s_voy = 0;
#ifdef HITEXT
    if (WIDE) {
        int k = tl_find(s, &s_vox, &s_voy);
        if (k >= 0) s_vk = k, s_vsc = 2;
    }
#endif
    float sc = (float)s_vsc;
    s_vx0 = (int)((cx - rad) * sc);
    s_vy0 = (int)((cy - rad) * sc);
    s_vw = (int)(rad * 2 * sc) + 3;
    s_vh = s_vw;
    if (s_vw > VM_MAX) s_vw = s_vh = VM_MAX;
    memset(s_vm, 0, sizeof(s_vm));
}

/* a stroke from (x0,y0) to (x1,y1), in pixels of the normal screen, half width hw */
static void vm_cap(float x0, float y0, float x1, float y1, float hw)
{
    float sc = (float)s_vsc;
    x0 *= sc, y0 *= sc, x1 *= sc, y1 *= sc, hw *= sc;
    float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
    int bx0 = (int)(fminf(x0, x1) - hw - 1) - s_vx0, bx1 = (int)(fmaxf(x0, x1) + hw + 2) - s_vx0;
    int by0 = (int)(fminf(y0, y1) - hw - 1) - s_vy0, by1 = (int)(fmaxf(y0, y1) + hw + 2) - s_vy0;
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 > s_vw) bx1 = s_vw;
    if (by1 > s_vh) by1 = s_vh;
    for (int j = by0; j < by1; j++)
        for (int i = bx0; i < bx1; i++) {
            float px = (float)(i + s_vx0) + 0.5f - x0, py = (float)(j + s_vy0) + 0.5f - y0;
            float t = l2 > 0 ? (px * dx + py * dy) / l2 : 0;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            float ex = px - t * dx, ey = py - t * dy;
            float d = sqrtf(ex * ex + ey * ey);
            float cv = hw - d + 0.5f;
            if (cv <= 0) continue;
            int v = cv >= 1 ? 255 : (int)(cv * 255);
            if (v > s_vm[j * VM_MAX + i]) s_vm[j * VM_MAX + i] = (uint8_t)v;
        }
}

/* an arc around (cx,cy), radius r, from angle a0 to a1 (256 = a full turn, 0 = up) */
static void vm_arc(float cx, float cy, float r, int a0, int a1, float hw)
{
    if (a1 < a0) return;
    int n = (a1 - a0) / 4 + 1;
    float px = 0, py = 0;
    for (int i = 0; i <= n; i++) {
        float a = (float)(a0 + (a1 - a0) * i / (float)n) * (6.2831853f / 256.f);
        float x = cx + sinf(a) * r, y = cy - cosf(a) * r;
        if (i) vm_cap(px, py, x, y, hw);
        else vm_cap(x, y, x, y, hw);
        px = x, py = y;
    }
}

static void vm_flush(Surf *s, Col c)
{
#ifdef HITEXT
    if (s_vk >= 0) {
        Col col = (Col)(((s_textMap && !s_crisp && !s_vraw) ? (s_dstMap ? s_dstMap : s_textMap)(c) : c) & 0x7FFF); /* drawn things are mapped like the picture, not like letters */
        int cr = col & 31, cg = (col >> 5) & 31, cb = (col >> 10) & 31, k = s_vk;
        for (int j = 0; j < s_vh; j++)
            for (int i = 0; i < s_vw; i++) {
                int v = s_vm[j * VM_MAX + i];
                int px = s_vx0 + i, py = s_vy0 + j;
                if (!v || px < 0 || py < 0 || px >= GW * 2 || py >= GH * 2) continue;
                int tx = s_vox * 2 + px, ty = s_voy * 2 + py;
                if (tx >= TLW || ty >= TLH) continue;
                int a = (v * 16 + 127) / 255, q = ty * TLW + tx, old = s_tla[k][q];
                if (!a) continue;
                if (!old || a >= 16) {
                    s_tla[k][q] = (uint8_t)a;
                    s_tlc[k][q] = col;
                } else if (a > old) {
                    s_tla[k][q] = (uint8_t)a;
                    s_tlc[k][q] = (Col)(mix_pre(s_tlc[k][q], cr, cg, cb, 16 * (a - old) / (16 - old)) & 0x7FFF);
                } else s_tlc[k][q] = (Col)(mix_pre(s_tlc[k][q], cr, cg, cb, a) & 0x7FFF);
            }
        return;
    }
#endif
    if (s_textMap && !s_crisp && !s_vraw) { /* the colours are mapped as the letters' are, so the soft edges stay in the theme */
        Col (*dm)(Col) = s_dstMap ? s_dstMap : s_textMap;
        Col fm = dm(c);
        int fr = fm & 31, fg = (fm >> 5) & 31, fb = (fm >> 10) & 31;
        for (int j = 0; j < s_vh; j++)
            for (int i = 0; i < s_vw; i++) {
                int v = s_vm[j * VM_MAX + i], a = (v * 16 + 127) / 255, px = s_vx0 + i, py = s_vy0 + j;
                if (!a || (unsigned)px >= GW || (unsigned)py >= GH) continue;
                Col *d = s->px + py * STRIDE + px;
                *d = (Col)((a >= 16 ? fm : mix_pre(dm(*d), fr, fg, fb, a)) & 0x7FFF);
            }
        return;
    }
    for (int j = 0; j < s_vh; j++)
        for (int i = 0; i < s_vw; i++) {
            int v = s_vm[j * VM_MAX + i], a = (v * 16 + 127) / 255;
            if (a) gfx_pixel_blend(s, s_vx0 + i, s_vy0 + j, c, a);
        }
}

/* filled triangle with soft edges: corners in pixels of the normal screen */
static void vm_tri(float ax, float ay, float bx, float by, float cx, float cy)
{
    float sc = (float)s_vsc, q[6] = { ax * sc, ay * sc, bx * sc, by * sc, cx * sc, cy * sc };
    float area = (q[2] - q[0]) * (q[5] - q[1]) - (q[3] - q[1]) * (q[4] - q[0]), sg = area < 0 ? -1.f : 1.f;
    int x0 = (int)(fminf(ax, fminf(bx, cx)) * sc) - 1 - s_vx0, x1 = (int)(fmaxf(ax, fmaxf(bx, cx)) * sc) + 2 - s_vx0;
    int y0 = (int)(fminf(ay, fminf(by, cy)) * sc) - 1 - s_vy0, y1 = (int)(fmaxf(ay, fmaxf(by, cy)) * sc) + 2 - s_vy0;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > s_vw) x1 = s_vw;
    if (y1 > s_vh) y1 = s_vh;
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++) {
            float px = (float)(i + s_vx0) + 0.5f, py = (float)(j + s_vy0) + 0.5f, best = -1e9f;
            for (int k = 0; k < 3; k++) {
                float ex0 = q[2 * k], ey0 = q[2 * k + 1], ex1 = q[2 * ((k + 1) % 3)], ey1 = q[2 * ((k + 1) % 3) + 1];
                float dx = ex1 - ex0, dy = ey1 - ey0, l = sqrtf(dx * dx + dy * dy);
                float d = sg * ((px - ex0) * dy - (py - ey0) * dx) / (l > 0 ? l : 1);
                if (d > best) best = d;
            }
            float cv = 0.5f - best;
            if (cv <= 0) continue;
            int v = cv >= 1 ? 255 : (int)(cv * 255);
            if (v > s_vm[j * VM_MAX + i]) s_vm[j * VM_MAX + i] = (uint8_t)v;
        }
}

/* a triangle in the box x,y,w,h pointing right (0), left (1), down (2) or up (3) */
void gfx_tri(Surf *s, int x, int y, int w, int h, int dir, Col c)
{
    float x0 = (float)x, y0 = (float)y, x1 = (float)(x + w), y1 = (float)(y + h), mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
    vm_begin(s, mx, my, (float)(w > h ? w : h) / 2 + 2.f);
    if (dir == 0) vm_tri(x0, y0, x0, y1, x1, my);
    else if (dir == 1) vm_tri(x1, y0, x1, y1, x0, my);
    else if (dir == 2) vm_tri(x0, y0, x1, y0, mx, y1);
    else vm_tri(x0, y1, x1, y1, mx, y0);
    vm_flush(s, c);
}

/* the metronome: a tall body with the arm swinging on it. (x,y) is the top left of a 10 x 12 cell */
void gfx_icon_metro(Surf *s, int x, int y, Col c)
{
    float cx = x + 5.f;
    vm_begin(s, cx, y + 6.f, 8.f);
    float hw = s_vsc == 1 ? 0.8f : 0.6f;
    vm_cap(cx - 1.4f, y + 0.8f, x + 0.6f, y + 11.2f, hw);
    vm_cap(cx + 1.4f, y + 0.8f, x + 9.4f, y + 11.2f, hw);
    vm_cap(cx - 1.4f, y + 0.8f, cx + 1.4f, y + 0.8f, hw);
    vm_cap(x + 0.6f, y + 11.2f, x + 9.4f, y + 11.2f, hw);
    vm_cap(cx - 0.6f, y + 9.4f, cx + 2.4f, y + 2.6f, hw * 0.9f);
    vm_cap(cx + 2.1f, y + 3.6f, cx + 2.1f, y + 3.6f, 1.3f);
    vm_flush(s, c);
}

/* a true round dot (centre in pixels of the normal screen) */
void gfx_dot(Surf *s, float cx, float cy, float r, Col c)
{
    vm_begin(s, cx, cy, r + 1.f);
    vm_cap(cx, cy, cx, cy, r);
    s_vraw = 1;
    vm_flush(s, c);
    s_vraw = 0;
}

/* the help button: a ring with a question mark in it */
void gfx_icon_help(Surf *s, float cx, float cy, Col c)
{
    vm_begin(s, cx, cy, 8.f);
    vm_arc(cx, cy, 5.6f, -128, 127, 0.7f);
    vm_flush(s, c);
    vm_begin(s, cx, cy, 8.f);
    float hx = cx, hy = cy - 1.5f, r = 2.1f;
    vm_arc(hx, hy, r, -80, 66, 0.65f);
    float a = 66 * (6.2831853f / 256.f), ex = hx + sinf(a) * r, ey = hy - cosf(a) * r;
    vm_cap(ex, ey, cx, cy + 0.8f, 0.65f);
    vm_cap(cx, cy + 3.2f, cx, cy + 3.2f, 0.8f);
    vm_flush(s, c);
}

static void gfx_knob_flat(Surf *s, int cx, int cy, int r, int val, int min, int max, int bipolar, int focus)
{
    if (max <= min) max = min + 1;
    int t = (val - min) * 192 / (max - min);
    int aVal = -96 + t;
    int lo = bipolar ? (aVal < 0 ? aVal : 0) : -96, hi = bipolar ? (aVal < 0 ? 0 : aVal) : aVal;
    float fx = cx + 0.5f, fy = cy + 0.5f, ra = r + 1.5f, hw = 1.0f;
    vm_begin(s, fx, fy, (float)r + 6.f);
    vm_arc(fx, fy, ra, -96, 96, hw);
    vm_flush(s, C_HILITE);
    vm_begin(s, fx, fy, (float)r + 6.f);
    if (hi > lo) vm_arc(fx, fy, ra, lo, hi, hw);
    vm_flush(s, C_KNOB);
    vm_begin(s, fx, fy, (float)r + 6.f);
    float na = (float)aVal * (6.2831853f / 256.f);
    vm_cap(fx, fy, fx + sinf(na) * (r - 0.5f), fy - cosf(na) * (r - 0.5f), 0.8f);
    vm_flush(s, C_TEXT);
    if (focus) {
        vm_begin(s, fx, fy, (float)r + 6.f);
        vm_arc(fx, fy, r + 4.f, -128, 127, 0.6f);
        vm_flush(s, C_ACCENT);
    }
}

void gfx_knob(Surf *s, int cx, int cy, int r, int val, int min, int max, int bipolar, int focus)
{
    if (max <= min) max = min + 1;
    int t = (val - min) * 192 / (max - min);
    int a0 = -96, aVal = -96 + t, aMid = 0;
    if (g_flat) { /* just the arc and the needle, drawn as clean vectors */
        gfx_knob_flat(s, cx, cy, r, val, min, max, bipolar, focus);
#ifdef DSFL_SIM
        int fr = focus ? r + 4 : r + 2;
        sim_obj_add(s, cx - fr, cy - fr, fr * 2 + 1, fr * 2 + 1, "(knob)");
#endif
        return;
    }
    gfx_disc(s, cx, cy, r + 2, C_BORDER);
    gfx_disc(s, cx, cy, r, HEXC(0x535353));
    gfx_disc(s, cx, cy - 1, r - 2, HEXC(0x616161));
    int from = bipolar ? (aVal < aMid ? aVal : aMid) : a0, to = bipolar ? (aVal < aMid ? aMid : aVal) : aVal;
    for (int a = -96; a <= 96; a += 2) {
        int x, y;
        polar(cx, cy, (r + 2) * 16, a, &x, &y);
        int on = a >= from && a <= to;
        gfx_pixel_blend(s, (x + 8) >> 4, (y + 8) >> 4, on ? C_ACCENT : HEXC(0x3C3C3C), on ? 16 : 10);
    }
    int ex, ey;
    polar(cx, cy, (r - 1) * 16, aVal, &ex, &ey);
    gfx_line(s, cx, cy, (ex + 8) >> 4, (ey + 8) >> 4, C_TEXT);
    if (focus) gfx_ring(s, cx, cy, r + 4, C_ACCENT);
#ifdef DSFL_SIM
    int rr = focus ? r + 4 : r + 2;
    sim_obj_add(s, cx - rr, cy - rr, rr * 2 + 1, rr * 2 + 1, "(knob)");
#endif
}

void gfx_led(Surf *s, int cx, int cy, int on, Col onCol)
{
    if (g_flat) { /* a square switch */
        gfx_fill(s, cx - 4, cy - 4, 8, 8, C_BORDER);
        gfx_fill(s, cx - 3, cy - 3, 6, 6, on ? onCol : HEXC(0x4E4E4E));
        return;
    }
    gfx_disc(s, cx, cy, 4, C_BORDER);
    gfx_disc(s, cx, cy, 3, on ? onCol : HEXC(0x4E4E4E));
    if (on) gfx_disc(s, cx - 1, cy - 1, 1, gfx_mix(onCol, HEXC(0xFFFFFF), 8));
}

void gfx_meter(Surf *s, int x, int y, int w, int h, int pct)
{
    if (pct > 100) pct = 100;
    int fillH = pct * h / 100, g70 = h * 70 / 100, g90 = h * 90 / 100;
    gfx_fill(s, x, y, w, h - fillH, HEXC(0x191919));
    int a = fillH < g70 ? fillH : g70;
    gfx_fill(s, x, y + h - a, w, a, HEXC(0x6CC54A));
    if (fillH > g70) {
        int b = (fillH < g90 ? fillH : g90) - g70;
        gfx_fill(s, x, y + h - g70 - b, w, b, HEXC(0xE0C341));
    }
    if (fillH > g90) gfx_fill(s, x, y + h - fillH, w, fillH - g90, HEXC(0xE45B45));
}

int gfx_text_big(Surf *s, const FFont *f, int x, int y, const char *t, int scale, Col top, Col bot, Col outline, int shine)
{
    int h = f->height * scale, w = 0;
    for (const char *q = t; *q; q++) w += glyph(f, *q)->adv * scale;
    for (int pass = 0; pass < 2; pass++) {
        int cx = x;
        for (const char *q = t; *q; q++) {
            const FGlyph *gl = glyph(f, *q);
            const uint8_t *bits = f->bits + gl->off;
            int n = 0;
            for (int j = 0; j < gl->h; j++)
                for (int i = 0; i < gl->w; i++, n++) {
                    int nib = (bits[n >> 1] >> ((n & 1) * 4)) & 15;
                    if (!nib || (pass == 0 && nib < 6)) continue;
                    int px = cx + (gl->x + i) * scale, py = y + (gl->y + j) * scale;
                    if (pass == 0) {
                        gfx_fill(s, px - 1, py - 1, scale + 2, scale + 2, outline);
                        continue;
                    }
                    int rel = (py - y) * 16 / (h ? h : 1);
                    Col c = gfx_mix(top, bot, rel);
                    int d = (px - x) + (py - y) / 2 - shine;
                    if (d >= 0 && d < 10) c = gfx_mix(c, 0xFFFF, d < 5 ? 8 + d : 18 - d);
                    if (nib >= 14) gfx_fill(s, px, py, scale, scale, c);
                    else gfx_blend(s, px, py, scale, scale, c, k_nibA[nib]);
                }
            cx += gl->adv * scale;
        }
    }
    return w;
}

static const uint16_t k_tiny[11] = { 075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717, 011244 };
int gfx_tiny(Surf *s, int x, int y, const char *t, Col c)
{
    int x0 = x;
    for (; *t; t++) {
        int k = *t >= '0' && *t <= '9' ? *t - '0' : *t == '/' ? 10 : -1;
        if (k >= 0)
            for (int j = 0; j < 5; j++)
                for (int i = 0; i < 3; i++)
                    if (k_tiny[k] >> (14 - (j * 3 + i)) & 1) gfx_pixel_blend(s, x + i, y + j, c, 16);
        x += 4;
    }
    return x - x0 - 1;
}
