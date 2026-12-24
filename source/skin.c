#include <stdlib.h>
#include <string.h>
#include "skin.h"
#include "theme.h"

const char *const k_roleName[ROLE_COUNT] = { "Back", "Panel", "Text", "Accent", "Steps", "Meters" };

const uint32_t k_swatch[SKIN_SWATCHES] = {
    0x101418,
    0x1C1D20,
    0x2B2F3A,
    0x3A2A40,
    0x1E3A2E,
    0x3D2B1F,
    0x0F380F,
    0x343D43,
    0x5A666E,
    0x7A5C8C,
    0x4F7CAC,
    0x3FA7A0,
    0x5E9440,
    0xB0803A,
    0xA44E47,
    0xC05A8C,
    0xF7941D,
    0xFFD23F,
    0x7DD34F,
    0x2EC4B6,
    0x3A86FF,
    0x8338EC,
    0xFF006E,
    0xE0574F,
    0xFFFFFF,
    0xDCE2E6,
    0xFFE3EE,
    0xFFD6A5,
    0xCAFFBF,
    0x9BF6FF,
    0xBDB2FF,
    0xFFC6FF,
};

static const uint32_t k_roles[SKIN_COUNT][ROLE_COUNT] = {
    { 0x3A3A3A, 0x565656, 0xEAEAEA, 0xFFAD56, 0x76565F, 0x7BDA5A }, { 0x18191C, 0x303338, 0xE6E6E6, 0xFF8A1F, 0x6E3E52, 0x5FD07A },
    { 0x346856, 0x88C070, 0xE0F8D0, 0xE0F8D0, 0x88C070, 0xE0F8D0 }, { 0xFFE6F0, 0xF8C3D9, 0x5B3A66, 0xFF4F9A, 0x8FD3F5, 0x5CCFA0 },
    { 0x3A3A3A, 0x565656, 0xEAEAEA, 0xFFAD56, 0x76565F, 0x7BDA5A },
    { 0xA6A6A6, 0xB6B6B6, 0x2A2A2A, 0xFFAD56, 0x9DB1FF, 0x3FA83A }, /* grey */
    { 0xE4E2DF, 0xDAD8D4, 0x1D1D1D, 0xE0662A, 0x8AA7D8, 0x6F8FC9 }, /* better: the colours of the website */
};

static uint32_t s_mine[ROLE_COUNT];
static int s_id = SKIN_CLASSIC, s_mineInit;
static Col *s_lut;
static int s_light;

typedef struct {
    int r, g, b;
} RGB;
static RGB s_role[ROLE_COUNT];

static RGB rgb_of(uint32_t h)
{
    RGB c = { (int)(h >> 16) & 255, (int)(h >> 8) & 255, (int)h & 255 };
    return c;
}
static RGB mixc(RGB a, RGB b, int t256)
{
    RGB c = { a.r + (b.r - a.r) * t256 / 256, a.g + (b.g - a.g) * t256 / 256, a.b + (b.b - a.b) * t256 / 256 };
    return c;
}
static int lum(RGB c) { return (c.r * 77 + c.g * 150 + c.b * 29) >> 8; }
static int cl8(int v) { return v > 255 ? 255 : v; }
static RGB scale(RGB c, int k256)
{
    RGB o = { cl8(c.r * k256 / 256), cl8(c.g * k256 / 256), cl8(c.b * k256 / 256) };
    return o;
}
static Col col_of(RGB c)
{
    return RGBC(c.r < 0 ? 0 : c.r > 255 ? 255 : c.r, c.g < 0 ? 0 : c.g > 255 ? 255 : c.g, c.b < 0 ? 0 : c.b > 255 ? 255 : c.b);
}

uint32_t skin_mine(int role)
{
    if (!s_mineInit) {
        memcpy(s_mine, k_roles[SKIN_MINE], sizeof(s_mine));
        s_mineInit = 1;
    }
    return s_mine[role];
}
int skin_get(void) { return s_id; }
int skin_is_light(void) { return s_id != SKIN_CLASSIC && s_id != SKIN_GAMEBOY && s_light; }
int skin_pixel_font(void) { return s_id == SKIN_BETTER; }

void skin_copy_to_mine(int from)
{
    for (int r = 0; r < ROLE_COUNT; r++) s_mine[r] = k_roles[from][r];
    s_mineInit = 1;
}

