/* PSP only: the animated start screen. */
#ifndef DSFL_PSP_INTRO_H
#define DSFL_PSP_INTRO_H

#include <stdint.h>

#define INTRO_READY 190 /* the frame from which the two buttons are there */

/* the two buttons, centred; ui_splash.c checks that they are where the app expects a touch */
#define INTRO_BTN_W 100
#define INTRO_BTN_H 34
#define INTRO_BTN_GAP 16
#define INTRO_BTN_DY 6 /* below the top of the row (psp/input.h SPLASH_ROW_Y) */

/* out is the whole 480x272 screen; frame 0 is the loading screen; focus: 0 Settings, 1 Start */
void intro_draw(uint16_t *out, int frame, int focus);
const uint16_t *intro_hi(void); /* the screen at 960x544 where it is that big, else NULL */

#endif
