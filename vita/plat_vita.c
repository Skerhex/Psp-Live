/* plat.h for the PS Vita (VitaSDK). Same job as psp/plat_psp.c: show a 480x272 frame, read the
   controls, play audio, record the microphone. The Vita screen is 960x544, so every pixel is
   shown 2x2. The front touch screen drives the pointer. */
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/display.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/audioout.h>
#include <psp2/audioin.h>
#include <psp2/power.h>
#include <string.h>

#include "plat.h"
#include "upscale.h"

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdarg.h>
#include <psp2/io/stat.h>
/* A small log in ux0:data/PSP-Live/log.txt: what started, what failed, how the audio is doing. */
static int s_logLines;
static char s_pending[160];
static volatile int s_hasPending;
static void vlog(const char *fmt, ...)
{
    if (s_logLines > 300) return;
    if (s_logLines == 0) sceIoMkdir("ux0:data/PSP-Live", 0777);
    FILE *f = fopen("ux0:data/PSP-Live/log.txt", s_logLines == 0 ? "w" : "a");
    if (!f) return;
    s_logLines++;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

int _newlib_heap_size_user = 96 * 1024 * 1024;

#define VW 960
#define VH 544
#define OUT_GRAIN 512
#define HW_RATE 48000 /* the main audio port only takes 48 kHz: OUT_RATE is the same, see plat.h */
#ifndef DSFL_OUT48
#error "the Vita build needs -DDSFL_OUT48"
#endif

static SceUID s_mutex = -1, s_audioThread = -1, s_fbBlock = -1;
static volatile SceUID s_owner = -1;
static volatile int s_audioRun;
static int s_page, s_port = -1;
static PlatFill s_fill;
static uint32_t *s_fb[2];
static uint32_t s_lut[32768];

/* A 10 second recording of what the audio thread produces, written once to ux0:data/PSP-Live as
 * capture-engine.wav (straight from the mixer) and capture-sent.wav (what goes to the speaker), so a
 * defect can be told apart: in the mixer, in the output stage, or in the console itself. */
#define CAP_FRAMES (48000 * 10)
static int16_t *s_capEng, *s_capOut;
static int s_capN, s_capState; /* 0 waiting for sound, 1 recording, 2 ready to write, 3 written */
static unsigned s_gapMax, s_gaps;
static void cap_write(const char *path, const int16_t *d, int frames)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint32_t sz = (uint32_t)frames * 4, v32;
    uint16_t v16;
    fwrite("RIFF", 1, 4, f);
    v32 = 36 + sz;
    fwrite(&v32, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f);
    v32 = 16;
    fwrite(&v32, 4, 1, f);
    v16 = 1;
    fwrite(&v16, 2, 1, f);
    v16 = 2;
    fwrite(&v16, 2, 1, f);
    v32 = 48000;
    fwrite(&v32, 4, 1, f);
    v32 = 48000 * 4;
    fwrite(&v32, 4, 1, f);
    v16 = 4;
    fwrite(&v16, 2, 1, f);
    v16 = 16;
    fwrite(&v16, 2, 1, f);
    fwrite("data", 1, 4, f);
    fwrite(&sz, 4, 1, f);
    fwrite(d, 4, (size_t)frames, f);
    fclose(f);
}
static void cap_flush(void)
{
    if (s_capState != 2) return;
    cap_write("ux0:data/PSP-Live/capture-engine.wav", s_capEng, s_capN);
    cap_write("ux0:data/PSP-Live/capture-sent.wav", s_capOut, s_capN);
    vlog("capture written; longest wait between buffers %u us (a buffer lasts %u), buffers over 14 ms: %u", s_gapMax,
            (unsigned)(OUT_GRAIN * 1000000ull / OUT_RATE), s_gaps);
    s_capState = 3;
}

uint64_t plat_time_us(void) { return (uint64_t)sceKernelGetSystemTimeWide(); }

