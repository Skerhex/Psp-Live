/* The only functions that differ between the PSP and the PC test build. */
#ifndef DSFL_PLAT_H
#define DSFL_PLAT_H

#include <stdint.h>

#define SCR_W 480
#define SCR_H 272
#ifdef DSFL_OUT48
#define OUT_RATE 48000 /* PS Vita: the engine mixes at this rate, nothing is converted afterwards */
#else
#define OUT_RATE 44100
#endif

/* Button bits, same values as PSP_CTRL_* */
#define PAD_SELECT 0x0001
#define PAD_START 0x0008
#define PAD_UP 0x0010
#define PAD_RIGHT 0x0020
#define PAD_DOWN 0x0040
#define PAD_LEFT 0x0080
#define PAD_L 0x0100
#define PAD_R 0x0200
#define PAD_TRIANGLE 0x1000
#define PAD_CIRCLE 0x2000
#define PAD_CROSS 0x4000
#define PAD_SQUARE 0x8000

typedef void (*PlatFill)(int16_t *stereo, int frames);

uint64_t plat_time_us(void);
void plat_pad(uint32_t *buttons, int *ax, int *ay);
void plat_vblank(void);
int plat_mouse(int *x, int *y, int *down); /* 1 when a mouse moved or clicked (browser only) */
void plat_show(const uint16_t *frame); /* SCR_W x SCR_H, 5551 */
int plat_lock(void); /* 1 if newly taken, 0 if this thread already had it */
void plat_unlock(void);
void plat_audio_start(PlatFill fill);
void plat_audio_stop(void);
void plat_fast_cpu(void);

/* microphone: mono 16 bit at MIC_RATE */
#define MIC_RATE 22050
int plat_mic_start(void); /* 0 = recording */
int plat_mic_read(int16_t *dst, int max); /* samples that arrived since the last call */
void plat_mic_stop(void);
void plat_mic_flush(void); /* forgets what plat_mic_read has not collected yet */
void plat_mic_monitor(int on); /* the microphone goes straight to the output, to hear yourself */
int plat_headphones(void); /* monitoring without them would howl */
/* changes what the monitor plays (not what is recorded); NULL = the microphone as it is */
void plat_mic_effect(void (*fx)(int16_t *samples, int n));
/* The mixer says: the song starts `frames` into the block it is filling now. */
void plat_song_heard(int frames);
/* Samples between the last plat_mic_flush and the moment the start of the song was heard. */
int plat_take_offset(void);
void plat_init(void);

#endif
