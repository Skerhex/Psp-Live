/* Clicks on the upper screen. The DS has no stylus there; the PSP pointer does. */
#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#ifdef DSFL_PSP
#include "perf.h"
#include "pspscreen.h"
#endif
#include "audio_ds.h"
#include "syrum_host.h"

typedef struct {
    int16_t kind, arg, x, y, w, h;
} Hot;
#define HOTS 40
static Hot s_hot[HOTS];
static int s_n;

void ui_hot_reset(void) { s_n = 0; }

void ui_hot(int kind, int arg, int x, int y, int w, int h)
{
    Hot n = { (int16_t)kind, (int16_t)arg, (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h };
    for (int i = 0; i < s_n; i++)
        if (!memcmp(&s_hot[i], &n, sizeof(n))) return;
    if (s_n < HOTS) s_hot[s_n++] = n;
#ifdef DSFL_PSP
    if (kind != HOT_PAGE) psp_target(1, x, y, w, h, 0);
#endif
}

static int is_instrument(const Channel *c)
{
    return c->type == CH_SYNTH || c->type == CH_ROMPLER || c->type == CH_DRAW || c->type == CH_SYRUM;
}

/* title bar or picture of the upper window */
static void open_editor_ds(App *a, int title, int x)
{
    Project *p = &a->proj;
    if (a->view == VIEW_RACK) {
        if (title && is_instrument(&p->ch[a->sel])) {
            a->tweak = a->plugOpen = 0;
            act_set_view(a, VIEW_PIANO);
        } else a->plugOpen = !a->plugOpen; /* the dock button no longer opens it here */
    } else if (a->view == VIEW_BROWSER) {
        if (!title && a->brPreview[0]) app_status(a, "Tap the sound in the list to hear it");
    } else if (a->view == VIEW_PLAYLIST) {
        int song = !p->songMode;
        if (title) {
            int was = a->tr.playing;
            if (was) audio_stop();
            p->songMode = (uint8_t)song;
            a->undoStale = 1;
            if (was) audio_play();
        } else {
            int bars = engine_song_bars(p), span = bars > 16 ? ((bars + 7) / 8) * 8 : 16;
            int bar = (x - COL_X) * span / COL_W;
            a->plScroll = bar > 2 ? bar - 2 : 0;
        }
    }
    ui_mark_all(a);
}

static void piano_panel(App *a, const Input *in)
{
    static const int prm[4] = { P_BPM, P_NOTE_VEL, P_NOTE_LEN, P_SNAP };
    static const int cx[4] = { 36, 96, 156, 216 };
    int ky = PANEL_Y + 118;
    if (in->ty >= ky - 28 && in->ty < ky + 20) {
        for (int i = 0; i < 4; i++)
            if (in->tx >= cx[i] - 28 && in->tx < cx[i] + 28 && param_valid(a, prm[i])) knob_start(a, prm[i]);
    } else if (in->ty >= PANEL_Y + 21 && in->ty < PANEL_Y + 75) { /* overview: jump to that bar */
        int bars = (a->proj.pat[a->proj.curPat].lenSteps + 15) / 16;
        int bar = (in->tx - 9) * a->proj.pat[a->proj.curPat].lenSteps / (238 * 16);
        a->prPage = bar < 0 ? 0 : bar >= bars ? bars - 1 : bar;
        ui_mark_all(a);
    }
}

/* title or picture of the strip */
static void open_editor(App *a, int title, int x)
{
    Project *p = &a->proj;
    if (!WIDE) {
        open_editor_ds(a, title, x);
        return;
    }
    if (a->view == VIEW_RACK) {
        if (title && is_instrument(&p->ch[a->sel])) {
            a->tweak = a->plugOpen = 0;
            act_set_view(a, VIEW_PIANO);
        } else a->plugOpen = !a->plugOpen; /* the instrument window (Syrum opens its own editor) */
    } else if (a->view == VIEW_PIANO) act_set_view(a, VIEW_RACK);
    else if (a->view == VIEW_PLAYLIST) {
        int was = a->tr.playing;
        if (was) audio_stop();
        p->songMode = (uint8_t)!p->songMode;
        a->undoStale = 1;
        if (was) audio_play();
    }
    ui_mark_all(a);
}

#define STRIP_CELLS 8
#define STRIP_KX 134
#define STRIP_CW 42

/* The strip under the editor: what is selected, and the knobs of the current view. */
void psp_strip(App *a, Surf *s)
{
    Project *p = &a->proj;
    int all[MAX_VIEW_PARAMS], prm[MAX_VIEW_PARAMS], n = 0, preset = 0;
    int count = view_params(a, all);
    for (int i = 0; i < count; i++) {
        if (all[i] == P_PRESET) preset = 1;
        else prm[n++] = all[i];
    }
    int y0 = PANEL_Y;
    gfx_fill(s, 0, y0, GW, 58, C_WIN);
    gfx_hline(s, 0, y0, GW, C_BORDER);
    gfx_hline(s, 0, y0 + 1, GW, C_HILITE);
    gfx_vline(s, 128, y0 + 2, 56, C_BORDER);

    const Channel *ch = &p->ch[a->sel];
    char name[144];
    const char *kind = "";
    switch (a->view) {
    case VIEW_RACK:
        snprintf(name, sizeof(name), "%s", ch->name);
        kind = chan_type_name(ch);
        break;
    case VIEW_PIANO:
        snprintf(name, sizeof(name), "%s", ch->name);
        kind = "Piano roll";
        break;
    case VIEW_MIXER:
        mix_title(a, a->mixSel, name, sizeof(name));
        kind = "Mixer";
        break;
    case VIEW_PLAYLIST:
        snprintf(name, sizeof(name), "Playlist");
        kind = p->songMode ? "Song mode" : "Pattern mode";
        break;
    case VIEW_PADS:
        snprintf(name, sizeof(name), "Pads");
        kind = ch->name;
        break;
    case VIEW_LIVE:
        snprintf(name, sizeof(name), "Live FX");
        kind = "Hold to use an effect";
        break;
    default: {
        const char *bn = strrchr(a->brPreview, '/');
        snprintf(name, sizeof(name), "%s", a->brPreview[0] ? (bn ? bn + 1 : a->brPreview) : "Browser");
        kind = a->brInfo[0] ? a->brInfo : "Tap a sound to hear it";
        break;
    }
    }
    gfx_round(s, 5, y0 + 6, 6, 6, C_ACCENT);
    gfx_text_fit(s, F_SMALL, 15, y0 + 3, 110, name, C_TEXT);
    ui_hot(HOT_TITLE, 0, 0, y0, 128, 17);
    int wave = a->view == VIEW_RACK || a->view == VIEW_BROWSER;
    if (preset && param_valid(a, P_PRESET)) {
        ParamInfo pi;
        param_info(a, P_PRESET, &pi);
        gfx_tri(s, 5, y0 + 22, 5, 7, 1, C_TEXT);
        gfx_tri(s, 118, y0 + 22, 5, 7, 0, C_TEXT);
        gfx_text_fit(s, F_SMALL, 14, y0 + 19, 100, pi.text, C_ACCENT);
        ui_hot(HOT_PRESET, 0, 0, y0 + 18, 128, 15);
    } else gfx_text_fit(s, F_SMALL, 5, y0 + 19, 120, kind, C_TEXT_DIM);
    if (wave) {
        ui_panel(s, 4, y0 + 34, 120, 21);
        ui_wave(s, 6, y0 + 36, 116, 17, audio_wave(a->sel), C_KNOB);
    } else if (preset) gfx_text_fit(s, F_SMALL, 5, y0 + 37, 120, kind, C_TEXT_DIM);
    ui_hot(HOT_DISPLAY, 0, 0, y0 + 33, 128, 25);

#ifdef DSFL_PSP
    if (a->view == VIEW_LIVE) { /* effects to hold, in place of knobs */
        for (int k = 0; k < PF_N; k++) {
            int col = k % 6, row = k / 6, x = 134 + col * 57, y = y0 + 4 + row * 27;
            ui_button(s, x, y, 55, 24, k_perfName[k], perf_held() == k);
            ui_hot(HOT_FX, k, x, y, 55, 24);
        }
        return;
    }
#endif
    int pages = (n + STRIP_CELLS - 1) / STRIP_CELLS, cur = 0;
    for (int i = 0; i < n; i++)
        if (prm[i] == a->param) cur = i / STRIP_CELLS;
    for (int j = 0; j < STRIP_CELLS; j++) {
        int k = cur * STRIP_CELLS + j;
        if (k >= n) break;
        ParamInfo pi;
        param_info(a, prm[k], &pi);
        int cx = STRIP_KX + STRIP_CW * j + STRIP_CW / 2, cy = y0 + 27;
        ui_hot(HOT_KNOB, prm[k], cx - STRIP_CW / 2, y0 + 2, STRIP_CW, 56);
        ui_knob(s, cx, cy, KC_R, pi.label, pi.text, pi.val, pi.min, pi.max, pi.bipolar, a->param == prm[k]);
    }
    if (pages > 1) {
        char pg[8];
        snprintf(pg, sizeof(pg), "%d/%d", cur + 1, pages);
        ui_button(s, 472 - 1, y0 + 14, 9, 30, NULL, 0);
        gfx_tri(s, 473, y0 + 25, 5, 8, 0, C_TEXT);
        ui_hot(HOT_PAGE, prm[(cur + 1) % pages * STRIP_CELLS], 468, y0, 12, 58);
    }
}

#ifdef DSFL_PSP
/* the effect button under the pointer, if one is held down */
static int fx_at(const Input *in)
{
    if (!in->touching) return -1;
    for (int i = 0; i < s_n; i++)
        if (s_hot[i].kind == HOT_FX && ui_at(in->tx, in->ty, s_hot[i].x, s_hot[i].y, s_hot[i].w, s_hot[i].h)) return s_hot[i].arg;
    return -1;
}

void panel_fx_release(App *a, const Input *in)
{
    if (WIDE && a->view == VIEW_LIVE && !in->touching && perf_held() >= 0) {
        perf_hold(-1);
        ui_mark_all(a);
    }
}

#endif

void panel_touch(App *a, const Input *in)
{
#ifdef DSFL_PSP
    if (WIDE && a->view == VIEW_LIVE && in->ty >= TOOLBAR_H) {
        int fx = fx_at(in);
        if (fx != perf_held()) {
            perf_hold(fx);
            ui_mark_all(a);
        }
        if (fx >= 0) return;
    }
#endif
    if (!in->tdown) {
        if (a->twParam >= 0) knob_drag(a, in);
        return;
    }
    a->twParam = -1;
    if (in->ty < TOOLBAR_H) {
        if (WIDE && in->tx >= HINT_X) act_set_vis(a, (a->setVis + 1) % 3);
        else toolbar_touch(a, in);
        return;
    }
    if (!WIDE && in->ty < HINT_Y + HINT_H) {
        act_set_vis(a, (a->setVis + 1) % 3);
        return;
    }
    if (!WIDE && a->view == VIEW_PIANO) {
        piano_panel(a, in);
        return;
    }
    for (int i = s_n - 1; i >= 0; i--) { /* last registered is on top */
        const Hot *h = &s_hot[i];
        if (!ui_at(in->tx, in->ty, h->x, h->y, h->w, h->h)) continue;
        switch (h->kind) {
        case HOT_KNOB:
            if (param_valid(a, h->arg)) knob_start(a, h->arg);
            break;
        case HOT_PAGE:
            a->param = h->arg;
            ui_mark_all(a);
            break;
        case HOT_PRESET:
            if (!param_valid(a, P_PRESET)) continue;
            ui_preset_step(a, in->tx < h->x + h->w / 2 ? -1 : 1);
            ui_mark_all(a);
            break;
        case HOT_TITLE: open_editor(a, 1, in->tx); break;
        case HOT_DISPLAY: open_editor(a, 0, in->tx); break;
        }
        return;
    }
}
