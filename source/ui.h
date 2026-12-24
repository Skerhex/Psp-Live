#ifndef DSFL_UI_H
#define DSFL_UI_H

#include "app.h"
#include "gfx.h"

extern Surf g_bot, g_top;

void ui_init(void);
void ui_present(int bot, int top);
void ui_rows(const Surf *s, int y0, int y1);
int ui_take_bands(int screen, int y0[2], int y1[2]);
int ui_draw(App *a);
void ui_input(App *a, Input *in);
void ui_param_adjust(App *a, int dir, int big);

#ifdef DSFL_PSP
void ui_set_wide(App *a, int wide);
void ui_psp_grid(App *a);
#endif

#endif
