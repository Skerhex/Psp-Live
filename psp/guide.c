/* The guide: pictures of this version with numbered marks, and every PSP control. */
#include <stdio.h>
#include <math.h>
#include <string.h>

#include "gfx.h"
#include "guide.h"
#ifdef HITEXT
#include "guide_shots_hi.h"
#else
#include "guide_shots.h"
#endif
#include "plat.h"
#include "skin.h"
#include "theme.h"

/* The guide is drawn here, on its own canvas, in its own colours and the plain smooth fonts: on the Vita at the real 960x544
   (the pictures are made for it), on the PSP at 480x272. Everything below is measured in PSP pixels ("units"). */
#ifdef HITEXT
#define GK 2
#else
#define GK 1
#endif
#define CW (SCR_W * GK)
#define CH (SCR_H * GK)
#define PIC_X 6 /* the picture of a page: three quarters of the screen, with the names beside it */
#define PIC_Y 25
#define PIC_W 360
#define PIC_H 204
#define BAR 20
#define C_BG HEXC(0x23272E)
#define C_BAR HEXC(0x14171B)
#define C_ROW HEXC(0x2B3038)
#define C_PILL HEXC(0x353B45)
#define TXT HEXC(0xF2F4F7)
#define DIM HEXC(0x9AA3AF)
#define ORG HEXC(0xE0662A)

/* a button's symbol inside a line of text */
#define BX "\001" /* Cross */
#define BO "\002" /* Circle */
#define BT "\003" /* Triangle */
#define BS "\004" /* Square */
#define LR "\006" /* left and right arrows */
#define UD "\007" /* up and down arrows */

typedef struct {
    const char *what, *press;
} Row;
typedef struct {
    short x, y; /* on the 480x272 screen the picture was taken from */
    const char *name;
    short dx, dy; /* where the label goes from there, when the automatic place is not good */
} Mark;
typedef struct {
    int x, y, w, h;
} Box4;
typedef struct {
    const char *title;
    const uint16_t *pal; /* a picture with names, or else a list of rows */
    const uint8_t *rle;
    int len;
    Mark mark[9];
    Row row[11];
} Page;

#define SHOT(n) k_pal_##n, k_rle_##n, (int)sizeof(k_rle_##n)
#define ROWS_ONLY                                                                                                                          \
    0, 0, 0,                                                                                                                               \
    {                                                                                                                                      \
        {                                                                                                                                  \
            0, 0, 0                                                                                                                        \
        }                                                                                                                                  \
    }