void skin_set_mine(int role, uint32_t rgb)
{
    skin_mine(0);
    s_mine[role] = rgb;
    if (s_id == SKIN_MINE) skin_set(SKIN_MINE);
}

static int hue_of(RGB c, int mx, int mn)
{
    int d = mx - mn;
    if (d <= 0) return 0;
    int h;
    if (mx == c.r) h = 60 * (c.g - c.b) / d;
    else if (mx == c.g) h = 120 + 60 * (c.b - c.r) / d;
    else h = 240 + 60 * (c.r - c.g) / d;
    return h < 0 ? h + 360 : h;
}

/* The grey theme keeps the track colours as they are and turns the neutral greys inside out: dark surfaces
 * become light grey, light lettering becomes dark grey. */
static int grey_of(int l)
{
    static const uint8_t in[] = { 0, 20, 30, 42, 58, 74, 86, 104, 128, 136, 150, 174, 234, 255 };
    static const uint8_t out[] = { 20, 34, 112, 164, 180, 194, 202, 210, 218, 84, 66, 48, 18, 10 };
    for (int i = 1; i < (int)sizeof(in); i++)
        if (l <= in[i]) return out[i - 1] + (out[i] - out[i - 1]) * (l - in[i - 1]) / (in[i] - in[i - 1]);
    return out[sizeof(out) - 1];
}

/* The Better theme: warm light greys, olive bars and periwinkle blue, like the website. The surfaces the program
 * uses are recognised by their exact colour; every other grey goes through a ramp that turns dark into light. */
static int better_ramp(int l)
{
    static const uint8_t in[] = { 0, 20, 30, 42, 58, 74, 86, 104, 128, 136, 150, 174, 234, 255 };
    static const uint8_t out[] = { 29, 44, 62, 190, 214, 228, 218, 206, 196, 120, 84, 52, 29, 24 };
    for (int i = 1; i < (int)sizeof(in); i++)
        if (l <= in[i]) return out[i - 1] + (out[i] - out[i - 1]) * (l - in[i - 1]) / (in[i] - in[i - 1]);
    return out[sizeof(out) - 1];
}

static int better_exact(Col c, uint32_t *to)
{
    static const struct {
        uint32_t from, to;
    } m[] = {
        { 0x6E6E6E, 0xDAD8D4 },
        { 0x626262, 0xD0CEC9 }, /* title bars: olive */
        { 0x808080, 0xF1F0EE },
        { 0x747474, 0xE4E2DF }, /* buttons: light */
        { 0x9A9A9A, 0xD2D0CC },
        { 0x8C8C8C, 0xBDBBB6 }, /* the pressed button: olive */
        { 0x6A6A6A, 0xE0DEDA },
        { 0x565656, 0xCBC9C4 }, /* step cells and grids */
        { 0x585858, 0xC6C4BF },
        { 0x484848, 0xD2D0CC },
        { 0xE8E8E8, 0x6F8FC9 },
        { 0xC4C4C4, 0x5A7AB6 }, /* a step that is on: periwinkle */
        { 0x4C4C4C, 0xCDCBC7 },
        { 0x5E5E5E, 0xD4D2CE },
        { 0x2E2E2E, 0xB4B2AD },
        { 0x505050, 0xD2D0CC },
        { 0x2A2A2A, 0xD6D4D0 },
        { 0x4A4A4A, 0xECEAE7 },
        { 0x3A3A3A, 0xDCDAD6 },
        { 0x262626, 0xCFCDC8 },
        { 0x767676, 0xF7F6F4 },
        { 0x1E1E1E, 0x2B2B2B },
        { 0xEAEAEA, 0x1D1D1D },
        { 0xAEAEAE, 0x5C5C56 },
        { 0x141414, 0x1D1D1D },
        { 0xFFAD56, 0xE0662A },
        { 0x946436, 0xB5501E },
        { 0x78EBD6, 0x6F8FC9 },
        { 0x3E9C8C, 0x5A7AB6 },
        { 0xB06F2C, 0xB5501E },
        { 0x8A8A8A, 0xB9B7B2 },
        { 0xE4E4E4, 0xFFFFFF },
        { 0x222222, 0x1D1D1D },
        { 0x4FD8EC, 0x4A6FB8 },
        { 0x7BDA5A, 0x6F8FC9 },
        { 0x8CE060, 0x6F8FC9 },
    };
    for (unsigned i = 0; i < sizeof(m) / sizeof(m[0]); i++)
        if (HEXC(m[i].from) == c) {
            *to = m[i].to;
            return 1;
        }
    return 0;
}

