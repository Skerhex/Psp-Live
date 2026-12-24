/* The Live view: a grid of slots like Ableton's session view. A column is a playlist track (and so a
 * mixer strip), a row is a scene. A slot holds a pattern (synth or drums), a sample or a recorded voice,
 * and it starts when it is launched: at once, or on the next beat, bar and so on. */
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

const char *live_slot_name(const App *a, const LiveSlot *sl, char *out, int len)
{
    const Project *p = &a->proj;
    if (sl->kind == LS_PATTERN) snprintf(out, len, "%s", p->pat[sl->ref % DSFL_PATTERNS].name);
    else if (sl->kind == LS_AUDIO) snprintf(out, len, "%s", p->ch[sl->ref % DSFL_CHANNELS].name);
    else out[0] = 0;
    return out;
}

#ifndef DSFL_PSP
void live_draw(App *a, Surf *s) { (void)a, (void)s; }
void live_touch(App *a, Input *in) { (void)a, (void)in; }
void live_keys(App *a, Input *in) { (void)a, (void)in; }
void live_grid(App *a) { (void)a; }
void live_sample_chosen(App *a, int ch) { (void)a, (void)ch; }
void act_live_launch(App *a, int col, int scene) { (void)a, (void)col, (void)scene; }
void act_live_play(App *a) { (void)a; }
void act_live_stop_all(App *a) { (void)a; }
void act_live_slot_set(App *a, int col, int scene, int kind, int ref, int bars)
{
    (void)a, (void)col, (void)scene, (void)kind, (void)ref, (void)bars;
}
int act_live_pattern_new(App *a)
{
    (void)a;
    return -1;
}
#else

#define C_AUDIO HEXC(0x4FA7B8)
#define LV_COLS 8
#define LV_CW 55
#define LV_SCENE_X (LV_CW * LV_COLS)
#define LV_SCENE_W (GW - LV_SCENE_X)
#define LV_HDR_Y TITLE_H
#define LV_HDR_H 12
#define LV_ROW_Y (LV_HDR_Y + LV_HDR_H + 1)
#define LV_ROW_H 12
#define LV_STOP_Y (LV_ROW_Y + LIVE_SCENES * LV_ROW_H)
#define LV_STOP_H 12
#define LV_INS_Y (LV_STOP_Y + LV_STOP_H + 2)
#define LV_INS_H (DOCK_Y - LV_INS_Y)

/* title bar */
enum { TB_QUANT = 0, TB_STOPALL, TB_PGL, TB_PGR, TB_RECSTOP };
static const short k_tb[5][2] = { { 16, 112 }, { 132, 52 }, { 190, 16 }, { 208, 16 }, { 232, 70 } };

static int tracks(const App *a) { return engine_tracks(&a->proj); }
static int first_col(App *a)
{
    int max = tracks(a) - LV_COLS;
    if (max < 0) max = 0;
    if (a->liveColScroll > max) a->liveColScroll = max;
    if (a->liveColScroll < 0) a->liveColScroll = 0;
    return a->liveColScroll;
}
static int cell_x(App *a, int col) { return (col - first_col(a)) * LV_CW; }
static int cell_y(int scene) { return LV_ROW_Y + scene * LV_ROW_H; }

static Col slot_col(const App *a, const LiveSlot *sl, int col)
{
    if (sl->kind != LS_AUDIO && a->proj.trkCol[col & 15]) return TRK_COL(&a->proj, col);
    return sl->kind == LS_AUDIO ? C_AUDIO : PAT_COL(a->proj.pat[sl->ref % DSFL_PATTERNS].color);
}

/* ---------------------------------------------------------------- actions */

/* the transport plays the grid: starts it if something else was playing or nothing was */
static void live_transport(App *a)
{
    if (a->tr.playing && a->tr.liveMode) return;
    if (a->tr.playing) audio_stop();
    audio_play_live();
}

void act_live_launch(App *a, int col, int scene)
{
    if (col < 0 || col >= tracks(a) || scene < 0 || scene >= LIVE_SCENES) return;
    live_transport(a);
    app_lock();
    engine_live_launch(&a->tr, &a->proj, col, scene);
    app_unlock();
    ui_mark_all(a);
}