void plat_init(void)
{
    vlog("plat_init start");
    s_mutex = sceKernelCreateSema("dsfl_lock", 0, 1, 1, NULL);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    for (int p = 0; p < 32768; p++) {
        uint32_t r = (uint32_t)(p & 31) * 255 / 31, g = (uint32_t)((p >> 5) & 31) * 255 / 31, b = (uint32_t)((p >> 10) & 31) * 255 / 31;
        s_lut[p] = 0xFF000000u | (b << 16) | (g << 8) | r;
    }
    s_fbBlock = sceKernelAllocMemBlock("fb", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 4 * 1024 * 1024, NULL);
    void *base = NULL;
    if (s_fbBlock >= 0) sceKernelGetMemBlockBase(s_fbBlock, &base);
    s_fb[0] = (uint32_t *)base;
    s_fb[1] = base ? (uint32_t *)base + VW * VH : NULL;
    if (base) memset(base, 0, 2 * VW * VH * 4);
    vlog("framebuffer block %d base %p", (int)s_fbBlock, base);
}

void plat_fast_cpu(void)
{
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
}

void plat_pad(uint32_t *buttons, int *ax, int *ay)
{
    SceCtrlData p;
    memset(&p, 0, sizeof(p));
    sceCtrlPeekBufferPositive(0, &p, 1);
    uint32_t b = p.buttons & (SCE_CTRL_SELECT | SCE_CTRL_START | SCE_CTRL_UP | SCE_CTRL_RIGHT | SCE_CTRL_DOWN | SCE_CTRL_LEFT |
                                     SCE_CTRL_TRIANGLE | SCE_CTRL_CIRCLE | SCE_CTRL_CROSS | SCE_CTRL_SQUARE);
    if (p.buttons & (SCE_CTRL_L1 | SCE_CTRL_LTRIGGER)) b |= PAD_L;
    if (p.buttons & (SCE_CTRL_R1 | SCE_CTRL_RTRIGGER)) b |= PAD_R;
    *buttons = b;
    *ax = p.lx;
    *ay = p.ly;
}

/* The front touch screen is the pointer: a touch moves it and presses, lifting releases. */
int plat_mouse(int *x, int *y, int *down)
{
    static int was, lx, ly;
    SceTouchData t;
    memset(&t, 0, sizeof(t));
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) < 0) return 0;
    if (t.reportNum > 0) {
        int px = t.report[0].x * SCR_W / 1920, py = t.report[0].y * SCR_H / 1088;
        lx = px < 0 ? 0 : px >= SCR_W ? SCR_W - 1 : px;
        ly = py < 0 ? 0 : py >= SCR_H ? SCR_H - 1 : py;
        was = 1;
        *x = lx;
        *y = ly;
        *down = 1;
        return 1;
    }
    if (was) {
        was = 0;
        *x = lx;
        *y = ly;
        *down = 0;
        return 1;
    }
    return 0;
}

void plat_vblank(void)
{
    if (s_hasPending) {
        vlog("%s", s_pending);
        s_hasPending = 0;
    }
    cap_flush();
    sceDisplayWaitVblankStart();
}

/* Syrum is drawn at the real size of the screen: no scaling, only the colours are converted */
static uint8_t s_have[2]; /* which pages hold the last 480x272 picture (the smooth one) */
#define have s_have
static void show_hi(const uint16_t *hi)
{
    uint32_t *fb = s_fb[s_page];
    for (int y = 0; y < VH; y++) {
        const uint16_t *src = hi + y * VW;
        uint32_t *o = fb + y * VW;
        for (int x = 0; x < VW; x++) o[x] = s_lut[src[x] & 0x7FFF];
    }
}