static Col better_map(RGB src, int mx, int mn)
{
    uint32_t to;
    if (better_exact(col_of(src), &to)) return col_of(rgb_of(to));
    if (mx - mn > 28) return col_of(src); /* a colour of the user's own, or of a track: kept */
    int v = better_ramp(lum(src));
    RGB w = { v + 4, v + 3, v }; /* a little warm, like the page */
    return col_of(w);
}

static Col map_one(RGB src, const RGB *role, int light)
{
    int L = lum(src);
    int mx = src.r > src.g ? (src.r > src.b ? src.r : src.b) : (src.g > src.b ? src.g : src.b);
    int mn = src.r < src.g ? (src.r < src.b ? src.r : src.b) : (src.g < src.b ? src.g : src.b);
    int S = mx ? (mx - mn) * 256 / mx : 0, H = hue_of(src, mx, mn);

    if (s_id == SKIN_BETTER) return better_map(src, mx, mn);
    if (s_id == SKIN_GREY) {
        if (col_of(src) == C_KNOB) return RGBC(20, 110, 140); /* the knob arcs must show on light grey */
        if (mx - mn > 28 && S > 55) return col_of(src);
        int v = grey_of(L);
        return RGBC(v, v, v);
    }

    /* the pastel colours of the tracks keep their own hue in every theme, so that two tracks never turn into the same
     * colour; only their depth is set for the theme. The bright accent of the program is not one of them. */
    int track = S >= 75 && S <= 152 && L >= 110 && !(H >= 28 && H <= 38);
    if (s_id == SKIN_GAMEBOY) {
        static const uint32_t gb[4] = { 0x081820, 0x346856, 0x88C070, 0xE0F8D0 };
        int q = L + S * 40 / 256;
        if (track && ((H / 30) & 1)) q -= 44; /* two light greens, told apart by hue; the dark one is the page */
        return col_of(rgb_of(gb[q < 48 ? 0 : q < 128 ? 1 : q < 182 ? 2 : 3]));
    }
    if (S > 140 && (H < 14 || H > 346) && mx > 150) return col_of(src);

    if (track) {
        RGB pn0 = role[ROLE_PANEL];
        if (light) { /* on a pale page the pastels are deepened and made richer, or they would vanish */
            RGB r = { L + (src.r - L) * 3 / 2, L + (src.g - L) * 3 / 2, L + (src.b - L) * 3 / 2 };
            r = scale(r, 190);
            return col_of(mixc(r, pn0, 26));
        }
        return col_of(mixc(src, pn0, 30)); /* on a dark page they stay light, with a little of the theme in them */
    }

    RGB bg = role[ROLE_BG], pn = role[ROLE_PANEL], tx = role[ROLE_TEXT];
    RGB wh = rgb_of(0xFFFFFF);
    RGB sh = light ? mixc(bg, wh, 120) : scale(bg, 140), sh2 = light ? mixc(bg, wh, 210) : scale(bg, 70);
    RGB top = light ? mixc(tx, rgb_of(0), 60) : mixc(tx, rgb_of(0xFFFFFF), 120);
    static const int stopL[7] = { 0, 30, 58, 100, 140, 222, 255 };
    RGB stopC[7] = { sh2, sh, bg, pn, mixc(pn, tx, light ? 215 : 150), tx, top };
    RGB grey = top;
    for (int i = 0; i < 6; i++)
        if (L <= stopL[i + 1]) {
            grey = mixc(stopC[i], stopC[i + 1], (L - stopL[i]) * 256 / (stopL[i + 1] - stopL[i]));
            break;
        }
    int thr = (H >= 170 && H < 260) ? 80 : 28;
    int w = (S - thr) * 5;
    if (w < 0) w = 0;
    if (w > 256) w = 256;
    if (!w) return col_of(grey);

    int fam = (H >= 14 && H < 66) ? ROLE_ACCENT : (H >= 66 && H < 170) ? ROLE_METERS : ROLE_STEPS;
    static const int refL[ROLE_COUNT] = { 0, 0, 0, 152, 99, 171 };
    RGB t = role[fam];
    int k = L * 256 / refL[fam];
    RGB sat;
    if (!light) sat = k <= 256 ? scale(t, k < 40 ? 40 : k) : mixc(t, rgb_of(0xFFFFFF), (k - 256) > 200 ? 200 : k - 256);
    else {
        if (k <= 256) {
            int f = (256 - k) * 220 / 256;
            sat = mixc(t, rgb_of(0xFFFFFF), f);
        } else sat = mixc(t, rgb_of(0), (k - 256) > 160 ? 160 : k - 256);
    }
    return col_of(mixc(grey, sat, w));
}