static void launch_scene(App *a, int scene)
{
    live_transport(a);
    int n = 0;
    app_lock();
    engine_live_scene(&a->tr, &a->proj, scene);
    for (int c = 0; c < tracks(a); c++) n += engine_live_filled(&a->proj, c, scene);
    app_unlock();
    a->liveScene = scene;
    char m[40];
    if (n) snprintf(m, sizeof(m), "Scene %d", scene + 1);
    else snprintf(m, sizeof(m), "Scene %d is empty: everything stops", scene + 1);
    app_status(a, m);
    ui_mark_all(a);
}

void act_live_stop_all(App *a)
{
    app_lock();
    engine_live_stop_all(&a->tr);
    app_unlock();
    ui_mark_all(a);
}

/* the play button of the toolbar, in this view: the scene that was last chosen starts */
void act_live_play(App *a)
{
    if (a->tr.playing) {
        audio_stop();
        return;
    }
    int n = 0, sc = a->liveScene < 0 || a->liveScene >= LIVE_SCENES ? 0 : a->liveScene;
    for (int c = 0; c < tracks(a); c++) n += engine_live_filled(&a->proj, c, sc);
    if (!n) {
        for (int s2 = 0; s2 < LIVE_SCENES && !n; s2++) {
            for (int c = 0; c < tracks(a); c++) n += engine_live_filled(&a->proj, c, s2);
            if (n) sc = s2;
        }
    }
    if (!n) {
        app_status(a, "Put something in a slot first");
        return;
    }
    launch_scene(a, sc);
}

void act_live_slot_set(App *a, int col, int scene, int kind, int ref, int bars)
{
    if (col < 0 || col >= LIVE_TRACKS || scene < 0 || scene >= LIVE_SCENES) return;
    app_lock();
    LiveSlot *s = &a->proj.live[col][scene];
    uint8_t q = s->kind ? s->quant : 0;
    *s = (LiveSlot){ (uint8_t)kind, (uint8_t)ref, q, 0, 0, (uint8_t)(bars < 1 ? 1 : bars > 64 ? 64 : bars), { 0, 0 } };
    if (kind == LS_PATTERN) a->proj.patKeep |= (uint16_t)(1u << ref);
    app_unlock();
    a->liveCol = col;
    a->liveScene = scene;
    a->undoStale = 1;
    ui_mark_all(a);
}

/* a pattern nobody uses yet, for a new slot; -1 when all sixteen are taken */
int act_live_pattern_new(App *a)
{
    Project *p = &a->proj;
    uint8_t rack[DSFL_RACK];
    int d = -1;
    for (int k = 0; k < DSFL_PATTERNS && d < 0; k++)
        if (!engine_pattern_listed(p, k) && !engine_rack(p, k, rack)) d = k;
    for (int k = 0; k < DSFL_PATTERNS && d < 0; k++)
        if (!engine_pattern_listed(p, k)) d = k;
    return d;
}

static void slot_clear(App *a, int col, int scene)
{
    app_lock();
    memset(&a->proj.live[col][scene], 0, sizeof(LiveSlot));
    LiveCol *c = &a->tr.live[col];
    if (c->cur == scene) c->cur = -1;
    if (c->next == scene) c->next = -1;
    app_unlock();
    a->undoStale = 1;
    ui_mark_all(a);
}

/* a slot goes to another place of the grid; if something is there already the two change places */
static void slot_move(App *a, int c1, int s1, int c2, int s2)
{
    Project *p = &a->proj;
    if (c1 == c2 && s1 == s2) return;
    app_lock();
    LiveSlot t = p->live[c1][s1];
    p->live[c1][s1] = p->live[c2][s2];
    p->live[c2][s2] = t;
    for (int k = 0; k < 2; k++) { /* what ran from those places stops, so no column points at the wrong slot */
        int c = k ? c2 : c1;
        LiveCol *lc = &a->tr.live[c];
        if (lc->cur == s1 || lc->cur == s2 || lc->next == s1 || lc->next == s2) engine_live_stop(&a->tr, c);
    }
    app_unlock();
    a->undoStale = 1;
    a->liveCol = c2;
    a->liveScene = s2;
    ui_mark_all(a);
}