static const Page k_pages[GUIDE_PAGES] = {
    { "Buttons: the basics", ROWS_ONLY,
            { { "Move between things", "D-pad (a box lights up)" }, { "Press the lit thing", BX },
                    { "Drag or move", "hold " BX " and use D-pad" }, { "Free pointer", "analog nub, then " BX }, { "Close or delete", BO },
                    { "Hear the chosen sound", BS }, { "Play or stop", "START" }, { "One pattern or whole song", "SELECT  (PAT / SNG)" },
                    { "Tempo and swing (playlist)", BT }, { "Turn the guide page", LR " (L R: change topic)" } } },
    { "Shortcuts 1: hold L or R and press", ROWS_ONLY,
            { { "Undo", "L + " BO }, { "Redo", "R + " BO }, { "Save the project", "L + START" }, { "Open the menu", "L + SELECT" },
                    { "Export to WAV", "L + " BT }, { "Metronome", "R + SELECT" }, { "Visualizer (waves)", "R + START" },
                    { "Next screen", "L + R" } } },
    { "Shortcuts 2: with the D-pad", ROWS_ONLY,
            { { "Turn the chosen knob", "R + " LR }, { "Scroll channels, keys, lists", "R + " UD }, { "Change pattern", BS " + " LR },
                    { "Playlist: pattern to place", BS " + " UD }, { "Notes: finer or wider grid", BS " + " UD },
                    { "Solo a channel", "L + " BX " on its light" } } },

    { "Playlist: what's there", SHOT(playlist),
            { { 34, 27, "Record voice", 105, 50 }, { 215, 64, "The song blocks", 75, 60 }, { 68, 120, "M mute, S solo", 95, 0 },
                    { 61, 131, "REC: arm the track", 100, 26 }, { 79, 131, "Track colour", 100, 50 }, { 190, 41, "Numbers: bars", 160, 51 },
                    { 155, 223, "Tempo and swing" }, { 470, 107, "+ track, arrows", -72, 62 } },
            { { 0, 0 } } },
    { "Playlist: how to", ROWS_ONLY,
            { { "Place the pattern", BX " on an empty spot" }, { "Open a block", BX " twice on the block" },
                    { "Delete a block", BO " on the block" }, { "Move a block", "hold " BX " and use D-pad" },
                    { "Stretch a block", BX " on right edge, drag" }, { "Duplicate a block", "R + " BX " on the block" },
                    { "More bars or tracks", BX " on the orange arrows" }, { "Start from a point", BX " on the top numbers" },
                    { "Loop a section", "R + " BX " on numbers, drag" }, { "Remove the loop", "L + " BX " on the numbers" },
                    { "Add or remove a track", BX " on + or - at the right" } } },

    { "Playlist: the track buttons", ROWS_ONLY,
            { { "Mute a track", "M  (L + M: mute all the others)" }, { "Hear only one track", "S (solo)" },
                    { "Record onto a track", "REC square, then REC on top" }, { "Change the track colour", "colour square: next colour" },
                    { "Colour: go back one", "L + colour square" }, { "Same colour everywhere", "playlist, Live and mixer" },
                    { "Track name", "tap it to mute too" }, { "Colour in the mixer", "tap the name tag of the strip" },
                    { "PS Vita: move around", "drag a finger on an empty spot" }, { "PS Vita: place a block", "just tap the empty spot" },
                    { "PS Vita: move a block", "drag the block itself" } } },

    { "Rack: what's there", SHOT(rack),
            { { 152, 53, "The rhythm steps", 63, 22 }, { 100, 53, "Channel name", 0, 46 }, { 283, 29, "Change the sound", 12, 79 },
                    { 335, 29, "Remove channel", 65, 32 }, { 142, 178, "New instrument", 88, 0 }, { 22, 53, "Light and volume", 68, 88 } },
            { { 0, 0 } } },
    { "Rack: how to", ROWS_ONLY,
            { { "Add or remove a hit", BX " on a square" }, { "Repeated hit (roll)", "R + " BX " on the square" },
                    { "Pitch and force of a hit", "hold " BX " on the square" }, { "See how hard hits are", "hold L" },
                    { "Write notes", BX " twice on the name" }, { "More channel options", "hold " BX " on the name" },
                    { "Change the sound", "pick channel, then Sample" }, { "Add an instrument", "+ Add, at the bottom" },
                    { "Remove from this pattern only", BO " twice, or Remove" }, { "Empty the channel", "L + " BS },
                    { "Mute a channel", BX " on its light" } } },

    { "Notes (piano roll): what's there", SHOT(piano),
            { { 93, 108, "The notes" }, { 28, 29, "Grid" }, { 68, 29, "Musical scale" }, { 424, 29, "Tools" }, { 10, 122, "Keyboard" },
                    { 238, 223, "Length and force" } },
            { { 0, 0 } } },
    { "Notes (piano roll): how to", ROWS_ONLY,
            { { "Place a note", BX " on an empty spot" }, { "Remove a note", BX " on the note" },
                    { "Move a note", "hold " BX " and use D-pad" }, { "Sliding note (slide)", "R + " BX " empty spot" },
                    { "Change tool", BO " (Draw Slide Sel Del)" }, { "Finer or wider grid", BS " + " UD },
                    { "Octave up or down", "R + " UD }, { "Copy the notes", "L + " BS }, { "Paste the notes", "R + " BS },
                    { "Hear the sound", BS } } },

    { "Pads: what's there", SHOT(pads),
            { { 60, 175, "Pads to play" }, { 62, 29, "Drums, chords, XY", 18, 55 }, { 142, 29, "Record", 73, 55 },
                    { 207, 29, "RPT: repeat", 133, 30 } },
            { { 0, 0 } } },
    { "Pads: how to", ROWS_ONLY,
            { { "Play a pad", BX " on the pad" }, { "Play louder", "press the pad higher up" }, { "Pad 1, 2, 3, 4", "R + D-pad" },
                    { "Pad 5, 6, 7", BS "   " BT "   " BO }, { "Record what you play", "REC, then START" },
                    { "Repeat while holding", "turn on RPT" } } },

    { "Mixer: what's there", SHOT(mixer),
            { { 103, 110, "Track volume" }, { 115, 47, "Name tag: colour", 100, 60 }, { 71, 189, "Light: mute" },
                    { 83, 176, "EQ, echo, reverb" }, { 156, 223, "Knobs" }, { 425, 30, "Add a track", -40, 40 },
                    { 470, 30, "Other tracks", -36, 80 } },
            { { 0, 0 } } },
    { "Mixer: how to", ROWS_ONLY,
            { { "Volume up or down", "hold " BX " on fader, D-pad" }, { "Change channel", "R + " UD },
                    { "Mute a channel", BX " on its light" }, { "Solo it", "L + " BX " on its light" }, { "Pick a knob", BT },
                    { "Turn the knob", "R + " LR }, { "Distortion and compressor", "Mstr channel, low knobs" },
                    { "Add a track (16 in all)", BX " on +Track" }, { "See other tracks", "arrows in the top corners" },
                    { "Track colour", BX " on the colour name tag" }, { "Which colour next", "each tap: next (L: back)" } } },

    { "Sounds and kits: what's there", SHOT(browser),
            { { 160, 73, "Sound list", 170, 57 }, { 172, 30, "Sounds or kits", 118, 30 }, { 226, 30, "Target channel", 179, 57 },
                    { 262, 186, "Load the whole kit", 128, 42 }, { 42, 186, "Try the kit", 183, 42 } },
            { { 0, 0 } } },
    { "Sounds and kits: how to", ROWS_ONLY,
            { { "Hear a sound", BX " (or " BS ")" }, { "Load it into the channel", BX " again, or " BO }, { "Scroll the list", "R + " UD },
                    { "Change a rack sound", "in the Rack press Sample" }, { "Your sounds (WAV files)", "data/samples folder" },
                    { "Your kits (folders)", "data/kits folder" }, { "Kits made for PSP-Live", "Boom Bap Dust" }, { "", "Cold Plugs" },
                    { "", "Trap Nights" } } },

    { "Voice: what's there", SHOT(voice),
            { { 112, 47, "On / off", -60, 0 }, { 112, 95, "Settings", -60, 0 }, { 160, 140, "Start recording", -80, 0 },
                    { 468, 46, "Close", -28, 39 } },
            { { 0, 0 } } },
    { "Voice: how to", ROWS_ONLY,
            { { "What you need", "headset with mic (PSP-3000)" }, { "Hear yourself, tuned", "headphones, Monitor On" },
                    { "Make the voice channel", "Rack: + Add, then Voice" }, { "Choose autotune", "No or Yes" },
                    { "Adjust autotune", BX " on the < > arrows" }, { "Start", "RECORD" }, { "Stop", "REC or START" },
                    { "Record again", "REC in the playlist" }, { "Voice early or late", "Timing < >" },
                    { "Close the window", BO " or X" } } },

    { "Menu: what's there", SHOT(menu),
            { { 150, 29, "File: save and open", -94, 3 }, { 193, 29, "Look: colours", 232, -12 }, { 168, 54, "What to export", -112, 21 },
                    { 132, 82, "WAV: one file", -76, 28 }, { 132, 126, "Stems: one per channel", -60, 19 }, { 431, 250, "MENU button" } },
            { { 0, 0 } } },
    { "Menu: how to", ROWS_ONLY,
            { { "Open the menu", "MENU button at the bottom" }, { "Close it", BO }, { "Save or open", "File tab" },
                    { "Change colours", "Look tab: Better, Dark, Candy..." }, { "Audio and metronome", "Setup tab" },
                    { "Export the song", "Export tab" }, { "Where files go", "PSP/GAME/PSP-Live/data/exports" },
                    { "Get them on a computer", "connect the PSP by USB" } } },

    { "Live view: what's there", SHOT(live),
            { { 397, 263, "LIVE button", -120, 0 }, { 28, 55, "A clip: tap to launch", 70, 38 }, { 462, 55, "Scene: a whole row", -60, 40 },
                    { 460, 152, "Stop all", -50, -20 }, { 75, 29, "Launch timing", 70, 40 }, { 140, 170, "Settings of the clip", 60, -34 },
                    { 218, 212, "Hold: effects", -150, 24 } },
            { { 0, 0 } } },
    { "Live view: how to", ROWS_ONLY,
            { { "Open or close the Live view", "LIVE button, next to MENU" }, { "Launch a clip", BX " on the slot" },
                    { "Launch a whole row", BX " on the scene number" }, { "Stop everything", "Stop all, or Stop" },
                    { "Move a clip", "hold " BX " on it, then D-pad" }, { "Copy a clip", "Copy, then Paste on another slot" },
                    { "Start on the beat", "Launch: Global or a bar count" }, { "Open this guide", "? button" },
                    { "Syrum (the synth)", "D-pad jumps between controls" }, { "Turn the page in Syrum", BT ", L, R or PARAMETERS" },
                    { "Leave Syrum", BS " or EXIT" } } },

    { "Live effects (hold a button)", ROWS_ONLY,
            { { "How they work", "hold the button: it plays" }, { "REP 1/4, 1/8, 1/16", "repeats the last beat piece" },
                    { "REVERSE", "plays the last piece backwards" }, { "SLOW / FAST", "half or double speed" },
                    { "LPF", "sound closes up, muffled" }, { "HPF", "sound thins out" }, { "CRUSH", "crunchy, low quality" },
                    { "DIST", "loud and dirty" }, { "DELAY", "echoes (they ring on after)" }, { "REVERB", "big room (rings on after)" },
                    { "On the exported WAV", "not recorded (live only)" } } },
};