void plat_show(const uint16_t *frame)
{
    extern const uint16_t *g_hiOut;
    if (!s_fb[0]) return;
    s_page ^= 1;
    uint32_t *fb = s_fb[s_page];
    if (g_hiOut) {
        show_hi(g_hiOut);
        have[s_page] = 0;
        goto flip;
    }
    /* Only the rows that changed since this page was last drawn are redone. The smooth upscale costs
       more than pixel doubling; if it ever makes a frame too slow, the next few frames are doubled
       and the rows they leave rough are redone smooth once the screen is calm again. */
    static uint32_t px[(SCR_W + 2 * UP_PAD) * (SCR_H + 2 * UP_PAD)];
    static uint16_t prev[2][SCR_W * SCR_H];
    static uint8_t rough[2][SCR_H], dirty[SCR_H];
    static int cheap;
    extern int g_sharp; /* Syrum: already crisp, so shown 2x2 and not smoothed again */
    const int dbl =
            1; /* always the sharp 2x: smooth and sharp frames taking turns looked like flicker, and the pixel font is made for it */
    (void)cheap;
    (void)g_sharp;
    const int sp = SCR_W + 2 * UP_PAD;
    for (int y = 0; y < SCR_H; y++) {
        const uint16_t *src = frame + y * SCR_W;
        uint32_t *row = px + (y + UP_PAD) * sp + UP_PAD;
        for (int x = 0; x < SCR_W; x++) row[x] = s_lut[src[x] & 0x7FFF];
        row[-1] = row[-2] = row[0];
        row[SCR_W] = row[SCR_W + 1] = row[SCR_W - 1];
    }
    memcpy(px, px + 2 * sp, sp * 4);
    memcpy(px + sp, px + 2 * sp, sp * 4);
    memcpy(px + (SCR_H + 2) * sp, px + (SCR_H + 1) * sp, sp * 4);
    memcpy(px + (SCR_H + 3) * sp, px + (SCR_H + 1) * sp, sp * 4);
    memset(dirty, 0, sizeof(dirty));
    for (int y = 0; y < SCR_H; y++) {
        int ch = !have[s_page] || (rough[s_page][y] && !dbl) || memcmp(frame + y * SCR_W, prev[s_page] + y * SCR_W, SCR_W * 2) != 0;
        if (!ch) continue;
        for (int k = y - 2; k <= y + 2; k++)
            if (k >= 0 && k < SCR_H) dirty[k] = 1;
    }
    uint32_t t0 = sceKernelGetProcessTimeLow();
    for (int y = 0; y < SCR_H;) {
        if (!dirty[y]) {
            y++;
            continue;
        }
        int y1 = y;
        while (y1 < SCR_H && dirty[y1]) y1++;
        if (dbl) upscale_double(px, SCR_W, fb, VW, y, y1);
        else upscale_smooth(px, SCR_W, SCR_H, fb, VW, y, y1);
        for (int k = y; k < y1; k++) rough[s_page][k] = (uint8_t)dbl;
        y = y1;
    }
    if (cheap) cheap--;
    else if (sceKernelGetProcessTimeLow() - t0 > 22000) cheap = 12;
    memcpy(prev[s_page], frame, sizeof(prev[0]));
    have[s_page] = 1;
flip:;
    SceDisplayFrameBuf f;
    memset(&f, 0, sizeof(f));
    f.size = sizeof(f);
    f.base = fb;
    f.pitch = VW;
    f.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    f.width = VW;
    f.height = VH;
    sceDisplaySetFrameBuf(&f, SCE_DISPLAY_SETBUF_NEXTFRAME);
}

int plat_lock(void)
{
    SceUID me = sceKernelGetThreadId();
    if (s_owner == me) return 0;
    sceKernelWaitSema(s_mutex, 1, NULL);
    s_owner = me;
    return 1;
}

void plat_unlock(void)
{
    if (s_owner != sceKernelGetThreadId()) return;
    s_owner = -1;
    sceKernelSignalSema(s_mutex, 1);
}

/* ---- microphone: the voice port runs at 16 kHz, the app wants 22.05 kHz ---- */
#define MIC_CHUNK 256
#define MIC_RING 16384
static int16_t s_micRing[MIC_RING];
static volatile unsigned s_micHead, s_micTail;
static volatile int s_micRun, s_monitor, s_micPort = -1;
static volatile uint64_t s_headTime, s_songAt;
static unsigned s_takeFrom;
/* The raw microphone port gives full 48 kHz sound. Its blocks also go, untouched, into a ring that the monitor
 * plays from directly when no live tuning is on: no conversion, so no dull sound, and the least delay. */
#define MON_RING 32768
static int16_t s_monRing[MON_RING];
static volatile unsigned s_monHead;
static volatile int s_mic48;
static void (*volatile s_fx)(int16_t *, int);

#define MON_GAIN 5 /* the raw microphone is quiet: the voice in the headphones is five times its level */
#define MON_HOLD 900u /* about 19 ms kept in hand: enough that the two block sizes never run dry */
static int s_monPrimed;
static unsigned s_monPos;
/* Plays the 48 kHz microphone blocks straight into the output. The blocks arrive 768 at a time and leave 512
 * at a time, so a little over one block is kept in hand; if the two clocks drift apart it re-aligns. */