Col skin_map(Col c);

/* text in the grey theme: the bright colours, fine as fills, are darkened to read on light grey */
static Col skin_ink(Col c)
{
    Col m = skin_map(c);
    if (s_id == SKIN_BETTER && (c & 0x8000)) { /* pale lettering turns into dark lettering of the same hue, so it reads on the light page */
        int r = m & 31, g = (m >> 5) & 31, b = (m >> 10) & 31;
        int l = (r * 77 + g * 150 + b * 29) >> 8;
        if (l <= 15) return m;
        int k = l > 22 ? 5 : 3; /* very pale: darker */
        return (Col)((r * k / 12) | ((g * k / 12) << 5) | ((b * k / 12) << 10) | 0x8000);
    }
    if (s_id != SKIN_GREY || !(c & 0x8000)) return m;
    int r = m & 31, g = (m >> 5) & 31, b = (m >> 10) & 31;
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    if (mx - mn <= 3 || (r * 77 + g * 150 + b * 29) >> 8 < 13) return m;
    return (Col)((r / 4) | ((g / 4) << 5) | ((b / 4) << 10) | 0x8000); /* near black, with a hint of the hue */
}

void skin_text_on(void)
{
    if (s_id == SKIN_CLASSIC || !s_lut) {
        gfx_set_text_map(NULL);
        gfx_set_dst_map(NULL);
        return;
    }
    gfx_set_text_map(skin_ink);
    gfx_set_dst_map(skin_map);
}

void skin_set(int id)
{
    s_id = id < 0 || id >= SKIN_COUNT ? SKIN_CLASSIC : id;
    gfx_set_crisp(0);
    gfx_set_pixel_font(0);
    gfx_set_text_map(NULL);
    gfx_set_dst_map(NULL);
    if (s_id == SKIN_CLASSIC) return;
    if (!s_lut) s_lut = (Col *)malloc(32768 * sizeof(Col));
    if (!s_lut) {
        s_id = SKIN_CLASSIC;
        return;
    }
    for (int r = 0; r < ROLE_COUNT; r++) s_role[r] = rgb_of(s_id == SKIN_MINE ? skin_mine(r) : k_roles[s_id][r]);
    s_light = lum(s_role[ROLE_BG]) > lum(s_role[ROLE_TEXT]);
    gfx_set_pixel_font(s_id == SKIN_BETTER);

    memset(s_lut, 0, 32768 * sizeof(Col));
    skin_text_on();
}

static Col lut_get(Col c)
{
    Col *e = &s_lut[c & 0x7FFF];
    if (!*e) {
        RGB src = { (c & 31) * 255 / 31, ((c >> 5) & 31) * 255 / 31, ((c >> 10) & 31) * 255 / 31 };
        *e = map_one(src, s_role, s_light);
    }
    return *e;
}

Col skin_map(Col c) { return !(c & 0x8000) ? (Col)(c | 0x8000) : (s_id == SKIN_CLASSIC || !s_lut) ? c : lut_get(c); }

int skin_apply(const Col *src, Col *dst, int n)
{
    if (s_id == SKIN_CLASSIC || !s_lut) {
        int i = 0;
        while (i < n && (src[i] & 0x8000)) i++;
        if (i == n) return 0;
        for (int k = 0; k < n; k++) dst[k] = (Col)(src[k] | 0x8000);
        return 1;
    }
    const Col *lut = s_lut;
    Col last = (Col)~src[0], out = 0;
    for (int i = 0; i < n; i++) {
        Col c = src[i];
        if (c != last) {
            last = c;
            if (!(c & 0x8000)) out = (Col)(c | 0x8000);
            else {
                out = lut[c & 0x7FFF];
                if (!out) out = lut_get(c);
            }
        }
        dst[i] = out;
    }
    return 1;
}