#ifdef HITEXT
static uint16_t s_cv[CW * CH];
#else
static uint16_t *s_cv;
#endif

static inline void blend(int x, int y, Col c, int a)
{
    if ((unsigned)x >= (unsigned)CW || (unsigned)y >= (unsigned)CH || a <= 0) return;
    uint16_t *d = &s_cv[y * CW + x];
    if (a >= 255) {
        *d = c;
        return;
    }
    int dr = *d & 31, dg = (*d >> 5) & 31, db = (*d >> 10) & 31, cr = c & 31, cg = (c >> 5) & 31, cb = (c >> 10) & 31;
    *d = (uint16_t)(0x8000 | ((dr * (255 - a) + cr * a + 127) / 255) | (((dg * (255 - a) + cg * a + 127) / 255) << 5) |
                    (((db * (255 - a) + cb * a + 127) / 255) << 10));
}

/* shapes with exact soft edges: d is the signed distance (in real pixels) of a point from the shape's edge */
enum { SH_RRECT, SH_DISC, SH_RING, SH_CAP, SH_TRI };
static float sdist(int kind, const float *q, float x, float y)
{
    switch (kind) {
    case SH_RRECT: {
        float dx = fabsf(x - q[0]) - (q[2] - q[4]), dy = fabsf(y - q[1]) - (q[3] - q[4]);
        float ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0, in = dx > dy ? dx : dy;
        return sqrtf(ox * ox + oy * oy) + (in < 0 ? in : 0) - q[4];
    }
    case SH_DISC: return sqrtf((x - q[0]) * (x - q[0]) + (y - q[1]) * (y - q[1])) - q[2];
    case SH_RING: return fabsf(sqrtf((x - q[0]) * (x - q[0]) + (y - q[1]) * (y - q[1])) - q[2]) - q[3];
    case SH_CAP: {
        float dx = q[2] - q[0], dy = q[3] - q[1], l2 = dx * dx + dy * dy, px = x - q[0], py = y - q[1];
        float t = l2 > 0 ? (px * dx + py * dy) / l2 : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        float ex = px - t * dx, ey = py - t * dy;
        return sqrtf(ex * ex + ey * ey) - q[4];
    }
    default: { /* a triangle, corners in order */
        float best = -1e9f, area = (q[2] - q[0]) * (q[5] - q[1]) - (q[3] - q[1]) * (q[4] - q[0]), sg = area < 0 ? -1.f : 1.f;
        for (int i = 0; i < 3; i++) {
            float ax = q[2 * i], ay = q[2 * i + 1], bx = q[2 * ((i + 1) % 3)], by = q[2 * ((i + 1) % 3) + 1];
            float ex = bx - ax, ey = by - ay, l = sqrtf(ex * ex + ey * ey);
            float d = sg * ((x - ax) * ey - (y - ay) * ex) / (l > 0 ? l : 1);
            if (d > best) best = d;
        }
        return best;
    }
    }
}

