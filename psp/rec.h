/* Voice channels: the autotune window, and recording the microphone onto the playlist. */
#ifndef PSPFL_REC_H
#define PSPFL_REC_H

#include "views.h"

void rec_new_voice(App *a); /* "+ Add > Voice" */
void rec_toggle(App *a); /* REC pressed: start on the playlist, or stop */
void rec_live(App *a, int col, int scene); /* record a voice into a slot of the Live grid; STOP ends it */
int rec_recording(void);
int rec_sync(void); /* the user's timing correction for voice takes, ms */
void rec_set_sync(int ms);
unsigned rec_frames(void); /* frames since the start, for double presses */
void rec_close(App *a);
void rec_draw(App *a, Surf *s); /* the window over the rack */
void rec_touch(App *a, Input *in);
void rec_tick(App *a); /* once per frame, whatever the view */
/* the take as it is being sung, drawn over the playlist lanes */
void rec_overlay(App *a, Surf *s, int hdrW, int barW, int visBars, int trkY, int trkH);

/* a voice channel has no steps: its row in the rack shows the sound */
int rec_is_voice(const App *a, int ch);
void rec_rack_strip(App *a, Surf *s, int ch, int x, int y, int w, int h);

/* from view_piano.c */
unsigned piano_scale_mask(int i);
const char *piano_scale_name(int i);

#endif
