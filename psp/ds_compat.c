/* The libnds / maxmod calls DS-FL makes, on top of plat.h. */
#include <string.h>
#include <nds.h>
#include <maxmod9.h>
#include <fat.h>

#include "compose.h"
#include "input.h"
#include "plat.h"

/* ---- video ---- */
u16 VRAM_A[SCR_W * 192];
static u16 s_sub[SCR_W * 192];
static u16 s_frame[SCR_W * SCR_H];
static int s_swap, s_dirty = 1;
static uint64_t s_shown;
static PspInput s_in;
static int s_inReady;
static PspTarget s_tg[2][PSP_TARGETS];
static int s_ntg[2];

static void flip(void)
{
    if (!s_dirty) return;
    /* "main on top" (Syrum only) moves VRAM_A to the left panel; the stylus stays with the right one */
    compose(s_frame, s_swap ? s_sub : VRAM_A, s_swap ? VRAM_A : s_sub, &s_in);
    plat_show(s_frame);
    s_dirty = 0;
    s_shown = plat_time_us();
}

void lcdMainOnBottom(void)
{
    s_swap = 0;
    s_dirty = 1;
}
void lcdMainOnTop(void)
{
    s_swap = 1;
    s_dirty = 1;
}
void videoSetMode(u32 m) { (void)m; }
void videoSetModeSub(u32 m) { (void)m; }
void vramSetBankA(VRAM_A_TYPE a) { (void)a; }
void vramSetBankC(VRAM_C_TYPE c) { (void)c; }
int bgInitSub(int layer, int type, int size, int mapBase, int tileBase)
{
    (void)layer;
    (void)type;
    (void)size;
    (void)mapBase;
    (void)tileBase;
    return 7;
}
u16 *bgGetGfxPtr(int id)
{
    (void)id;
    return s_sub;
}
void dmaCopy(const void *src, void *dst, u32 size)
{
    memcpy(dst, src, size);
    s_dirty = 1;
    /* progress bars are drawn from long loops that never wait for vblank */
    if (s_shown && plat_time_us() - s_shown > 100000) flip();
}
void dmaCopyWords(int ch, const void *src, void *dst, u32 size)
{
    (void)ch;
    dmaCopy(src, dst, size);
}
void DC_FlushRange(const void *base, u32 size)
{
    (void)base;
    (void)size;
}
void swiWaitForVBlank(void)
{
    flip();
    plat_vblank();
}

/* ---- buttons and stylus ---- */
static u32 s_held, s_down, s_repeat;
static int s_repDelay = 18, s_repRate = 4, s_repLeft;

static void input_ready(void)
{
    if (!s_inReady) {
        input_init(&s_in);
        for (int k = 0; k < 2; k++) {
            s_in.tg[k] = s_tg[k];
            s_in.ntg[k] = &s_ntg[k];
        }
        s_inReady = 1;
    }
}

void psp_mode(int mode)
{
    input_ready();
    s_in.mode = mode;
    s_in.crossMode = s_in.crossMode ? 3 : 0; /* a press does not carry over to another screen */
    s_dirty = 1;
}

void psp_grid(int x, int y, int cw, int ch, int cols, int rows)
{
    input_ready();
    s_in.grid = (Box){ x, y, cw, ch };
    s_in.cols = cols;
    s_in.rows = rows;
    s_in.gridMore = 0;
}

void psp_grid_more(int flags) { s_in.gridMore = flags; }

unsigned long long psp_time_us(void) { return plat_time_us(); }

int psp_from_pad(void) { return s_in.fromPad; }

void psp_target(int top, int x, int y, int w, int h, int scroll)
{
    PspTarget *list = s_tg[top != 0];
    int *n = &s_ntg[top != 0], cx = 2 * x + w, cy = 2 * y + h;
    if (w < 1 || h < 1) return;
    for (int i = 0; i < *n; i++) { /* the same thing registered twice keeps its smaller box */
        PspTarget *t = &list[i];
        int dx = cx - (2 * t->x + t->w), dy = cy - (2 * t->y + t->h);
        int in = x >= t->x && y >= t->y && x + w <= t->x + t->w && y + h <= t->y + t->h;
        int out = t->x >= x && t->y >= y && t->x + t->w <= x + w && t->y + t->h <= y + h;
        if (!(in || out) || dx < -28 || dx > 28 || dy < -28 || dy > 28) continue;
        if (in) *t = (PspTarget){ (short)x, (short)y, (short)w, (short)h, (unsigned char)scroll };
        return;
    }
    if (*n < PSP_TARGETS) list[(*n)++] = (PspTarget){ (short)x, (short)y, (short)w, (short)h, (unsigned char)scroll };
    s_dirty = 1;
}

void psp_target_clear(int top)
{
    s_ntg[top != 0] = 0;
    s_dirty = 1;
}

void psp_target_cover(int top, int x, int y, int w, int h)
{
    PspTarget *list = s_tg[top != 0];
    int *n = &s_ntg[top != 0], k = 0;
    for (int i = 0; i < *n; i++) {
        int cx = list[i].x + list[i].w / 2, cy = list[i].y + list[i].h / 2;
        if (cx < x || cy < y || cx >= x + w || cy >= y + h) list[k++] = list[i];
    }
    *n = k;
}

void psp_modal(int on)
{
    if (s_in.modal != on) s_dirty = 1;
    s_in.modal = on;
}

int psp_take_scroll(int *dx, int *dy)
{
    *dx = s_in.scrollX;
    *dy = s_in.scrollY;
    s_in.scrollX = s_in.scrollY = 0;
    return *dx || *dy;
}

void psp_splash_row(int x, int y, int w, int h)
{
    input_ready();
    s_in.row = (Box){ x, y, w, h };
    s_dirty = 1;
}