static void shape(int kind, float x0, float y0, float x1, float y1, const float *u, int n, Col c, int alpha)
{
    float q[8];
    for (int i = 0; i < n; i++) q[i] = u[i] * GK;
    int bx0 = (int)(x0 * GK) - 1, by0 = (int)(y0 * GK) - 1, bx1 = (int)(x1 * GK) + 2, by1 = (int)(y1 * GK) + 2;
    for (int y = by0; y < by1; y++)
        for (int x = bx0; x < bx1; x++) {
            float d = sdist(kind, q, x + 0.5f, y + 0.5f), cv = 0.5f - d;
            if (cv <= 0) continue;
            blend(x, y, c, (int)((cv >= 1 ? 1.f : cv) * alpha));
        }
}

static void rrect(float x, float y, float w, float h, float r, Col c)
{
    float q[5] = { x + w / 2, y + h / 2, w / 2, h / 2, r };
    shape(SH_RRECT, x, y, x + w, y + h, q, 5, c, 255);
}
static void disc(float cx, float cy, float r, Col c)
{
    float q[3] = { cx, cy, r };
    shape(SH_DISC, cx - r, cy - r, cx + r, cy + r, q, 3, c, 255);
}
static void ring(float cx, float cy, float r, float hw, Col c)
{
    float q[4] = { cx, cy, r, hw };
    shape(SH_RING, cx - r - hw, cy - r - hw, cx + r + hw, cy + r + hw, q, 4, c, 255);
}
static void cap(float x0, float y0, float x1, float y1, float hw, Col c, int alpha)
{
    float q[5] = { x0, y0, x1, y1, hw };
    shape(SH_CAP, (x0 < x1 ? x0 : x1) - hw, (y0 < y1 ? y0 : y1) - hw, (x0 > x1 ? x0 : x1) + hw, (y0 > y1 ? y0 : y1) + hw, q, 5, c, alpha);
}
static void tri(float ax, float ay, float bx, float by, float cx, float cy, Col c)
{
    float q[6] = { ax, ay, bx, by, cx, cy };
    float x0 = fminf(ax, fminf(bx, cx)), x1 = fmaxf(ax, fmaxf(bx, cx)), y0 = fminf(ay, fminf(by, cy)), y1 = fmaxf(ay, fmaxf(by, cy));
    shape(SH_TRI, x0, y0, x1, y1, q, 6, c, 255);
}
static void fillr(int x, int y, int w, int h, Col c)
{
    for (int j = y * GK; j < (y + h) * GK; j++)
        for (int i = x * GK; i < (x + w) * GK; i++) blend(i, j, c, 255);
}

