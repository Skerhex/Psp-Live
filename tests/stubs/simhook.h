#pragma once
#include <stdio.h>
int sim_printf(const char *fmt, ...);
#define printf sim_printf
