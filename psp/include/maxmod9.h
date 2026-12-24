#pragma once
#include "nds.h"
typedef unsigned int mm_word;
typedef void *mm_addr;
typedef enum { MM_STREAM_8BIT_MONO, MM_STREAM_8BIT_STEREO, MM_STREAM_16BIT_MONO, MM_STREAM_16BIT_STEREO } mm_stream_formats;
typedef enum { MM_TIMER0, MM_TIMER1, MM_TIMER2, MM_TIMER3 } mm_stream_timer;
typedef mm_word (*mm_stream_func)(mm_word length, mm_addr dest, mm_stream_formats format);
typedef struct {
    mm_word sampling_rate, buffer_length;
    mm_stream_func callback;
    mm_word format, timer;
    bool manual;
} mm_stream;
typedef struct {
    mm_word mod_count, samp_count;
    mm_addr mem_bank;
    mm_word fifo_channel;
} mm_ds_system;
bool mmInit(mm_ds_system *s);
void mmStreamOpen(mm_stream *s);
void mmStreamClose(void);
