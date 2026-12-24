/* The start screen: a pattern of cubes. They rise one by one, light up with the notes of the start sound
   (psp/intro.c is drawn in step with instr_render_chime), and the name is written as the last chord lands. */
#include "intro.h"

#include <math.h>
#include <string.h>

#include "gfx.h"
#include "input.h"
#include "plat.h"
#include "skin.h"
#include "theme.h"
#include "title_data.h"
#ifdef HITEXT
#include "title_hi_data.h"
#endif

/* the story, in frames (60 a second), as the start sound has it: a hit at 75, seven bells from 81, a chord at 160 */
#define HIT_AT 75
#define BELL_AT 81
#define PEN_AT 126 /* the name starts to be written */
#define DONE_AT 160 /* the last letter is written: the chord */
#define SUB_AT 158
#define BY_AT 170

/* the cubes */
#define COLS 16
#define ROWS 4
#define CUBE 18
#define PITCH_X 27
#define PITCH_Y 21
#define GX0 ((SCR_W - ((COLS - 1) * PITCH_X + CUBE)) / 2)
#define GY0 132

/* the title */
#define TITLE_X ((SCR_W - TITLE_W) / 2)
#define TITLE_Y 32
#define WOBBLE 56 /* columns behind the pen that are still trembling */

/* The start screen is drawn on its own canvas: on the Vita at the real 960x544 (the name, letters and round things are
   made for it), on the PSP at 480x272. Positions are in PSP pixels ("units"); K says how many canvas pixels make one. */
#ifdef HITEXT
#define K 2
static uint16_t s_cv[SCR_W * 2 * SCR_H * 2];
#else
#define K 1
#endif
#define CW (SCR_W * K)
#define CH (SCR_H * K)
static uint16_t *s_out;

static inline Col mix(Col a, Col b, int a16)
{
    if (a16 <= 0) return a;
    if (a16 >= 16) return b;
    int ar = a & 31, ag = (a >> 5) & 31, ab = (a >> 10) & 31;
    int r = ar + ((((b & 31) - ar) * a16) >> 4);
    int g = ag + (((((b >> 5) & 31) - ag) * a16) >> 4);
    int bl = ab + (((((b >> 10) & 31) - ab) * a16) >> 4);
    return (Col)(r | (g << 5) | (bl << 10) | 0x8000);
}

/* a canvas pixel; t: 0..16 */
static void blend(int x, int y, Col c, int t)
{
    if ((unsigned)x >= (unsigned)CW || (unsigned)y >= (unsigned)CH || t <= 0) return;
    uint16_t *d = s_out + y * CW + x;
    *d = t >= 16 ? c : mix(*d, c, t);
}

/* a rectangle in units */
static void fillu(int x, int y, int w, int h, Col c, int t)
{
    for (int j = y * K; j < (y + h) * K; j++)
        for (int i = x * K; i < (x + w) * K; i++) blend(i, j, c, t);
}

static float ease(float t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }

