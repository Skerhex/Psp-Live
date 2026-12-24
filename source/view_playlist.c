#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "history.h"
#include "audio_ds.h"
#ifdef DSFL_PSP
#include "pspscreen.h"
#include "rec.h"
#endif

#define RULER_Y TITLE_H
#ifdef DSFL_PSP
#define RULER_H 13 /* room for the two page arrows */
#else
#define RULER_H 11
#endif
#define TRK_Y (RULER_Y + RULER_H)
#ifdef DSFL_PSP
#define TRK_H 29
#else
#define TRK_H 18
#endif
#define HDR_W (WIDE ? 92 : 40)
#ifdef DSFL_PSP
#define BAR_W (WIDE ? 32 : 18) /* leaves a column at the right for the page and track buttons */
#define PAGE_W 20
#define GRID_END (HDR_W + VIS_BARS * BAR_W)
#define SIDE_W (GW - GRID_END)
#else
#define BAR_W (WIDE ? 25 : 19)
#endif
#define VIS_BARS (WIDE ? 11 : 11)
#define ROWS DSFL_PL_SHOWN
#define ROW_Y(t) (TRK_Y + ((t) - a->plVScroll) * TRK_H) /* where track t is drawn */
#define ROW_SEEN(t) ((t) >= a->plVScroll && (t) < a->plVScroll + ROWS)
#define TRACK_AT(y) (a->plVScroll + ((y) - TRK_Y) / TRK_H) /* for y within the rows */
#define ON_ROWS(y) ((y) >= TRK_Y && (y) < TRK_Y + ROWS * TRK_H)
#ifndef DSFL_PSP
#define GRID_END GW
#endif

/* title bar: left edge and width of each control. The narrow screen packs them to fit Copy and Paste. */
enum { TB_REC, TB_DRAW, TB_DEL, TB_CUT, TB_WAV, TB_PREV, TB_NAME, TB_NEXT, TB_COPY, TB_PASTE, TB_UNDO, TB_REDO, TB_COUNT };
#ifdef DSFL_PSP
static const short k_tbWide[TB_COUNT][2] = { { 15, 39 }, { 56, 30 }, { 87, 21 }, { 109, 22 }, { 132, 30 }, { 163, 13 }, { 177, 62 },
    { 241, 13 }, { 258, 30 }, { 289, 34 }, { 328, 16 }, { 346, 16 } };
static const short k_tbNarrow[TB_COUNT][2] = { { 14, 30 }, { 46, 22 }, { 69, 16 }, { 86, 16 }, { 103, 22 }, { 126, 9 }, { 136, 28 },
    { 165, 9 }, { 175, 21 }, { 197, 24 }, { 223, 13 }, { 237, 13 } };
#define TB (WIDE ? k_tbWide : k_tbNarrow)
#else
static const short k_tbDs[TB_COUNT][2] = { { 15, 39 }, { 56, 30 }, { 87, 21 }, { 109, 22 }, { 132, 30 }, { 163, 13 }, { 177, 62 },
    { 241, 13 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } };
#define TB k_tbDs
#endif
#define TB_HIT(k) (x >= TB[k][0] - 1 && x < TB[k][0] + TB[k][1])

#ifdef DSFL_VITA
static int s_panS, s_panV; /* where the scrolling started */
#endif
#define TB_CW 17 /* the four buttons of a track in the playlist */
#define TB_CH 12
#define TB_GX (HDR_W - 40)
enum { D_NONE, D_SCROLL, D_CLIP, D_ERASE, D_RESIZE, D_RULER, D_LOOP, D_PAN };
#define C_AUDIO HEXC(0x4FA7B8)

static const char *track_name(App *a, int t, char *out, int len);

const char *mix_title(App *a, int k, char *out, int len)
{
#ifdef DSFL_PSP
    if (k) return track_name(a, k - 1, out, len);
#endif
    snprintf(out, len, "%s", a->proj.mix[k].name);
    return out;
}

static const char *track_name(App *a, int t, char *out, int len)
{
    const Project *p = &a->proj;
    int best = -1;
    for (int i = 0; i < DSFL_MAX_CLIPS; i++)
        if (p->clips[i].used && p->clips[i].track == t && (best < 0 || p->clips[i].bar < p->clips[best].bar)) best = i;
    if (best < 0) {
        for (int sc = 0; sc < LIVE_SCENES && t < LIVE_TRACKS; sc++) /* a column of the Live grid names it */
            if (p->live[t][sc].kind) {
                char tmp[16];
                return ui_fit_name(live_slot_name(a, &p->live[t][sc], tmp, sizeof(tmp)), HDR_W - 14, out, len);
            }
        snprintf(out, len, "Trk %d", t + 1);
        return out;
    }
    const Clip *c = &p->clips[best];
    return ui_fit_name((c->flags & CLIP_AUDIO) ? p->ch[c->pat].name : p->pat[c->pat].name, HDR_W - 14, out, len);
}

static void keep_rows(App *a)
{
    int max = engine_tracks(&a->proj) - ROWS;
    a->plVScroll = a->plVScroll > max ? max : a->plVScroll < 0 ? 0 : a->plVScroll;
    if (a->plCurT >= engine_tracks(&a->proj)) a->plCurT = engine_tracks(&a->proj) - 1;
}

#ifdef DSFL_PSP
/* up, add a track, take the last one away, down: the column right of the grid */
enum { SD_UP, SD_ADD, SD_DEL, SD_DOWN };
static const short k_side[4][2] = { { 0, 40 }, { 41, 31 }, { 73, 31 }, { 105, 39 } }; /* y in the column, height */

static void side_draw(App *a, Surf *s)
{
    Project *p = &a->proj;
    int n = engine_tracks(p);
    gfx_fill(s, GRID_END, TRK_Y, SIDE_W, ROWS * TRK_H, C_TITLE_BOT);
    for (int k = 0; k < 4; k++) {
        int y = TRK_Y + k_side[k][0], h = k_side[k][1], cx = GRID_END + SIDE_W / 2;
        int can = k == SD_UP ? a->plVScroll > 0 : k == SD_DOWN ? a->plVScroll < n - ROWS : k == SD_ADD ? n < DSFL_PL_TRACKS : n > ROWS;
        Col c = can ? C_ACCENT : C_TEXT_DIM;
        ui_button(s, GRID_END + 1, y, SIDE_W - 2, h, NULL, 0);
        if (k == SD_UP) gfx_tri(s, cx - 4, y + h / 2 - 3, 9, 5, 3, c);
        else if (k == SD_DOWN) gfx_tri(s, cx - 4, y + h / 2 - 2, 9, 5, 2, c);
        else {
            gfx_fill(s, cx - 4, y + h / 2, 9, 2, c);
            if (k == SD_ADD) gfx_fill(s, cx - 1, y + h / 2 - 3, 3, 8, c);
        }
    }
}

static void side_touch(App *a, int y)
{
    Project *p = &a->proj;
    int k = 0;
    while (k < 3 && y >= TRK_Y + k_side[k + 1][0]) k++;
    if (k == SD_UP) a->plVScroll--;
    else if (k == SD_DOWN) a->plVScroll++;
    else {
        app_lock();
        int n = k == SD_ADD ? engine_track_add(p) : engine_track_remove(p);
        app_unlock();
        char m[48];
        if (n > 0) {
            snprintf(m, sizeof(m), k == SD_ADD ? "Track %d added" : "Track %d removed", k == SD_ADD ? n : n + 1);
            a->plVScroll = n - ROWS;
        } else snprintf(m, sizeof(m), k == SD_ADD ? "All %d tracks are in use" : "Empty the last track first (8 stay)", DSFL_PL_TRACKS);
        app_status(a, m);
    }
    keep_rows(a);
    ui_mark_all(a);
}
#endif