/* Copy takes the selected slot; Paste puts it in the selected place (what was there goes away) */
static void slot_copy(App *a)
{
    a->liveClip = a->proj.live[a->liveCol][a->liveScene];
    app_status(a, "Copied: select a slot and tap Paste");
}

static void slot_paste(App *a)
{
    if (a->liveClip.kind == LS_EMPTY) {
        app_status(a, "Nothing copied yet: tap Copy on a slot");
        return;
    }
    int col = a->liveCol, sc = a->liveScene;
    app_lock();
    a->proj.live[col][sc] = a->liveClip;
    LiveCol *lc = &a->tr.live[col];
    if (lc->cur == sc || lc->next == sc) engine_live_stop(&a->tr, col);
    if (a->liveClip.kind == LS_PATTERN) a->proj.patKeep |= (uint16_t)(1u << (a->liveClip.ref % DSFL_PATTERNS));
    app_unlock();
    a->undoStale = 1;
    app_status(a, "Pasted");
    ui_mark_all(a);
}

/* the slot from the "draw" button or the pads: a new pattern, opened where it is filled in */
static void new_pattern_slot(App *a, int record)
{
    int d = act_live_pattern_new(a);
    if (d < 0) {
        app_status(a, "All 16 patterns are in use: pick one with the arrows");
        return;
    }
    Project *p = &a->proj;
    if (!engine_rack(p, d, (uint8_t[DSFL_RACK]){ 0 })) engine_rack_seed(p, d, p->curPat);
    act_live_slot_set(a, a->liveCol, a->liveScene, LS_PATTERN, d, 1);
    act_set_pattern(a, d);
    if (record) {
        if (a->tr.playing) audio_stop();
        app_lock();
        p->songMode = 0; /* START plays this pattern over and over while it is recorded */
        app_unlock();
        act_set_view(a, VIEW_PADS);
        a->padRec = 1;
        app_status(a, "Play the pads: REC + START records into this slot");
    } else {
        act_set_view(a, VIEW_RACK);
        app_status(a, "Fill the pattern, then tap LIVE to go back");
    }
}

static void sample_slot(App *a)
{
    a->brTarget = 2;
    act_set_view(a, VIEW_BROWSER);
    app_status(a, "Pick a sample for the slot");
}

/* called by the sample browser when a sound was chosen for the slot */
void live_sample_chosen(App *a, int ch)
{
    act_live_slot_set(a, a->liveCol, a->liveScene, LS_AUDIO, ch, audio_bars(a, ch));
    act_set_view(a, VIEW_LIVE);
    app_status(a, "Sample in the slot: tap it to launch");
}

static void edit_slot(App *a, const LiveSlot *sl)
{
    Project *p = &a->proj;
    if (sl->kind == LS_PATTERN) {
        act_set_pattern(a, sl->ref);
        act_set_view(a, VIEW_RACK);
    } else if (sl->kind == LS_AUDIO && sl->ref < p->numChannels) {
        if (!engine_in_rack(p, p->curPat, sl->ref) && rk_n(a) < DSFL_RACK) engine_rack_add(p, p->curPat, sl->ref);
        act_select_channel(a, sl->ref);
        rk_show(a, sl->ref);
        act_set_view(a, VIEW_RACK);
    } else return;
    app_status(a, "Tap LIVE to go back to the grid");
}

/* ---------------------------------------------------------------- drawing */

static void stepper(Surf *s, int x, int y, int w, const char *label, const char *val)
{
    int lw = label ? gfx_text_w(F_SMALL, label) + 4 : 0;
    if (label) gfx_text(s, F_SMALL, x, y, label, C_TEXT_DIM);
    int bx = x + lw, bw = w - lw;
    ui_button(s, bx, y, bw, 13, NULL, 0);
    gfx_tri(s, bx + 4, y + 3, 4, 6, 1, C_TEXT_DIM);
    gfx_tri(s, bx + bw - 8, y + 3, 4, 6, 0, C_TEXT_DIM);
    gfx_text_c(s, F_SMALL, bx + 10, bw - 20, y + 1, val, C_TEXT);
}

