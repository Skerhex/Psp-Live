#ifndef DSFL_ADPCM_H
#define DSFL_ADPCM_H
#include <stdint.h>

static const int16_t k_imaStep[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80,
    88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
    1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
static const int8_t k_imaIdx[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };

typedef struct {
    int32_t pred;
    int32_t idx;
} ImaState;

static inline int16_t ima_decode(ImaState *s, int nib)
{
    int step = k_imaStep[s->idx], diff = step >> 3;
    if (nib & 4) diff += step;
    if (nib & 2) diff += step >> 1;
    if (nib & 1) diff += step >> 2;
    s->pred += (nib & 8) ? -diff : diff;
    if (s->pred > 32767) s->pred = 32767;
    else if (s->pred < -32768) s->pred = -32768;
    s->idx += k_imaIdx[nib];
    if (s->idx < 0) s->idx = 0;
    else if (s->idx > 88) s->idx = 88;
    return (int16_t)s->pred;
}

static inline int ima_encode(ImaState *s, int sample)
{
    int step = k_imaStep[s->idx], diff = sample - s->pred, nib = 0;
    if (diff < 0) {
        nib = 8;
        diff = -diff;
    }
    if (diff >= step) {
        nib |= 4;
        diff -= step;
    }
    if (diff >= step >> 1) {
        nib |= 2;
        diff -= step >> 1;
    }
    if (diff >= step >> 2) nib |= 1;
    ima_decode(s, nib);
    return nib;
}

#endif