int audio_bars(App *a, int ch)
{
    uint32_t fr = audio_frames(ch), rate = audio_sample_rate(ch);
    if (!fr || !rate) return 1;
    int src = a->proj.ch[ch].srcBpm;
    uint64_t num = (uint64_t)fr * (src ? src : a->proj.bpm), den = (uint64_t)rate * 240u;
    int b = (int)(src ? (num + den / 2) / den : (num + den - 1) / den);
    return b < 1 ? 1 : b > 64 ? 64 : b;
}

#ifndef DSFL_PSP
static int brush_bars(App *a) { return a->plBrushAudio >= 0 ? audio_bars(a, a->plBrushAudio) : engine_pattern_bars(&a->proj, a->plBrush); }
#endif

static int s_skipCi = -1; /* a clip just placed by a tap: it must not count towards the open-twice */
static int place_brush(App *a, int t, int bar)
{
    Project *p = &a->proj;
    app_lock();
    int ni = a->plBrushAudio >= 0 ? engine_clip_add_audio(p, t, bar, a->plBrushAudio, audio_bars(a, a->plBrushAudio))
                                  : engine_clip_add(p, t, bar, a->plBrush);
    app_unlock();
    s_skipCi = ni;
    return ni;
}

static void pl_duplicate(App *a, int ci)
{
    Project *p = &a->proj;
    Clip c = p->clips[ci];
    int len = engine_clip_bars(p, &c), at = c.bar + len, ni = -1;
    for (; at + len <= DSFL_PL_BARS && ni < 0; at++) {
        app_lock();
        ni = engine_clip_place(p, &c, c.track, at, -1);
        app_unlock();
    }
    if (ni < 0) {
        app_status(a, "No room to duplicate");
        return;
    }
    a->plSel = ni;
    a->plCurBar = p->clips[ni].bar;
    a->plCurT = c.track;
    if (a->plCurBar >= a->plScroll + VIS_BARS) a->plScroll = a->plCurBar - VIS_BARS + 1;
    app_status(a, "Clip duplicated");
}

static void pick_up(App *a, const Clip *c)
{
    if (c->flags & CLIP_AUDIO) a->plBrushAudio = c->pat;
    else {
        a->plBrushAudio = -1;
        a->plBrush = c->pat;
    }
}

static int bar_x(App *a, int bar);
#ifdef DSFL_PSP
/* Cross twice on a clip goes into it, Circle takes it away. */
#define TWICE 40 /* frames between the two presses */
static int s_lastCi = -1, s_openCi = -1;
static unsigned s_lastAt;

static void open_clip(App *a, int ci)
{
    Project *p = &a->proj;
    const Clip c = p->clips[ci];
    if (!c.used) return;
    if (c.flags & CLIP_AUDIO) { /* a recording or a sample: its window in the rack */
        act_select_channel(a, c.pat);
        act_set_view(a, VIEW_RACK);
        a->rackScroll = c.pat > 7 ? c.pat - 7 : 0;
        a->plugOpen = 1;
        return;
    }
    act_set_pattern(a, c.pat);
    /* the roll of the channel in hand, or of the first one that has notes here */
    if (!p->notesIn[c.pat][a->sel]) {
        int ch = -1;
        for (int i = p->numChannels - 1; i >= 0; i--)
            if (p->notesIn[c.pat][i]) ch = i;
        if (ch < 0 && rec_is_voice(a, a->sel)) ch = rk_ch(a, 0);
        if (ch >= 0) act_select_channel(a, ch);
    }
    act_set_view(a, VIEW_PIANO);
}

/* Copy keeps the selected clip; while Paste is lit, Cross on empty space puts it there. */
static Clip s_copy;
static char s_copyName[DSFL_NAME_MAX];
static int s_haveCopy, s_pasting;

static void copy_clip(App *a)
{
    const Project *p = &a->proj;
    if (a->plSel < 0 || !p->clips[a->plSel].used) {
        app_status(a, "Press Cross on a clip first, then Copy");
        return;
    }
    s_copy = p->clips[a->plSel];
    if (s_copy.flags & CLIP_AUDIO) memcpy(s_copyName, p->ch[s_copy.pat].name, sizeof(s_copyName));
    s_haveCopy = 1;
    app_status(a, "Copied: now press Paste");
}

static void toggle_paste(App *a)
{
    if (!s_haveCopy) {
        app_status(a, "Copy a clip with Copy first");
        return;
    }
    s_pasting = !s_pasting;
    a->plTool = 0;
    app_status(a, s_pasting ? "Cross where to paste (Paste to finish)" : "Paste: done");
}

static int paste_at(App *a, int t, int bar)
{
    Project *p = &a->proj;
    /* the recording it came from may be gone since */
    if ((s_copy.flags & CLIP_AUDIO) && (s_copy.pat >= p->numChannels || strncmp(s_copyName, p->ch[s_copy.pat].name, sizeof(s_copyName)))) {
        s_haveCopy = s_pasting = 0;
        return -1;
    }
    app_lock();
    int ni = engine_clip_place(p, &s_copy, t, bar, -1);
    app_unlock();
    return ni;
}

static void circle_delete(App *a)
{
    Project *p = &a->proj;
    int x, y, ci = -1;
    if (psp_pointer(&x, &y)) {
        if (x >= HDR_W && x < GRID_END && ON_ROWS(y)) ci = engine_clip_at(p, TRACK_AT(y), a->plScroll + (x - HDR_W) / BAR_W);
    } else ci = engine_clip_at(p, a->plCurT, a->plCurBar);
    if (ci < 0) return;
    app_lock();
    engine_clip_remove(p, ci);
    app_unlock();
    a->plSel = -1;
    s_lastCi = -1;
    app_status(a, "Clip deleted (L+Circle to undo)");
    ui_mark_all(a);
}
#endif
static void pl_drop_target(App *a, int *nb, int *nt)
{
    int b = a->dragB + (a->plGhostDX + (a->plGhostDX >= 0 ? BAR_W / 2 : -BAR_W / 2)) / BAR_W;
    int t = a->dragC + (a->plGhostDY + (a->plGhostDY >= 0 ? TRK_H / 2 : -TRK_H / 2)) / TRK_H;
    *nb = b < 0 ? 0 : b >= DSFL_PL_BARS ? DSFL_PL_BARS - 1 : b;
    *nt = t < 0 ? 0 : t >= engine_tracks(&a->proj) ? engine_tracks(&a->proj) - 1 : t;
}

static int bar_x(App *a, int bar) { return HDR_W + (bar - a->plScroll) * BAR_W; }
#ifdef DSFL_PSP
void pl_grid(App *a)
{
    psp_grid(HDR_W, TRK_Y, BAR_W, TRK_H, VIS_BARS, ROWS);
    psp_grid_more((a->plVScroll > 0 ? PSP_SCROLL_UP : 0) | (a->plVScroll < engine_tracks(&a->proj) - ROWS ? PSP_SCROLL_DOWN : 0));
}
#endif

#ifdef DSFL_PSP
/* The arrows beside the ruler: show the previous or the next screenful of the song. */
static void page(App *a, int dir)
{
    int sc = a->plScroll + dir * VIS_BARS, max = DSFL_PL_BARS - VIS_BARS;
    sc = sc < 0 ? 0 : sc > max ? max : sc;
    if (sc == a->plScroll) return;
    a->plCurBar += sc - a->plScroll; /* the keyboard cursor stays at the same place on screen */
    if (a->plCurBar < sc) a->plCurBar = sc;
    if (a->plCurBar >= sc + VIS_BARS) a->plCurBar = sc + VIS_BARS - 1;
    a->plScroll = sc;
    a->plSel = -1;
    char b[32];
    snprintf(b, sizeof(b), "Bars %d-%d", sc + 1, sc + VIS_BARS);
    app_status(a, b);
    ui_mark_all(a);
}
#endif