/* -1 for the left arrow, +1 for the rest */
static int stepper_dir(int tx, int x, int w, const char *label)
{
    int lw = label ? gfx_text_w(F_SMALL, label) + 4 : 0;
    return tx < x + lw + 14 ? -1 : 1;
}

enum { IN_QUANT = 0, IN_REPEAT, IN_THEN, IN_LEN, IN_EDIT, IN_CLEAR, IN_COPY, IN_PASTE, IN_COUNT };
typedef struct {
    short x, y, w;
    const char *label;
} InBox;

/* where the controls of the slot panel are; the same table draws and answers touches */
static int in_layout(const LiveSlot *sl, InBox *b)
{
    int n = 0;
    int y1 = LV_INS_Y + 2, y2 = LV_INS_Y + 19;
    if (sl->kind == LS_EMPTY) {
        static const char *lab[4] = { "Draw", "Play + rec", "Sample", "Voice" };
        for (int i = 0; i < 4; i++) b[n++] = (InBox){ (short)(6 + i * 118), (short)y2, 112, lab[i] };
        b[n++] = (InBox){ 424, (short)y1, 50, "Paste" };
        return n;
    }
    b[IN_QUANT] = (InBox){ 6, (short)y2, 118, "Launch" };
    b[IN_REPEAT] = (InBox){ 130, (short)y2, 112, "Repeat" };
    b[IN_THEN] = (InBox){ 248, (short)y2, 118, "Then" };
    b[IN_LEN] = (InBox){ 220, (short)y1, 142, sl->kind == LS_PATTERN ? "Pattern" : "Bars" };
    b[IN_EDIT] = (InBox){ 372, (short)y1, 48, "Edit" };
    b[IN_CLEAR] = (InBox){ 424, (short)y1, 50, "Clear" };
    b[IN_COPY] = (InBox){ 372, (short)y2, 48, "Copy" };
    b[IN_PASTE] = (InBox){ 424, (short)y2, 50, "Paste" };
    return IN_PASTE + 1;
}

static const char *repeat_text(const LiveSlot *sl, char *b, int n)
{
    if (!sl->loops) return "Loop";
    snprintf(b, n, "%dx", sl->loops);
    return b;
}

static void draw_inspector(App *a, Surf *s)
{
    Project *p = &a->proj;
    gfx_fill(s, 0, LV_INS_Y - 1, GW, LV_INS_H + 1, C_WIN_DARK);
    gfx_hline(s, 0, LV_INS_Y - 1, GW, C_BORDER);
    int col = a->liveCol, sc = a->liveScene;
    if (col >= tracks(a)) return;
    const LiveSlot *sl = &p->live[col][sc];
    char nm[24], tn[16], tx[40];
    mix_title(a, col + 1, tn, sizeof(tn));
    int y1 = LV_INS_Y + 2;
    InBox b[IN_COUNT];
    if (sl->kind == LS_EMPTY) {
        snprintf(tx, sizeof(tx), "%s, scene %d: empty. Put in:", tn, sc + 1);
        gfx_text_fit(s, F_SMALL, 6, y1, 300, tx, C_TEXT);
        int n = in_layout(sl, b);
        for (int i = 0; i < n; i++) ui_button(s, b[i].x, b[i].y, b[i].w, 13, b[i].label, 0);
        return;
    }
    in_layout(sl, b);
    Col c = slot_col(a, sl, a->liveCol);
    gfx_round(s, 6, y1, 206, 13, C_BORDER);
    gfx_fill(s, 7, y1 + 1, 204, 11, c);
    live_slot_name(a, sl, nm, sizeof(nm));
    int bars = sl->kind == LS_PATTERN ? engine_pattern_bars(p, sl->ref) : sl->bars;
    snprintf(tx, sizeof(tx), "%s  (%s, %d bar%s)", nm, sl->kind == LS_PATTERN ? "pattern" : "audio", bars, bars == 1 ? "" : "s");
    gfx_text_fit(s, F_SMALL, 10, y1, 198, tx, ui_ink(c));

    char v[24];
    if (sl->kind == LS_PATTERN) snprintf(v, sizeof(v), "%.12s", p->pat[sl->ref].name);
    else snprintf(v, sizeof(v), "%d", sl->bars);
    stepper(s, b[IN_LEN].x, b[IN_LEN].y, b[IN_LEN].w, b[IN_LEN].label, v);
    ui_button(s, b[IN_EDIT].x, b[IN_EDIT].y, b[IN_EDIT].w, 13, "Edit", 0);
    ui_button(s, b[IN_CLEAR].x, b[IN_CLEAR].y, b[IN_CLEAR].w, 13, "Clear", 0);
    ui_button(s, b[IN_COPY].x, b[IN_COPY].y, b[IN_COPY].w, 13, "Copy", 0);
    ui_button(s, b[IN_PASTE].x, b[IN_PASTE].y, b[IN_PASTE].w, 13, "Paste", 0);
    stepper(s, b[IN_QUANT].x, b[IN_QUANT].y, b[IN_QUANT].w, b[IN_QUANT].label, sl->quant ? engine_live_quant_name(sl->quant) : "Global");
    char rb[8];
    stepper(s, b[IN_REPEAT].x, b[IN_REPEAT].y, b[IN_REPEAT].w, b[IN_REPEAT].label, repeat_text(sl, rb, sizeof(rb)));
    if (sl->loops) stepper(s, b[IN_THEN].x, b[IN_THEN].y, b[IN_THEN].w, b[IN_THEN].label, engine_live_follow_name(sl->follow));
    else gfx_text(s, F_SMALL, b[IN_THEN].x, b[IN_THEN].y, "Plays until you stop it", C_TEXT_DIM);
}

