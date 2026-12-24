/* PSP only: the full-screen guide behind the "?" button. */
#ifndef DSFL_PSP_GUIDE_H
#define DSFL_PSP_GUIDE_H

#include <stdint.h>

/* the first page of each topic: a picture, then how to do things (the buttons: one page, then two of shortcuts) */
enum { GP_BUTTONS = 0, GP_COMBOS = 1, GP_PLAYLIST = 3, GP_RACK = 6, GP_PIANO = 8, GP_PADS = 10, GP_MIXER = 12, GP_SOUNDS = 14,
    GP_VOICE = 16, GP_MENU = 18, GP_SCREENS = 20, GUIDE_PAGES = 23 };

void guide_draw(uint16_t *out, int page); /* out is the whole 480x272 screen */
int guide_step(int page, int dir, int topic);
const uint16_t *guide_hi(void); /* the guide at 960x544 when the screen is that big, else NULL */

#endif