static void clip_preview(App *a, Surf *s, int pat, int x, int y, int w, int h, int barOff, int bars, Col c)
{
    Project *p = &a->proj;
    const Pattern *pt = &p->pat[pat];
    int steps = bars * 16;
    uint8_t rack[DSFL_RACK];
    int rows = engine_rack(p, pat, rack);
    for (int r = 0; r < rows; r++) {
        int ch = rack[r], yy = y + (r * (h - 1)) / (rows > 1 ? rows : 1);
        if (p->notesIn[pat][ch]) continue;
        for (int st = 0; st < steps; st++) {
            int idx = (barOff * 16 + st) % (pt->lenSteps ? pt->lenSteps : 16);
            if (!pt->steps[ch][idx].on) continue;
            gfx_pixel_blend(s, x + 1 + st * (w - 2) / steps, yy, c, 12);
        }
    }
    int plen = (pt->lenSteps ? pt->lenSteps : 16) * DSFL_TICKS_PER_STEP, span = bars * DSFL_TICKS_PER_BAR;
    for (int i = 0; i < p->noteCount; i++) {
        const Note *n = &p->notes[i];
        if (n->pat != pat) continue;
        for (int rep = -(barOff * DSFL_TICKS_PER_BAR / plen) * plen; rep < span + barOff * DSFL_TICKS_PER_BAR; rep += plen) {
            int st = n->start + rep - barOff * DSFL_TICKS_PER_BAR, en = st + n->len;
            if (en <= 0 || st >= span) continue;
            if (st < 0) st = 0;
            if (en > span) en = span;
            int yy = y + h - 2 - (n->key % 24) * (h - 3) / 24;
            gfx_hline(s, x + 1 + st * (w - 2) / span, yy, (en - st) * (w - 2) / span, c);
        }
    }
}

