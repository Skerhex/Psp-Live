#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "views.h"
#include "audio_ds.h"
#include "instr.h"
#include "ui.h"

#define PY0 22
#define HDR_H 15
#define BAR_Y (PY0 + HDR_H + 2)
#define BAR_H 15
#define KROW_Y 126
#define WV_X 6
#ifdef DSFL_PSP
#define NAME_X 124 /* after the Detect button */
#else
#define NAME_X 80
#endif
#define WV_Y (BAR_Y + 19)
#define WV_W 244
#define WV_H 38
#define CHOP_Y (WV_Y + WV_H + 4)
#define SYN_KY2 (DOCK_Y - 2 - KC_UP)
#define SYN_KY1 (SYN_KY2 - 2 * KC_UP - 3)
#define SYN_OY (BAR_Y + BAR_H + GAP)
#define SYN_OH (SYN_KY1 - KC_UP - 1 - GAP - SYN_OY)
#define SYN_BW ((COL_W - 2 * 3) / 3)
#define PB_W (COL_W - 2 * 21)

static Channel *cur(App *a) { return &a->proj.ch[a->sel]; }

int plugin_ctls(App *a, Ctl *o)
{
    const Channel *c = cur(a);
    int n = 0;
    if (c->type == CH_SYNTH) {
        static const int r1[7] = { P_SYN0 + SP_OCT2, P_SYN0 + SP_DETUNE, P_SYN0 + SP_MIX, P_SYN0 + SP_CUT, P_SYN0 + SP_RES, P_CH_DRIVE,
            P_CH_PAN };
        static const int r2[7] = { P_SYN0 + SP_ENV, P_SYN0 + SP_ATK, P_SYN0 + SP_DEC, P_SYN0 + SP_SUS, P_SYN0 + SP_REL, P_CH_FINE,
            P_CH_VOL };
        static const char *l1[7] = { "OCT", "DET", "MIX", "CUT", "RES", "DRIVE", "PAN" };
        static const char *l2[7] = { "ENV", "ATK", "DEC", "SUS", "REL", "FINE", "VOL" };
        for (int i = 0; i < 7; i++) o[n++] = (Ctl){ r1[i], ui_col_cx(7, i), SYN_KY1, KC_R, l1[i], 2 };
        for (int i = 0; i < 7; i++) o[n++] = (Ctl){ r2[i], ui_col_cx(7, i), SYN_KY2, KC_R, l2[i], 2 };
    } else if (c->type == CH_ROMPLER || c->type == CH_DRAW) {
        static const int r[10] = { P_SYN0 + SP_CUT, P_SYN0 + SP_ATK, P_SYN0 + SP_DEC, P_SYN0 + SP_SUS, P_SYN0 + SP_REL, P_CH_DRIVE,
            P_CH_PAN, P_CH_PITCH, P_CH_FINE, P_CH_VOL };
        static const char *lb[10] = { "TONE", "ATK", "DEC", "SUS", "REL", "DRIVE", "PAN", "PITCH", "FINE", "VOL" };
        for (int i = 0; i < 10; i++) o[n++] = (Ctl){ r[i], CELL_X0 + (i % 5) * CELL_DX, KROW_Y + 11 + (i / 5) * 24, 8, lb[i], 1 };
    } else if (c->type == CH_SLICER) {
        o[n++] = (Ctl){ P_CH_VOL, 26, 140, 10, "VOL", 0 };
        o[n++] = (Ctl){ P_CH_PAN, 64, 140, 10, NULL, 0 };
        o[n++] = (Ctl){ P_SYN0 + SP_REL, 102, 140, 10, "TAIL", 0 };
        o[n++] = (Ctl){ P_CH_DRIVE, 140, 140, 10, NULL, 0 };
    } else {
        o[n++] = (Ctl){ P_CH_VOL, 22, 140, 10, "VOL", 0 };
        o[n++] = (Ctl){ P_CH_PAN, 54, 140, 10, NULL, 0 };
        o[n++] = (Ctl){ P_CH_PITCH, 86, 140, 10, NULL, 0 };
        o[n++] = (Ctl){ P_CH_FINE, 118, 140, 10, NULL, 0 };
        o[n++] = (Ctl){ P_CH_DRIVE, 150, 140, 10, NULL, 0 };
    }
    return n;
}