static uint32_t hash(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t h = a * 374761393u + b * 668265263u + c * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

typedef struct {
    Col ink, orange, blue, bg;
} Pal;

/* a cube of a step sequencer: a face and a lip. e: how lit (0..16), lit: 1 orange, 0 blue, t: how much of it is there */
static void cube(const Pal *p, int x, int y, int lift, int e, int orange, int t)
{
    const Col lit = orange ? p->orange : p->blue;
    Col face = mix(p->bg, p->ink, 2), lip = mix(p->bg, p->ink, 4), edge = mix(p->bg, p->ink, 7), top = mix(p->bg, HEXC(0xFFFFFF), 6);
    if (e > 0) {
        face = mix(face, lit, e);
        lip = mix(lip, mix(lit, p->ink, 5), e);
        edge = mix(edge, mix(lit, p->ink, 7), e);
        top = mix(top, mix(lit, HEXC(0xFFFFFF), 6), e);
        int g = e > 8 ? (e - 8) / 4 + 1 : 0; /* the glow */
        if (g) fillu(x - 2, y - lift - 2, CUBE + 4, CUBE + 4, lit, g * t / 16);
    } else if (lift) fillu(x + 2, y + CUBE - 2, CUBE - 2, 3, p->ink, 2 * t / 16); /* the shadow of a raised cube */
    int y0 = y - lift;
    for (int j = 0; j < CUBE; j++) {
        int in = (j == 0 || j == CUBE - 1) ? 1 : 0;
        Col row = j < CUBE - 4 ? face : lip;
        for (int i = in; i < CUBE - in; i++) {
            Col c = row;
            if (i == 0 || i == CUBE - 1 || j == 0 || j == CUBE - 1) c = edge;
            else if (j == 1) c = top;
            fillu(x + i, y0 + j, 1, 1, c, t);
        }
    }
}
/* how a cube looks at this frame, from the sound: the hit, the bells, the chord, then the loop that waits for you */
static void cell(int c, int r, int f, int *e, int *lift, int *orange)
{
    static const int8_t bellRow[7] = { 3, 2, 1, 3, 1, 0, 0 };
    static const int8_t bellCol[7] = { 0, 2, 5, 7, 9, 12, 14 };
    int steady = ((c * 3 + r * 5) % 7 == 0) || (r == 3 && c % 4 == 0 && c);
    *e = *lift = *orange = 0;
    if (f > 12 && f < HIT_AT && !(hash(c, r, f / 4) & 31)) *e = 3; /* the crackle of the needle that is not there */
    if (f >= HIT_AT && f < HIT_AT + 24) { /* the hit: a shiver through all of them, the low row lights */
        int k = 16 - (f - HIT_AT) * 16 / 24;
        *lift = k / 4 - (c & 1);
        if (r == 3 && c % 4 == 0) {
            *e = k;
            *orange = 1;
        }
    }
    for (int k = 0; k < 7; k++) {
        int age = f - (BELL_AT + (int)(11.4f * k + 0.5f));
        if (c != bellCol[k] || r != bellRow[k] || age < 0 || age > 56) continue;
        int e2 = 16 - age * 16 / 56;
        if (e2 > *e) {
            *e = e2;
            *orange = 0;
        }
        if (age < 6 && 6 - age > *lift) *lift = 6 - age;
    }
    float d = fabsf(c - 7.5f) + fabsf(r - 1.5f) * 2.0f; /* the chord: a wave from the middle */
    int age = f - (DONE_AT + (int)(d * 1.7f));
    if (age >= 0) {
        int e2 = steady ? (age < 10 ? 16 : 11) : age < 10 ? 16 - age : 16 - age * 16 / 22;
        if (e2 < 0) e2 = 0;
        if (e2 > *e) {
            *e = e2;
            *orange = age < 10;
        }
        if (age < 7 && 7 - age > *lift) *lift = 7 - age;
    }
    if (f >= INTRO_READY - 14) { /* the loop: a playhead goes round the pattern */
        int ph = ((f - (INTRO_READY - 14)) / 5) % COLS;
        if (c == ph) {
            if (steady) {
                *e = 16;
                *orange = 0;
                *lift = 3;
            } else if (*e < 3) *e = 3;
        }
    }
}
static void cubes(const Pal *p, int f)
{
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            float v = ease((f - (3 + c * 2 + r * 3)) / 16.0f);
            if (v <= 0) continue;
            int e, lift, orange;
            cell(c, r, f, &e, &lift, &orange);
            int fall = (int)((1 - v) * 14); /* they come down into place */
            cube(p, GX0 + c * PITCH_X, GY0 + r * PITCH_Y - fall, lift, e, orange, (int)(v * 16 + 0.5f));
        }
}