/* fonts: 0 small, 1 body, 2 title. Heights in units: 12, 13, 17 */
static const int k_fh[3] = { 12, 13, 17 };
static int tw(int which, const char *t) { return (gfx_font_w(gfx_font_std(which, GK == 2), t) + GK - 1) / GK; }
static void tput(int which, int x, int y, const char *t, Col c)
{
    gfx_font_put(s_cv, CW, CH, gfx_font_std(which, GK == 2), x * GK, y * GK, t, c);
}

/* a PSP button, always in its own colours */
static void button(float cx, float cy, float r, int which)
{
    disc(cx, cy, r, HEXC(0x5A626E));
    disc(cx, cy, r - 0.7f, HEXC(0x0C0E10));
    float k = r * 0.42f, w = r * 0.13f;
    if (which == 1) {
        Col c = HEXC(0x9CC4FF);
        cap(cx - k, cy - k, cx + k, cy + k, w, c, 255);
        cap(cx - k, cy + k, cx + k, cy - k, w, c, 255);
    } else if (which == 2) ring(cx, cy, r * 0.5f, w, HEXC(0xFF8080));
    else if (which == 3) {
        Col c = HEXC(0x6FF0A8);
        float a = r * 0.55f;
        cap(cx, cy - a, cx - a, cy + a * 0.7f, w, c, 255);
        cap(cx, cy - a, cx + a, cy + a * 0.7f, w, c, 255);
        cap(cx - a, cy + a * 0.7f, cx + a, cy + a * 0.7f, w, c, 255);
    } else {
        Col c = HEXC(0xFFA0E0);
        float a = r * 0.45f;
        cap(cx - a, cy - a, cx + a, cy - a, w, c, 255);
        cap(cx - a, cy + a, cx + a, cy + a, w, c, 255);
        cap(cx - a, cy - a, cx - a, cy + a, w, c, 255);
        cap(cx + a, cy - a, cx + a, cy + a, w, c, 255);
    }
}

