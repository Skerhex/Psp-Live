/* PC build of the PSP port: runs the real app with scripted PSP buttons, saves screenshots and audio. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../plat.h"

static long s_frame;
static uint64_t s_us;
static PlatFill s_fill;
static uint16_t s_last[SCR_W * SCR_H];
static FILE *s_wav;
static double s_carry;
static long s_peak, s_samples;
static int s_lock;

uint64_t plat_time_us(void) { return s_us += 3; }
void plat_init(void) {}
void plat_fast_cpu(void) {}
int plat_lock(void) { return s_lock ? 0 : (s_lock = 1); }
void plat_unlock(void)
{
    if (!s_lock--) {
        fprintf(stderr, "unbalanced unlock\n");
        exit(1);
    }
}
void plat_audio_start(PlatFill f) { s_fill = f; }
void plat_audio_stop(void) { s_fill = NULL; }
extern const uint16_t *g_hiOut;
static uint16_t s_lastHi[960 * 544];
static int s_hasHi;
void plat_show(const uint16_t *f)
{
    memcpy(s_last, f, sizeof(s_last));
    s_hasHi = g_hiOut != NULL;
    if (g_hiOut) memcpy(s_lastHi, g_hiOut, sizeof(s_lastHi));
}

typedef struct {
    long from, to;
    uint32_t btn;
    int ax, ay;
} Ev;
static Ev s_ev[4096];
static int s_nev;
static struct {
    long frame;
    const char *name;
} s_shot[64];
static int s_nshot;
static long s_end, s_rec0, s_rec1, s_recN;
static FILE *s_recf;
static unsigned long long s_fz;

static struct {
    long from, to;
    int x0, y0, x1, y1;
} s_ms[4096];
static int s_nms;

/* the pointer glides from the first point to the second while the button is down */
int plat_mouse(int *x, int *y, int *down)
{
    for (int i = 0; i < s_nms; i++)
        if (s_frame >= s_ms[i].from && s_frame <= s_ms[i].to) {
            long n = s_ms[i].to - s_ms[i].from, k = s_frame - s_ms[i].from;
            *x = s_ms[i].x0 + (int)((s_ms[i].x1 - s_ms[i].x0) * k / (n ? n : 1));
            *y = s_ms[i].y0 + (int)((s_ms[i].y1 - s_ms[i].y0) * k / (n ? n : 1));
            *down = 1;
            return 1;
        }
    return 0;
}

static void load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) exit(2);
    char line[160], name[64];
    while (fgets(line, sizeof(line), f)) {
        Ev e = { 0, 0, 0, 128, 128 };
        long a;
        if (sscanf(line, "pad %ld %ld %x %d %d", &e.from, &e.to, &e.btn, &e.ax, &e.ay) == 5) s_ev[s_nev++] = e;
        else if (sscanf(line, "mouse %ld %ld %d %d %d %d", &e.from, &e.to, &s_ms[s_nms].x0, &s_ms[s_nms].y0, &s_ms[s_nms].x1,
                         &s_ms[s_nms].y1) == 6) {
            s_ms[s_nms].from = e.from;
            s_ms[s_nms++].to = e.to;
        } else if (sscanf(line, "fuzz %ld", &a) == 1) s_fz = (unsigned long long)a;
        else if (sscanf(line, "shot %ld %63s", &a, name) == 2) {
            s_shot[s_nshot].frame = a;
            s_shot[s_nshot++].name = strdup(name);
        } else if (sscanf(line, "rec %ld %ld %ld", &s_rec0, &s_rec1, &s_recN) == 3) {
        } else if (sscanf(line, "end %ld", &a) == 1) s_end = a;
    }
    fclose(f);
}

static unsigned fz(unsigned n)
{
    s_fz = s_fz * 6364136223846793005ULL + 1442695040888963407ULL;
    return (unsigned)(s_fz >> 33) % n;
}

void plat_pad(uint32_t *b, int *ax, int *ay)
{
    *b = 0;
    *ax = *ay = 128;
    if (s_fz && s_frame > 100) {
        if (s_nms == 0 || s_frame > s_ms[0].to + 2) {
            if (!fz(3)) {
                s_nms = 1;
                s_ms[0].from = s_frame + 1;
                s_ms[0].to = s_frame + 1 + fz(20);
                s_ms[0].x0 = fz(480);
                s_ms[0].y0 = fz(4) ? 46 + fz(180) : fz(272);
                s_ms[0].x1 = fz(3) ? s_ms[0].x0 : (int)fz(480);
                s_ms[0].y1 = fz(3) ? s_ms[0].y0 : (int)fz(272);
            }
        }
        static uint32_t held;
        static int hx = 128, hy = 128, left;
        static const uint32_t k[] = { PAD_CIRCLE, PAD_CROSS, PAD_CROSS, PAD_CROSS, PAD_TRIANGLE, PAD_SQUARE, PAD_L, PAD_R, PAD_UP, PAD_DOWN,
            PAD_LEFT, PAD_RIGHT, PAD_START, PAD_SELECT };
        if (--left <= 0) {
            left = 1 + fz(20);
            held = 0;
            hx = hy = 128;
            unsigned r = fz(10);
            if (r < 4) {
                hx = fz(256);
                hy = fz(256);
                if (fz(2)) held = PAD_CROSS;
            } else if (r < 8) {
                held = k[fz(14)];
                if (!fz(4)) held |= k[fz(14)];
            }
        }
        *b = held;
        *ax = hx;
        *ay = hy;
        return;
    }
    for (int i = 0; i < s_nev; i++)
        if (s_frame >= s_ev[i].from && s_frame <= s_ev[i].to) {
            *b |= s_ev[i].btn;
            if (s_ev[i].ax != 128) *ax = s_ev[i].ax;
            if (s_ev[i].ay != 128) *ay = s_ev[i].ay;
        }
}