static void draw_ctls(App *a, Surf *s)
{
    Ctl k[16];
    int n = plugin_ctls(a, k);
    for (int i = 0; i < n; i++) {
        ParamInfo pi;
        param_info(a, k[i].p, &pi);
        int focus = a->param == k[i].p || a->twParam == k[i].p;
        if (k[i].cell == 2) {
            ui_kcell(s, k[i].cx, k[i].cy, k[i].label ? k[i].label : pi.label, pi.text, pi.val, pi.min, pi.max, pi.bipolar, focus);
            continue;
        }
        if (k[i].cell) {
            ui_knob_cell(s, k[i].cx, k[i].cy, k[i].label ? k[i].label : pi.label, pi.text, pi.val, pi.min, pi.max, pi.bipolar, focus);
            continue;
        }
        ui_knob(s, k[i].cx, k[i].cy, k[i].r, k[i].label ? k[i].label : pi.label, pi.text, pi.val, pi.min, pi.max, pi.bipolar, focus);
    }
}

static void env_shape(Surf *s, int x, int y, int w, int h, const uint8_t *prm, Col c)
{
    int at = prm[SP_ATK] * w / 4 / 127 + 1, dc = prm[SP_DEC] * w / 4 / 127 + 1, rl = prm[SP_REL] * w / 4 / 127 + 1;
    int sus = y + h - 1 - prm[SP_SUS] * (h - 2) / 127, x1 = x + at, x2 = x1 + dc, x3 = x + w - rl - 1;
    gfx_line(s, x, y + h - 1, x1, y + 1, c);
    gfx_line(s, x1, y + 1, x2, sus, c);
    gfx_line(s, x2, sus, x3, sus, c);
    gfx_line(s, x3, sus, x + w - 1, y + h - 1, c);
}

static void osc_scope(Surf *s, int x, int y, int w, int h, const uint8_t *prm, Col c)
{
    int mid = y + h / 2, py = mid;
    for (int i = 0; i < w; i++) {
        int ph = i * 256 / w;
        int v = 0;
        for (int o = 0; o < 2; o++) {
            int wave = prm[o ? SP_OSC2 : SP_OSC1], p2 = o ? (ph * (1 << (prm[SP_OCT2] > 2 ? prm[SP_OCT2] - 2 : 0))) & 255 : ph, val;
            switch (wave) {
            case 0: val = 128 - p2; break;
            case 1: val = p2 < 128 ? 100 : -100; break;
            case 2: val = p2 < 128 ? -128 + p2 * 2 : 383 - p2 * 2; break;
            case 3: {
                static const int8_t sq[16] = { 0, 49, 90, 117, 127, 117, 90, 49, 0, -49, -90, -117, -127, -117, -90, -49 };
                val = sq[p2 >> 4];
                break;
            }
            default: val = ((int32_t)((uint32_t)i * 1103515245u + 12345u) >> 16) % 200 - 100; break;
            }
            v += o ? val * prm[SP_MIX] / 127 : val;
        }
        int yy = mid - v * (h / 2 - 1) / 160;
        if (yy < y) yy = y;
        if (yy > y + h - 1) yy = y + h - 1;
        if (i) gfx_line(s, x + i - 1, py, x + i, yy, c);
        py = yy;
    }
}