/* text with button symbols in it; returns where it ended */
static int text(int which, int x, int y, const char *t, Col c)
{
    char run[96];
    int n = 0, fh = k_fh[which];
    float cy = y + fh * 0.56f, r = fh * 0.45f;
    for (;; t++) {
        if ((unsigned char)*t > 7) {
            if (n < (int)sizeof(run) - 1) run[n++] = *t;
            continue;
        }
        if (n) {
            run[n] = 0;
            tput(which, x, y, run, c);
            x += tw(which, run);
            n = 0;
        }
        if (!*t) return x;
        if (*t == 6 || *t == 7) {
            float a = r * 0.9f;
            if (*t == 6) {
                tri(x + 1, cy, x + 1 + a, cy - a, x + 1 + a, cy + a, c);
                tri(x + 3 + 2 * a, cy - a, x + 3 + 2 * a, cy + a, x + 3 + 3 * a, cy, c);
                x += (int)(4 + 3 * a) + 3;
            } else {
                tri(x + 1 + a, cy - a * 1.2f, x + 1, cy + a * 0.4f, x + 1 + 2 * a, cy + a * 0.4f, c);
                tri(x + 3 + 3 * a, cy - a * 0.4f, x + 3 + 5 * a, cy - a * 0.4f, x + 3 + 4 * a, cy + a * 1.2f, c);
                x += (int)(4 + 5 * a) + 3;
            }
        } else {
            button(x + 1 + r, cy, r, *t);
            x += (int)(2 * r) + 4;
        }
    }
}

static int text_w(int which, const char *t)
{
    int x = 0, fh = k_fh[which];
    float r = fh * 0.45f;
    char run[96];
    int n = 0;
    for (;; t++) {
        if ((unsigned char)*t > 7) {
            if (n < (int)sizeof(run) - 1) run[n++] = *t;
            continue;
        }
        run[n] = 0;
        x += tw(which, run);
        n = 0;
        if (!*t) return x;
        x += *t == 6 ? (int)(4 + 3 * r * 0.9f) + 3 : *t == 7 ? (int)(4 + 5 * r * 0.9f) + 3 : (int)(2 * r) + 4;
    }
}

static void decode(const Page *p)
{
    int x = 0, y = 0, w = PIC_W * GK, h = PIC_H * GK;
    for (int i = 0; i + 1 < p->len; i += 2) {
        uint16_t c = p->pal[p->rle[i + 1]];
        for (int k = p->rle[i]; k > 0 && y < h; k--) {
            s_cv[(PIC_Y * GK + y) * CW + PIC_X * GK + x] = c;
            if (++x == w) {
                x = 0;
                y++;
            }
        }
    }
}

/* how much is going on in a square of the picture: the number names should not cover writing */
static int busy(float cx, float cy, float r)
{
    int x0 = (int)((cx - r) * GK), x1 = (int)((cx + r) * GK), y0 = (int)((cy - r) * GK), y1 = (int)((cy + r) * GK), n = 0;
    if (x0 < 0 || y0 < 0 || x1 >= CW || y1 >= CH) return 1 << 20;
    uint16_t ref = s_cv[y0 * CW + x0];
    for (int y = y0; y < y1; y += 1)
        for (int x = x0; x < x1; x += 1) n += s_cv[y * CW + x] != ref;
    return n;
}

typedef struct {
    float x, y;
} Pt;

/* the legend text of a mark, broken into at most 3 lines of width w */
static int wrap(int which, const char *t, int w, char out[3][48])
{
    int n = 0;
    out[0][0] = 0;
    char word[48];
    while (*t) {
        int k = 0;
        while (*t && *t != ' ' && k < 47) word[k++] = *t++;
        word[k] = 0;
        while (*t == ' ') t++;
        char tryl[96];
        snprintf(tryl, sizeof(tryl), "%s%s%s", out[n], out[n][0] ? " " : "", word);
        if (tw(which, tryl) <= w || !out[n][0]) snprintf(out[n], 48, "%s", tryl);
        else if (n < 2) {
            n++;
            snprintf(out[n], 48, "%s", word);
        }
    }
    return n + 1;
}