static void monitor_direct(int16_t *buf, int frames)
{
    unsigned h = s_monHead;
    if (h - s_monPos > MON_RING / 2) s_monPos = h - MON_HOLD; /* first time, or far behind */
    if (!s_monPrimed) {
        if (h - s_monPos < MON_HOLD) return; /* collect a little first */
        s_monPrimed = 1;
    }
    if (h - s_monPos > MON_HOLD + 2 * 768u) s_monPos = h - MON_HOLD; /* the clocks drifted: catch up */
    if ((int)(h - s_monPos) < frames) {
        s_monPrimed = 0; /* ran dry: collect again */
        return;
    }
    for (int i = 0; i < frames; i++) {
        int m = s_monRing[s_monPos++ % MON_RING] * MON_GAIN;
        for (int c = 0; c < 2; c++) {
            int o = buf[i * 2 + c] + m;
            buf[i * 2 + c] = (int16_t)(o > 32767 ? 32767 : o < -32768 ? -32768 : o);
        }
    }
}

/* Adds the newest microphone sound (22.05 kHz) to an output block of frames at OUT_RATE. */
static void monitor_mix(int16_t *buf, int frames)
{
    static unsigned pos, acc; /* ring position; fraction of a mic sample carried over, 16.16 */
    static int primed, prev;
    unsigned h = s_micHead;
    if (!s_monitor || !s_micRun) {
        primed = 0;
        s_monPrimed = 0;
        return;
    }
    if (s_mic48 && !s_fx) {
        monitor_direct(buf, frames);
        primed = 0;
        return;
    }
    s_monPrimed = 0;
    const unsigned step = (unsigned)(((uint64_t)MIC_RATE << 16) / OUT_RATE);
    unsigned total = acc + (unsigned)frames * step;
    int take = (int)(total >> 16);
    if (!primed) {
        if (h < 2 * MIC_CHUNK) return;
        pos = h - 2 * MIC_CHUNK;
        acc = 0;
        prev = 0;
        primed = 1;
        total = (unsigned)frames * step;
        take = (int)(total >> 16);
    }
    if (h - pos > 3 * MIC_CHUNK) pos = h - 2 * MIC_CHUNK;
    if ((int)(h - pos) < take) {
        primed = 0;
        return;
    }
    int16_t m[512];
    if (take > 500) take = 500;
    m[0] = (int16_t)prev;
    for (int i = 1; i <= take; i++) m[i] = s_micRing[pos++ % MIC_RING];
    void (*fx)(int16_t *, int) = s_fx;
    if (fx) fx(m + 1, take);
    m[take + 1] = m[take];
    for (int i = 0; i < frames; i++) {
        unsigned t = acc + (unsigned)i * step;
        int k = (int)(t >> 16), f = (int)((t >> 1) & 0x7FFF);
        if (k > take) k = take;
        int v = (m[k] + (((m[k + 1] - m[k]) * f) >> 15)) * 4;
        for (int c = 0; c < 2; c++) {
            int o = buf[i * 2 + c] + v;
            buf[i * 2 + c] = (int16_t)(o > 32767 ? 32767 : o < -32768 ? -32768 : o);
        }
    }
    prev = m[take];
    acc = total & 0xFFFF;
}

/* Last stage before the speaker. The Vita speaker cannot play anything below about 150 Hz; that energy only
 * makes it distort. So by default a 2nd-order high-pass at 120 Hz removes it, and a look-ahead limiter turns
 * loud peaks down smoothly instead of cutting them. If the file ux0:data/PSP-Live/headphones.txt exists the
 * high-pass drops to 25 Hz and the limit rises, to keep the full bass on headphones. */
#define LIM_L 64 /* look-ahead window, samples */
#define LIM_R 256 /* ring size, power of two */
static float s_ceil = 29000.0f, s_gain = 2.2f;
static float s_b0, s_b1, s_b2, s_a1, s_a2;
static void output_setup(int headphones)
{
    double fc = headphones ? 25.0 : 120.0, w = 2 * 3.14159265358979 * fc / HW_RATE, q = 0.7071;
    double al = sin(w) / (2 * q), c = cos(w), a0 = 1 + al;
    s_b0 = (float)(((1 + c) / 2) / a0);
    s_b1 = (float)(-(1 + c) / a0);
    s_b2 = s_b0;
    s_a1 = (float)(-2 * c / a0);
    s_a2 = (float)((1 - al) / a0);
    s_ceil = headphones ? 30000.0f : 29000.0f; /* peaks stay clear of full scale */
    s_gain = headphones ? 1.8f : 2.2f; /* louder program: the console volume can stay low, so its amplifier stays clean */
}
/* A look-ahead limiter that cannot overshoot: for each output sample the gain is the average of the
 * LIM_L window minimums that contain it, and every one of those is at or below what that sample needs. The
 * minimum falls at once and recovers slowly (about 50 ms), so a bass note is not modulated within its cycle. */