static void draw_cell(App *a, Surf *s, int col, int sc, int blink)
{
    Project *p = &a->proj;
    int x = cell_x(a, col) + 1, y = cell_y(sc), w = LV_CW - 2, h = LV_ROW_H - 1;
    const LiveSlot *sl = &p->live[col][sc];
    const LiveCol *lc = &a->tr.live[col];
    int live = a->tr.playing && a->tr.liveMode;
    int playing = live && lc->cur == sc, queued = live && lc->next == sc;
    int sel = a->liveCol == col && a->liveScene == sc;
    if (sl->kind == LS_EMPTY) {
        gfx_fill(s, x, y, w, h, C_WIN_DARK);
        gfx_fill(s, x + 3, y + 3, 5, 5, HEXC(0x3E3E3E));
    } else {
        Col c = slot_col(a, sl, col), ink;
        Col bg = playing ? c : gfx_mix(c, C_TEXT_DARK, 5);
        ink = ui_ink(bg);
        gfx_fill(s, x, y, w, h, bg);
        gfx_fill(s, x + 1, y + 1, 9, h - 2, C_BORDER);
        Col ic = playing ? C_PLAY : queued ? (blink ? C_ACCENT : C_TEXT_DIM) : C_TEXT_DIM;
        gfx_tri(s, x + 3, y + 2, 5, 7, 0, ic);
        char nm[16];
        live_slot_name(a, sl, nm, sizeof(nm));
        char fit[16];
        gfx_text(s, F_SMALL, x + 12, y - 1, ui_fit_name(nm, w - 14, fit, sizeof(fit)), ink);
        if (playing) {
            uint32_t len = (uint32_t)engine_live_len_ticks(p, sl);
            uint32_t pos = (a->tr.abs - lc->start) % len;
            gfx_fill(s, x + 10, y + h - 2, (w - 10) * (int)pos / (int)len, 2, ink);
        }
    }
    if (queued) gfx_rect(s, x, y, w, h, blink ? C_ACCENT : C_TEXT_DIM);
    if (sel) gfx_rect(s, x - 1, y - 1, w + 2, h + 2, C_TEXT);
    if (a->liveDrag && a->liveHover == col * 16 + sc + 1 && a->liveHover != a->liveDrag) gfx_rect(s, x - 1, y - 1, w + 2, h + 2, C_ACCENT);
}

