/* plat.h for the real console (PSPSDK). */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspaudio.h>
#include <psphprm.h>
#include <psppower.h>
#include <pspfpu.h>
#include <string.h>
#include <math.h>

#include "plat.h"

PSP_MODULE_INFO("DSFL", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(512);
PSP_HEAP_SIZE_KB(-1024);

#define BUF_W 512
#define VRAM ((uint16_t *)0x44000000) /* uncached */
#define AUDIO_FRAMES 512

static SceUID s_mutex = -1, s_audioThread = -1;
static volatile SceUID s_owner = -1;
static volatile int s_audioRun;
static int s_page, s_chan = -1;
static PlatFill s_fill;

uint64_t plat_time_us(void) { return (uint64_t)sceKernelGetSystemTimeWide(); }

static int exit_cb(int a, int b, void *c)
{
    (void)a;
    (void)b;
    (void)c;
    sceKernelExitGame();
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    int cb = sceKernelCreateCallback("exit", exit_cb, NULL);
    sceKernelRegisterExitCallback(cb);
    sceKernelSleepThreadCB();
    return 0;
}

void plat_init(void)
{
    pspFpuSetEnable(0); /* divide-by-zero must not crash, as on the DS */
    SceUID t = sceKernelCreateThread("callbacks", callback_thread, 0x11, 0x1000, 0, NULL);
    if (t >= 0) sceKernelStartThread(t, 0, NULL);
    s_mutex = sceKernelCreateSema("dsfl_lock", 0, 1, 1, NULL);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    sceDisplaySetMode(0, SCR_W, SCR_H);
    memset(VRAM, 0, BUF_W * SCR_H * 2 * 2);
}

void plat_fast_cpu(void) { scePowerSetClockFrequency(333, 333, 166); }

void plat_pad(uint32_t *buttons, int *ax, int *ay)
{
    SceCtrlData p;
    sceCtrlPeekBufferPositive(&p, 1);
    *buttons = p.Buttons;
    *ax = p.Lx;
    *ay = p.Ly;
}

int plat_mouse(int *x, int *y, int *down)
{
    (void)x;
    (void)y;
    (void)down;
    return 0;
}

void plat_vblank(void) { sceDisplayWaitVblankStart(); }

void plat_show(const uint16_t *frame)
{
    s_page ^= 1;
    uint16_t *fb = VRAM + s_page * BUF_W * SCR_H;
    for (int y = 0; y < SCR_H; y++) memcpy(fb + y * BUF_W, frame + y * SCR_W, SCR_W * 2);
    sceDisplaySetFrameBuf(fb, BUF_W, PSP_DISPLAY_PIXEL_FORMAT_5551, PSP_DISPLAY_SETBUF_NEXTFRAME);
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

/* the microphone ring: filled by mic_thread, read by the recording and by the monitor */
#define MIC_CHUNK 256
#define MIC_RING 16384
static int16_t s_micRing[MIC_RING];
static volatile unsigned s_micHead, s_micTail;
static volatile int s_micRun, s_monitor;
static volatile uint64_t s_headTime, s_songAt; /* microseconds: the newest mic sample, the first sound of the song */
static unsigned s_takeFrom;
static void (*volatile s_fx)(int16_t *, int);
#define MON_FRAMES 256 /* a shorter output block while monitoring: less delay */

/* Adds the newest microphone sound to an output block. Two output frames per microphone sample. */
static void monitor_mix(int16_t *buf, int frames)
{
    static unsigned pos;
    static int primed;
    unsigned h = s_micHead;
    if (!s_monitor || !s_micRun) {
        primed = 0;
        return;
    }
    if (!primed) {
        if (h < 2 * MIC_CHUNK) return;
        pos = h - 2 * MIC_CHUNK;
        primed = 1;
    }
    if (h - pos > 3 * MIC_CHUNK) pos = h - 2 * MIC_CHUNK; /* never fall behind */
    int16_t mic[AUDIO_FRAMES / 2];
    int want = frames / 2;
    if ((int)(h - pos) < want) { /* ran dry: gather a little again */
        primed = 0;
        return;
    }
    for (int i = 0; i < want; i++) mic[i] = s_micRing[pos++ % MIC_RING];
    void (*fx)(int16_t *, int) = s_fx;
    if (fx) fx(mic, want);
    for (int i = 0; i < want; i++) {
        int v = mic[i] * 4; /* the microphone is quiet: the voice in the monitor is four times its level */
        for (int k = 0; k < 4; k++) {
            int o = buf[i * 4 + k] + v;
            buf[i * 4 + k] = (int16_t)(o > 32767 ? 32767 : o < -32768 ? -32768 : o);
        }
    }
}

/* Last stage before the speaker or the headphones. The PSP speaker cannot play anything below about 150 Hz; that
 * energy only makes it distort. So on the speaker a 2nd-order high-pass at 120 Hz removes it, and a look-ahead
 * limiter turns loud peaks down smoothly instead of cutting them. With headphones plugged in the high-pass
 * drops to 25 Hz and the limit rises, to keep the full bass. */
#define LIM_L 64 /* look-ahead window, samples */
#define LIM_R 256 /* ring size, power of two */
static float s_ceil = 29000.0f, s_gain = 2.2f;
static float s_b0, s_b1, s_b2, s_a1, s_a2;
static int s_phones = -1;
static void output_setup(int headphones)
{
    double fc = headphones ? 25.0 : 120.0, w = 2 * 3.14159265358979 * fc / OUT_RATE, q = 0.7071;
    double al = sin(w) / (2 * q), c = cos(w), a0 = 1 + al;
    s_b0 = (float)(((1 + c) / 2) / a0);
    s_b1 = (float)(-(1 + c) / a0);
    s_b2 = s_b0;
    s_a1 = (float)(-2 * c / a0);
    s_a2 = (float)((1 - al) / a0);
    s_ceil = headphones ? 30000.0f : 29000.0f; /* peaks stay clear of full scale */
    s_gain = headphones ? 1.8f : 2.2f; /* louder program: the console volume can stay low, so its amplifier stays clean */
    s_phones = headphones;
}
/* A look-ahead limiter that cannot overshoot: for each output sample the gain is the average of the
 * LIM_L window minimums that contain it, and every one of those is at or below what that sample needs. The
 * minimum falls at once and recovers slowly, so a bass note is not modulated within its cycle. */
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
    static int16_t buf[4][AUDIO_FRAMES * 2] __attribute__((aligned(64)));
    pspFpuSetEnable(0); /* each thread has its own: the live autotune uses floats here */
    int n = 0, len = AUDIO_FRAMES, blocks = 0;
    while (s_audioRun) {
        int want = s_monitor ? MON_FRAMES : AUDIO_FRAMES;
        if (want != len && sceAudioSetChannelDataLen(s_chan, want) >= 0) len = want;
        if ((blocks++ & 31) == 0) {
            int ph = sceHprmIsHeadphoneExist() == 1;
            if (ph != s_phones) output_setup(ph);
        }
        s_fill(buf[n], len);
        monitor_mix(buf[n], len);
        output_stage(buf[n], len);
        sceAudioOutputPannedBlocking(s_chan, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, buf[n]);
        n = (n + 1) & 3;
    }
    return 0;
}

void plat_audio_start(PlatFill fill)
{
    s_fill = fill;
    s_chan = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, AUDIO_FRAMES, PSP_AUDIO_FORMAT_STEREO);
    if (s_chan < 0) return;
    s_audioRun = 1;
    s_audioThread = sceKernelCreateThread("audio", audio_thread, 0x12, 128 * 1024, PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU, NULL);
    if (s_audioThread >= 0) sceKernelStartThread(s_audioThread, 0, NULL);
}