static void output_stage(int16_t *buf, int frames)
{
    static float z1[2], z2[2], gs = 1.0f, sum = (float)LIM_L;
    static float need[LIM_R], mnr[LIM_R], sig[LIM_R][2];
    static int t, inited;
    if (!inited) {
        for (int i = 0; i < LIM_R; i++) need[i] = mnr[i] = 1.0f;
        inited = 1;
    }
    for (int i = 0; i < frames; i++, t++) {
        float s[2], pk = 0;
        for (int c = 0; c < 2; c++) {
            float x = (float)buf[i * 2 + c] * s_gain;
            float y = s_b0 * x + z1[c];
            z1[c] = s_b1 * x - s_a1 * y + z2[c];
            z2[c] = s_b2 * x - s_a2 * y;
            s[c] = y;
            float a = y < 0 ? -y : y;
            if (a > pk) pk = a;
        }
        need[t & (LIM_R - 1)] = pk > s_ceil ? s_ceil / pk : 1.0f;
        sig[t & (LIM_R - 1)][0] = s[0];
        sig[t & (LIM_R - 1)][1] = s[1];
        int k = t - LIM_L + 1; /* the sample whose whole window has now arrived */
        float mn = 1.0f;
        for (int j = 0; j < LIM_L; j++) {
            float n = need[(k + j) & (LIM_R - 1)];
            if (n < mn) mn = n;
        }
        gs = mn < gs ? mn : gs + (mn - gs) * 0.0004f;
        sum += gs - mnr[(k - LIM_L) & (LIM_R - 1)];
        mnr[k & (LIM_R - 1)] = gs;
        float g = sum / (float)LIM_L;
        for (int c = 0; c < 2; c++) {
            float y = sig[k & (LIM_R - 1)][c] * g;
            buf[i * 2 + c] = (int16_t)(y > 32767.0f ? 32767 : y < -32768.0f ? -32768 : (int)y);
        }
    }
}

static int audio_thread(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    /* the console may still be playing the buffer it was handed when the call returns, so each block goes
     * into the next of several buffers, never into the one just sent */
    static int16_t ring[4][OUT_GRAIN * 2] __attribute__((aligned(64)));
    int cur = 0;
    int16_t *out = ring[0];
    uint64_t t0, work = 0, worst = 0;
    unsigned bufs = 0, late = 0, peak = 0;
    while (s_audioRun) {
        t0 = plat_time_us();
        s_fill(out, OUT_GRAIN); /* the engine mixes at 48 kHz, as played: straight to the port */
        monitor_mix(out, OUT_GRAIN);
        int capHere = 0;
        if (s_capEng && s_capState < 2) {
            unsigned pk0 = 0;
            for (int i = 0; i < OUT_GRAIN * 2; i += 8) {
                unsigned a = (unsigned)(out[i] < 0 ? -out[i] : out[i]);
                if (a > pk0) pk0 = a;
            }
            if (s_capState == 0 && pk0 > 3000) s_capState = 1;
            if (s_capState == 1) {
                memcpy(s_capEng + s_capN * 2, out, OUT_GRAIN * 4);
                capHere = 1;
            }
        }
        output_stage(out, OUT_GRAIN);
        if (capHere) {
            memcpy(s_capOut + s_capN * 2, out, OUT_GRAIN * 4);
            s_capN += OUT_GRAIN;
            if (s_capN + OUT_GRAIN > CAP_FRAMES) s_capState = 2;
        }
        uint64_t used = plat_time_us() - t0;
        for (int i = 0; i < OUT_GRAIN * 2; i++) {
            unsigned a = (unsigned)(out[i] < 0 ? -out[i] : out[i]);
            if (a > peak) peak = a;
        }
        work += used;
        if (used > worst) worst = used;
        if (used > OUT_GRAIN * 1000000ull / OUT_RATE) late++; /* took longer than the buffer lasts: a gap */
        if (++bufs == 470) { /* about every five seconds */
            if (!s_hasPending) {
                snprintf(s_pending, sizeof(s_pending), "audio: %u buffers, avg %u us, worst %u us (buffer = %u us), late %u, peak %u", bufs,
                        (unsigned)(work / bufs), (unsigned)worst, (unsigned)(OUT_GRAIN * 1000000ull / OUT_RATE), late, peak);
                s_hasPending = 1;
            }
            bufs = late = peak = 0;
            work = worst = 0;
        }
        sceAudioOutOutput(s_port, out);
        cur = (cur + 1) & 3;
        out = ring[cur];
        {
            uint64_t now = plat_time_us();
            static uint64_t last;
            if (last && s_capState == 1) {
                unsigned d = (unsigned)(now - last);
                if (d > s_gapMax) s_gapMax = d;
                if (d > 14000) s_gaps++;
            }
            last = now;
        }
    }
    return 0;
}

