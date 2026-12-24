#!/bin/bash
set -e
cd "$(dirname "$0")/.."
for f in source/*.c source/syrum/*.c; do
  extra=""; [ "$(basename $f)" = main.c ] && extra="-Dmain=dsfl_main"
  gcc -std=gnu11 -O1 -g $SIMFLAGS -Wall -Wno-format-truncation -DDSFL_SIM $extra -Itests/stubs -Isource -c $f -o /tmp/simobj_$(echo $f | tr / _).o
done
gcc -std=gnu11 -O1 -g $SIMFLAGS -w -DDSFL_SIM -Itests/stubs -Isource -c tests/sim.c -o /tmp/simobj_sim.o
gcc $SIMFLAGS /tmp/simobj_*.o -lm -o /tmp/simbin && echo "BUILT /tmp/simbin"