static void numbers(const Page *p)
{
    int count = 0;
    while (count < 9 && p->mark[count].name) count++;
    Pt dot[9], bad[9];
    const float R = 6.0f;
    for (int i = 0; i < count; i++) {
        dot[i].x = PIC_X + p->mark[i].x * 0.75f;
        dot[i].y = PIC_Y + p->mark[i].y * 0.75f;
    }
    for (int i = 0; i < count; i++) {
        static const float dir[8][2] = { { 1, 0 }, { 0.7071f, 0.7071f }, { 0, 1 }, { -0.7071f, 0.7071f }, { -1, 0 }, { -0.7071f, -0.7071f },
            { 0, -1 }, { 0.7071f, -0.7071f } };
        int best = 1 << 30;
        Pt pick = dot[i];
        for (int di = 0; di < 3; di++)
            for (int k = 0; k < 8; k++) {
                float d = di == 0 ? 12.f : di == 1 ? 20.f : 28.f;
                Pt c = { dot[i].x + dir[k][0] * d, dot[i].y + dir[k][1] * d };
                int sc = busy(c.x, c.y, R + 1.5f) * 2 + di * 12;
                if (c.x - R < PIC_X + 1 || c.x + R > PIC_X + PIC_W - 1 || c.y - R < PIC_Y + 1 || c.y + R > PIC_Y + PIC_H - 1) sc += 1 << 18;
                for (int j = 0; j < i; j++) {
                    float dx = c.x - bad[j].x, dy = c.y - bad[j].y, dd = c.x - dot[j].x, de = c.y - dot[j].y;
                    if (dx * dx + dy * dy < (2 * R + 2) * (2 * R + 2) || dd * dd + de * de < (R + 4) * (R + 4)) sc += 1 << 17;
                }
                for (int j = 0; j < count; j++) {
                    float dd = c.x - dot[j].x, de = c.y - dot[j].y;
                    if (j != i && dd * dd + de * de < (R + 3) * (R + 3)) sc += 1 << 17;
                }
                if (sc < best) best = sc, pick = c;
            }
        bad[i] = pick;
    }
    for (int i = 0; i < count; i++) { /* the lines first, then the dots and numbers over them */
        cap(dot[i].x, dot[i].y, bad[i].x, bad[i].y, 1.5f, HEXC(0x14171B), 200);
    }
    for (int i = 0; i < count; i++) cap(dot[i].x, dot[i].y, bad[i].x, bad[i].y, 0.6f, HEXC(0xFFFFFF), 255);
    for (int i = 0; i < count; i++) {
        disc(dot[i].x, dot[i].y, 3.0f, HEXC(0x14171B));
        disc(dot[i].x, dot[i].y, 2.0f, ORG);
        disc(bad[i].x, bad[i].y, R + 1.2f, HEXC(0xFFFFFF));
        disc(bad[i].x, bad[i].y, R, ORG);
        char b[4];
        snprintf(b, sizeof(b), "%d", i + 1);
        tput(0, (int)(bad[i].x - tw(0, b) / 2.0f + 0.5f), (int)(bad[i].y - 6.0f), b, HEXC(0xFFFFFF));
    }
    /* the legend, beside the picture */
    int lx = PIC_X + PIC_W + 10, lw = SCR_W - 6 - lx - 16, which = 1, total = 0;
    char ln[3][48];
    for (int pass = 0; pass < 2; pass++) {
        total = 0;
        for (int i = 0; i < count; i++) total += wrap(which, p->mark[i].name, lw, ln) * (k_fh[which] - 1) + 5;
        if (total <= PIC_H + 2) break;
        which = 0;
    }
    int y = PIC_Y;
    for (int i = 0; i < count; i++) {
        int nl = wrap(which, p->mark[i].name, lw, ln);
        float cy = y + (k_fh[which] - 1) * 0.5f + 1;
        disc(lx + 6, cy + 0.5f, R + 0.9f, HEXC(0xFFFFFF));
        disc(lx + 6, cy + 0.5f, R, ORG);
        char b[4];
        snprintf(b, sizeof(b), "%d", i + 1);
        tput(0, (int)(lx + 6 - tw(0, b) / 2.0f + 0.5f), (int)(cy - 5.5f), b, HEXC(0xFFFFFF));
        for (int l = 0; l < nl; l++) tput(which, lx + 17, y + l * (k_fh[which] - 1), ln[l], TXT);
        y += nl * (k_fh[which] - 1) + 5;
    }
}

