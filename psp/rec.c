/*
 * A voice channel is a sampler whose sound comes from the microphone. REC plays
 * the song from the ruler marker and records; the take becomes an audio clip on
 * the playlist. The untouched take is kept next to the processed one
 * (voice_NN_orig.wav), so the autotune can be changed at any time.
 */
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio_ds.h"
#include "history.h"
#include "plat.h"
#include "rec.h"
#include "storage.h"
#include "tune.h"
#include "ui.h"
#include "wav.h"

#define MAX_SECONDS 60
#define MAX_FRAMES (MIC_RATE * MAX_SECONDS)
#define BIN (MIC_RATE / 100) /* samples per bar of the live waveform */
#define PEAKS (MAX_SECONDS * 100 + 1)

enum { V_ON, V_KEY, V_SCALE, V_SPEED, V_AMOUNT, V_HUMAN, V_SHIFT, V_FORMANT, V_MIX };
enum { R_IDLE, R_RECORDING, R_PROCESS, R_RETUNE };

static int s_monitor = 1, s_micOpen, s_micTried, s_phones;
static int s_state, s_wait, s_n, s_level, s_ch, s_startBar, s_lane, s_wasMuted, s_placed;
static int16_t *s_raw, *s_out;
static uint8_t s_peaks[PEAKS];
static char s_msg[64];
static int s_sync; /* the user's own correction of the timing, in ms: + = the voice comes later */
static int s_offset; /* samples at the start of the take that were sung before the song was heard */
static int s_liveCol = -1, s_liveScene; /* the take is for this slot of the Live grid; -1 = for the playlist */

int rec_sync(void) { return s_sync; }
void rec_set_sync(int ms) { s_sync = ms < -200 ? -200 : ms > 200 ? 200 : ms; }