static void header(App *a, Surf *s)
{
    Channel *c = cur(a);
    char t[40];
    gfx_fill(s, 0, PY0, GW, DOCK_Y - PY0, C_WIN);
    gfx_grad(s, 0, PY0, GW, HDR_H, C_TITLE_TOP, C_TITLE_BOT);
    gfx_hline(s, 0, PY0 + HDR_H - 1, GW, C_BORDER);
    ui_fruit(s, 1, PY0 + 1);
    snprintf(t, sizeof(t), "%s - %s", c->name, chan_type_name(c));
    gfx_text_fit(s, F_BODY, 16, PY0 + 1, 200, t, C_TEXT);
    ui_close(s, GW - 7, PY0 + 7);
}

static void preset_bar(App *a, Surf *s)
{
    ParamInfo pi;
    param_info(a, P_PRESET, &pi);
    char n[32];
    snprintf(n, sizeof(n), "%d / %d", pi.val + 1, pi.max + 1);
    int nw = gfx_text_w(F_SMALL, n);
    gfx_round(s, COL_X, BAR_Y, PB_W, BAR_H, C_BORDER);
    ui_target(s, COL_X, BAR_Y, PB_W, BAR_H);
    gfx_grad(s, COL_X + 1, BAR_Y + 1, PB_W - 2, BAR_H - 2, HEXC(0x3C3C3C), HEXC(0x252525));
    gfx_text_fit(s, F_SMALL, COL_X + 5, BAR_Y + 1, PB_W - 26 - nw, pi.text, C_ACCENT);
    gfx_text_r(s, F_SMALL, COL_X + PB_W - 16, BAR_Y + 1, n, C_TEXT);
    gfx_tri(s, COL_X + PB_W - 11, BAR_Y + 6, 7, 4, 2, C_TEXT);
    int ax = COL_X + PB_W + 3;
    ui_button(s, ax, BAR_Y, 18, BAR_H, NULL, 0);
    gfx_tri(s, ax + 7, BAR_Y + 4, 4, 7, 1, C_TEXT);
    ui_button(s, ax + 21, BAR_Y, 18, BAR_H, NULL, 0);
    gfx_tri(s, ax + 28, BAR_Y + 4, 4, 7, 0, C_TEXT);
}

#define CV_X 4
#define CV_Y (BAR_Y + 19)
#define CV_W 248
#define CV_H (KROW_Y - 2 - CV_Y)
static const char *k_shape[6] = { "Sine", "Saw", "Square", "Tri", "Smooth", "Random" };

static void draw_canvas(App *a, Surf *s)
{
    Channel *c = cur(a);
    const int8_t *w = instr_draw_wave(c);
    int mid = CV_Y + CV_H / 2, amp = CV_H / 2 - 3;
    ui_panel(s, CV_X, CV_Y, CV_W, CV_H);
    for (int q = 1; q < 4; q++) gfx_vline(s, CV_X + q * CV_W / 4, CV_Y + 2, CV_H - 4, HEXC(0x393939));
    gfx_hline(s, CV_X + 2, mid, CV_W - 4, HEXC(0x4B4B4B));
    Col fill = gfx_mix(HEXC(0xE67AB4), C_LCD_BG, 9), line = HEXC(0xF29AC8);
    int px = 0, py = mid;
    for (int i = 0; i < DRAW_N; i++) {
        int x0 = CV_X + 2 + i * (CV_W - 4) / DRAW_N, x1 = CV_X + 2 + (i + 1) * (CV_W - 4) / DRAW_N;
        int y = mid - w[i] * amp / 127;
        if (y < mid) gfx_fill(s, x0, y, x1 - x0, mid - y, fill);
        else if (y > mid) gfx_fill(s, x0, mid + 1, x1 - x0, y - mid, fill);
        int cx = (x0 + x1) / 2;
        if (i) gfx_line(s, px, py, cx, y, line);
        px = cx;
        py = y;
    }
    int flat = 1;
    for (int i = 0; i < DRAW_N && flat; i++) flat = w[i] > -3 && w[i] < 3;
    if (flat && !a->drawing) gfx_text_c(s, F_SMALL, CV_X, CV_W, mid - 16, "draw a wave here", C_TEXT_DIM);
}