void pl_draw(App *a, Surf *s)
{
    Project *p = &a->proj;
    char b[24];
#ifdef DSFL_PSP
    ui_titlebar(s, "", NULL); /* REC takes the place of the name */
    int rx = TB[TB_REC][0];
    ui_button(s, rx, 1, TB[TB_REC][1], 13, NULL, rec_recording());
    ui_rec_label(s, rx, TB[TB_REC][1], rec_recording() ? "STOP" : "REC", rec_recording(), rec_recording() ? C_REC : HEXC(0xF0302A), C_TEXT);
#else
    ui_titlebar(s, "Playlist", NULL);
#endif
    ui_button(s, TB[TB_DRAW][0], 1, TB[TB_DRAW][1], 13, "Draw", a->plTool == 0);
    ui_button(s, TB[TB_DEL][0], 1, TB[TB_DEL][1], 13, "Del", a->plTool == 1);
    ui_button(s, TB[TB_CUT][0], 1, TB[TB_CUT][1], 13, "Cut", a->plTool == 2);
    ui_button(s, TB[TB_WAV][0], 1, TB[TB_WAV][1], 13, "+Wav", 0);

    int au = a->plBrushAudio >= 0;
    Col bc = au ? C_AUDIO : PAT_COL(p->pat[a->plBrush].color);
    int px = TB[TB_PREV][0], pw = TB[TB_PREV][1], nx = TB[TB_NAME][0], nw = TB[TB_NAME][1];
    ui_button(s, px, 1, pw, 13, NULL, 0);
    gfx_tri(s, px + pw / 2 - 2, 4, 4, 6, 1, C_TEXT);
    gfx_round(s, nx, 1, nw, 13, C_BORDER);
    ui_target(s, nx, 1, nw, 13);
    gfx_fill(s, nx + 1, 2, nw - 2, 11, bc);
    int icon = au && nw >= 60; /* the little wave, where there is room for it */
    if (icon) {
        for (int i = 0; i < 7; i++) gfx_vline(s, nx + 4 + i * 2, 7 - (i * 5 % 4), 1 + (i * 5 % 4) * 2, ui_ink(bc));
    }
    {
        char bn[16];
        int tx = nx + (icon ? 20 : 4);
        gfx_text(s, F_SMALL, tx, 1,
                ui_fit_name(au ? p->ch[a->plBrushAudio].name : p->pat[a->plBrush].name, nx + nw - tx - 2, bn, sizeof(bn)), ui_ink(bc));
    }
    ui_button(s, TB[TB_NEXT][0], 1, TB[TB_NEXT][1], 13, NULL, 0);
    gfx_tri(s, TB[TB_NEXT][0] + TB[TB_NEXT][1] / 2 - 1, 4, 4, 6, 0, C_TEXT);
#ifdef DSFL_PSP
    ui_button(s, TB[TB_COPY][0], 1, TB[TB_COPY][1], 13, "Copy", 0);
    ui_button(s, TB[TB_PASTE][0], 1, TB[TB_PASTE][1], 13, "Paste", s_pasting);
    if (!s_haveCopy) gfx_blend(s, TB[TB_PASTE][0], 1, TB[TB_PASTE][1], 13, C_TITLE_BOT, 8);
    /* back and forward through what was done: an arrow with a tail, so it is not taken for the pattern arrows */
    for (int u = 0; u < 2; u++) {
        int bx = TB[u ? TB_REDO : TB_UNDO][0], bw = TB[u ? TB_REDO : TB_UNDO][1];
        ui_button(s, bx, 1, bw, 13, NULL, 0);
        gfx_tri(s, u ? bx + bw / 2 + 1 : bx + bw / 2 - 4, 4, 4, 6, u ? 0 : 1, C_TEXT);
        gfx_hline(s, u ? bx + bw / 2 - 3 : bx + bw / 2, 7, 4, C_TEXT);
        if (!history_can(u)) gfx_blend(s, bx, 1, bw, 13, C_TITLE_BOT, 8);
    }
#endif

    gfx_grad(s, 0, RULER_Y, GW, RULER_H, HEXC(0x3E3E3E), HEXC(0x333333));
    gfx_hline(s, 0, RULER_Y + RULER_H - 1, GW, C_BORDER);
    for (int i = 0; i < VIS_BARS; i++) {
        int bar = a->plScroll + i, x = bar_x(a, bar);
        sprintf(b, "%d", bar + 1);
        ui_line_target(s, x - BAR_W / 2 + 1, RULER_Y, BAR_W - 2, RULER_H - 1);
        if (x + 2 + gfx_text_w(F_SMALL, b) < GW && (bar < 99 || bar % 2 == 0))
            gfx_text(s, F_SMALL, x + 3, RULER_Y - 2, b, (bar % 4 == 0) ? C_TEXT : C_TEXT_DIM);
        gfx_vline(s, x, RULER_Y + 3, RULER_H - 4, HEXC(0x6C6C6C));
    }
    int songBars = engine_song_bars(p);
    if (songBars > a->plScroll && songBars < a->plScroll + VIS_BARS)
        gfx_tri(s, bar_x(a, songBars) - 3, RULER_Y + RULER_H - 5, 6, 4, 2, C_TEXT_DIM);
    int loop = p->loopEnd > p->loopStart;
    if (loop) {
        int x0 = bar_x(a, p->loopStart), x1 = bar_x(a, p->loopEnd);
        if (x0 < HDR_W) x0 = HDR_W;
        if (x1 > GW) x1 = GW;
        if (x1 > x0) {
            gfx_blend(s, x0, RULER_Y + 1, x1 - x0, RULER_H - 2, HEXC(0x7DD34F), 6);
            gfx_hline(s, x0, RULER_Y + RULER_H - 2, x1 - x0, C_GREEN);
        }
    }
    if (p->playFrom >= a->plScroll && p->playFrom < a->plScroll + VIS_BARS) {
        int x = bar_x(a, p->playFrom);
        gfx_fill(s, x, RULER_Y + 1, 2, RULER_H - 2, C_ACCENT);
        gfx_tri(s, x + 2, RULER_Y + 1, 4, 5, 0, C_ACCENT);
    }

#ifdef DSFL_PSP
    /* one screenful of bars back or forward */
    for (int k = 0; k < 2; k++) {
        int x = k ? GW - PAGE_W : HDR_W - PAGE_W - 1;
        int can = k ? a->plScroll < DSFL_PL_BARS - VIS_BARS : a->plScroll > 0;
        ui_button(s, x, RULER_Y, PAGE_W, RULER_H - 1, NULL, 0);
        gfx_tri(s, x + 8, RULER_Y + 2, 5, 8, !k, can ? C_ACCENT : C_TEXT_DIM);
    }
    /* the Live view, one step under REC */
    ui_button(s, TB[TB_REC][0], RULER_Y, TB[TB_REC][1], RULER_H - 1, "LIVE", 0);
#endif

    keep_rows(a);
    for (int t = a->plVScroll; t < a->plVScroll + ROWS; t++) {
        int y = ROW_Y(t);
#ifdef DSFL_PSP
        ui_list_target(s, 1, y + 1, HDR_W - 3, TRK_H - 2, t - a->plVScroll, ROWS, a->plVScroll, engine_tracks(p));
#else
        ui_target(s, 1, y + 1, HDR_W - 3, TRK_H - 2);
#endif
        gfx_fill(s, HDR_W, y, GRID_END - HDR_W, TRK_H, (t & 1) ? C_PL_BG2 : C_PL_BG);
        for (int i = 0; i <= VIS_BARS; i++) {
            int bar = a->plScroll + i, x = bar_x(a, bar);
            if (x < GW) gfx_vline(s, x, y, TRK_H, bar % 4 == 0 ? HEXC(0x6C6C6C) : HEXC(0x595959));
        }
        gfx_hline(s, HDR_W, y + TRK_H - 1, GW - HDR_W, HEXC(0x3E3E3E));
        int muted = (p->plMute >> t) & 1;
        gfx_fill(s, 0, y, HDR_W, TRK_H, C_TITLE_BOT);
        gfx_fill(s, HDR_W - 5, y, 4, TRK_H - 1, TRK_COL(p, t));
        gfx_hline(s, 0, y + TRK_H - 1, HDR_W, C_BORDER);
        gfx_vline(s, HDR_W - 1, y, TRK_H, C_BORDER);
        gfx_led(s, 6, y + 9, 1, muted ? HEXC(0x8E8E8E) : C_GREEN);
        track_name(a, t, b, sizeof(b));
#ifdef DSFL_PSP
        gfx_text_fit(s, F_SMALL, 12, y + 8, TB_GX - 15, b, muted ? C_TEXT_DIM : C_TEXT);
        { /* four square buttons, two by two: M and S above, REC and the colour below */
            int solo = t + 1 <= DSFL_MIX_INSERTS && p->mix[t + 1].solo, armed = a->plArm1 == t + 1;
            int x0 = TB_GX, x1 = TB_GX + TB_CW + 1, y0 = y + 2, y1 = y + 15;
            ui_button(s, x0, y0, TB_CW, TB_CH, "M", muted);
            ui_button(s, x1, y0, TB_CW, TB_CH, "S", solo);
            ui_button(s, x0, y1, TB_CW, TB_CH, NULL, armed); /* REC: the next recording goes to this track */
            gfx_fill(s, x0 + TB_CW / 2 - 3, y1 + TB_CH / 2 - 3, 7, 7, armed ? C_REC : HEXC(0x8A4A4A));
            ui_button(s, x1, y1, TB_CW, TB_CH, NULL, 0); /* the colour of the track: tap it to change */
            gfx_fill(s, x1 + 3, y1 + 3, TB_CW - 6, TB_CH - 6, TRK_COL(p, t));
            if (!engine_mix_audible(p, t + 1 <= DSFL_MIX_INSERTS ? t + 1 : 0)) muted = 1;
        }
#else
        gfx_text(s, F_SMALL, 12, y + 8, b, muted ? C_TEXT_DIM : C_TEXT);
#endif
        if (muted) gfx_blend(s, HDR_W, y, GW - HDR_W, TRK_H - 1, HEXC(0x000000), 5);
    }
    if (loop) {
        for (int k = 0; k < 2; k++) {
            int x = bar_x(a, k ? p->loopEnd : p->loopStart);
            if (x >= HDR_W && x < GRID_END) gfx_vline(s, x, TRK_Y, ROWS * TRK_H, HEXC(0x7DD34F));
        }
    }

    for (int i = 0; i < DSFL_MAX_CLIPS; i++) {
        const Clip *c = &p->clips[i];
        if (!c->used || !ROW_SEEN(c->track)) continue;
        int bars = engine_clip_bars(p, c);
        if (c->bar + bars <= a->plScroll || c->bar >= a->plScroll + VIS_BARS) continue;
        int x = bar_x(a, c->bar), w = bars * BAR_W - 1, y = ROW_Y(c->track) + 1;
        int barOff = 0;
        if (x < HDR_W) {
            barOff = (HDR_W - x) / BAR_W;
            x += barOff * BAR_W;
            w -= barOff * BAR_W;
            bars -= barOff;
        }
        if (x + w > GRID_END) w = GRID_END - x;
        int cau = (c->flags & CLIP_AUDIO) != 0;
        Col pc = cau ? C_AUDIO : CLIP_COL(p, c);
        gfx_fill(s, x, y, w, TRK_H - 2, C_BORDER);
        gfx_fill(s, x + 1, y + 1, w - 1 > 1 ? w - 2 : 1, TRK_H - 4, pc);
        if (w >= 14) {
            char cn[16];
            gfx_text(s, F_SMALL, x + 2, y + 1, ui_fit_name(cau ? p->ch[c->pat].name : p->pat[c->pat].name, w - 4, cn, sizeof(cn)),
                    C_TEXT_DARK);
        }
        if (cau) {
            /* drawn by time, not by the clip's length: a clip is whole bars and the sound rarely is */
            int src = p->ch[c->pat].srcBpm, mid = y + 11, off = (barOff + c->off) * BAR_W;
            uint64_t perBar = (uint64_t)audio_sample_rate(c->pat) * 240u / (src ? src : p->bpm ? p->bpm : 140);
            for (int j = 1; j < w - 1; j++) {
                uint32_t from = (uint32_t)((uint64_t)(off + j) * perBar / BAR_W), to = (uint32_t)((uint64_t)(off + j + 1) * perBar / BAR_W);
                int lo, hi;
                if (!audio_span(c->pat, from, to, &lo, &hi)) break;
                int y0 = mid - hi * 4 / 32768, y1 = mid - lo * 4 / 32768;
                gfx_vline(s, x + j, y0, y1 - y0 + 1, gfx_mix(pc, HEXC(0x000000), 10));
            }
        } else clip_preview(a, s, c->pat, x, y + 8, w, TRK_H - 11, barOff, bars, gfx_mix(pc, HEXC(0x000000), 10));
        if (i == a->plSel) {
            gfx_round_rect(s, x, y, w, TRK_H - 2, HEXC(0xFFFFFF));
            if (c->bar + engine_clip_bars(p, c) <= a->plScroll + VIS_BARS && a->plTool == 0)
                gfx_fill(s, x + w - 3, y + 4, 2, TRK_H - 9, HEXC(0xFFFFFF));
        }
        if (c->off) gfx_vline(s, x, y + 2, TRK_H - 6, HEXC(0xFFFFFF));
        if (a->drag == D_CLIP && a->plMoved && i == a->dragA) gfx_blend(s, x, y, w, TRK_H - 2, C_PL_BG, 10);
    }

    if (a->plCurBar >= a->plScroll && a->plCurBar < a->plScroll + VIS_BARS && ROW_SEEN(a->plCurT)) {
        int x = bar_x(a, a->plCurBar), y = ROW_Y(a->plCurT);
        Col cc = a->plFocus == 0 ? (a->plTool ? HEXC(0xE0605A) : HEXC(0xFFFFFF)) : HEXC(0x8E8E8E);
        gfx_rect(s, x, y, BAR_W + 1, TRK_H, cc);
        gfx_fill(s, x, y, 3, 3, cc);
    }

    if (a->drag == D_CLIP && a->plMoved && a->dragA >= 0) {
        const Clip *c = &p->clips[a->dragA];
        int bars = engine_clip_bars(p, c), w = bars * BAR_W - 1;
        int nb, nt;
        pl_drop_target(a, &nb, &nt);
        int tx = bar_x(a, nb), ty = ROW_Y(nt) + 1;
        gfx_round_rect(s, tx, ty, w, TRK_H - 2, HEXC(0xFFFFFF));
        int gx = bar_x(a, a->dragB) + a->plGhostDX, gy = ROW_Y(a->dragC) + 1 + a->plGhostDY;
        if (gy < TRK_Y) gy = TRK_Y;
        if (gy > TRK_Y + (ROWS - 1) * TRK_H + 1) gy = TRK_Y + (ROWS - 1) * TRK_H + 1;
        int cx0 = gx < HDR_W ? HDR_W : gx, cx1 = gx + w > GRID_END ? GRID_END : gx + w;
        if (cx1 > cx0) {
            Col pc = (c->flags & CLIP_AUDIO) ? C_AUDIO : CLIP_COL(p, c);
            gfx_blend(s, cx0, gy, cx1 - cx0, TRK_H - 2, pc, 9);
            gfx_fill(s, cx0, gy, cx1 - cx0, 5, pc);
            gfx_rect(s, cx0, gy, cx1 - cx0, TRK_H - 2, gfx_mix(pc, HEXC(0xFFFFFF), 6));
            char cn[16];
            gfx_text(s, F_SMALL, cx0 + 2, gy - 2,
                    ui_fit_name((c->flags & CLIP_AUDIO) ? p->ch[c->pat].name : p->pat[c->pat].name, cx1 - cx0 - 4, cn, sizeof(cn)),
                    C_TEXT_DARK);
        }
    }

#ifdef DSFL_PSP
    rec_overlay(a, s, HDR_W, BAR_W, VIS_BARS, TRK_Y, TRK_H);
#endif

#ifdef DSFL_PSP
    side_draw(a, s);
#endif
    gfx_fill(s, 0, TRK_Y + ROWS * TRK_H, GW, DOCK_Y - (TRK_Y + ROWS * TRK_H), C_WIN_DARK);
}

