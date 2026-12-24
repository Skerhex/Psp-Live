#ifndef DSFL_PSP_INPUT_H
#define DSFL_PSP_INPUT_H

#include <stdint.h>

#include "../source/pspscreen.h"

/* the single screen: toolbar, editor, knob strip, dock */
#define BAR_H 22
#define DOCK_TOP 174 /* DOCK_Y of the app */
#define STRIP_TOP 34 /* PANEL_Y of the app */
#define STRIP_H 58
/* Syrum keeps the two DS panels side by side */
#define SYR_H 180
#define SYR_Y 46
#define SPLASH_ROW_Y 218

typedef struct {
    int x, y, w, h;
} Box;

typedef struct {
    uint32_t keys; /* DS KEY_* bits currently held */
    int cx, cy; /* pointer position, PSP pixels */
    int tx, ty; /* stylus position, DS pixels of the screen being touched */
    int upper; /* that screen is the upper one */
    int cursor; /* pointer visible */
    int mode; /* PSP_* */
    Box row; /* splash buttons inside the lower buffer */
    int introFrame, introFocus;
    Box grid; /* first cell (x, y) and its size (w, h), editor coordinates */
    int cols, rows; /* grid size; cols 0 = none */
    int gridMore; /* PSP_SCROLL_UP / DOWN */
    int line; /* the outline is a line down the timeline, not a box */
    int lineEnd; /* where it ends, PSP pixels */
    int fromPad; /* the arrows are in charge: an outline shows what they are on, no pointer */
    const PspTarget *tg[2]; /* lower, upper buffer */
    const int *ntg[2];
    Box focus; /* the outline, PSP pixels; w 0 = none */
    int modal; /* only the lower buffer's things */
    int scrollX, scrollY; /* asked for by the arrows, until the app takes it */
    /* private */
    int fx, fy, crossMode, chord, band;
    int navDir, navHeld, navMask;
    Box ring; /* the outline as drawn: it glides to "focus" */
    Box backFrom, backTo; /* the last jump, so the opposite arrow undoes it */
    int backDx, backDy;
    int pend[2], tap[2];
    int page, backMode; /* the guide */
    uint32_t guidePad, held; /* buttons last seen by it, and those to ignore after it */
} PspInput;

void input_init(PspInput *in);
void input_point(PspInput *in, int x, int y); /* put the pointer at a PSP pixel (mouse) */
void input_step(PspInput *in, uint32_t pad, int ax, int ay);
/* 1 when the pointer shows over the editor: where it is, in editor pixels */
int input_over_editor(const PspInput *in, int *x, int *y);

#endif
