#ifndef DSFL_THEME_H
#define DSFL_THEME_H

#include "gfx.h"

#define C_DESK HEXC(0x2A2A2A)
#define C_WIN HEXC(0x4A4A4A)
#define C_WIN_DARK HEXC(0x3A3A3A)
#define C_TITLE_TOP HEXC(0x6E6E6E)
#define C_TITLE_BOT HEXC(0x626262)
#define C_BORDER HEXC(0x1E1E1E)
#define C_HILITE HEXC(0x767676)
#define C_TEXT HEXC(0xEAEAEA)
#define C_TEXT_DIM HEXC(0xAEAEAE)
#define C_TEXT_DARK HEXC(0x141414)
#define C_ACCENT HEXC(0xFFAD56)
#define C_ACCENT_DIM HEXC(0x946436)
#define C_GREEN HEXC(0x8CE060)
#define C_PLAY HEXC(0x7BDA5A)
#define C_REC HEXC(0xF25F52)

#define C_BTN_TOP HEXC(0x808080)
#define C_BTN_BOT HEXC(0x747474)
#define C_BTN_SEL_TOP HEXC(0x9A9A9A)
#define C_BTN_SEL_BOT HEXC(0x8C8C8C)

#define C_STEP_A HEXC(0x6A6A6A)
#define C_STEP_B HEXC(0x565656)
#define C_STEP_A_DK HEXC(0x585858)
#define C_STEP_B_DK HEXC(0x484848)
#define C_STEP_ON HEXC(0xE8E8E8)
#define C_STEP_ON_DK HEXC(0xC4C4C4)

#define C_PR_BG HEXC(0x565656)
#define C_PR_BLACK HEXC(0x4C4C4C)
#define C_PR_BEAT HEXC(0x5E5E5E)
#define C_PR_BAR HEXC(0x2E2E2E)
#define C_NOTE HEXC(0x78EBD6)
#define C_NOTE_DK HEXC(0x3E9C8C)
#define C_NOTE_SEL HEXC(0xFFAD56)
#define C_NOTE_SEL_DK HEXC(0xB06F2C)
#define C_GHOST HEXC(0x8A8A8A)
#define C_KEY_WHITE HEXC(0xE4E4E4)
#define C_KEY_BLACK HEXC(0x222222)
#define KEYC(c) (skin_is_light() ? (Col)((c) & 0x7FFF) : (c))

#define C_PL_BG HEXC(0x565656)
#define C_PL_BG2 HEXC(0x505050)
#define C_LCD_BG HEXC(0x262626)

/* Pastel track colours: a channel keeps the colour of its row, a pattern the colour it was given. */
static const uint32_t k_patHex[16] = { 0x9DB1FF, 0x78EBD6, 0xF2EE8C, 0xFFAA6E, 0xFF97B5, 0xDA7BE6, 0x6FD3F2, 0xA6E57A, 0xC3A6FF, 0xFFCE6B,
    0x8FE0A8, 0xF28C7E, 0x9FC0F0, 0xE0B48C, 0xD6E86A, 0xD9C79A };
#define PAT_COL(i) HEXC(k_patHex[(i) & 15])
#define CH_COL(c) PAT_COL((c)->line)
/* the colour of a playlist track: the one chosen for it, or its own place in the palette */
#define TRK_COL(p, t) PAT_COL((p)->trkCol[(t) & 15] ? (p)->trkCol[(t) & 15] - 1 : (t))
/* a clip takes the colour of its track once the track has one of its own, else that of its pattern */
#define CLIP_COL(p, c) ((p)->trkCol[(c)->track & 15] ? TRK_COL(p, (c)->track) : PAT_COL((p)->pat[(c)->pat].color))
#define C_KNOB HEXC(0x4FD8EC) /* the arc of a knob */

#endif