static void bars(const Page *p, int page)
{
    char num[16];
    snprintf(num, sizeof(num), "%d / %d", page + 1, GUIDE_PAGES);
    fillr(0, 0, SCR_W, BAR, C_BAR);
    fillr(0, BAR, SCR_W, 1, ORG);
    text(2, 8, 1, p->title, TXT);
    tput(2, SCR_W - 8 - tw(2, num), 1, num, DIM);
    fillr(0, SCR_H - 19, SCR_W, 19, C_BAR);
    fillr(0, SCR_H - 19, SCR_W, 1, HEXC(0x3A414B));
    int x = text(1, 8, SCR_H - 16, LR " or " BX "  page", DIM);
    text(1, x + 16, SCR_H - 16, "L  R  topic", DIM);
    text(1, SCR_W - 8 - text_w(1, BO " close"), SCR_H - 16, BO " close", DIM);
}

void guide_draw(uint16_t *out, int page)
{
#ifndef HITEXT
    s_cv = out;
#endif
    if (page < 0 || page >= GUIDE_PAGES) page = 0;
    const Page *p = &k_pages[page];
    for (int i = 0; i < CW * CH; i++) s_cv[i] = C_BG;
    if (p->pal) {
        decode(p);
        float q[5] = { PIC_X + PIC_W / 2.f, PIC_Y + PIC_H / 2.f, PIC_W / 2.f + 1.2f, PIC_H / 2.f + 1.2f, 1.f };
        (void)q;
        numbers(p);
        /* a thin frame round the picture */
        for (int i = 0; i < 4; i++) {
            int x = PIC_X - 1, y = PIC_Y - 1, w = PIC_W + 2, h = PIC_H + 2;
            if (i == 0) fillr(x, y, w, 1, HEXC(0x4A525E));
            else if (i == 1) fillr(x, y + h - 1, w, 1, HEXC(0x4A525E));
            else if (i == 2) fillr(x, y, 1, h, HEXC(0x4A525E));
            else fillr(x + w - 1, y, 1, h, HEXC(0x4A525E));
        }
    } else {
        for (int i = 0; i < 11 && p->row[i].what; i++) {
            int y = 22 + i * 21;
            rrect(6, (float)y, SCR_W - 12, 19, 4, i & 1 ? C_ROW : C_BG);
            rrect(206, (float)y + 1, SCR_W - 6 - 206 - 1, 17, 4, C_PILL);
            text(2, 12, y + 1, p->row[i].what, TXT);
            text(2, 212, y + 1, p->row[i].press, TXT);
        }
        if (page == 0) text(0, 8, 238, "PSP-Live by @skerhex, from DS-FL by @y2krazy (GPL-3.0)", DIM);
    }
    bars(p, page);
#ifdef HITEXT
    for (int y = 0; y < SCR_H; y++) /* the 480x272 copy: the average of 2x2 */
        for (int x = 0; x < SCR_W; x++) {
            const uint16_t *a = &s_cv[(2 * y) * CW + 2 * x], *b = a + CW;
            int r = (a[0] & 31) + (a[1] & 31) + (b[0] & 31) + (b[1] & 31),
                g = ((a[0] >> 5) & 31) + ((a[1] >> 5) & 31) + ((b[0] >> 5) & 31) + ((b[1] >> 5) & 31),
                bl = ((a[0] >> 10) & 31) + ((a[1] >> 10) & 31) + ((b[0] >> 10) & 31) + ((b[1] >> 10) & 31);
            out[y * SCR_W + x] = (uint16_t)(0x8000 | (r >> 2) | ((g >> 2) << 5) | ((bl >> 2) << 10));
        }
#endif
}

const uint16_t *guide_hi(void)
{
#ifdef HITEXT
    return s_cv;
#else
    return 0;
#endif
}

/* the page after this one, or the first page of the topic before or after */
int guide_step(int page, int dir, int topic)
{
    if (!topic) return (page + GUIDE_PAGES + dir) % GUIDE_PAGES;
    static const uint8_t first[] = { GP_BUTTONS, GP_COMBOS, GP_PLAYLIST, GP_RACK, GP_PIANO, GP_PADS, GP_MIXER, GP_SOUNDS, GP_VOICE, GP_MENU,
        GP_SCREENS };
    const int n = (int)sizeof(first);
    int t = 0;
    while (t + 1 < n && first[t + 1] <= page) t++;
    return first[(t + n + dir) % n];
}
