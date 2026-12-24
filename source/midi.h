#ifndef DSFL_MIDI_H
#define DSFL_MIDI_H

#include <stdint.h>
#include "engine.h"

uint8_t *midi_export(const Project *p, int pat, uint32_t *len);

int midi_active(const Project *p, uint8_t used[DSFL_CHANNELS]);

int midi_patterns(const Project *p, int *out, int max);

#endif