void live_draw(App *a, Surf *s)
{
    Project *p = &a->proj;
    int n = tracks(a), f = first_col(a);
    int live = a->tr.playing && a->tr.liveMode;
    int blink = (int)((a->frameNo >> 3) & 1);

    ui_titlebar(s, "", NULL);
    {
        char q[16];
        snprintf(q, sizeof(q), "%s", engine_live_quant_name(p->liveQuant));
        stepper(s, k_tb[TB_QUANT][0], 1, k_tb[TB_QUANT][1], "Quantize", q);
    }
    ui_button(s, k_tb[TB_STOPALL][0], 1, k_tb[TB_STOPALL][1], 13, "Stop all", 0);
    if (n > LV_COLS) {
        ui_button(s, k_tb[TB_PGL][0], 1, k_tb[TB_PGL][1], 13, NULL, 0);
        gfx_tri(s, k_tb[TB_PGL][0] + 6, 4, 4, 6, 1, f > 0 ? C_ACCENT : C_TEXT_DIM);
        ui_button(s, k_tb[TB_PGR][0], 1, k_tb[TB_PGR][1], 13, NULL, 0);
        gfx_tri(s, k_tb[TB_PGR][0] + 6, 4, 4, 6, 0, f < n - LV_COLS ? C_ACCENT : C_TEXT_DIM);
    }
    if (rec_recording()) {
        ui_button(s, k_tb[TB_RECSTOP][0], 1, k_tb[TB_RECSTOP][1], 13, NULL, 1);
        gfx_fill(s, k_tb[TB_RECSTOP][0] + 6, 5, 6, 6, C_REC);
        gfx_text(s, F_SMALL, k_tb[TB_RECSTOP][0] + 16, 1, "STOP REC", C_TEXT_DARK);
    }

    /* column heads */
    gfx_fill(s, 0, LV_HDR_Y, GW, LV_HDR_H + 1, C_TITLE_BOT);
    for (int i = 0; i < LV_COLS && f + i < n; i++) {
        int col = f + i, x = i * LV_CW + 1;
        Col c = TRK_COL(p, col);
        char nm[16], fit[16];
        mix_title(a, col + 1, nm, sizeof(nm));
        int muted = (p->plMute >> col) & 1;
        gfx_fill(s, x, LV_HDR_Y + 1, LV_CW - 2, LV_HDR_H - 1, muted ? gfx_mix(c, C_TEXT_DARK, 9) : c);
        gfx_text(s, F_SMALL, x + 3, LV_HDR_Y - 1, ui_fit_name(nm, LV_CW - 8, fit, sizeof(fit)),
                ui_ink(muted ? gfx_mix(c, C_TEXT_DARK, 9) : c));
    }
    gfx_fill(s, 0, LV_ROW_Y, GW, LIVE_SCENES * LV_ROW_H, C_WIN);
    for (int i = 0; i < LV_COLS && f + i < n; i++)
        for (int sc = 0; sc < LIVE_SCENES; sc++) draw_cell(a, s, f + i, sc, blink);

    /* the scenes */
    gfx_fill(s, LV_SCENE_X, LV_HDR_Y, LV_SCENE_W, LV_HDR_H + 1, C_TITLE_BOT);
    gfx_text_c(s, F_SMALL, LV_SCENE_X, LV_SCENE_W, LV_HDR_Y - 1, "Scenes", C_TEXT);
    for (int sc = 0; sc < LIVE_SCENES; sc++) {
        int y = cell_y(sc), act = live && sc == a->liveScene;
        char nb[4];
        snprintf(nb, sizeof(nb), "%d", sc + 1);
        ui_button(s, LV_SCENE_X + 1, y, LV_SCENE_W - 2, LV_ROW_H - 1, NULL, 0);
        gfx_tri(s, LV_SCENE_X + 6, y + 2, 5, 7, 0, act ? C_PLAY : C_TEXT_DIM);
        gfx_text(s, F_SMALL, LV_SCENE_X + 18, y - 1, nb, C_TEXT);
    }

    /* stop buttons under the columns */
    gfx_fill(s, 0, LV_STOP_Y, GW, LV_STOP_H, C_TITLE_BOT);
    for (int i = 0; i < LV_COLS && f + i < n; i++) {
        int col = f + i, x = i * LV_CW + 1;
        const LiveCol *lc = &a->tr.live[col];
        int stopping = live && lc->next == -2;
        ui_button(s, x, LV_STOP_Y + 1, LV_CW - 2, LV_STOP_H - 2, NULL, 0);
        gfx_fill(s, x + LV_CW / 2 - 4, LV_STOP_Y + 3, 6, 6, stopping && blink ? C_ACCENT : (live && lc->cur >= 0 ? C_TEXT : C_TEXT_DIM));
    }
    ui_button(s, LV_SCENE_X + 1, LV_STOP_Y + 1, LV_SCENE_W - 2, LV_STOP_H - 2, "Stop", 0);

    draw_inspector(a, s);
}