void plat_audio_stop(void)
{
    s_audioRun = 0;
    if (s_audioThread >= 0) {
        sceKernelWaitThreadEnd(s_audioThread, NULL);
        sceKernelDeleteThread(s_audioThread);
        s_audioThread = -1;
    }
    if (s_chan >= 0) {
        sceAudioChRelease(s_chan);
        s_chan = -1;
    }
}

/* The PSP-3000 and PSP Go built-in microphone (or a PSP headset on the remote port).
   A thread fills a ring so nothing is lost while a frame is being drawn. */
static SceUID s_micThread = -1;

static int mic_thread(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    static int16_t chunk[MIC_CHUNK] __attribute__((aligned(64)));
    while (s_micRun) {
        if (sceAudioInputBlocking(MIC_CHUNK, MIC_RATE, chunk) < 0) break;
        unsigned h = s_micHead;
        for (int i = 0; i < MIC_CHUNK && h - s_micTail < MIC_RING; i++) s_micRing[h++ % MIC_RING] = chunk[i];
        s_headTime = plat_time_us();
        s_micHead = h;
    }
    return 0;
}

int plat_mic_start(void)
{
    if (s_micThread >= 0) return 0;
    if (sceAudioInputInit(0, 30, 0) < 0) return -1;
    s_micHead = s_micTail = 0;
    s_headTime = plat_time_us();
    s_micRun = 1;
    s_micThread = sceKernelCreateThread("mic", mic_thread, 0x13, 16 * 1024, PSP_THREAD_ATTR_USER, NULL);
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
void plat_song_heard(int frames)
{
    int rest = s_chan >= 0 ? sceAudioGetChannelRestLen(s_chan) : 0;
    s_songAt = plat_time_us() + (uint64_t)((rest > 0 ? rest : 0) + frames) * 1000000u / OUT_RATE;
}
int plat_take_offset(void)
{
    unsigned head = s_micHead;
    int64_t us = (int64_t)(s_songAt - s_headTime);
    return (int)(head - s_takeFrom) + (int)(us * MIC_RATE / 1000000);
}
void plat_mic_monitor(int on) { s_monitor = on; }
int plat_headphones(void) { return sceHprmIsHeadphoneExist() == 1; }

void plat_mic_stop(void)
{
    if (s_micThread < 0) return;
    s_monitor = 0;
    s_micRun = 0;
    sceKernelWaitThreadEnd(s_micThread, NULL);
    sceKernelDeleteThread(s_micThread);
    s_micThread = -1;
}
