#include <stdio.h>
#include <string.h>

#include "views.h"
#include "ui.h"
#include "skin.h"

static Col s_px[STRIDE * GH];
static Surf s_card = { s_px };

static void pill(Surf *s, int x, int y, const char *t, Col c)
{
    int w = gfx_text_w(F_SMALL, t) + 10;
    gfx_round(s, x, y, w, 13, c);
    gfx_text(s, F_SMALL, x + 5, y + 1, t, C_TEXT_DARK);
}

static int song_bars(const Project *p)
{
    int b = p->songMode ? engine_song_bars(p) : 0;
    return b ? b : (p->pat[p->curPat].lenSteps + 15) / 16;
}

void share_draw_card(const App *a, Surf *s, int ox, int oy)
{
    const Project *p = &a->proj;
    char t[48];
    gfx_grad(s, ox, oy, GW, GH, HEXC(0x3C3C3C), HEXC(0x191919));
    for (int i = -GH; i < GW; i += 12) gfx_line(s, ox + i, oy + GH, ox + i + GH, oy, HEXC(0x353535));
    gfx_round(s, ox + 6, oy + 6, GW - 12, GH - 12, HEXC(0x1D1D1D));
    gfx_round(s, ox + 7, oy + 7, GW - 14, GH - 14, HEXC(0x404040));

    if (p->name[0]) snprintf(t, sizeof(t), "%s", p->name);
    else snprintf(t, sizeof(t), "My beat");
    gfx_disc(s, ox + 20, oy + 22, 5, C_ACCENT);
    gfx_fill(s, ox + 21, oy + 15, 3, 2, C_GREEN);
    if (gfx_text_w(F_TITLE, t) * 2 <= GW - 46)
        gfx_text_big(s, F_TITLE, ox + 30, oy + 12, t, 2, HEXC(0xFFFFFF), HEXC(0xD4D4D4), HEXC(0x131313), -1000);
    else gfx_text_fit(s, F_TITLE, ox + 30, oy + 16, GW - 46, t, HEXC(0xFFFFFF));
    int bars = song_bars(p);
    uint32_t sec = (uint32_t)bars * 4 * 60 / (p->bpm ? p->bpm : 120);
    snprintf(t, sizeof(t), "%d BPM", p->bpm);
    pill(s, ox + 14, oy + 46, t, C_ACCENT);
    snprintf(t, sizeof(t), "%lu:%02lu", (unsigned long)(sec / 60), (unsigned long)(sec % 60));
    pill(s, ox + 72, oy + 46, t, C_GREEN);
    snprintf(t, sizeof(t), "%d bar%s  %d ch", bars, bars == 1 ? "" : "s", p->numChannels);
    pill(s, ox + 118, oy + 46, t, HEXC(0x7FB7D6));

    int gx = ox + 14, gy = oy + 66, gw = GW - 28, gh = 98;
    gfx_round(s, gx - 2, gy - 2, gw + 4, gh + 4, HEXC(0x171717));
    if (p->songMode && engine_song_bars(p)) {
        int sb = engine_song_bars(p), th = gh / engine_tracks(p);
        for (int i = 0; i < DSFL_MAX_CLIPS; i++) {
            const Clip *c = &p->clips[i];
            if (!c->used) continue;
            int len = engine_clip_bars(p, c);
            int x0 = gx + c->bar * gw / sb, x1 = gx + (c->bar + len) * gw / sb;
            gfx_round(s, x0, gy + c->track * th + 1, x1 - x0 - 1 > 1 ? x1 - x0 - 1 : 1, th - 2,
                    (c->flags & CLIP_AUDIO) ? HEXC(0x4FA7B8) : PAT_COL(p->pat[c->pat].color));
        }
    } else {
        const Pattern *pt = &p->pat[p->curPat];
        int rows = p->numChannels > 8 ? 8 : p->numChannels, steps = pt->lenSteps;
        int ch = rows ? gh / rows : gh, cw = gw / steps;
        for (int r = 0; r < rows; r++)
            for (int k = 0; k < steps; k++) {
                int on = pt->steps[r][k].on;
                for (int n = 0; n < p->noteCount && !on; n++)
                    on = p->notes[n].pat == p->curPat && p->notes[n].ch == r && p->notes[n].start / DSFL_TICKS_PER_STEP == k;
                gfx_fill(s, gx + k * cw, gy + r * ch + 1, cw - 1, ch - 2, on ? C_STEP_ON : ((k / 4) & 1 ? C_STEP_B : C_STEP_A));
            }
    }
    gfx_text_r(s, F_SMALL, ox + GW - 12, oy + GH - 22, "PSP-Live by @skerhex, from DS-FL by @y2krazy", HEXC(0x9F9F9F));
}

