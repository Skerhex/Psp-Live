#ifndef DSFL_SYNTHKIT_H
#define DSFL_SYNTHKIT_H

#include <stdint.h>

#define SYNTH_RATE 32000

#include "engine.h"

uint32_t synth_make(int which, int16_t **out, uint32_t *outBytes);

#endif