void plat_audio_start(PlatFill fill)
{
    s_fill = fill;
    s_port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, OUT_GRAIN, HW_RATE, SCE_AUDIO_OUT_MODE_STEREO);
    vlog("audio port %d", s_port);
    {
        FILE *hf = fopen("ux0:data/PSP-Live/headphones.txt", "rb");
        if (hf) fclose(hf);
        output_setup(hf != NULL);
        vlog("output: %s", hf ? "headphones (full bass)" : "speaker (high-pass 120 Hz)");
    }
    if (s_port < 0) return;
    int vol[2] = { SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB };
    sceAudioOutSetVolume(s_port, SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH, vol);
    s_capEng = (int16_t *)malloc((size_t)CAP_FRAMES * 4);
    s_capOut = (int16_t *)malloc((size_t)CAP_FRAMES * 4);
    if (!s_capEng || !s_capOut) s_capEng = NULL;
    s_audioRun = 1;
    s_audioThread = sceKernelCreateThread("audio", audio_thread, 0x10000100, 128 * 1024, 0, 0, NULL);
    if (s_audioThread >= 0) sceKernelStartThread(s_audioThread, 0, NULL);
}

void plat_audio_stop(void)
{
    s_audioRun = 0;
    if (s_audioThread >= 0) {
        sceKernelWaitThreadEnd(s_audioThread, NULL, NULL);
        sceKernelDeleteThread(s_audioThread);
        s_audioThread = -1;
    }
    if (s_port >= 0) {
        sceAudioOutReleasePort(s_port);
        s_port = -1;
    }
}

static SceUID s_micThread = -1;

static int mic_thread(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    if (s_mic48) {
        static int16_t in[768] __attribute__((aligned(64)));
        /* 48 kHz -> 22.05 kHz for the recorder and the tuner: a low-pass first so nothing folds back, then
         * linear interpolation. Butterworth, 9.5 kHz. */
        const double w = 2 * 3.14159265358979 * 9500.0 / 48000.0, al = sin(w) / (2 * 0.7071), cw = cos(w), a0 = 1 + al;
        const float b0 = (float)(((1 - cw) / 2) / a0), b1 = (float)((1 - cw) / a0), a1 = (float)(-2 * cw / a0), a2 = (float)((1 - al) / a0);
        float z1 = 0, z2 = 0, prevf = 0;
        unsigned frac = 0;
        const unsigned step = (unsigned)(((uint64_t)48000 << 16) / MIC_RATE);
        while (s_micRun) {
            if (sceAudioInInput(s_micPort, in) < 0) break;
            unsigned mh = s_monHead;
            for (int i = 0; i < 768; i++) s_monRing[(mh + (unsigned)i) % MON_RING] = in[i];
            s_monHead = mh + 768;
            float lp[768];
            for (int i = 0; i < 768; i++) {
                float x = (float)in[i], y = b0 * x + z1;
                z1 = b1 * x - a1 * y + z2;
                z2 = b0 * x - a2 * y;
                lp[i] = y;
            }
            unsigned h = s_micHead;
            for (;;) {
                unsigned k = frac >> 16;
                if (k >= 768) break;
                float a = k == 0 ? prevf : lp[k - 1], b = lp[k];
                float v = a + (b - a) * (float)((frac >> 1) & 0x7FFF) / 32768.0f;
                if (h - s_micTail < MIC_RING) s_micRing[h++ % MIC_RING] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
                frac += step;
            }
            frac -= 768u << 16;
            prevf = lp[767];
            s_headTime = plat_time_us();
            s_micHead = h;
        }
        return 0;
    }
    static int16_t in[256] __attribute__((aligned(64)));
    unsigned frac = 0; /* 16.16, position between in[k] and in[k+1] */
    int prev = 0;
    const unsigned step = (unsigned)(((uint64_t)16000 << 16) / MIC_RATE);
    while (s_micRun) {
        if (sceAudioInInput(s_micPort, in) < 0) break;
        unsigned h = s_micHead;
        /* 16 kHz -> 22.05 kHz by linear interpolation; `prev` is the last sample of the block before */
        for (;;) {
            unsigned k = frac >> 16;
            if (k >= 256) break;
            int a = k == 0 ? prev : in[k - 1], b = in[k];
            int v = a + (((b - a) * (int)((frac >> 1) & 0x7FFF)) >> 15);
            if (h - s_micTail < MIC_RING) s_micRing[h++ % MIC_RING] = (int16_t)v;
            frac += step;
        }
        frac -= 256u << 16;
        prev = in[255];
        s_headTime = plat_time_us();
        s_micHead = h;
    }
    return 0;
}