static uint32_t s_crcT[256];
static uint32_t crc_up(uint32_t c, const uint8_t *d, uint32_t n)
{
    if (!s_crcT[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t k = i;
            for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320u ^ (k >> 1) : k >> 1;
            s_crcT[i] = k;
        }
    for (uint32_t i = 0; i < n; i++) c = s_crcT[(c ^ d[i]) & 255] ^ (c >> 8);
    return c;
}

typedef struct {
    FILE *f;
    uint32_t crc, a1, a2;
    int ok;
} PngW;
static void put(PngW *w, const void *d, uint32_t n, int adler)
{
    const uint8_t *b = (const uint8_t *)d;
    if (fwrite(b, 1, n, w->f) != n) w->ok = 0;
    w->crc = crc_up(w->crc, b, n);
    if (adler)
        for (uint32_t i = 0; i < n; i++) {
            w->a1 = (w->a1 + b[i]) % 65521;
            w->a2 = (w->a2 + w->a1) % 65521;
        }
}
static void be32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)(v >> 24);
    b[1] = (uint8_t)(v >> 16);
    b[2] = (uint8_t)(v >> 8);
    b[3] = (uint8_t)v;
}

static void chunk_start(PngW *w, const char *type, uint32_t len)
{
    uint8_t b[4];
    be32(b, len);
    fwrite(b, 1, 4, w->f);
    w->crc = 0xFFFFFFFFu;
    put(w, type, 4, 0);
}
static void chunk_end(PngW *w)
{
    uint8_t b[4];
    be32(b, w->crc ^ 0xFFFFFFFFu);
    if (fwrite(b, 1, 4, w->f) != 4) w->ok = 0;
}

static int png_write(const char *path, const Surf *s, int scale)
{
    const uint32_t W = GW * scale, H = GH * scale, row = 1 + W * 3, raw = row * H;
    const uint32_t blocks = (raw + 65534) / 65535, zlen = 2 + blocks * 5 + raw + 4;
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    PngW w = { f, 0, 1, 0, 1 };
    static const uint8_t sig[8] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
    fwrite(sig, 1, 8, f);
    uint8_t ih[13];
    be32(ih, W);
    be32(ih + 4, H);
    ih[8] = 8;
    ih[9] = 2;
    ih[10] = ih[11] = ih[12] = 0;
    chunk_start(&w, "IHDR", 13);
    put(&w, ih, 13, 0);
    chunk_end(&w);

    chunk_start(&w, "IDAT", zlen);
    static const uint8_t zh[2] = { 0x78, 0x01 };
    put(&w, zh, 2, 0);
    static uint8_t line[1 + 256 * 2 * 3];
    uint32_t left = raw, inBlock = 0;
    for (uint32_t y = 0; y < H; y++) {
        line[0] = 0;
        const Col *src = s->px + (y / scale) * STRIDE;
        for (uint32_t x = 0; x < W; x++) {
            Col c = skin_map(src[x / scale]);
            line[1 + x * 3] = (uint8_t)((c & 31) * 255 / 31);
            line[2 + x * 3] = (uint8_t)(((c >> 5) & 31) * 255 / 31);
            line[3 + x * 3] = (uint8_t)(((c >> 10) & 31) * 255 / 31);
        }
        for (uint32_t o = 0; o < row;) {
            if (!inBlock) {
                uint32_t n = left > 65535 ? 65535 : left;
                uint8_t bh[5] = { (uint8_t)(left <= 65535), (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)~n, (uint8_t)(~n >> 8) };
                put(&w, bh, 5, 0);
                inBlock = n;
            }
            uint32_t n = row - o < inBlock ? row - o : inBlock;
            put(&w, line + o, n, 1);
            o += n;
            inBlock -= n;
            left -= n;
        }
    }
    uint8_t ad[4];
    be32(ad, (w.a2 << 16) | w.a1);
    put(&w, ad, 4, 0);
    chunk_end(&w);
    chunk_start(&w, "IEND", 0);
    chunk_end(&w);
    if (fclose(f) != 0) w.ok = 0;
    if (!w.ok) remove(path);
    return w.ok;
}

/* the card keeps the DS size */
static int card_png(const App *a, const char *path, int scale)
{
#ifdef DSFL_PSP
    int was = g_gw;
    g_gw = 256;
#endif
    share_draw_card(a, &s_card, 0, 0);
    int ok = png_write(path, &s_card, scale);
#ifdef DSFL_PSP
    g_gw = was;
#endif
    return ok;
}

int share_write_card(const App *a, const char *wavPath, char *pngPath, int pngLen)
{
    snprintf(pngPath, pngLen, "%s", wavPath);
    char *dot = strrchr(pngPath, '.');
    if (!dot || (int)(dot - pngPath) + 5 > pngLen) return 0;
    strcpy(dot, ".png");
    return card_png(a, pngPath, 2);
}

int share_write_png(const App *a, const char *path) { return card_png(a, path, 1); }
