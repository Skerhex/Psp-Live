/* Autotune: move a sung line to the notes of a scale. */
#ifndef PSPFL_TUNE_H
#define PSPFL_TUNE_H

#include <stdint.h>

typedef struct {
    int on; /* pitch correction */
    int root; /* 0 = C */
    unsigned mask; /* bit n set = n semitones above the root is in the scale */
    int speedMs; /* how fast it reaches the note: 0 = at once, the robot effect */
    int amount; /* 0..100, how much of the correction is applied */
    int human; /* 0..100, how much of the singer's own vibrato is kept */
    int shift; /* transpose, semitones */
    int formant; /* throat size, semitones: up = smaller, down = bigger */
    int mix; /* 0 = the raw voice, 100 = the processed one */
} TuneOpt;

/* Returns 0 when there is not enough memory (out is then a plain copy). */
int tune_voice(const int16_t *in, int16_t *out, int n, int rate, const TuneOpt *o);

/* The same correction as it is sung, for the headphones: in blocks, a few milliseconds late. */
void tune_live_reset(int rate);
void tune_live_set(const TuneOpt *o);
void tune_live_run(int16_t *buf, int n);

#endif
