#!/bin/bash
# usage: psp/test/build.sh OUTDIR [extra gcc flags]
set -e
cd "$(dirname "$0")/../.."
OUT=${1:-/tmp/psphost}; shift || true
mkdir -p "$OUT/obj" "$OUT/shots"
for f in source/*.c source/syrum/*.c psp/ds_compat.c psp/input.c psp/compose.c psp/guide.c psp/intro.c psp/net_psp.c psp/rec.c psp/tune.c psp/test/host.c; do
  case $f in source/net.c|source/web.c) continue;; esac
  extra=""; [ $f = source/main.c ] && extra="-Dmain=dsfl_main"
  gcc -std=gnu11 -O1 -g -Wall -Wno-format-truncation -funsigned-char -DDSFL_PSP $extra "$@" -Ipsp/include -Ipsp -Isource -c $f -o "$OUT/obj/$(echo $f | tr / _).o"
done
gcc "$@" "$OUT"/obj/*.o -lm -o "$OUT/dsfl_host"