static void save(const char *name)
{
    char p[128];
    snprintf(p, sizeof(p), "shots/%s.ppm", name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6 %d %d 255\n", SCR_W, SCR_H);
    for (int i = 0; i < SCR_W * SCR_H; i++) {
        uint16_t c = s_last[i];
        fputc((c & 31) * 255 / 31, f);
        fputc(((c >> 5) & 31) * 255 / 31, f);
        fputc(((c >> 10) & 31) * 255 / 31, f);
    }
    fclose(f);
    if (s_hasHi) { /* the Vita's Syrum picture */
        snprintf(p, sizeof(p), "shots/%s_hi.ppm", name);
        f = fopen(p, "wb");
        fprintf(f, "P6 960 544 255\n");
        for (int i = 0; i < 960 * 544; i++) {
            uint16_t c = s_lastHi[i];
            fputc((c & 31) * 255 / 31, f);
            fputc(((c >> 5) & 31) * 255 / 31, f);
            fputc(((c >> 10) & 31) * 255 / 31, f);
        }
        fclose(f);
    }
}

/* With LOOPBACK set the microphone hears the speaker, LOOP_DELAY output samples after they were
   mixed: a take recorded that way must land exactly on the song. */
#define LOOP_DELAY 2646 /* 60 ms */
#define HIST 65536
static int16_t s_hist[HIST];
static long s_takeFrom, s_songOut;
void plat_vblank(void)
{
    s_frame++;
    if (s_lock) {
        fprintf(stderr, "lock still held at frame %ld\n", s_frame);
        exit(1);
    }
    s_us += 16683;
    if (!s_wav) s_wav = fopen("shots/audio.raw", "wb");
    s_carry += OUT_RATE / 59.94;
    while (s_fill && s_carry >= 512) {
        static int16_t buf[1024];
        s_fill(buf, 512);
        for (int i = 0; i < 512; i++) s_hist[(s_samples + i) % HIST] = (int16_t)((buf[2 * i] + buf[2 * i + 1]) / 2);
        fwrite(buf, 4, 512, s_wav);
        for (int i = 0; i < 1024; i++)
            if (abs(buf[i]) > s_peak) s_peak = abs(buf[i]);
        s_samples += 512;
        s_carry -= 512;
    }
    for (int i = 0; i < s_nshot; i++)
        if (s_shot[i].frame == s_frame) save(s_shot[i].name);
    if (s_recN && s_frame >= s_rec0 && s_frame < s_rec1 && (s_frame - s_rec0) % s_recN == 0) {
        if (!s_recf) s_recf = fopen("shots/rec.raw", "wb");
        for (int i = 0; i < SCR_W * SCR_H; i++) {
            uint16_t c = s_last[i];
            fputc((c & 31) * 255 / 31, s_recf);
            fputc(((c >> 5) & 31) * 255 / 31, s_recf);
            fputc(((c >> 10) & 31) * 255 / 31, s_recf);
        }
    }
    if (s_frame >= s_end) {
        if (s_recf) fclose(s_recf);
        fprintf(stderr, "frames %ld, audio %ld samples, peak %ld, lock depth %d\n", s_frame, s_samples, s_peak, s_lock);
        fclose(s_wav);
        exit(0);
    }
}

extern int dsfl_main(int, char **);
int main(int argc, char **argv)
{
    load_script(argc > 1 ? argv[1] : "script.txt");
    return dsfl_main(argc, argv);
}

/* Test microphone: a buzzy "voice" a bit sharp of A3, with vibrato, one frame's worth per call. */
static int s_micPos = -1;

void plat_song_heard(int frames) { s_songOut = s_samples + frames; }
void plat_mic_effect(void (*fx)(int16_t *, int)) { (void)fx; }
int plat_take_offset(void) { return (int)((s_songOut + LOOP_DELAY) / 2 - s_takeFrom); }
int plat_mic_start(void)
{
    s_micPos = (int)(s_samples / 2);
    return 0;
}
int plat_mic_read(int16_t *dst, int max)
{
    static double ph;
    if (getenv("LOOPBACK")) {
        long now = s_samples / 2;
        int n = 0;
        for (; s_micPos < now && n < max; s_micPos++) {
            long at = (long)s_micPos * 2 - LOOP_DELAY;
            dst[n++] = at >= 0 ? s_hist[at % HIST] : 0;
        }
        return n;
    }
    int n = max < MIC_RATE / 60 ? max : MIC_RATE / 60;
    for (int i = 0; i < n; i++, s_micPos++) {
        double f = 228.0 * pow(2.0, 0.25 / 12 * sin(s_micPos * 2 * M_PI * 5.0 / MIC_RATE)), v = 0;
        ph += f / MIC_RATE;
        for (int h = 1; h <= 8; h++) v += sin(2 * M_PI * h * ph) / h;
        dst[i] = (int16_t)(v * 5000);
    }
    return n;
}
void plat_mic_stop(void) { s_micPos = -1; }
void plat_mic_flush(void) { s_takeFrom = s_micPos; }
void plat_mic_monitor(int on) { (void)on; }
int plat_headphones(void) { return 1; }