static const char *const k_root[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const struct {
    const char *name;
    uint8_t lo, hi, step;
} k_par[DSFL_VOX] = {
    { "Autotune", 0, 1, 1 },
    { "Key", 0, 11, 1 },
    { "Scale", 0, 26, 1 },
    { "Speed", 0, 100, 5 },
    { "Amount", 0, 100, 10 },
    { "Humanize", 0, 100, 10 },
    { "Transpose", 0, 24, 1 },
    { "Formant", 0, 24, 1 },
    { "Mix", 0, 100, 10 },
};

int rec_is_voice(const App *a, int ch)
{
    return ch >= 0 && ch < a->proj.numChannels && a->proj.ch[ch].type == CH_SAMPLER && (a->proj.ch[ch].flags & CH_FLAG_VOICE);
}

int rec_recording(void) { return s_state == R_RECORDING; }

/* ---------------------------------------------------------------- channels */

static int add_voice(App *a)
{
    Project *p = &a->proj;
    int count = 0;
    for (int i = 0; i < p->numChannels; i++) count += rec_is_voice(a, i);
    int ch = act_add_channel(a, CH_SAMPLER, KIT_NONE);
    if (ch < 0) return -1;
    app_lock();
    Channel *c = &p->ch[ch];
    c->flags = CH_FLAG_VOICE | CH_FLAG_MONO;
    c->samplePath[0] = 0;
    c->mixTrack = 5; /* the "Audio" insert: EQ, reverb and COMP apply to the voices alone */
    if (count) snprintf(c->name, DSFL_NAME_MAX, "Voice %d", (count + 1) % 100);
    else snprintf(c->name, DSFL_NAME_MAX, "Voice");
    static const uint8_t def[DSFL_VOX] = { 1, 0, 0, 0, 100, 0, 12, 12, 100 };
    memcpy(c->vox, def, DSFL_VOX);
    c->vox[V_KEY] = (uint8_t)a->scaleRoot;
    c->vox[V_SCALE] = (uint8_t)a->scaleType;
    app_unlock();
    act_select_channel(a, ch);
    ui_mark_all(a);
    return ch;
}

static void open_window(App *a)
{
    a->recWin = 1;
    a->plugOpen = a->tweak = 0;
    a->fxEdit = 0;
    ui_mark_all(a);
}

void rec_new_voice(App *a)
{
    if (add_voice(a) < 0) return;
    s_msg[0] = 0;
    open_window(a);
    app_status(a, "Voice: pick the autotune, then RECORD");
}

void rec_close(App *a)
{
    a->recWin = 0;
    ui_mark_all(a);
}

/* ---------------------------------------------------------------- files */

static int put_le(FILE *f, uint32_t v, int bytes)
{
    for (int i = 0; i < bytes; i++)
        if (fputc((int)(v >> (8 * i) & 255), f) == EOF) return 0;
    return 1;
}

static int write_wav(const char *rel, const int16_t *d, int n)
{
    char full[DSFL_PATH_MAX];
    storage_path(full, sizeof(full), rel);
    FILE *f = fopen(full, "wb");
    if (!f) return 0;
    fwrite("RIFF", 1, 4, f);
    put_le(f, 36 + (uint32_t)n * 2, 4);
    fwrite("WAVEfmt ", 1, 8, f);
    put_le(f, 16, 4);
    put_le(f, 1, 2);
    put_le(f, 1, 2);
    put_le(f, MIC_RATE, 4);
    put_le(f, MIC_RATE * 2, 4);
    put_le(f, 2, 2);
    put_le(f, 16, 2);
    fwrite("data", 1, 4, f);
    put_le(f, (uint32_t)n * 2, 4);
    int ok = fwrite(d, 2, (size_t)n, f) == (size_t)n;
    return fclose(f) == 0 && ok;
}

/* "samples/voice_NN.wav" -> "samples/voice_NN_orig.wav" */
static void orig_path(const char *path, char *out, int len) { snprintf(out, len, "%.*s_orig.wav", (int)strlen(path) - 4, path); }

static int exists(const char *rel)
{
    char full[DSFL_PATH_MAX];
    storage_path(full, sizeof(full), rel);
    FILE *f = fopen(full, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static void next_name(char *out, int len)
{
    char orig[DSFL_PATH_MAX];
    for (int i = 1; i < 1000; i++) {
        snprintf(out, len, "samples/voice_%02d.wav", i);
        orig_path(out, orig, sizeof(orig));
        if (!exists(out) && !exists(orig)) return;
    }
}

static int buffers(void)
{
    if (!s_raw) s_raw = malloc(MAX_FRAMES * sizeof(int16_t));
    if (!s_out) s_out = malloc(MAX_FRAMES * sizeof(int16_t));
    return s_raw && s_out;
}

static TuneOpt options(const Channel *c)
{
    const uint8_t *v = c->vox;
    TuneOpt o = { v[V_ON], v[V_KEY] % 12, piano_scale_mask(v[V_SCALE]), v[V_SPEED] * 4, v[V_AMOUNT], v[V_HUMAN], v[V_SHIFT] - 12,
        v[V_FORMANT] - 12, v[V_MIX] };
    return o;
}

/* moves the take by the user's timing correction; returns the new length */
static int shift_take(int n)
{
    int d = s_sync * MIC_RATE / 1000;
    if (d > 0) {
        if (n + d > MAX_FRAMES) n = MAX_FRAMES - d;
        memmove(s_raw + d, s_raw, (size_t)n * 2);
        memset(s_raw, 0, (size_t)d * 2);
        return n + d;
    }
    if (-d >= n) return n;
    memmove(s_raw, s_raw - d, (size_t)(n + d) * 2);
    return n + d;
}

/* s_raw -> autotune -> path, and into the channel; returns 0 and sets s_msg on failure */
static int process(App *a, int ch, const char *path, int n)
{
    Channel *c = &a->proj.ch[ch];
    TuneOpt o = options(c);
    n = shift_take(n);
    int tuned = tune_voice(s_raw, s_out, n, MIC_RATE, &o);
    if (!write_wav(path, s_out, n)) {
        snprintf(s_msg, sizeof(s_msg), "Can't save the file");
        return 0;
    }
    char name[DSFL_NAME_MAX];
    memcpy(name, c->name, sizeof(name));
    int ok = act_load_sample(a, ch, path);
    memcpy(c->name, name, sizeof(name)); /* the channel stays "Voice", whatever the file is called */
    if (!ok) {
        snprintf(s_msg, sizeof(s_msg), "Sound memory is full");
        return 0;
    }
    snprintf(s_msg, sizeof(s_msg), tuned ? "Ready" : "Low memory: no autotune");
    return 1;
}

/* ---------------------------------------------------------------- recording */

static int clip_free(const Project *p, int lane, int bar, int bars)
{
    for (int b = bar; b < bar + bars && b < DSFL_PL_BARS; b++)
        if (engine_clip_at(p, lane, b) >= 0) return 0;
    return 1;
}

static int voice_has_clip(const Project *p, int ch)
{
    for (int i = 0; i < DSFL_MAX_CLIPS; i++)
        if (p->clips[i].used && (p->clips[i].flags & CLIP_AUDIO) && p->clips[i].pat == ch) return 1;
    return 0;
}

static void start_recording(App *a)
{
    Project *p = &a->proj;
    s_msg[0] = 0;
    s_liveCol = -1;
    /* the track to record on: the one armed in the playlist (the red dot), else the first free one */
    int startBar = p->playFrom < DSFL_PL_BARS ? p->playFrom : 0, lane = -1;
    if (a->plArm1 > 0 && a->plArm1 - 1 < engine_tracks(p)) lane = a->plArm1 - 1;
    for (int t = 1; t < engine_tracks(p) && lane < 0; t++) /* lane 0 is where the beat usually is */
        if (clip_free(p, t, startBar, 8)) lane = t;
    if (lane < 0) lane = engine_tracks(p) - 1;
    /* every voice has its own sound, so a second voice needs its own channel: a take on a track that already
     * holds a voice replaces that voice; anywhere else it gets a voice channel with no take yet, or a new one */
    int ch = -1, here = engine_clip_at(p, lane, startBar);
    if (here >= 0 && (p->clips[here].flags & CLIP_AUDIO) && rec_is_voice(a, p->clips[here].pat)) ch = p->clips[here].pat;
    if (ch < 0 && rec_is_voice(a, a->sel) && !voice_has_clip(p, a->sel)) ch = a->sel;
    for (int i = p->numChannels - 1; i >= 0 && ch < 0; i--)
        if (rec_is_voice(a, i) && !voice_has_clip(p, i)) ch = i;
    if (ch >= 0 && rk_n(a) < DSFL_RACK) engine_rack_add(&a->proj, a->proj.curPat, ch); /* show it in this rack */
    if (!buffers()) {
        app_status(a, "Not enough memory to record");
        return;
    }
    if (ch < 0) ch = add_voice(a);
    if (ch < 0) return;
    if (plat_mic_start() != 0) {
        snprintf(s_msg, sizeof(s_msg), "No microphone");
        app_status(a, s_msg);
        return;
    }
    act_select_channel(a, ch);
    if (a->tr.playing) act_play_toggle(a);

    s_ch = ch;
    s_startBar = startBar;
    /* a new take on this channel replaces its clips */
    app_lock();
    int patterns = 0;
    for (int i = 0; i < DSFL_MAX_CLIPS; i++) {
        Clip *c = &p->clips[i];
        if (!c->used) continue;
        if ((c->flags & CLIP_AUDIO) && c->pat == ch) c->used = 0;
        else if (!(c->flags & CLIP_AUDIO)) patterns++;
    }
    /* nothing to sing over: lay the current pattern down for a few bars */
    s_placed = 0;
    if (!patterns) {
        int len = engine_pattern_bars(p, p->curPat);
        for (int b = s_startBar; b < s_startBar + 8; b += len) s_placed |= engine_clip_add(p, 0, b, p->curPat) >= 0;
    }
    s_lane = lane;
    a->plVScroll = s_lane < DSFL_PL_SHOWN ? 0 : s_lane - DSFL_PL_SHOWN + 1;
    s_wasMuted = p->ch[ch].mute;
    p->ch[ch].mute = 1; /* don't play the old take over the new one */
    p->songMode = 1;
    app_unlock();

    s_n = s_level = 0;
    memset(s_peaks, 0, sizeof(s_peaks));
    s_state = R_RECORDING;
    a->recWin = 0;
    act_set_view(a, VIEW_PLAYLIST);
    a->plScroll = s_startBar;
    a->plSel = -1;
    s_micOpen = 1;
    plat_mic_flush(); /* what the monitor heard before is not part of the take */
    act_play_toggle(a);
    app_lock();
    a->tr.linear = 1;
    app_unlock();
    app_status(a, "Recording...  REC or START to stop");
    ui_mark_all(a);
}

/* how much of the take so far came before the song was heard */
static int take_offset(void)
{
    int k = plat_take_offset();
    return k < -MIC_RATE / 4 ? 0 : k > MIC_RATE ? 0 : k;
}

static void stop_recording(App *a)
{
    s_offset = take_offset(); /* asked while the microphone still runs */
    plat_mic_stop();
    s_micOpen = 0;
    app_lock();
    a->tr.linear = 0;
    app_unlock();
    if (a->tr.playing) act_play_toggle(a);
    s_state = R_PROCESS;
    s_wait = 3; /* let "Working..." reach the screen first */
    app_status(a, "Processing voice...");
    ui_mark_all(a);
}

static int voice_in_live(const Project *p, int ch)
{
    for (int t = 0; t < LIVE_TRACKS; t++)
        for (int sc = 0; sc < LIVE_SCENES; sc++)
            if (p->live[t][sc].kind == LS_AUDIO && p->live[t][sc].ref == ch) return 1;
    return 0;
}

/* Record a voice into a slot of the Live grid. The grid keeps playing what is running, from its start, and the
 * take is the same length as the time it was running: STOP REC ends it and the slot loops it. */
void rec_live(App *a, int col, int scene)
{
    Project *p = &a->proj;
    if (s_state != R_IDLE) return;
    s_msg[0] = 0;
    if (!buffers()) {
        app_status(a, "Not enough memory to record");
        return;
    }
    int ch = -1;
    for (int i = p->numChannels - 1; i >= 0 && ch < 0; i--)
        if (rec_is_voice(a, i) && !voice_has_clip(p, i) && !voice_in_live(p, i)) ch = i;
    if (ch < 0) ch = add_voice(a);
    if (ch < 0) return;
    if (plat_mic_start() != 0) {
        snprintf(s_msg, sizeof(s_msg), "No microphone");
        app_status(a, s_msg);
        return;
    }
    act_select_channel(a, ch);
    /* what plays now plays again from the start, so the take can be sung over it */
    int again[LIVE_TRACKS];
    for (int i = 0; i < LIVE_TRACKS; i++) again[i] = a->tr.playing && a->tr.liveMode ? a->tr.live[i].cur : -1;
    if (a->tr.playing) audio_stop();

    s_ch = ch;
    s_startBar = 0;
    s_lane = col;
    s_liveCol = col;
    s_liveScene = scene;
    s_placed = 0;
    app_lock();
    s_wasMuted = p->ch[ch].mute;
    p->ch[ch].mute = 1; /* nothing of an older take over the new one */
    app_unlock();

    s_n = s_level = 0;
    memset(s_peaks, 0, sizeof(s_peaks));
    s_state = R_RECORDING;
    s_micOpen = 1;
    plat_mic_flush();
    audio_play_live();
    app_lock();
    for (int i = 0; i < LIVE_TRACKS; i++)
        if (again[i] >= 0 && i != col) engine_live_launch(&a->tr, p, i, again[i]);
    app_unlock();
    app_status(a, "Recording...  tap STOP REC");
    ui_mark_all(a);
}

void rec_toggle(App *a)
{
    if (s_state == R_RECORDING) stop_recording(a);
    else if (s_state == R_IDLE) start_recording(a);
}

/* trim, level, save both files, process and put the clip on the playlist */
static void finish(App *a)
{
    Project *p = &a->proj;
    s_state = R_IDLE;
    ui_mark_all(a);
    if (!rec_is_voice(a, s_ch)) return; /* deleted or another song loaded meanwhile */
    app_lock();
    p->ch[s_ch].mute = (uint8_t)s_wasMuted;
    app_unlock();

    /* sample 0 of the take must be the start of the song */
    int skip = s_offset, n = s_n - skip, peak = 0;
    if (n > MAX_FRAMES) n = MAX_FRAMES;
    if (n < 0) n = 0;
    if (skip > 0) memmove(s_raw, s_raw + skip, (size_t)n * 2);
    else if (skip < 0 && n > 0) {
        memmove(s_raw - skip, s_raw, (size_t)(n + skip) * 2);
        memset(s_raw, 0, (size_t)-skip * 2);
    }
    for (int i = 0; i < n; i++) {
        int v = abs(s_raw[i]);
        if (v > peak) peak = v;
    }
    s_n = 0;
    if (n < MIC_RATE / 5 || peak < 300) {
        app_status(a, n < MIC_RATE / 5 ? "Too short: try again" : "No sound from the mic");
        return;
    }
    int gain = (29000 << 8) / peak;
    if (gain > 8 << 8) gain = 8 << 8;
    for (int i = 0; i < n; i++) s_raw[i] = (int16_t)((s_raw[i] * gain) >> 8);

    char path[DSFL_PATH_MAX], orig[DSFL_PATH_MAX];
    next_name(path, sizeof(path));
    orig_path(path, orig, sizeof(orig));
    if (!write_wav(orig, s_raw, n) || !process(a, s_ch, path, n)) {
        app_status(a, s_msg[0] ? s_msg : "Can't save the file");
        return;
    }
    uint32_t bpm = p->bpm ? p->bpm : 140;
    n += s_sync * MIC_RATE / 1000;
    int bars = (int)(((uint64_t)(n > 1 ? n : 1) * bpm + MIC_RATE * 240ull - 1) / (MIC_RATE * 240ull));
    if (s_liveCol >= 0) { /* the slot of the Live grid that asked for it */
        int col = s_liveCol;
        s_liveCol = -1;
        act_live_slot_set(a, col, s_liveScene, LS_AUDIO, s_ch, bars);
        a->liveCol = col;
        app_status(a, "Voice in the slot: tap it to launch");
        return;
    }
    if (s_startBar + bars > DSFL_PL_BARS) bars = DSFL_PL_BARS - s_startBar;
    app_lock();
    int ci = -1;
    for (int k = 0; k < engine_tracks(p) && ci < 0; k++)
        ci = engine_clip_add_audio(p, (s_lane + k) % engine_tracks(p), s_startBar, s_ch, bars);
    app_unlock();
    a->plSel = ci;
    if (ci < 0) app_status(a, "Saved, but no room in the playlist here");
    else {
        a->plCurT = p->clips[ci].track;
        a->plCurBar = s_startBar;
        app_status(a, s_placed ? "Voice in playlist (pattern placed below)" : "Voice in playlist. START to listen");
    }
}

/* the settings changed: run the kept original through them again */
static void retune(App *a)
{
    s_state = R_IDLE;
    ui_mark_all(a);
    if (!rec_is_voice(a, s_ch) || !a->proj.ch[s_ch].samplePath[0]) return;
    char path[DSFL_PATH_MAX], orig[DSFL_PATH_MAX], full[DSFL_PATH_MAX];
    snprintf(path, sizeof(path), "%s", a->proj.ch[s_ch].samplePath);
    if (strlen(path) < 5 || !buffers()) return;
    orig_path(path, orig, sizeof(orig));
    storage_path(full, sizeof(full), orig);
    WavSample w;
    if (wav_load(full, MAX_FRAMES * 2, &w) != WAV_OK) {
        snprintf(s_msg, sizeof(s_msg), "The original file is missing");
        return;
    }
    int n = w.frames > MAX_FRAMES ? MAX_FRAMES : (int)w.frames;
    memcpy(s_raw, w.data, (size_t)n * 2);
    free(w.data);
    process(a, s_ch, path, n);
}

static unsigned s_frames;
unsigned rec_frames(void) { return s_frames; }

/* Hear yourself: the microphone is open while the voice window shows and while recording. */
static void monitor_tick(App *a)
{
    int phones = plat_headphones(), window = a->recWin && a->view == VIEW_RACK && s_state == R_IDLE;
    int want = s_monitor && phones && (window || s_state == R_RECORDING);
    if (phones != s_phones) {
        s_phones = phones;
        if (window) ui_mark_all(a);
    }
    if (window && want && !s_micOpen && !s_micTried) {
        s_micTried = 1; /* once: a missing microphone is not asked for every frame */
        s_micOpen = plat_mic_start() == 0;
    }
    if (!(window && want)) s_micTried = 0;
    if (window && s_micOpen) plat_mic_flush();
    if (s_micOpen && !want && s_state != R_RECORDING) {
        plat_mic_stop();
        s_micOpen = 0;
    }
    /* what is heard in the headphones goes through the same autotune as the take */
    static int tuning;
    int ch = s_state == R_RECORDING ? s_ch : a->sel, tune = 0;
    if (want && s_micOpen && rec_is_voice(a, ch)) {
        TuneOpt o = options(&a->proj.ch[ch]);
        tune = o.on || o.shift;
        if (tune && !tuning) tune_live_reset(MIC_RATE);
        tune_live_set(&o);
    }
    if (tune != tuning) plat_mic_effect(tune ? tune_live_run : NULL);
    tuning = tune;
    plat_mic_monitor(want && s_micOpen);
}

void rec_tick(App *a)
{
    s_frames++;
    /* the instrument window of a voice channel is the voice window */
    if (a->plugOpen && a->view == VIEW_RACK && rec_is_voice(a, a->sel)) open_window(a);
    if (a->recWin && !rec_is_voice(a, a->sel)) rec_close(a);
    monitor_tick(a);

    if (s_state == R_RECORDING) {
        int got = plat_mic_read(s_raw + s_n, MAX_FRAMES - s_n), pk = 0;
        for (int i = s_n; i < s_n + got; i++) {
            int v = abs(s_raw[i]);
            if (v > pk) pk = v;
            int bin = i / BIN;
            if (bin < PEAKS && (v >> 7) > s_peaks[bin]) s_peaks[bin] = (uint8_t)(v >> 7 > 255 ? 255 : v >> 7);
        }
        s_n += got;
        s_level = pk > s_level ? pk : s_level * 7 / 8;
        if (s_n >= MAX_FRAMES || !a->tr.playing) stop_recording(a);
        static int s_tick;
        if ((a->view == VIEW_PLAYLIST || a->view == VIEW_RACK) && !(++s_tick % 6)) a->dirtyBot = 1;
    } else if (s_state >= R_PROCESS && --s_wait <= 0) {
        history_checkpoint(a);
        if (s_state == R_PROCESS) finish(a);
        else retune(a);
        history_commit(a, 0);
    }
}

/* ---------------------------------------------------------------- drawing */

void rec_overlay(App *a, Surf *s, int hdrW, int barW, int visBars, int trkY, int trkH)
{
    int row = s_lane - a->plVScroll;
    if (s_state != R_RECORDING || row < 0 || row >= DSFL_PL_SHOWN) return;
    uint32_t bpm = a->proj.bpm ? a->proj.bpm : 140;
    int scroll = a->plScroll, x0 = hdrW + (s_startBar - scroll) * barW, y = trkY + row * trkH + 1;
    int heard = s_n - take_offset() + s_sync * MIC_RATE / 1000;
    int w = (int)((uint64_t)(heard > 0 ? heard : 0) * bpm * (uint32_t)barW / (MIC_RATE * 240ull)) + 2;
    int left = x0 < hdrW ? hdrW : x0, right = x0 + w > hdrW + visBars * barW ? hdrW + visBars * barW : x0 + w;
    if (right > GW) right = GW;
    if (right <= left) return;
    gfx_fill(s, left, y, right - left, trkH - 2, HEXC(0x5A1F1C));
    gfx_hline(s, left, y, right - left, C_REC);
    int off = take_offset() - s_sync * MIC_RATE / 1000;
    uint64_t den = (uint64_t)bpm * (uint32_t)barW;
    for (int x = left; x < right; x++) {
        int64_t from = (int64_t)((uint64_t)(x - x0) * MIC_RATE * 240ull / den) + off;
        int64_t to = (int64_t)((uint64_t)(x - x0 + 1) * MIC_RATE * 240ull / den) + off;
        int top = 0;
        for (int64_t b = from < 0 ? 0 : from / BIN; b * BIN < to && b < PEAKS; b++)
            if (s_peaks[b] > top) top = s_peaks[b];
        int h = top * (trkH - 6) / 256;
        gfx_vline(s, x, y + (trkH - 2 - h) / 2, h ? h : 1, HEXC(0xFF9A90));
    }
    if (right - left > 18) gfx_text(s, F_SMALL, left + 2, y - 2, "REC", HEXC(0xFFFFFF));
}

void rec_rack_strip(App *a, Surf *s, int ch, int x, int y, int w, int h)
{
    const Channel *c = &a->proj.ch[ch];
    int live = s_state == R_RECORDING && ch == s_ch, mid = y + h / 2;
    gfx_round(s, x, y, w, h, live ? C_REC : C_BORDER);
    gfx_fill(s, x + 1, y + 1, w - 2, h - 2, live ? HEXC(0x3A1E1C) : HEXC(0x404040));
    if (live) {
        /* the take fills the strip from the left; after 8 seconds it starts to squeeze */
        int bins = s_n / BIN, span = bins > 800 ? bins : 800;
        for (int i = 0; i < w - 4; i++) {
            int b = i * span / (w - 4);
            if (b > bins || b >= PEAKS) break;
            int top = 0;
            for (int k = b; k <= (i + 1) * span / (w - 4) && k < PEAKS; k++)
                if (s_peaks[k] > top) top = s_peaks[k];
            int ph = top * (h - 4) / 256;
            gfx_vline(s, x + 2 + i, mid - ph / 2, ph ? ph : 1, HEXC(0xFF9A90));
        }
    } else if (c->samplePath[0]) ui_wave(s, x + 2, y + 1, w - 4, h - 2, audio_wave(ch), HEXC(0x9CC7DA));
    else gfx_text_c(s, F_SMALL, x, w, mid - 6, "Press REC in the playlist", C_TEXT_DIM);
}

/* rows of the window */
#define WW 280
#define X0 ((GW - WW) / 2)
#define CW 140 /* one column: label, <, value, > */
#define Y_PAR 36
#define ROW 17
#define Y_REC 108
#define Y_MSG 132
#define Y_PLAY 148

static void cell(int k, int *x, int *y)
{
    *x = X0 + (k - 1) / 4 * CW;
    *y = Y_PAR + (k - 1) % 4 * ROW;
}

static void value_text(const App *a, int k, char *b, int n)
{
    const uint8_t *v = a->proj.ch[a->sel].vox;
    switch (k) {
    case V_KEY: snprintf(b, n, "%s", k_root[v[k] % 12]); break;
    case V_SCALE: snprintf(b, n, "%s", piano_scale_name(v[k])); break;
    case V_SPEED:
        if (v[k]) snprintf(b, n, "%d ms", v[k] * 4);
        else snprintf(b, n, "instant");
        break;
    case V_SHIFT:
    case V_FORMANT: snprintf(b, n, "%+d", v[k] - 12); break;
    default: snprintf(b, n, "%d%%", v[k]); break;
    }
}

void rec_draw(App *a, Surf *s)
{
    const Channel *ch = &a->proj.ch[a->sel];
    char b[24];
    int x, y, has = ch->samplePath[0] != 0;
    ui_titlebar(s, "Voice - autotune", NULL);
    ui_button(s, GW - 20, 1, 18, 13, "X", 0);
    gfx_fill(s, 0, TITLE_H, GW, DOCK_Y - TITLE_H, C_WIN);

    gfx_text(s, F_SMALL, X0 + 4, 20, "Autotune", C_TEXT);
    ui_button(s, X0 + 58, 18, 34, 14, "No", !ch->vox[V_ON]);
    ui_button(s, X0 + 96, 18, 34, 14, "Yes", ch->vox[V_ON]);
    gfx_text(s, F_SMALL, X0 + 160, 20, "Monitor", C_TEXT);
    ui_button(s, X0 + 214, 18, 34, 14, s_monitor ? "On" : "Off", s_monitor);

    for (int k = V_KEY; k < DSFL_VOX; k++) {
        cell(k, &x, &y);
        Col c = ch->vox[V_ON] || k >= V_SHIFT ? C_TEXT : C_TEXT_DIM;
        gfx_text(s, F_SMALL, x + 2, y, k_par[k].name, c);
        ui_button(s, x + 58, y - 2, 12, 14, "<", 0);
        value_text(a, k, b, sizeof(b));
        if (gfx_text_w(F_SMALL, b) <= 54) gfx_text_c(s, F_SMALL, x + 71, 54, y, b, c);
        else gfx_text_fit(s, F_SMALL, x + 71, y, 54, b, c);
        ui_button(s, x + 126, y - 2, 12, 14, ">", 0);
    }

    gfx_round(s, X0 + 45, Y_REC, 160, 20, C_BORDER);
    ui_target(s, X0 + 45, Y_REC, 160, 20);
    gfx_fill(s, X0 + 46, Y_REC + 1, 158, 18, HEXC(0x5D5D5D));
    {
        const char *word = s_state == R_IDLE ? "RECORD" : "Working...";
        int cw = 9 + 6 + gfx_text_w(F_BODY, word), x0 = X0 + 45 + (160 - cw) / 2;
        gfx_dot(s, x0 + 4.5f, Y_REC + 10.5f, 4.6f, HEXC(0xF0302A));
        gfx_text(s, F_BODY, x0 + 15, Y_REC + 3, word, HEXC(0xFFFFFF));
    }

    gfx_text_c(s, F_SMALL, X0, WW, Y_MSG,
            s_msg[0]                 ? s_msg
            : s_monitor && !s_phones ? "Plug in headphones to hear yourself"
            : has                    ? "Change values: the voice updates"
                                     : "Record from the playlist: use headphones",
            s_msg[0] ? C_ACCENT : C_TEXT_DIM);
    /* nudge the voice against the beat, when the ear says it is early or late */
    gfx_text(s, F_SMALL, X0 + 4, Y_PLAY + 1, "Timing", C_TEXT);
    ui_button(s, X0 + 58, Y_PLAY, 12, 15, "<", 0);
    snprintf(b, sizeof(b), "%+d ms", s_sync);
    gfx_text_c(s, F_SMALL, X0 + 71, 54, Y_PLAY + 1, b, C_TEXT);
    ui_button(s, X0 + 126, Y_PLAY, 12, 15, ">", 0);
    if (has) ui_button(s, X0 + 160, Y_PLAY, 100, 15, "Listen", 0);
}

static void later(App *a)
{
    if (!a->proj.ch[a->sel].samplePath[0]) return;
    s_ch = a->sel;
    s_state = R_RETUNE;
    s_wait = 45; /* a moment for more taps before the work starts */
    snprintf(s_msg, sizeof(s_msg), "Working...");
}

void rec_touch(App *a, Input *in)
{
    if (!in->tdown) return;
    int x = in->tx, y = in->ty;
    if (y < TITLE_H) {
        if (x >= GW - 22) rec_close(a);
        return;
    }
    Channel *ch = &a->proj.ch[a->sel];
    if (ui_at(x, y, X0 + 45, Y_REC, 160, 20)) {
        if (s_state == R_RETUNE) { /* apply what's pending first */
            history_checkpoint(a);
            retune(a);
            history_commit(a, 0);
        }
        rec_toggle(a);
        return;
    }
    int nudge = ui_at(x, y, X0 + 55, Y_PLAY, 18, 15) ? -10 : ui_at(x, y, X0 + 123, Y_PLAY, 18, 15) ? 10 : 0;
    if (nudge) {
        rec_set_sync(s_sync + nudge);
        act_save_settings(a);
        if (ch->samplePath[0]) later(a);
        a->dirtyBot = 1;
        ui_mark_all(a);
        return;
    }
    if (ui_at(x, y, X0 + 160, Y_PLAY, 100, 15) && ch->samplePath[0]) {
        act_audition(a, a->sel, 0);
        return;
    }
    if (ui_at(x, y, X0 + 214, 18, 34, 14)) {
        s_monitor = !s_monitor;
    } else if (y >= 16 && y < 33 && x >= X0 + 56 && x < X0 + 132) {
        int v = x >= X0 + 94;
        if (v != ch->vox[V_ON]) {
            ch->vox[V_ON] = (uint8_t)v;
            later(a);
        }
    } else
        for (int k = V_KEY; k < DSFL_VOX; k++) {
            int cx, cy;
            cell(k, &cx, &cy);
            /* the hit areas sit on the two arrows drawn by rec_draw, a little wider than them */
            int dir = ui_at(x, y, cx + 54, cy - 3, 20, ROW) ? -1 : ui_at(x, y, cx + 122, cy - 3, 20, ROW) ? 1 : 0;
            if (!dir) continue;
            int hi = k == V_SCALE ? piano_scale_count() - 1 : k_par[k].hi;
            int v = ch->vox[k] + dir * k_par[k].step;
            if (k == V_KEY || k == V_SCALE) v = (v + hi + 1) % (hi + 1); /* lists go round */
            v = v < k_par[k].lo ? k_par[k].lo : v > hi ? hi : v;
            if (v != ch->vox[k]) {
                ch->vox[k] = (uint8_t)v;
                later(a);
            }
            break;
        }
    ui_mark_all(a);
}
