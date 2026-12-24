/* PSP buttons and analog nub -> DS buttons and stylus. */
#include <string.h>
#include <nds.h>
#include "guide.h"
#include "input.h"
#include "gfx.h"
#include "plat.h"

#define DEAD 56 /* worn nubs rest well off centre */
#define CHORD_FRAMES 5
#define NAV_WAIT 11 /* frames an arrow is held before it repeats */
#define NAV_CELL 4 /* then one step every so many frames */
#define NAV_FAST 48 /* after this long, one every NAV_CELL - 1 */
#define NAV_STEP 6 /* pixels per press off the grids */

void input_init(PspInput *in)
{
    memset(in, 0, sizeof(*in));
    in->cx = SCR_W * 3 / 4;
    in->cy = SCR_H / 2;
    in->fx = in->cx << 8;
    in->fy = in->cy << 8;
    in->tx = 128;
    in->ty = 96;
}

static int speed(int v) /* 8.8 pixels per frame, quadratic for fine control */
{
    int m = v < 0 ? -v : v;
    if (m <= DEAD) return 0;
    m -= DEAD;
    if (m > 127 - DEAD) m = 127 - DEAD;
    int s = 64 + (m * m * 1600) / ((127 - DEAD) * (127 - DEAD));
    return v < 0 ? -s : s;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void input_point(PspInput *in, int x, int y)
{
    in->cx = clampi(x, 0, SCR_W - 1);
    in->cy = clampi(y, 0, SCR_H - 1);
    in->fx = in->cx << 8;
    in->fy = in->cy << 8;
    in->cursor = 1;
    in->fromPad = 0;
}

/* Which part of the screen is under the pointer. 0 = nothing. */
enum { B_NONE = 0, B_BAR, B_EDIT, B_STRIP, B_DOCK, B_LEFT, B_RIGHT, B_ROW };

static int band_at(const PspInput *in)
{
    int x = in->cx, y = in->cy;
    if (in->mode == PSP_SPLASH) {
        int w = in->row.w, x0 = (SCR_W - w) / 2;
        return x >= x0 && x < x0 + w && y >= SPLASH_ROW_Y && y < SPLASH_ROW_Y + in->row.h ? B_ROW : B_NONE;
    }
    if (in->mode == PSP_SYRUM) return g_syrView ? B_RIGHT : B_LEFT; /* the one page fills the screen */
    if (in->mode == PSP_CLASSIC) return y < SYR_Y || y >= SYR_Y + SYR_H ? B_NONE : x < SCR_W / 2 ? B_LEFT : B_RIGHT;
    if (y < BAR_H) return B_BAR;
    if (y < BAR_H + DOCK_TOP) return B_EDIT;
    if (y < BAR_H + DOCK_TOP + STRIP_H) return B_STRIP;
    return B_DOCK;
}

/* Stylus position in the buffer that was under the pointer when the press began. "upper" is the
 * buffer with the toolbar and knobs. Those are not clamped: a knob drag goes up past the strip. */
static void stylus(PspInput *in)
{
    int x = in->cx, y = in->cy;
    in->upper = in->band == B_BAR || in->band == B_STRIP || in->band == B_LEFT;
    switch (in->band) {
    case B_BAR:
        in->tx = x;
        in->ty = y;
        break;
    case B_EDIT:
        in->tx = x;
        in->ty = clampi(y - BAR_H, 0, 191);
        break;
    case B_STRIP:
        in->tx = x;
        in->ty = y - (BAR_H + DOCK_TOP) + STRIP_TOP;
        break;
    case B_DOCK:
        in->tx = x;
        in->ty = clampi(y - (SCR_H - (192 - DOCK_TOP)) + DOCK_TOP, 0, 191);
        break;
    case B_LEFT:
    case B_RIGHT:
        if (in->mode == PSP_SYRUM) {
            in->tx = clampi(x * SYR_W / SCR_W, 0, SYR_W - 1);
            in->ty = clampi(y * 192 / SCR_H, 0, 191);
            break;
        }
        in->tx = clampi((x - (in->band == B_RIGHT ? SCR_W / 2 : 0)) * 256 / (SCR_W / 2), 0, 255);
        in->ty = clampi((y - SYR_Y) * 192 / SYR_H, 0, 191);
        break;
    case B_ROW:
        in->tx = clampi(x - (SCR_W - in->row.w) / 2, 0, in->row.w - 1) + in->row.x;
        in->ty = clampi(y - SPLASH_ROW_Y, 0, in->row.h - 1) + in->row.y;
        break;
    default: break;
    }
}

int input_over_editor(const PspInput *in, int *x, int *y)
{
    PspInput p = *in;
    if (!p.cursor || (p.mode != PSP_NORMAL && p.mode != PSP_CLASSIC)) return 0;
    p.band = band_at(&p);
    if (p.band != B_EDIT && p.band != B_RIGHT) return 0;
    stylus(&p);
    *x = p.tx;
    *y = p.ty;
    return 1;
}

static void move_to(PspInput *in, int x, int y)
{
    in->cx = clampi(x, 0, SCR_W - 1);
    in->cy = clampi(y, 0, SCR_H - 1);
    in->fx = in->cx << 8;
    in->fy = in->cy << 8;
}

/* where the editor (the lower DS screen) sits on the PSP, and its size in either layout */
static int to_screen_x(const PspInput *in, int x) { return in->mode == PSP_CLASSIC ? SCR_W / 2 + (x * (SCR_W / 2) + 128) / 256 : x; }
static int to_screen_y(const PspInput *in, int y) { return in->mode == PSP_CLASSIC ? SYR_Y + (y * SYR_H + 96) / 192 : BAR_H + y; }
static int to_app_x(const PspInput *in, int x) { return in->mode == PSP_CLASSIC ? (x - SCR_W / 2) * 256 / (SCR_W / 2) : x; }
static int to_app_y(const PspInput *in, int y) { return in->mode == PSP_CLASSIC ? (y - SYR_Y) * 192 / SYR_H : y - BAR_H; }

/* One arrow step: from cell to cell inside the editor's grid, a few pixels elsewhere. */
static void nav_step(PspInput *in, int dx, int dy, int px)
{
    const Box *g = &in->grid;
    if (in->cols > 0 && in->rows > 0 && (in->mode == PSP_NORMAL || in->mode == PSP_CLASSIC)) {
        int x = to_app_x(in, in->cx) - g->x, y = to_app_y(in, in->cy) - g->y;
        if (x >= 0 && y >= 0 && x < g->w * in->cols && y < g->h * in->rows) {
            int c = x / g->w + dx, r = y / g->h + dy;
            if (c >= 0 && r >= 0 && c < in->cols && r < in->rows) {
                move_to(in, to_screen_x(in, g->x + c * g->w + g->w / 2), to_screen_y(in, g->y + r * g->h + g->h / 2));
                return;
            }
            px = (dx ? g->w : g->h) / 2 + 2; /* step out of the grid */
        }
    }
    move_to(in, in->cx + dx * px, in->cy + dy * px);
}

/* ---- jumping between the things on screen ---- */
typedef struct {
    Box r;
    int scroll; /* PSP_SCROLL_* and PSP_LINE */
} Cand;

/* where a rectangle of a buffer shows on the PSP; 0 when it doesn't */
static int on_screen(const PspInput *in, int top, int x, int y, int w, int h, Box *out)
{
    int my = y + h / 2;
    *out = (Box){ x, y, w, h };
    if (in->mode == PSP_SYRUM) { /* only the page that shows */
        if ((top != 0) != !g_syrView) return 0;
        *out = (Box){ x * SCR_W / SYR_W, y * SCR_H / 192, w * SCR_W / SYR_W, h * SCR_H / 192 };
        return 1;
    }
    if (in->mode == PSP_CLASSIC) {
        out->x = (top ? 0 : SCR_W / 2) + x * (SCR_W / 2) / 256;
        out->w = w * (SCR_W / 2) / 256;
        out->y = SYR_Y + y * SYR_H / 192;
        out->h = h * SYR_H / 192;
    } else if (in->mode == PSP_SPLASH) {
        if (top || x < in->row.x || x >= in->row.x + in->row.w || my < in->row.y || my >= in->row.y + in->row.h) return 0;
        out->x = (SCR_W - in->row.w) / 2 + x - in->row.x;
        out->y = SPLASH_ROW_Y + y - in->row.y;
    } else if (in->mode != PSP_NORMAL) return 0;
    else if (!top) out->y = my < DOCK_TOP ? BAR_H + y : SCR_H - (192 - DOCK_TOP) + y - DOCK_TOP;
    else if (my >= BAR_H) {
        if (my < STRIP_TOP || my >= STRIP_TOP + STRIP_H) return 0;
        out->y = BAR_H + DOCK_TOP + y - STRIP_TOP;
    }
    return 1;
}

static int candidates(const PspInput *in, Cand *c, int max)
{
    int n = 0;
    for (int k = 0; k < 2; k++) {
        if (!in->tg[k] || (k && in->modal)) continue;
        for (int i = 0; i < *in->ntg[k] && n < max; i++) {
            const PspTarget *t = &in->tg[k][i];
            if (on_screen(in, k, t->x, t->y, t->w, t->h, &c[n].r)) c[n++].scroll = t->scroll;
        }
    }
    const Box *g = &in->grid;
    if (in->mode == PSP_NORMAL || in->mode == PSP_CLASSIC)
        for (int row = 0; row < in->rows; row++)
            for (int col = 0; col < in->cols && n < max; col++)
                if (on_screen(in, 0, g->x + col * g->w, g->y + row * g->h, g->w, g->h, &c[n].r))
                    c[n++].scroll =
                            (row == 0 ? in->gridMore & PSP_SCROLL_UP : 0) | (row == in->rows - 1 ? in->gridMore & PSP_SCROLL_DOWN : 0);
    return n;
}

static int inside(const Box *r, int x, int y) { return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h; }

/* the smallest thing under the pointer, or -1 */
static int under(const Cand *c, int n, int x, int y)
{
    int best = -1;
    for (int i = 0; i < n; i++)
        if (inside(&c[i].r, x, y) && (best < 0 || c[i].r.w * c[i].r.h < c[best].r.w * c[best].r.h)) best = i;
    return best;
}

static int nearest(const Cand *c, int n, int x, int y)
{
    int best = -1, bd = 1 << 30;
    for (int i = 0; i < n; i++) {
        int dx = c[i].r.x + c[i].r.w / 2 - x, dy = c[i].r.y + c[i].r.h / 2 - y, d = dx * dx + dy * dy;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}

/* the next thing from the box "from" going (dx, dy): straight ahead first, then anything that way */
static int toward(const Cand *c, int n, Box from, int px, int py, int dx, int dy)
{
    int fx = from.x + from.w / 2, fy = from.y + from.h / 2, best = -1, bs = 1 << 30;
    for (int pass = 0; pass < 2 && best < 0; pass++)
        for (int i = 0; i < n; i++) {
            const Box *r = &c[i].r;
            if (inside(r, px, py)) continue;
            int cx = r->x + r->w / 2, cy = r->y + r->h / 2;
            int along = dx ? (cx - fx) * dx : (cy - fy) * dy;
            if (along < 2) continue;
            int lo = dx ? r->y : r->x, hi = lo + (dx ? r->h : r->w);
            int flo = dx ? from.y : from.x, fhi = flo + (dx ? from.h : from.w);
            int gap = lo >= fhi ? lo - fhi + 1 : flo >= hi ? flo - hi + 1 : 0;
            if (!pass && gap > along / 2 + 4) continue;
            int off = dx ? cy - fy : cx - fx;
            int score = along + 4 * gap + (off < 0 ? -off : off) / 4;
            if (score < bs) {
                bs = score;
                best = i;
            }
        }
    return best;
}

static Cand s_cand[2 * PSP_TARGETS + 1600];
#define CANDS ((int)(sizeof(s_cand) / sizeof(s_cand[0])))

static void go_to(PspInput *in, const Cand *c) { move_to(in, c->r.x + c->r.w / 2, c->r.y + c->r.h / 2); }

static int same(const Box *a, const Box *b) { return a->x == b->x && a->y == b->y && a->w == b->w && a->h == b->h; }

/* One arrow press with the outline showing. */
static void jump(PspInput *in, int dx, int dy)
{
    int n = candidates(in, s_cand, CANDS);
    if (!n) {
        nav_step(in, dx, dy, NAV_STEP);
        return;
    }
    int at = under(s_cand, n, in->cx, in->cy);
    Box from = at >= 0 ? s_cand[at].r : (Box){ in->cx, in->cy, 1, 1 };
    if (at >= 0 && ((dy < 0 && (s_cand[at].scroll & PSP_SCROLL_UP)) || (dy > 0 && (s_cand[at].scroll & PSP_SCROLL_DOWN)))) {
        in->scrollY = dy;
        return;
    }
    if (at >= 0 && ((dx < 0 && (s_cand[at].scroll & PSP_SCROLL_LEFT)) || (dx > 0 && (s_cand[at].scroll & PSP_SCROLL_RIGHT)))) {
        in->scrollX = dx;
        return;
    }
    /* the opposite arrow goes back to exactly where the last one came from */
    int to = -1;
    if (at >= 0 && dx == -in->backDx && dy == -in->backDy && same(&from, &in->backTo))
        for (int i = 0; i < n && to < 0; i++)
            if (same(&s_cand[i].r, &in->backFrom)) to = i;
    if (to < 0) to = toward(s_cand, n, from, in->cx, in->cy, dx, dy);
    if (to >= 0) {
        in->backFrom = from;
        in->backTo = s_cand[to].r;
        in->backDx = dx;
        in->backDy = dy;
        go_to(in, &s_cand[to]);
    } else {
        in->scrollX = dx;
        in->scrollY = dy;
    }
}

/* Keeps the outline on something, also after the screen has changed under it. */
static void follow(PspInput *in)
{
    in->focus = (Box){ 0, 0, 0, 0 };
    in->line = 0;
    if (!in->fromPad || !in->cursor) return;
    int n = candidates(in, s_cand, CANDS);
    int at = under(s_cand, n, in->cx, in->cy);
    if (at < 0 && !in->crossMode) {
        at = nearest(s_cand, n, in->cx, in->cy);
        if (at >= 0) go_to(in, &s_cand[at]);
    }
    if (at < 0) return;
    in->focus = s_cand[at].r;
    if (s_cand[at].scroll & PSP_LINE) {
        in->line = 1;
        in->lineEnd = in->rows > 0 ? to_screen_y(in, in->grid.y + in->grid.h * in->rows) : in->focus.y + in->focus.h;
    }
}

static int ease(int from, int to) { return from + (to - from + (to > from ? 1 : -1)) / 2; }

/* What is drawn goes half of the way to the outlined thing each frame. */
static void glide(PspInput *in)
{
    Box *r = &in->ring, t = in->focus;
    if (!t.w || !r->w) {
        *r = t;
        return;
    }
    int x1 = ease(r->x + r->w, t.x + t.w), y1 = ease(r->y + r->h, t.y + t.h);
    r->x = ease(r->x, t.x);
    r->y = ease(r->y, t.y);
    r->w = x1 - r->x;
    r->h = y1 - r->y;
}

/* The arrows outline one thing after another. With R or Square held they are the DS D-pad instead. */
static void arrows(PspInput *in, uint32_t pad)
{
    int held = (int)(pad & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT));
    if (pad & (PAD_R | PAD_SQUARE)) held = 0;
    int fresh = held & ~in->navMask;
    in->navMask = held;
    if (!held) {
        in->navDir = 0;
        return;
    }
    /* One direction at a time, the latest pressed: rolling from one arrow to another does not move twice. */
    if (fresh) {
        in->navDir = fresh & -fresh;
        in->navHeld = 0;
    } else if (!(held & in->navDir)) {
        in->navDir = held & -held;
        in->navHeld = 1;
    } else in->navHeld++;
    int dir = (pad & PAD_CROSS) ? held : in->navDir; /* a drag may go diagonally */
    int dx = ((dir & PAD_RIGHT) != 0) - ((dir & PAD_LEFT) != 0), dy = ((dir & PAD_DOWN) != 0) - ((dir & PAD_UP) != 0);
    int shown = in->cursor; /* coming from the joystick the first press already moves on from the pointer */
    in->cursor = 1;
    in->fromPad = 1;
    if (!shown && !(pad & PAD_CROSS)) return; /* nothing on screen yet: the first press only shows where we are */
    if (!(pad & PAD_CROSS)) {
        int every = in->navHeld >= NAV_FAST ? NAV_CELL - 1 : NAV_CELL;
        if (in->navHeld == 0 || (in->navHeld >= NAV_WAIT && (in->navHeld - NAV_WAIT) % every == 0)) jump(in, dx, dy);
        return;
    }
    /* Cross held: a drag, so move by small steps (cell by cell on a grid) */
    if (in->navHeld == 0) nav_step(in, dx, dy, NAV_STEP);
    else if (in->navHeld >= NAV_WAIT) {
        int onGrid = in->cols > 0 && to_app_x(in, in->cx) >= in->grid.x && to_app_x(in, in->cx) < in->grid.x + in->grid.w * in->cols &&
                     to_app_y(in, in->cy) >= in->grid.y && to_app_y(in, in->cy) < in->grid.y + in->grid.h * in->rows;
        if (onGrid) {
            if ((in->navHeld - NAV_WAIT) % NAV_CELL == 0) nav_step(in, dx, dy, NAV_STEP);
        } else {
            int v = 2 + (in->navHeld - NAV_WAIT) / 8;
            nav_step(in, dx, dy, v > 7 ? 7 : v);
        }
    }
}

/* a chord of START+SELECT is swallowed, so each one is held back briefly */
static uint32_t start_select(PspInput *in, uint32_t pad)
{
    static const uint32_t bit[2] = { PAD_START, PAD_SELECT };
    static const uint32_t key[2] = { KEY_START, KEY_SELECT };
    uint32_t out = 0;
    int down[2] = { (pad & PAD_START) != 0, (pad & PAD_SELECT) != 0 };
    /* with a shoulder button held it is one of the app's own shortcuts: no delay */
    if ((pad & (PAD_L | PAD_R)) && !in->chord && !(down[0] && down[1])) {
        in->pend[0] = down[0] ? CHORD_FRAMES + 1 : 0;
        in->pend[1] = down[1] ? CHORD_FRAMES + 1 : 0;
        in->tap[0] = in->tap[1] = 0;
        return (down[0] ? KEY_START : 0) | (down[1] ? KEY_SELECT : 0);
    }
    if (in->chord) {
        if (!down[0] && !down[1]) in->chord = 0;
        return 0;
    }
    if (down[0] && down[1] && (in->pend[0] <= CHORD_FRAMES || in->pend[1] <= CHORD_FRAMES)) {
        in->chord = 1;
        in->pend[0] = in->pend[1] = 0;
        return 0;
    }
    for (int i = 0; i < 2; i++) {
        if (pad & bit[i]) {
            if (in->pend[i] <= CHORD_FRAMES) in->pend[i]++;
            if (in->pend[i] > CHORD_FRAMES) out |= key[i];
        } else {
            if (in->pend[i] > 0 && in->pend[i] <= CHORD_FRAMES) in->tap[i] = 2; /* quick press */
            in->pend[i] = 0;
        }
        if (in->tap[i]) {
            in->tap[i]--;
            out |= key[i];
        }
    }
    return out;
}

void input_step(PspInput *in, uint32_t pad, int ax, int ay)
{
    static const struct {
        uint32_t pad, key;
    } map[] = { { PAD_CIRCLE, KEY_A }, { PAD_TRIANGLE, KEY_X }, { PAD_SQUARE, KEY_Y }, { PAD_L, KEY_L }, { PAD_R, KEY_R } };
    static const struct {
        uint32_t pad, key;
    } cross[] = { { PAD_UP, KEY_UP }, { PAD_DOWN, KEY_DOWN }, { PAD_LEFT, KEY_LEFT }, { PAD_RIGHT, KEY_RIGHT } };
    if (in->mode == PSP_GUIDE) { /* the guide has the buttons to itself */
        uint32_t hit = pad & ~in->guidePad;
        in->guidePad = pad;
        in->held = pad; /* whatever is still down when it closes is ignored until released */
        if (hit & (PAD_RIGHT | PAD_CROSS)) in->page = guide_step(in->page, 1, 0);
        if (hit & PAD_LEFT) in->page = guide_step(in->page, -1, 0);
        if (hit & PAD_R) in->page = guide_step(in->page, 1, 1);
        if (hit & PAD_L) in->page = guide_step(in->page, -1, 1);
        if (hit & (PAD_CIRCLE | PAD_START)) in->mode = in->backMode;
        in->keys = 0;
        in->crossMode = 0;
        in->pend[0] = in->pend[1] = in->tap[0] = in->tap[1] = 0;
        return;
    }
    in->held &= pad;
    pad &= ~in->held;
    uint32_t keys = start_select(in, pad);
    for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if (pad & map[i].pad) keys |= map[i].key;
    if (pad & (PAD_R | PAD_SQUARE))
        for (unsigned i = 0; i < sizeof(cross) / sizeof(cross[0]); i++)
            if (pad & cross[i].pad) keys |= cross[i].key;
    /* L or R with Circle is the DS B: undo and redo, which Cross cannot send while the pointer shows */
    if ((pad & (PAD_L | PAD_R)) && (pad & PAD_CIRCLE)) keys = (keys & ~KEY_A) | KEY_B;
    arrows(in, pad);

    int vx = speed(ax - 128), vy = speed(ay - 128);
    if (in->navMask) vx = vy = 0; /* the thumb is on the arrows: a touched nub does not bring the pointer back */
    if (vx || vy) {
        in->cursor = 1;
        in->fromPad = 0;
        in->fx = clampi(in->fx + vx, 0, (SCR_W - 1) << 8);
        in->fy = clampi(in->fy + vy, 0, (SCR_H - 1) << 8);
        in->cx = in->fx >> 8;
        in->cy = in->fy >> 8;
    }

    /* Cross is the stylus while the pointer shows (also with L/R held: the app's L+tap and R+tap), B otherwise.
       Whatever it was when pressed, it stays until released. */
    if (!(pad & PAD_CROSS)) in->crossMode = 0;
    else if (!in->crossMode) {
        in->crossMode = 1;
        if (in->cursor) { /* over the app it is the stylus, over a border nothing */
            in->band = band_at(in);
            in->crossMode = in->band ? 2 : 3;
        }
    }
    if (in->crossMode == 1) keys |= KEY_B;
    if (in->crossMode == 2) {
        keys |= KEY_TOUCH;
        stylus(in);
    }
    follow(in);
    glide(in);
    in->keys = keys;
}