/* The name is written left to right, trembling for a moment; the front of it is orange. */
static void word(const Pal *p, int frame)
{
    if (frame < PEN_AT) return;
#ifdef HITEXT
    const int tw = TITLEH_W, th = TITLEH_H, tx0 = (CW - tw) / 2, ty0 = TITLE_Y * K + (TITLE_H_PX * K - th) / 2;
    const uint8_t *bm = k_title_hi;
#else
    const int tw = TITLE_W, th = TITLE_H_PX, tx0 = TITLE_X, ty0 = TITLE_Y;
    const uint8_t *bm = k_title;
#endif
    float speed = (float)(TITLE_W + WOBBLE) / (DONE_AT - PEN_AT), head = (frame - PEN_AT) * speed * ((float)tw / TITLE_W);
    float wob = (float)WOBBLE * ((float)tw / TITLE_W);
    for (int x = 0; x < tw && x <= head; x++) {
        float age = (head - x) / wob, amp = age < 1 ? 7 * K * (1 - age) * (1 - age) : 0;
        int dy = amp > 0 ? (int)lroundf(amp * sinf(x * (0.13f / K) - frame * 0.5f)) : 0;
        Col c = age < 0.2f ? p->orange : age < 1 ? mix(p->orange, p->ink, (int)((age - 0.2f) * 20)) : p->ink;
        for (int y = 0; y < th; y++)
            if (bm[y * tw + x]) blend(tx0 + x, ty0 + y + dy, c, bm[y * tw + x]);
    }
}

/* smooth text, centred on cx; the colour fades in from the paper by a (0..16) */
static void words(int which, int cx, int y, const char *t, Col bg, Col c, int a)
{
    const FFont *f = gfx_font_std(which, K == 2);
    int w = (gfx_font_w(f, t) + K - 1) / K;
    gfx_font_put(s_out, CW, CH, f, (cx - w / 2) * K, y * K, t, mix(bg, c, a));
}

/* 0..16: how far into the fade that starts at "from" */
static int fade(int frame, int from)
{
    int a = frame - from;
    return a <= 0 ? 0 : a >= 16 ? 16 : a;
}

/* the colours the theme gives the screen's parts, taken once */
typedef struct {
    Col bg, text, dim, accent, border, face, dark;
} Look;

static void button(const Look *lk, int x, int y, int w, int h, const char *label, int on)
{
    int e = (int)(K > 1 ? 1.5f * K : 1);
    for (int j = y * K; j < (y + h) * K; j++)
        for (int i = x * K; i < (x + w) * K; i++) {
            int edge = i < x * K + e || j < y * K + e || i >= (x + w) * K - e || j >= (y + h) * K - e;
            blend(i, j, on ? lk->accent : edge ? lk->border : lk->face, 16);
        }
    words(2, x + w / 2, y + (h - 17) / 2, label, lk->bg, on ? lk->dark : lk->text, 16);
}

#ifndef INTRO_PICTURE
/* the round "bp*" mark of the Better PSP site, in the corner: the same pixel picture as the program's icon */
static void badge(int cx, int cy, int r, Col bg)
{
    const Col olive = HEXC(0x6A7020), white = HEXC(0xFFFFFF);
    enum { N = 40 };
    static uint16_t px[N * N];
    int c0 = N / 2;
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++) {
            int d = x * x + y * y;
            px[(c0 + y) * N + c0 + x] = d > r * r + r ? 0 : d > (r - 3) * (r - 3) ? olive : white;
        }
    int w = gfx_text_w(F_SMALL, "bp*");
    Surf sf = { px, 0 };
    (void)sf;
    /* the letters, with the program's pixel font, into the little picture */
    gfx_font_put(px, N, N, F_SMALL, c0 - w / 2, c0 - F_SMALL->height / 2 + 1, "bp*", olive);
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++) {
            Col c = px[(c0 + y) * N + c0 + x];
            if (!c) continue;
            for (int j = 0; j < K; j++)
                for (int i = 0; i < K; i++) blend((cx + x) * K + i, (cy + y) * K + j, c, 16);
        }
    (void)bg;
}
#endif

