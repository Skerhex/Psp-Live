#ifndef DSFL_SYRUM_HOST_H
#define DSFL_SYRUM_HOST_H

#include "app.h"

int syrum_host_start(uint32_t rate);
void syrum_host_set_rate(uint32_t rate);
void syrum_host_attach(const void *mixer);
void syrum_host_sync(Project *p, int ch);
void syrum_host_default_patch(Project *p, int patch);
void syrum_host_cpu_load(int pct);
void syrum_host_overload(void);
int syrum_host_ready(void);
int syrum_host_wave(int16_t *out, int n);

int syrum_edit_active(void);
void syrum_edit_open(App *a);
void syrum_edit_close(App *a);
void syrum_edit_frame(App *a, const Input *in);

#endif