void pl_head(App *a, Surf *s)
{
    if (!a->tr.playing || !a->proj.songMode) return;
    int x = bar_x(a, a->tr.bar) + (a->tr.step % 16) * BAR_W / 16;
    if (x < HDR_W || x >= GRID_END) return;
    gfx_vline(s, x, TRK_Y, ROWS * TRK_H, C_ACCENT);
    gfx_tri(s, x - 3, RULER_Y + 1, 7, 5, 2, C_ACCENT);
    ui_ov_rect(x - 3, RULER_Y + 1, 7, TRK_Y + ROWS * TRK_H - RULER_Y - 1);
}

#define OV_X 9
#define OV_Y (PANEL_Y + 20)
#define OV_W 238
#define OV_H 84

void pl_top_head(App *a, Surf *s)
{
    Project *p = &a->proj;
    if (!a->tr.playing || !p->songMode) return;
    int bars = engine_song_bars(p), span = bars > 16 ? ((bars + 7) / 8) * 8 : 16;
    int x = OV_X + 1 + (a->tr.bar * 16 + a->tr.step % 16) * (OV_W - 2) / (span * 16);
    gfx_vline(s, x, OV_Y + 1, OV_H - 2, HEXC(0xFFFFFF));
    ui_ov_rect(x, OV_Y + 1, 1, OV_H - 2);
}

void pl_top(App *a, Surf *s)
{
    Project *p = &a->proj;
    char t[48];
    int bars = engine_song_bars(p);
    int secs = bars * 4 * 60 / (p->bpm ? p->bpm : 140);
    if (bars) snprintf(t, sizeof(t), "Song  %d bars  %d:%02d", bars, secs / 60, secs % 60);
    else snprintf(t, sizeof(t), "Song  (empty)");
    ui_window(s, 3, PANEL_Y + 3, 250, 150, t);
    const char *mode = p->songMode ? "SONG" : "PAT";
    int mw = gfx_text_w(F_SMALL, mode) + 8;
    gfx_round(s, 248 - mw, PANEL_Y + 5, mw, 10, p->songMode ? C_ACCENT : HEXC(0x6C6C6C));
    gfx_text(s, F_SMALL, 252 - mw, PANEL_Y + 4, mode, p->songMode ? HEXC(0x1D1D1D) : C_TEXT);

    ui_panel(s, OV_X, OV_Y, OV_W, OV_H);
    int span = bars > 16 ? ((bars + 7) / 8) * 8 : 16, th = (OV_H - 2) / engine_tracks(p);
    for (int b = 0; b < span; b += 4) gfx_vline(s, OV_X + 1 + b * (OV_W - 2) / span, OV_Y + 1, OV_H - 2, HEXC(0x444444));
    if (p->loopEnd > p->loopStart) {
        int lx0 = OV_X + 1 + p->loopStart * (OV_W - 2) / span, lx1 = OV_X + 1 + p->loopEnd * (OV_W - 2) / span;
        if (lx1 > OV_X + OV_W - 1) lx1 = OV_X + OV_W - 1;
        if (lx1 > lx0) gfx_blend(s, lx0, OV_Y + 1, lx1 - lx0, OV_H - 2, C_GREEN, 2);
    }
    for (int i = 0; i < DSFL_MAX_CLIPS; i++) {
        const Clip *c = &p->clips[i];
        if (!c->used) continue;
        int x0 = OV_X + 1 + c->bar * (OV_W - 2) / span, x1 = OV_X + 1 + (c->bar + engine_clip_bars(p, c)) * (OV_W - 2) / span;
        int w = x1 - x0 - 1 > 1 ? x1 - x0 - 1 : 1, y = OV_Y + 1 + c->track * th;
        Col cc = (c->flags & CLIP_AUDIO) ? C_AUDIO : CLIP_COL(p, c);
        gfx_fill(s, x0, y, w, th - 1, cc);
        gfx_hline(s, x0, y, w, gfx_mix(cc, HEXC(0xFFFFFF), 5));
    }
    if (!bars) gfx_text_c(s, F_SMALL, OV_X, OV_W, OV_Y + OV_H / 2 - 5, "Tap the playlist to place patterns", C_TEXT_DIM);
    int vx0 = OV_X + 1 + a->plScroll * (OV_W - 2) / span, vx1 = OV_X + 1 + (a->plScroll + VIS_BARS) * (OV_W - 2) / span;
    if (vx1 > OV_X + OV_W - 1) vx1 = OV_X + OV_W - 1;
    gfx_rect(s, vx0, OV_Y + 1, vx1 - vx0, OV_H - 2, gfx_mix(C_ACCENT, C_LCD_BG, 6));

    int ty = OV_Y + OV_H + 6, tw = 76, th2 = 38;
    for (int k = 0; k < 3; k++) {
        int tx = OV_X + k * (tw + 5), foc = a->plFocus == k + 1 && k < 2;
        gfx_round(s, tx, ty, tw, th2, foc ? C_ACCENT : C_BORDER);
        ui_target(s, tx, ty, tw, th2);
        Col bg = k < 2 ? C_LCD_BG : (a->plBrushAudio >= 0 ? C_AUDIO : PAT_COL(p->pat[a->plBrush].color));
        gfx_fill(s, tx + 1, ty + 1, tw - 2, th2 - 2, bg);
        static const char *lab[3] = { "TEMPO", "SWING", "BRUSH" };
        gfx_text(s, F_SMALL, tx + 5, ty + 1, lab[k], k < 2 ? (foc ? C_ACCENT : C_TEXT_DIM) : gfx_mix(ui_ink(bg), bg, 5));
        if (k == 0) snprintf(t, sizeof(t), "%d", p->bpm);
        else if (k == 1) snprintf(t, sizeof(t), "%d%%", p->swing);
        if (k < 2) gfx_text_c(s, F_TITLE, tx, tw, ty + 14, t, foc ? HEXC(0xFFC27A) : C_ACCENT);
        else {
            char nm[16];
            gfx_text_c(s, F_BODY, tx, tw, ty + 17,
                    ui_fit_name(a->plBrushAudio >= 0 ? p->ch[a->plBrushAudio].name : p->pat[a->plBrush].name, tw - 8, nm, sizeof(nm)),
                    ui_ink(bg));
        }
        if (foc) {
            gfx_tri(s, tx + tw - 12, ty + 15, 7, 4, 3, C_ACCENT);
            gfx_tri(s, tx + tw - 12, ty + 26, 7, 4, 2, C_ACCENT);
        }
    }
}