#ifdef DSFL_PSP
/* what Detect found, in words: "120 BPM   A minor" */
static void heard_text(App *a, const SampleInfo *in, char *b, int len)
{
    static const char *k_key[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    int bpm = engine_guess_bpm(audio_label(a->sel), 0, 0); /* written in the file's name */
    if (!bpm) bpm = in->bpm;
    if (bpm) snprintf(b, len, "%d BPM   ", bpm);
    else snprintf(b, len, "no beat   ");
    int n = (int)strlen(b);
    if (in->root >= 0) snprintf(b + n, len - n, in->minor < 0 ? "note %s" : in->minor ? "%s minor" : "%s major", k_key[in->root]);
    else snprintf(b + n, len - n, "no key");
}

static void heard_chip(App *a, Surf *s)
{
    const SampleInfo *in = audio_sample_known(a->sel);
    if (!in) return;
    char b[40];
    heard_text(a, in, b, sizeof(b));
    int w = gfx_text_w(F_SMALL, b) + 8, x = WV_X + WV_W - w, y = WV_Y + WV_H - 11;
    gfx_round(s, x, y, w, 11, C_BORDER);
    gfx_fill(s, x + 1, y + 1, w - 2, 9, C_LCD_BG);
    gfx_text(s, F_SMALL, x + 4, y, b, C_ACCENT);
}
#endif

static void wave_strip(App *a, Surf *s)
{
    Channel *c = cur(a);
    int slicer = c->type == CH_SLICER;
    ui_panel(s, WV_X - 2, WV_Y - 2, WV_W + 4, WV_H + 4);
    ui_wave(s, WV_X, slicer ? WV_Y + 8 : WV_Y, WV_W, slicer ? WV_H - 8 : WV_H, audio_wave(a->sel),
            slicer ? HEXC(0xE6B36A) : HEXC(0x9CC7DA));
    uint32_t sfr = audio_slice_frames(a->sel);
    for (int i = 0; slicer && sfr && i < c->nSlices; i++) {
        int x = WV_X + (int)((uint64_t)c->slice[i] * WV_W / sfr);
        int x1 = i + 1 < c->nSlices ? WV_X + (int)((uint64_t)c->slice[i + 1] * WV_W / sfr) : WV_X + WV_W;
        if (i == a->chopHear && x1 > x + 1) gfx_blend(s, x + 1, WV_Y, x1 - x - 1, WV_H, C_TEXT, 3);
        gfx_vline(s, x, WV_Y, WV_H, i == a->chopSel ? C_TEXT : C_ACCENT);
        char n[4];
        snprintf(n, sizeof(n), "%d", i + 1);
        if (x1 - x >= 9) gfx_tiny(s, x + 2, WV_Y + 1, n, C_ACCENT);
    }
#ifdef DSFL_PSP
    heard_chip(a, s);
#endif
}

void plugin_wave_partial(App *a, Surf *s)
{
    Channel *c = cur(a);
    if (c->type != CH_SAMPLER && c->type != CH_SLICER) return;
    wave_strip(a, s);
    ui_rows(s, WV_Y - 2, WV_Y + WV_H + 2);
}

void plugin_draw(App *a, Surf *s)
{
    Channel *c = cur(a);
    char t[48];
    header(a, s);
    if (c->type == CH_SYNTH) {
        preset_bar(a, s);
        for (int o = 0; o < 2; o++) {
            int x = COL_X + o * (SYN_BW + 3);
            ui_button(s, x, SYN_OY, 40, SYN_OH, NULL, 0);
            snprintf(t, sizeof(t), "%d %s", o + 1, instr_wave_name(c->prm[o ? SP_OSC2 : SP_OSC1]));
            gfx_text_c(s, F_SMALL, x, 40, SYN_OY + (SYN_OH - 12) / 2, t, C_TEXT);
            ui_panel(s, x + 42, SYN_OY, SYN_BW - 42, SYN_OH);
            uint8_t one[SP_COUNT];
            memcpy(one, c->prm, SP_COUNT);
            if (o) one[SP_OSC1] = c->prm[SP_OSC2];
            one[SP_MIX] = 0;
            osc_scope(s, x + 44, SYN_OY + 3, SYN_BW - 46, SYN_OH - 6, one, HEXC(0x9CC7DA));
        }
        ui_deck(s, SYN_KY1);
        ui_deck(s, SYN_KY2);
        int ex = COL_X + 2 * (SYN_BW + 3), ew = COL_X + COL_W - ex;
        ui_panel(s, ex, SYN_OY, ew, SYN_OH);
        env_shape(s, ex + 3, SYN_OY + 3, ew - 6, SYN_OH - 6, c->prm, HEXC(0x9CC7DA));
    } else if (c->type == CH_DRAW) {
        for (int i = 0; i < 6; i++) ui_button(s, 4 + i * 41, BAR_Y, 40, 16, k_shape[i], 0);
        draw_canvas(a, s);
    } else if (c->type == CH_ROMPLER) {
        preset_bar(a, s);
        ui_panel(s, COL_X, BAR_Y + BAR_H + GAP, COL_W, KROW_Y - 3 - (BAR_Y + BAR_H + GAP));
        ui_wave(s, COL_X + 2, BAR_Y + BAR_H + GAP + 2, COL_W - 4, KROW_Y - 7 - (BAR_Y + BAR_H + GAP), audio_wave(a->sel), HEXC(0x9CE0A0));
    } else {
        int slicer = c->type == CH_SLICER;
        ui_button(s, 4, BAR_Y, 70, BAR_H, "Load sample", 0);
#ifdef DSFL_PSP
        ui_button(s, 76, BAR_Y, 44, BAR_H, "Detect", audio_sample_known(a->sel) != NULL);
#endif
        {
            uint32_t fr0 = audio_frames(a->sel), rt0 = audio_sample_rate(a->sel);
            char ln[24] = "";
            if (fr0 && rt0) {
                uint32_t ms = (uint32_t)((uint64_t)fr0 * 1000 / rt0);
                if (c->srcBpm && c->type != CH_SLICER) ms = ms * c->srcBpm / (a->proj.bpm ? a->proj.bpm : 140);
                snprintf(ln, sizeof(ln), "%lu.%02lus  %luk", (unsigned long)(ms / 1000), (unsigned long)(ms % 1000 / 10),
                        (unsigned long)(rt0 / 1000));
            }
            int lw = ln[0] ? gfx_text_w(F_SMALL, ln) + 8 : 0;
            char lb[48];
            snprintf(lb, sizeof(lb), "%s", audio_label(a->sel));
            char *dot = strrchr(lb, '.');
            if (dot && dot != lb && (!strcasecmp(dot, ".wav") || !strcasecmp(dot, ".flac") || !strcasecmp(dot, ".aif"))) *dot = 0;
            gfx_text_fit(s, F_SMALL, NAME_X, BAR_Y + 1, 252 - NAME_X - lw, lb, C_TEXT);
            if (ln[0]) gfx_text_r(s, F_SMALL, 252, BAR_Y + 1, ln, C_TEXT_DIM);
        }
        wave_strip(a, s);
        static const char *k_chop[5] = { "Auto", "4", "8", "16", "Off" };
        static const int k_cx[6] = { 30, 62, 86, 110, 136, 166 };
        gfx_text(s, F_SMALL, 4, CHOP_Y + 1, "CHOP", C_TEXT_DIM);
        for (int i = 0; i < 5; i++) ui_button(s, k_cx[i], CHOP_Y, k_cx[i + 1] - k_cx[i] - 2, 13, k_chop[i], 0);
        if (!slicer) gfx_blend(s, k_cx[4], CHOP_Y, 28, 13, C_WIN, 9);
        if (slicer) {
            snprintf(t, sizeof(t), "%d SLICES", c->nSlices);
            gfx_text(s, F_BODY, 172, CHOP_Y, t, C_ACCENT);
            gfx_text(s, F_SMALL, 172, CHOP_Y + 16, "Slide = hear slices", C_TEXT_DIM);
            gfx_text(s, F_SMALL, 172, CHOP_Y + 28, "Drag line = move", C_TEXT_DIM);
            gfx_text(s, F_SMALL, 172, CHOP_Y + 40, "Keys C5 up and", C_TEXT_DIM);
            gfx_text(s, F_SMALL, 172, CHOP_Y + 52, "drum pads play", C_TEXT_DIM);
        } else {
            int sync = c->srcBpm != 0;
            gfx_text(s, F_SMALL, 168, BAR_Y + 66, "TEMPO SYNC", C_TEXT_DIM);
            ui_button(s, 168, BAR_Y + 79, 84, 16, sync ? "ON - fits tempo" : "OFF", sync);
            gfx_text(s, F_SMALL, 168, BAR_Y + 96, "LOOP BPM", C_TEXT_DIM);
            ui_button(s, 168, BAR_Y + 109, 16, 16, NULL, 0);
            gfx_tri(s, 173, BAR_Y + 113, 4, 7, 1, C_TEXT);
            gfx_round(s, 186, BAR_Y + 109, 48, 15, C_BORDER);
            gfx_fill(s, 187, BAR_Y + 110, 46, 13, C_LCD_BG);
            snprintf(t, sizeof(t), "%d", c->srcBpm ? c->srcBpm : audio_sample_bpm(a->sel, audio_label(a->sel), a->proj.bpm));
            gfx_text_c(s, F_BODY, 187, 46, BAR_Y + 110, t, sync ? C_ACCENT : C_TEXT_DIM);
            ui_button(s, 236, BAR_Y + 109, 16, 16, NULL, 0);
            gfx_tri(s, 242, BAR_Y + 113, 4, 7, 0, C_TEXT);
        }
    }
    draw_ctls(a, s);
}

int plugin_touch(App *a, Input *in)
{
    Channel *c = cur(a);
    int x = in->tx, y = in->ty;
    if (c->type == CH_SLICER && a->chopSel > 0 && a->chopSel < c->nSlices) {
        uint32_t fr = audio_slice_frames(a->sel);
        if (in->touching && fr) {
            int k = a->chopSel;
            int64_t pos = (int64_t)(x - WV_X) * fr / WV_W;
            uint32_t lo = c->slice[k - 1] + 256, hi = k + 1 < c->nSlices ? c->slice[k + 1] - 256 : fr - 256;
            if (pos < lo) pos = lo;
            if (pos > hi) pos = hi;
            if (c->slice[k] != (uint32_t)pos) {
                c->slice[k] = (uint32_t)pos;
                a->waveDirty = 1;
            }
            return 1;
        }
        if (in->tup) {
            audio_slicer_refresh(a->sel);
            audio_trigger(a->sel, a->chopSel);
            a->chopSel = -1;
            ui_mark_all(a);
            return 1;
        }
    }
    if (c->type == CH_SLICER && a->chopHear >= 0) {
        if (in->tup) {
            a->chopHear = -1;
            a->waveDirty = 1;
            return 1;
        }
        if (in->touching && !in->tdown) {
            uint32_t fr = audio_slice_frames(a->sel);
            if (fr) {
                uint32_t pos = (uint32_t)((uint64_t)(x < WV_X ? 0 : x > WV_X + WV_W - 1 ? WV_W - 1 : x - WV_X) * fr / WV_W);
                int i = 0;
                while (i + 1 < c->nSlices && pos >= c->slice[i + 1]) i++;
                if (i != a->chopHear) {
                    a->chopHear = i;
                    audio_trigger(a->sel, i);
                    a->waveDirty = 1;
                }
            }
            return 1;
        }
    }
    if (c->type == CH_DRAW && a->drawing) {
        if (in->touching) {
            int i = (x - CV_X - 2) * DRAW_N / (CV_W - 4), amp = CV_H / 2 - 3;
            int v = (CV_Y + CV_H / 2 - y) * 127 / amp;
            i = i < 0 ? 0 : i >= DRAW_N ? DRAW_N - 1 : i;
            v = v < -127 ? -127 : v > 127 ? 127 : v;
            int8_t *w = instr_draw_wave(c);
            int i0 = a->drawIdx < 0 ? i : a->drawIdx, v0 = a->drawIdx < 0 ? v : a->drawVal;
            int lo = i0 < i ? i0 : i, hi = i0 < i ? i : i0;
            for (int k = lo; k <= hi; k++) w[k] = (int8_t)(hi == lo ? v : v0 + (v - v0) * (k - i0) / (i - i0));
            a->drawIdx = i;
            a->drawVal = v;
            a->drawDirty = 1;
            draw_canvas(a, &g_bot);
            ui_rows(&g_bot, CV_Y, CV_Y + CV_H);
            if ((a->frameNo & 7) == 0) {
                audio_draw_update(a->sel);
                a->drawDirty = 0;
                a->dirtyTop = 1;
            }
            return 1;
        }
        if (in->tup) {
            a->drawing = 0;
            if (a->drawDirty) {
                audio_draw_update(a->sel);
                a->drawDirty = 0;
            }
            if (!a->tr.playing) audio_hold(a->sel, 0, 0, 0);
            ui_mark_all(a);
            return 1;
        }
        return 1;
    }
    if (!in->tdown) return 0;
    if (y >= PY0 && y < PY0 + HDR_H) {
        if (x >= GW - 22) {
            a->plugOpen = 0;
            a->tweak = 0;
            ui_mark_all(a);
        }
        return 1;
    }
    if (c->type != CH_SAMPLER && c->type != CH_SLICER && c->type != CH_DRAW && y >= BAR_Y && y < BAR_Y + BAR_H) {
        int pr;
        ParamInfo pi;
        param_info(a, P_PRESET, &pi);
        (void)pr;
        if (x < COL_X + PB_W + 2) ui_dd_open(a, DD_PRESET, COL_X, BAR_Y + BAR_H, PB_W);
        else ui_preset_step(a, x < COL_X + PB_W + 23 ? -1 : 1);
        return 1;
    }
    if (c->type == CH_DRAW) {
        if (y >= BAR_Y && y < BAR_Y + 16 && x >= 4) {
            int i = (x - 4) / 41;
            if (i < 6) {
                instr_draw_shape(c, i == 4 ? 4 : i == 5 ? 5 : i);
                audio_draw_update(a->sel);
                if (!a->tr.playing) audio_trigger(a->sel, 0);
                ui_mark_all(a);
            }
            return 1;
        }
        if (y >= CV_Y && y < CV_Y + CV_H) {
            a->drawing = 1;
            a->drawIdx = -1;
            if (!a->tr.playing) audio_hold(a->sel, 0, 100, 1);
            Input in2 = *in;
            in2.tdown = 0;
            in2.touching = 1;
            return plugin_touch(a, &in2);
        }
        return 0;
    }
    if (c->type == CH_SYNTH && y >= SYN_OY && y < SYN_OY + SYN_OH) {
        for (int o = 0; o < 2; o++) {
            int bx = COL_X + o * (SYN_BW + 3);
            if (x >= bx && x < bx + SYN_BW) {
                int k = o ? SP_OSC2 : SP_OSC1;
                c->prm[k] = (uint8_t)((c->prm[k] + 1) % 5);
                ui_mark_all(a);
                return 1;
            }
        }
        return 0;
    }
    if (c->type == CH_SAMPLER || c->type == CH_SLICER) {
        if (y >= CHOP_Y && y < CHOP_Y + 13 && x >= 30 && x < 166) {
            static const int k_cx[6] = { 30, 62, 86, 110, 136, 166 }, mode[5] = { 0, 4, 8, 16, -1 };
            int i = 0;
            while (i < 4 && x >= k_cx[i + 1]) i++;
            if (mode[i] < 0) {
                if (c->type == CH_SLICER) {
                    audio_slicer_off(a->sel);
                    app_status(a, "Back to a plain sampler");
                }
            } else {
                int n = audio_slicer_make(a->sel, mode[i]);
                char m[40];
                if (n) snprintf(m, sizeof(m), "Chopped into %d slices", n);
                else snprintf(m, sizeof(m), "Load a sample first");
                app_status(a, m);
                if (n) audio_trigger(a->sel, 0);
            }
            a->chopSel = -1;
            ui_mark_all(a);
            return 1;
        }
        if (c->type == CH_SLICER && y >= WV_Y - 2 && y < WV_Y + WV_H + 2) {
            uint32_t fr = audio_slice_frames(a->sel);
            if (!fr) return 1;
            a->chopSel = -1;
            for (int i = 1; i < c->nSlices; i++) {
                int lx = WV_X + (int)((uint64_t)c->slice[i] * WV_W / fr);
                if (x >= lx - 5 && x <= lx + 5) {
                    a->chopSel = i;
                    break;
                }
            }
            if (a->chopSel < 0) {
                uint32_t pos = (uint32_t)((uint64_t)(x < WV_X ? 0 : x - WV_X) * fr / WV_W);
                int i = 0;
                while (i + 1 < c->nSlices && pos >= c->slice[i + 1]) i++;
                audio_trigger(a->sel, i);
                a->chopHear = i;
            }
            a->waveDirty = 1;
            return 1;
        }
#ifdef DSFL_PSP
        if (y >= BAR_Y && y < BAR_Y + BAR_H && x >= 76 && x < 120) { /* Detect */
            const SampleInfo *in = audio_sample_detect(a->sel);
            if (!in) {
                app_status(a, "Load a sample first");
                return 1;
            }
            if (c->type == CH_SAMPLER && c->srcBpm) { /* tempo sync on: follow what was found */
                int bpm = audio_sample_bpm(a->sel, audio_label(a->sel), a->proj.bpm);
                app_lock();
                c->srcBpm = (uint16_t)bpm;
                app_unlock();
            }
            char m[48], h[40];
            heard_text(a, in, h, sizeof(h));
            snprintf(m, sizeof(m), "Detected: %s", h);
            app_status(a, m);
            ui_mark_all(a);
            return 1;
        }
#endif
        if (y >= BAR_Y && y < BAR_Y + BAR_H && x < 76) {
            a->plugOpen = 0;
            a->tweak = 0;
            a->brTarget = 0;
            act_set_view(a, VIEW_BROWSER);
            return 1;
        }
        if (c->type == CH_SLICER) return 0;
        if (x >= 166 && y >= BAR_Y + 78 && y < BAR_Y + 95) {
            uint32_t fr = audio_frames(a->sel), rate = audio_sample_rate(a->sel);
            int bpm = c->srcBpm ? 0 : audio_sample_bpm(a->sel, audio_label(a->sel), a->proj.bpm);
            app_lock();
            c->srcBpm = (uint16_t)bpm;
            app_unlock();
            if (!c->srcBpm && !(fr && rate)) app_status(a, "Load a loop first");
            ui_mark_all(a);
            return 1;
        }
        if (y >= BAR_Y + 108 && y < BAR_Y + 125 && x >= 166) {
            int d = x < 186 ? -1 : x >= 236 ? 1 : 0;
            if (d && c->srcBpm) {
                app_lock();
                c->srcBpm = (uint16_t)(c->srcBpm + d < 40 ? 40 : c->srcBpm + d > 300 ? 300 : c->srcBpm + d);
                app_unlock();
                ui_mark_all(a);
            }
            return 1;
        }
    }
    return 0;
}