void intro_draw(uint16_t *out, int frame, int focus)
{
    const int btnY = SPLASH_ROW_Y + INTRO_BTN_DY;
    const int btnX0 = SCR_W / 2 - INTRO_BTN_GAP / 2 - INTRO_BTN_W, btnX1 = SCR_W / 2 + INTRO_BTN_GAP / 2;
#ifdef HITEXT
    s_out = s_cv;
#else
    s_out = out;
#endif
    /* everything is drawn in the colours the theme gives it: the letters' soft edges must not be themed a second time */
    Look lk = { skin_map(C_DESK), skin_map(HEXC(0xF4F4F4)), skin_map(C_TEXT_DIM), skin_map(C_ACCENT), skin_map(C_BORDER),
        skin_map(C_TITLE_BOT), skin_map(C_TEXT_DARK) };
    for (int i = 0; i < CW * CH; i++) s_out[i] = lk.bg;

#ifndef INTRO_PICTURE /* the pictures of the PSP menu: cubes and name only */
    int a = fade(frame, SUB_AT);
    if (a) words(2, SCR_W / 2, 103, "make music on your psp", lk.bg, lk.text, a);

    if (!frame) words(1, SCR_W / 2, btnY + 12, "Loading instruments...", lk.bg, lk.dim, 16);
    else if (frame >= INTRO_READY) {
        button(&lk, btnX0, btnY, INTRO_BTN_W, INTRO_BTN_H, "Settings", !focus);
        button(&lk, btnX1, btnY, INTRO_BTN_W, INTRO_BTN_H, "Start", focus);
    } else words(0, SCR_W / 2, 256, "START: skip", lk.bg, lk.dim, 16);
#else
    (void)btnX0;
    (void)btnX1;
    (void)focus;
    (void)btnY;
#endif

    /* what the sound lights up and the name are drawn in the colours the theme gives the page, the accent and the notes */
    Pal pal = { skin_is_light() ? HEXC(0x1D1D1D) : HEXC(0xF2F2F2), skin_map(C_ACCENT), skin_map(C_NOTE), skin_map(C_DESK) };
    cubes(&pal, frame);
    word(&pal, frame);
#ifndef INTRO_PICTURE
    if (fade(frame, BY_AT)) { /* the signature: small, grey, in the bottom right corner */
        const FFont *f = gfx_font_std(0, K == 2);
        const char *t = "by @skerhex";
        int w = (gfx_font_w(f, t) + K - 1) / K;
        gfx_font_put(s_out, CW, CH, f, (SCR_W - 8 - w) * K, (SCR_H - 16) * K, t, mix(lk.bg, lk.dim, fade(frame, BY_AT)));
    }
    badge(22, 22, 15, lk.bg);
#endif
#ifdef HITEXT
    for (int y = 0; y < SCR_H; y++) /* the 480x272 copy: the average of 2x2 */
        for (int x = 0; x < SCR_W; x++) {
            const uint16_t *p = &s_cv[(2 * y) * CW + 2 * x], *q = p + CW;
            int r = (p[0] & 31) + (p[1] & 31) + (q[0] & 31) + (q[1] & 31),
                g = ((p[0] >> 5) & 31) + ((p[1] >> 5) & 31) + ((q[0] >> 5) & 31) + ((q[1] >> 5) & 31),
                b = ((p[0] >> 10) & 31) + ((p[1] >> 10) & 31) + ((q[0] >> 10) & 31) + ((q[1] >> 10) & 31);
            out[y * SCR_W + x] = (uint16_t)(0x8000 | (r >> 2) | ((g >> 2) << 5) | ((b >> 2) << 10));
        }
#endif
}

const uint16_t *intro_hi(void)
{
#ifdef HITEXT
    return s_cv;
#else
    return 0;
#endif
}