int plat_mic_start(void)
{
    if (s_micThread >= 0) return 0;
    s_mic48 = 0;
    s_micPort = sceAudioInOpenPort(SCE_AUDIO_IN_PORT_TYPE_RAW, 768, 48000, SCE_AUDIO_IN_PARAM_FORMAT_S16_MONO);
    if (s_micPort >= 0) s_mic48 = 1;
    else s_micPort = sceAudioInOpenPort(SCE_AUDIO_IN_PORT_TYPE_VOICE, 256, 16000, SCE_AUDIO_IN_PARAM_FORMAT_S16_MONO);
    vlog("mic port %d, %s", s_micPort, s_mic48 ? "raw 48 kHz" : "voice 16 kHz");
    if (s_micPort < 0) return -1;
    s_monHead = s_monPos = 0;
    s_monPrimed = 0;
    s_micHead = s_micTail = 0;
    s_headTime = plat_time_us();
    s_micRun = 1;
    s_micThread = sceKernelCreateThread("mic", mic_thread, 0x10000100, 32 * 1024, 0, 0, NULL);
    if (s_micThread < 0) return -1;
    sceKernelStartThread(s_micThread, 0, NULL);
    return 0;
}

int plat_mic_read(int16_t *dst, int max)
{
    unsigned t = s_micTail, h = s_micHead;
    int n = 0;
    while (t != h && n < max) dst[n++] = s_micRing[t++ % MIC_RING];
    s_micTail = t;
    return n;
}

void plat_mic_flush(void) { s_takeFrom = s_micTail = s_micHead; }
void plat_mic_effect(void (*fx)(int16_t *, int)) { s_fx = fx; }
void plat_song_heard(int frames) { s_songAt = plat_time_us() + (uint64_t)(OUT_GRAIN + frames) * 1000000u / OUT_RATE; }
int plat_take_offset(void)
{
    unsigned head = s_micHead;
    int64_t us = (int64_t)(s_songAt - s_headTime);
    return (int)(head - s_takeFrom) + (int)(us * MIC_RATE / 1000000);
}
void plat_mic_monitor(int on) { s_monitor = on; }
/* The Vita has no headphone sensor an app can read: the person is asked to wear them. */
int plat_headphones(void) { return 1; }

void plat_mic_stop(void)
{
    if (s_micThread < 0) return;
    s_monitor = 0;
    s_micRun = 0;
    sceKernelWaitThreadEnd(s_micThread, NULL, NULL);
    sceKernelDeleteThread(s_micThread);
    s_micThread = -1;
    if (s_micPort >= 0) {
        sceAudioInReleasePort(s_micPort);
        s_micPort = -1;
    }
}

/* The app itself runs on a thread with a big stack. */
extern int dsfl_main(int, char **);
static int app_thread(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    vlog("app thread running");
    dsfl_main(0, NULL);
    vlog("dsfl_main returned");
    return 0;
}

int main(void)
{
    SceUID t = sceKernelCreateThread("app", app_thread, 0x10000100, 1024 * 1024, 0, 0, NULL);
    vlog("main: create app thread -> %d", (int)t);
    if (t >= 0) {
        sceKernelStartThread(t, 0, NULL);
        sceKernelWaitThreadEnd(t, NULL, NULL);
    } else {
        app_thread(0, NULL); /* no thread: run on the main one rather than quit silently */
    }
    sceKernelExitProcess(0);
    return 0;
}