static void erase_at(App *a, int x, int y)
{
    Project *p = &a->proj;
    if (x < HDR_W || x >= GRID_END || !ON_ROWS(y)) return;
    int t = TRACK_AT(y);
    int ci = engine_clip_at(p, t, a->plScroll + (x - HDR_W) / BAR_W);
    if (ci < 0) return;
    app_lock();
    engine_clip_remove(p, ci);
    app_unlock();
    if (a->plSel == ci) a->plSel = -1;
    ui_mark_all(a);
}

void pl_touch(App *a, Input *in)
{
    Project *p = &a->proj;
    if (in->tup) {
#ifdef DSFL_VITA
        if (a->drag == D_PAN) { /* a finger that did not move is a tap: it places the brush */
            a->drag = D_NONE;
            if (!a->plMoved) {
                int ni = place_brush(a, a->dragA, a->dragC);
                if (ni >= 0) a->plSel = ni;
                else app_status(a, "No room for that clip there");
            }
            a->plMoved = 0;
            ui_mark_all(a);
            return;
        }
#endif
#ifdef DSFL_PSP
        if (s_openCi >= 0 && !a->plMoved) {
            int ci = s_openCi;
            s_openCi = s_lastCi = -1;
            a->drag = D_NONE;
            open_clip(a, ci);
            ui_mark_all(a);
            return;
        }
        s_openCi = -1;
#endif
        if (a->drag == D_CLIP && a->dragA >= 0 && a->plMoved) {
            Clip *c = &p->clips[a->dragA];
            int nb, nt;
            pl_drop_target(a, &nb, &nt);
            if (nb != c->bar || nt != c->track) {
                Clip k = *c;
                app_lock();
                int ni = engine_clip_place(p, &k, nt, nb, a->dragA);
                app_unlock();
                if (ni < 0) app_status(a, "Overlaps another clip");
                else {
                    a->plSel = ni;
                    a->plCurBar = nb;
                    a->plCurT = nt;
                }
            }
        }
        if (a->drag == D_RULER && a->plMoved) { /* it was a scroll, not a tap: the start point stays where it was */
            app_lock();
            p->playFrom = (uint16_t)a->dragA;
            app_unlock();
        }
        if (a->drag == D_LOOP) {
            char m[48];
            if (p->loopEnd > p->loopStart) snprintf(m, sizeof(m), "Loop bars %d-%d  (L+tap ruler: off)", p->loopStart + 1, p->loopEnd);
            else snprintf(m, sizeof(m), "Loop off");
            app_status(a, m);
        }
        a->drag = D_NONE;
        a->plMoved = 0;
        ui_mark_all(a);
        return;
    }
    int x = in->tx, y = in->ty;
    if (in->tdown) {
        a->drag = D_NONE;
        a->plMoved = 0;
        if (a->plFocus) {
            a->plFocus = 0;
            a->dirtyTop = 1;
        }
#ifdef DSFL_PSP
        if (y >= RULER_Y && y < TRK_Y && TB_HIT(TB_REC)) {
            act_set_view(a, VIEW_LIVE);
            ui_mark_all(a);
            return;
        }
#endif
        if (y < TITLE_H) {
#ifdef DSFL_PSP
            if (TB_HIT(TB_REC)) {
                s_pasting = 0;
                rec_toggle(a);
                ui_mark_all(a);
                return;
            }
            if (TB_HIT(TB_COPY)) {
                copy_clip(a);
                ui_mark_all(a);
                return;
            }
            if (TB_HIT(TB_PASTE)) {
                toggle_paste(a);
                ui_mark_all(a);
                return;
            }
            if (TB_HIT(TB_UNDO) || TB_HIT(TB_REDO)) {
                s_pasting = 0;
                history_undo(a, TB_HIT(TB_REDO));
                ui_mark_all(a);
                return;
            }
            /* any other control of the bar ends pasting */
            s_pasting = 0;
#endif
            if (TB_HIT(TB_DRAW)) a->plTool = 0;
            else if (TB_HIT(TB_DEL)) a->plTool = 1;
            else if (TB_HIT(TB_CUT)) {
                a->plTool = 2;
                app_status(a, "Cut: tap a clip where it should split");
            } else if (TB_HIT(TB_WAV)) {
                a->brTarget = 1;
                act_set_view(a, VIEW_BROWSER);
                app_status(a, "Pick a WAV to drop on the playlist");
            } else if (TB_HIT(TB_PREV)) {
                a->plBrushAudio = -1;
                a->plBrush = (a->plBrush + DSFL_PATTERNS - 1) % DSFL_PATTERNS;
            } else if (TB_HIT(TB_NEXT)) {
                a->plBrushAudio = -1;
                a->plBrush = (a->plBrush + 1) % DSFL_PATTERNS;
            } else if (TB_HIT(TB_NAME) && a->plBrushAudio < 0) act_set_pattern(a, a->plBrush);
            ui_mark_all(a);
            return;
        }
#ifdef DSFL_PSP
        if (y < TRK_Y && (x >= GW - PAGE_W || (x < HDR_W && x >= HDR_W - PAGE_W - 1))) {
            page(a, x >= HDR_W ? 1 : -1);
            return;
        }
#endif
        if (y < TRK_Y) {
            int bar = x < HDR_W ? a->plScroll : a->plScroll + (x - HDR_W + BAR_W / 2) / BAR_W;
            if (in->held & KEY_L) {
                app_lock();
                p->loopStart = p->loopEnd = 0;
                app_unlock();
                app_status(a, "Loop off");
                ui_mark_all(a);
                return;
            }
            if (in->held & KEY_R) {
                bar = x < HDR_W ? a->plScroll : a->plScroll + (x - HDR_W) / BAR_W;
                a->drag = D_LOOP;
                a->dragB = bar;
                app_lock();
                p->loopStart = (uint16_t)bar;
                p->loopEnd = (uint16_t)(bar + 1);
                app_unlock();
                ui_mark_all(a);
                return;
            }
            a->drag = D_RULER;
            a->dragA = p->playFrom;
            a->dragB = a->plScroll;
            a->dragC = bar < DSFL_PL_BARS ? bar : DSFL_PL_BARS - 1;
            app_lock();
            p->playFrom = (uint16_t)a->dragC; /* set as soon as it is touched: a tap needs nothing more */
            app_unlock();
            {
                char m[40];
                snprintf(m, sizeof(m), "Song plays from bar %d", a->dragC + 1);
                app_status(a, m);
            }
            ui_mark_all(a);
            return;
        }
        if (!ON_ROWS(y)) return;
#ifdef DSFL_PSP
        if (x >= GRID_END) {
            side_touch(a, y);
            return;
        }
#endif
        int t = TRACK_AT(y);
#ifdef DSFL_PSP
        if (x < HDR_W - 3 && x >= TB_GX - 1) { /* the four buttons of the track */
            int col = x >= TB_GX + TB_CW + 1 - 1 ? 1 : 0, row = y - ROW_Y(t) >= 14;
            if (!row && !col) {
                unsigned others = ((1u << engine_tracks(p)) - 1) ^ (1u << t);
                if (in->held & KEY_L) p->plMute = (uint16_t)(p->plMute == others ? 0 : others);
                else p->plMute ^= (uint16_t)(1u << t);
            } else if (!row) {
                if (t + 1 <= DSFL_MIX_INSERTS) {
                    p->mix[t + 1].solo ^= 1;
                    app_status(a, p->mix[t + 1].solo ? "Solo: only this track plays" : "Solo off");
                }
            } else if (!col) {
                a->plArm1 = a->plArm1 == t + 1 ? 0 : t + 1;
                app_status(a, a->plArm1 ? "Track armed: REC records here (tap again to release)" : "Track released");
            } else { /* the next colour (L: the one before) */
                int cur = p->trkCol[t] ? p->trkCol[t] - 1 : t & 15;
                cur = (cur + ((in->held & KEY_L) ? 15 : 1)) & 15;
                p->trkCol[t] = (uint8_t)(cur + 1);
                app_status(a, "Track colour changed");
            }
            ui_mark_all(a);
            return;
        }
#endif
        if (x < HDR_W) {
            unsigned others = ((1u << engine_tracks(p)) - 1) ^ (1u << t);
            if (in->held & KEY_L) p->plMute = (uint16_t)(p->plMute == others ? 0 : others);
            else p->plMute ^= (uint16_t)(1u << t);
            ui_mark_all(a);
            return;
        }
        int bar = a->plScroll + (x - HDR_W) / BAR_W;
        a->plCurT = t;
        a->plCurBar = bar;
        if (a->plTool == 1 || (in->held & KEY_L)) {
            a->drag = D_ERASE;
            erase_at(a, x, y);
            ui_mark_all(a);
            return;
        }
        int ci = engine_clip_at(p, t, bar);
        if (a->plTool == 2) {
            if (ci < 0) {
                app_status(a, "Cut: tap inside a clip");
                return;
            }
            int at = a->plScroll + (x - HDR_W + BAR_W / 2) / BAR_W;
            Clip *c = &p->clips[ci];
            if (at <= c->bar) at = c->bar + 1;
            app_lock();
            int ni = engine_clip_split(p, ci, at);
            app_unlock();
            if (ni < 0) app_status(a, "Can't cut there (1-bar clip?)");
            else {
                a->plSel = ni;
                app_status(a, "Clip split");
            }
            ui_mark_all(a);
            return;
        }
#ifdef DSFL_PSP
        s_openCi = -1;
        if (ci < 0) s_lastCi = -1;
        if (ci >= 0 && ci == s_skipCi) {
            s_skipCi = s_lastCi = -1;
        } else if (ci >= 0 && a->plTool == 0 && !(in->held & KEY_R)) {
            if (ci == s_lastCi && rec_frames() - s_lastAt < TWICE) s_openCi = ci;
            s_lastCi = ci;
            s_lastAt = rec_frames();
        } else s_lastCi = -1;
#endif
        if (ci >= 0 && ci == a->plSel && a->plTool == 0) {
            const Clip *c = &p->clips[ci];
            int ex = bar_x(a, c->bar + engine_clip_bars(p, c));
            if (x >= ex - 7 && x <= ex + 2) {
                a->drag = D_RESIZE;
                a->dragA = ci;
                return;
            }
        }
        if (ci < 0 && a->plSel >= 0 && a->plTool == 0 && p->clips[a->plSel].used && p->clips[a->plSel].track == t) {
            const Clip *c = &p->clips[a->plSel];
            int ex = bar_x(a, c->bar + engine_clip_bars(p, c));
#ifdef DSFL_PSP
            if (x >= ex - 2 && x < ex) { /* just past the clip is empty space: it places */
#else
            if (x >= ex - 2 && x <= ex + 4) {
#endif
                a->drag = D_RESIZE;
                a->dragA = a->plSel;
                return;
            }
        }
#ifdef DSFL_VITA
        if (ci < 0 && a->plTool == 0 && !(in->held & KEY_R)) { /* on empty space a finger drags the project around */
            a->drag = D_PAN;
            a->dragA = t;
            a->dragC = bar;
            s_panS = a->plScroll;
            s_panV = a->plVScroll;
            return;
        }
#endif
        if (ci >= 0 && (in->held & KEY_R)) {
            pl_duplicate(a, ci);
            ui_mark_all(a);
            return;
        }
        if (ci >= 0) {
            a->plSel = ci;
#ifdef DSFL_PSP
            /* a recording doesn't become the brush: empty space keeps giving patterns */
            if (!((p->clips[ci].flags & CLIP_AUDIO) && rec_is_voice(a, p->clips[ci].pat))) pick_up(a, &p->clips[ci]);
            app_status(a, "Cross again: open   Circle: delete");
#else
            pick_up(a, &p->clips[ci]);
#endif
            a->drag = D_CLIP;
            a->dragA = ci;
            a->dragB = p->clips[ci].bar;
            a->dragC = p->clips[ci].track;
            a->plGhostDX = a->plGhostDY = 0;
        } else {
#ifdef DSFL_PSP
            int ni = s_pasting ? paste_at(a, t, bar) : place_brush(a, t, bar);
#else
            int ni = place_brush(a, t, bar);
#endif
            if (ni >= 0) a->plSel = ni;
            else app_status(a, "No room for that clip there");
        }
        ui_mark_all(a);
        return;
    }
    switch (a->drag) {
#ifdef DSFL_VITA
    case D_PAN: {
        int dx = x - in->startX, dy = y - in->startY;
        if (!a->plMoved && dx * dx + dy * dy < 100) break; /* a finger is never quite still */
        a->plMoved = 1;
        int sc = s_panS - dx / BAR_W, vmax = engine_tracks(p) - ROWS, vs = s_panV - dy / TRK_H;
        sc = sc < 0 ? 0 : sc > DSFL_PL_BARS - VIS_BARS ? DSFL_PL_BARS - VIS_BARS : sc;
        vs = vs > vmax ? vmax : vs;
        vs = vs < 0 ? 0 : vs;
        if (sc != a->plScroll || vs != a->plVScroll) {
            a->plScroll = sc;
            a->plVScroll = vs;
            ui_mark_all(a);
        }
        break;
    }
#endif
    case D_SCROLL: {
        int sc = a->dragB - (x - in->startX) / BAR_W;
        sc = sc < 0 ? 0 : sc > DSFL_PL_BARS - VIS_BARS ? DSFL_PL_BARS - VIS_BARS : sc;
        if (sc != a->plScroll) {
            a->plScroll = sc;
            ui_mark_all(a);
        }
        break;
    }
    case D_CLIP: {
        int dx = x - in->startX, dy = y - in->startY;
        if (!a->plMoved && dx * dx + dy * dy < 16) break;
        if (dx != a->plGhostDX || dy != a->plGhostDY || !a->plMoved) {
            a->plMoved = 1;
            a->plGhostDX = dx;
            a->plGhostDY = dy;
            a->dirtyBot = 1;
        }
        break;
    }
    case D_ERASE: erase_at(a, x, y); break;
    case D_RESIZE: {
        if (!a->plMoved && x - in->startX > -4 && x - in->startX < 4) break;
        a->plMoved = 1;
        Clip *c = &p->clips[a->dragA];
        int bars = (x - bar_x(a, c->bar) + BAR_W / 2) / BAR_W;
        if (bars < 1) bars = 1;
        if (bars != engine_clip_bars(p, c)) {
            app_lock();
            int ok = engine_clip_resize(p, a->dragA, bars);
            app_unlock();
            if (ok) a->dirtyBot = a->dirtyTop = 1;
        }
        break;
    }
    case D_RULER: {
        int dx = x - in->startX;
        if (!a->plMoved && dx > -14 && dx < 14) break; /* a finger on the touch screen is never still */
        a->plMoved = 1;
        int sc = a->dragB - dx / BAR_W;
        sc = sc < 0 ? 0 : sc > DSFL_PL_BARS - VIS_BARS ? DSFL_PL_BARS - VIS_BARS : sc;
        if (sc != a->plScroll) {
            a->plScroll = sc;
            ui_mark_all(a);
        }
        break;
    }
    case D_LOOP: {
        int bar = x < HDR_W ? a->plScroll : a->plScroll + (x - HDR_W) / BAR_W;
        int s0 = bar < a->dragB ? bar : a->dragB, e0 = (bar < a->dragB ? a->dragB : bar) + 1;
        if (e0 > DSFL_PL_BARS) e0 = DSFL_PL_BARS;
        if (s0 != p->loopStart || e0 != p->loopEnd) {
            app_lock();
            p->loopStart = (uint16_t)s0;
            p->loopEnd = (uint16_t)e0;
            app_unlock();
            ui_mark_all(a);
        }
        break;
    }
    default: break;
    }
}

void pl_keys(App *a, Input *in)
{
    Project *p = &a->proj;
    if (in->down & KEY_X) {
        a->plFocus = (a->plFocus + 1) % 3;
        ui_mark_all(a);
    }
    if (a->plFocus) {
        int d = ((in->rep & KEY_UP) ? 1 : 0) - ((in->rep & KEY_DOWN) ? 1 : 0);
        int big = (in->held & KEY_R) != 0;
        if (in->rep & KEY_RIGHT) d += 10;
        if (in->rep & KEY_LEFT) d -= 10;
        if (d) {
            if (a->plFocus == 1) p->bpm = (uint16_t)engine_clamp_bpm(p->bpm + d * (big ? 10 : 1));
            else {
                int sw = p->swing + d * (big ? 10 : 1);
                p->swing = (uint8_t)(sw < 0 ? 0 : sw > 100 ? 100 : sw);
            }
            ui_mark_all(a);
        }
        if (in->down & KEY_B) {
            a->plFocus = 0;
            ui_mark_all(a);
        }
        return;
    }
    if (in->held & KEY_Y) {
        if (in->rep & KEY_UP) {
            a->plBrushAudio = -1;
            a->plBrush = (a->plBrush + 1) % DSFL_PATTERNS;
            ui_mark_all(a);
        }
        if (in->rep & KEY_DOWN) {
            a->plBrushAudio = -1;
            a->plBrush = (a->plBrush + DSFL_PATTERNS - 1) % DSFL_PATTERNS;
            ui_mark_all(a);
        }
    } else if (in->rep & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) {
        int step = (in->held & KEY_R) ? 4 : 1;
        if (in->rep & KEY_UP) a->plCurT = (a->plCurT + engine_tracks(p) - 1) % engine_tracks(p);
        if (in->rep & KEY_DOWN) a->plCurT = (a->plCurT + 1) % engine_tracks(p);
        if (a->plCurT < a->plVScroll) a->plVScroll = a->plCurT;
        if (a->plCurT >= a->plVScroll + ROWS) a->plVScroll = a->plCurT - ROWS + 1;
        if (in->rep & KEY_LEFT) a->plCurBar = a->plCurBar - step < 0 ? 0 : a->plCurBar - step;
        if (in->rep & KEY_RIGHT) a->plCurBar = a->plCurBar + step >= DSFL_PL_BARS ? DSFL_PL_BARS - 1 : a->plCurBar + step;
        if (a->plCurBar < a->plScroll) a->plScroll = a->plCurBar;
        if (a->plCurBar >= a->plScroll + VIS_BARS) a->plScroll = a->plCurBar - VIS_BARS + 1;
        if (in->rep & (KEY_LEFT | KEY_RIGHT)) { /* the song plays from where the cursor was moved to */
            app_lock();
            p->playFrom = (uint16_t)a->plCurBar;
            app_unlock();
            char m[40];
            snprintf(m, sizeof(m), "Song plays from bar %d", a->plCurBar + 1);
            app_status(a, m);
        }
        int ci = engine_clip_at(p, a->plCurT, a->plCurBar);
        a->plSel = ci;
        ui_mark_all(a);
    }
    if ((in->down & KEY_A) && (in->held & KEY_L)) {
        int ci = engine_clip_at(p, a->plCurT, a->plCurBar);
        if (ci < 0) ci = a->plSel;
        if (ci >= 0) {
            pl_duplicate(a, ci);
            ui_mark_all(a);
        }
        return;
    }
#ifdef DSFL_PSP
    if (in->down & KEY_A) circle_delete(a);
#else
    if (in->down & KEY_A) {
        int ci = engine_clip_at(p, a->plCurT, a->plCurBar);
        if (ci >= 0) {
            pick_up(a, &p->clips[ci]);
            if (a->plBrushAudio < 0) act_set_pattern(a, a->plBrush);
            a->plSel = ci;
        } else {
            int ni = place_brush(a, a->plCurT, a->plCurBar);
            if (ni >= 0) {
                a->plSel = ni;
                a->plCurBar += brush_bars(a);
                if (a->plCurBar >= DSFL_PL_BARS) a->plCurBar = DSFL_PL_BARS - 1;
            } else app_status(a, "No room for that clip there");
            if (a->plCurBar >= a->plScroll + VIS_BARS) a->plScroll = a->plCurBar - VIS_BARS + 1;
        }
        ui_mark_all(a);
    }
    if (in->down & KEY_B) {
        int ci = engine_clip_at(p, a->plCurT, a->plCurBar);
        if (ci < 0) ci = a->plSel;
        if (ci >= 0) {
            app_lock();
            engine_clip_remove(p, ci);
            app_unlock();
            a->plSel = -1;
            ui_mark_all(a);
        }
    }
#endif
    static int s_headBar = -1; /* the playhead's bar at the last look */
    if (!a->tr.playing || !p->songMode) s_headBar = -1;
    else if (a->drag == D_NONE && a->tr.bar != s_headBar) {
        /* follow the playhead off the screen, unless another page was being looked at already */
        int watching = s_headBar < 0 || (s_headBar >= a->plScroll && s_headBar < a->plScroll + VIS_BARS);
        if (watching && (a->tr.bar < a->plScroll || a->tr.bar >= a->plScroll + VIS_BARS)) {
            a->plScroll = a->tr.bar;
            a->dirtyBot = 1;
        }
        s_headBar = a->tr.bar;
    }
}