/* ---------------------------------------------------------------- touch */

static void cycle(int *v, int dir, int lo, int hi)
{
    *v += dir;
    if (*v > hi) *v = lo;
    if (*v < lo) *v = hi;
}

static void change_slot(App *a, int ctl, int dir)
{
    Project *p = &a->proj;
    int col = a->liveCol, sc = a->liveScene;
    LiveSlot *sl = &p->live[col][sc];
    LiveSlot n = *sl;
    int v;
    switch (ctl) {
    case IN_QUANT:
        v = n.quant;
        cycle(&v, dir, 0, LQ_COUNT - 1);
        n.quant = (uint8_t)v;
        break;
    case IN_REPEAT:
        v = n.loops;
        cycle(&v, dir, 0, 8);
        n.loops = (uint8_t)v;
        break;
    case IN_THEN:
        v = n.follow;
        cycle(&v, dir, 0, LF_COUNT - 1);
        n.follow = (uint8_t)v;
        break;
    case IN_LEN:
        if (n.kind == LS_AUDIO) {
            v = n.bars;
            cycle(&v, dir, 1, 16);
            n.bars = (uint8_t)v;
        } else {
            v = n.ref;
            for (int k = 0; k < DSFL_PATTERNS; k++) {
                cycle(&v, dir, 0, DSFL_PATTERNS - 1);
                if (engine_pattern_listed(p, v)) break;
            }
            n.ref = (uint8_t)v;
        }
        break;
    default: return;
    }
    app_lock();
    *sl = n;
    if (n.kind == LS_PATTERN) p->patKeep |= (uint16_t)(1u << n.ref);
    app_unlock();
    a->undoStale = 1;
    ui_mark_all(a);
}

static int hit(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }

void live_touch(App *a, Input *in)
{
    Project *p = &a->proj;
    int n = tracks(a), f = first_col(a);
    if (a->liveDrag) { /* a slot is held: let go over another place and it goes there */
        int col = f + in->tx / LV_CW, sc = (in->ty - LV_ROW_Y) / LV_ROW_H;
        int over = in->tx >= 0 && in->tx < LV_SCENE_X && in->ty >= LV_ROW_Y && in->ty < LV_STOP_Y && col < n ? col * 16 + sc + 1 : 0;
        if (over != a->liveHover) {
            a->liveHover = over;
            ui_mark_all(a);
        }
        if (in->tup || !in->touching) {
            int src = a->liveDrag - 1;
            a->liveDrag = a->liveHover = 0;
            if (over && over - 1 != src) {
                slot_move(a, src / 16, src % 16, col, sc);
                app_status(a, "Moved");
            } else act_live_launch(a, src / 16, src % 16); /* only a tap: launch it */
            ui_mark_all(a);
        }
        return;
    }
    if (!in->tdown) return;
    int x = in->tx, y = in->ty;

    /* title bar */
    if (y < TITLE_H) {
        if (hit(x, y, k_tb[TB_QUANT][0], 0, k_tb[TB_QUANT][1], TITLE_H)) {
            int v = p->liveQuant;
            cycle(&v, stepper_dir(x, k_tb[TB_QUANT][0], k_tb[TB_QUANT][1], "Quantize"), LQ_16TH, LQ_COUNT - 1);
            app_lock();
            p->liveQuant = (uint8_t)v;
            app_unlock();
            a->undoStale = 1;
            char m[40];
            snprintf(m, sizeof(m), "Launch on the next %s", v == LQ_16TH ? "step" : engine_live_quant_name(v));
            app_status(a, m);
        } else if (hit(x, y, k_tb[TB_STOPALL][0], 0, k_tb[TB_STOPALL][1], TITLE_H)) act_live_stop_all(a);
        else if (n > LV_COLS && hit(x, y, k_tb[TB_PGL][0], 0, k_tb[TB_PGL][1], TITLE_H)) a->liveColScroll = f - 4;
        else if (n > LV_COLS && hit(x, y, k_tb[TB_PGR][0], 0, k_tb[TB_PGR][1], TITLE_H)) a->liveColScroll = f + 4;
        else if (rec_recording() && hit(x, y, k_tb[TB_RECSTOP][0], 0, k_tb[TB_RECSTOP][1], TITLE_H)) rec_toggle(a);
        ui_mark_all(a);
        return;
    }

    /* the slots */
    if (x < LV_SCENE_X && y >= LV_ROW_Y && y < LV_STOP_Y) {
        int col = f + x / LV_CW, sc = (y - LV_ROW_Y) / LV_ROW_H;
        if (col >= n) return;
        a->liveCol = col;
        a->liveScene = sc;
        if (p->live[col][sc].kind != LS_EMPTY) {
            a->liveDrag = col * 16 + sc + 1; /* tap = launch, hold and carry = move */
            a->liveHover = a->liveDrag;
        }
        ui_mark_all(a);
        return;
    }
    /* the scene buttons */
    if (x >= LV_SCENE_X && y >= LV_ROW_Y && y < LV_STOP_Y) {
        int sc = (y - LV_ROW_Y) / LV_ROW_H;
        a->liveScene = sc;
        launch_scene(a, sc);
        return;
    }
    /* the stop buttons */
    if (y >= LV_STOP_Y && y < LV_STOP_Y + LV_STOP_H) {
        if (x >= LV_SCENE_X) act_live_stop_all(a);
        else {
            int col = f + x / LV_CW;
            if (col < n) {
                app_lock();
                engine_live_stop(&a->tr, col);
                app_unlock();
            }
        }
        ui_mark_all(a);
        return;
    }
    /* the panel of the selected slot */
    if (y >= LV_INS_Y && a->liveCol < n) {
        const LiveSlot *sl = &p->live[a->liveCol][a->liveScene];
        InBox b[IN_COUNT];
        int cnt = in_layout(sl, b);
        if (sl->kind == LS_EMPTY) {
            for (int i = 0; i < cnt; i++) {
                if (!hit(x, y, b[i].x, b[i].y, b[i].w, 13)) continue;
                if (i == 4) slot_paste(a);
                else if (i == 0) new_pattern_slot(a, 0);
                else if (i == 1) new_pattern_slot(a, 1);
                else if (i == 2) sample_slot(a);
                else rec_live(a, a->liveCol, a->liveScene);
                return;
            }
            return;
        }
        for (int i = 0; i < cnt; i++) {
            if (!hit(x, y, b[i].x, b[i].y, b[i].w, 13)) continue;
            if (i == IN_COPY) slot_copy(a);
            else if (i == IN_PASTE) slot_paste(a);
            else if (i == IN_EDIT) edit_slot(a, sl);
            else if (i == IN_CLEAR) {
                slot_clear(a, a->liveCol, a->liveScene);
                app_status(a, "Slot cleared  (L+B = undo)");
            } else if (i == IN_THEN && !sl->loops) return;
            else change_slot(a, i, stepper_dir(x, b[i].x, b[i].w, b[i].label));
            return;
        }
    }
}

void live_grid(App *a)
{
    int n = tracks(a), f = first_col(a);
    int cols = n - f < LV_COLS ? n - f : LV_COLS;
    psp_grid(1, LV_ROW_Y, LV_CW, LV_ROW_H, cols, LIVE_SCENES);
    psp_grid_more((f > 0 ? PSP_SCROLL_LEFT : 0) | (f + LV_COLS < n ? PSP_SCROLL_RIGHT : 0));
}

void live_keys(App *a, Input *in)
{
    Project *p = &a->proj;
    /* the grid shows the clips running: redraw about twenty times a second while it plays */
    static uint32_t s_last;
    int live = a->tr.playing && a->tr.liveMode;
    if (live) {
        uint32_t ph = a->tr.abs / 12;
        if (ph != s_last) {
            s_last = ph;
            a->dirtyBot = 1;
        }
    } else if (s_last != 0xFFFFFFFFu) {
        s_last = 0xFFFFFFFFu;
        a->dirtyBot = 1;
    }
    (void)in;
    (void)p;
}

#endif
