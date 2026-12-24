#ifndef DSFL_PSP_COMPOSE_H
#define DSFL_PSP_COMPOSE_H

#include <stdint.h>
#include "input.h"

/* bot holds the editor (and dock), top the toolbar and knob strip; both are 480x192. */
void compose(uint16_t *out, const uint16_t *bot, const uint16_t *top, const PspInput *in);

#endif