void psp_intro(int frame, int focus)
{
    input_ready();
    s_in.introFrame = frame;
    s_in.introFocus = focus;
    s_dirty = 1;
}

void psp_guide(int page)
{
    input_ready();
    if (s_in.mode != PSP_GUIDE) s_in.backMode = s_in.mode;
    s_in.mode = PSP_GUIDE;
    s_in.page = page;
    s_in.guidePad = ~0u; /* the press that opened it does not count */
    s_dirty = 1;
}

int psp_pointer(int *x, int *y)
{
    input_ready();
    return input_over_editor(&s_in, x, y);
}

void scanKeys(void)
{
    uint32_t pad = 0;
    int ax = 128, ay = 128;
    input_ready();
    plat_pad(&pad, &ax, &ay);
    PspInput was = s_in;
    int mx, my, down = 0;
    if (plat_mouse(&mx, &my, &down)) {
        input_point(&s_in, mx, my);
        if (down) pad |= PAD_CROSS;
    }
    input_step(&s_in, pad, ax, ay);
    if (was.cx != s_in.cx || was.cy != s_in.cy || was.cursor != s_in.cursor || was.fromPad != s_in.fromPad ||
            memcmp(&was.focus, &s_in.focus, sizeof(was.focus)) || memcmp(&was.ring, &s_in.ring, sizeof(was.ring)) ||
            was.line != s_in.line || was.mode != s_in.mode || was.page != s_in.page)
        s_dirty = 1;
    s_down = s_in.keys & ~s_held;
    s_repeat = s_down;
    if (s_down || s_in.keys != s_held) s_repLeft = s_repDelay;
    else if (s_held && --s_repLeft <= 0) {
        s_repeat = s_in.keys;
        s_repLeft = s_repRate;
    }
    s_held = s_in.keys;
}
u32 keysDown(void) { return s_down; }
u32 keysHeld(void) { return s_held; }
u32 keysDownRepeat(void) { return s_repeat; }
void keysSetRepeat(u8 delay, u8 repeat)
{
    s_repDelay = delay;
    s_repRate = repeat;
}
void touchRead(touchPosition *d)
{
    memset(d, 0, sizeof(*d));
    d->px = (u16)s_in.tx;
    d->py = (u16)s_in.ty;
    d->z1 = (u16)s_in.upper;
}

/* ---- system ---- */
bool fatInitDefault(void) { return true; }
void defaultExceptionHandler(void) { plat_init(); }
bool isDSiMode(void) { return true; } /* DSi budgets: 32 kHz mix, 10 MB of samples, Syrum */
bool setCpuClock(bool fast)
{
    (void)fast;
    plat_fast_cpu();
    return true;
}
/* Like the DS interrupt flag: enter returns the previous state and leave restores it,
   so a nested enter needs no leave of its own (app_lock relies on that). */
int enterCriticalSection(void) { return plat_lock(); }
void leaveCriticalSection(int taken)
{
    if (taken) plat_unlock();
}
void timerStart(int timer, ClockDivider divider, u16 ticks, VoidFn cb)
{
    (void)timer;
    (void)divider;
    (void)ticks;
    (void)cb;
}
u16 timerTick(int timer) /* DS-FL uses timer 2 at bus/1024 and timer 3 at bus/64 */
{
    uint64_t hz = BUS_CLOCK / (timer == 3 ? 64 : 1024);
    return (u16)(plat_time_us() * hz / 1000000u);
}

/* ---- audio: pull the app's stream and resample it to the PSP's 44.1 kHz ---- */
#define CHUNK 256
static mm_stream_func s_cb;
static uint32_t s_step, s_pos; /* 16.16 */
static int16_t s_buf[CHUNK * 2];
static int16_t s_a[2], s_b[2];
static int s_i = CHUNK;

static void next_frame(void)
{
    if (s_i >= CHUNK) {
        int taken = enterCriticalSection();
        s_cb(CHUNK, s_buf, MM_STREAM_16BIT_STEREO);
        leaveCriticalSection(taken);
        s_i = 0;
    }
    s_a[0] = s_b[0];
    s_a[1] = s_b[1];
    s_b[0] = s_buf[s_i * 2];
    s_b[1] = s_buf[s_i * 2 + 1];
    s_i++;
}

static int s_fillPos;
int ds_audio_fill_pos(void) { return s_fillPos; }

static void fill(int16_t *out, int frames)
{
    for (int f = 0; f < frames; f++) {
        s_fillPos = f;
        while (s_pos >= 0x10000) {
            next_frame();
            s_pos -= 0x10000;
        }
        for (int c = 0; c < 2; c++) out[f * 2 + c] = (int16_t)(s_a[c] + (((s_b[c] - s_a[c]) * (int)(s_pos >> 1)) >> 15));
        s_pos += s_step;
    }
}

bool mmInit(mm_ds_system *s)
{
    (void)s;
    return true;
}
void mmStreamOpen(mm_stream *s)
{
    s_cb = s->callback;
    s_step = (uint32_t)(((uint64_t)s->sampling_rate << 16) / OUT_RATE);
    s_pos = 0x10000;
    s_i = CHUNK;
    s_a[0] = s_a[1] = s_b[0] = s_b[1] = 0;
    plat_audio_start(fill);
}
void mmStreamClose(void) { plat_audio_stop(); }
void soundEnable(void) {}
void soundKill(int id) { (void)id; }
int soundPlaySample(const void *data, SoundFormat format, u32 size, u16 freq, u8 volume, u8 pan, bool loop, u16 loopPoint)
{
    (void)data;
    (void)format;
    (void)size;
    (void)freq;
    (void)volume;
    (void)pan;
    (void)loop;
    (void)loopPoint;
    return -1;
}
