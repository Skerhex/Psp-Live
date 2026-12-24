#!/bin/bash
# usage: build.sh PROJECT_DIR  (needs emscripten and ./data/dsfl)
set -e
P=$1
F="-O2 -std=gnu11 -funsigned-char -DDSFL_PSP -w -I$P/psp/include -I$P/psp -I$P/source"
SRC=$(ls $P/source/*.c $P/source/syrum/*.c | grep -vE '/(main|net|web)\.c$')
emcc $F -Dmain=dsfl_main -c $P/source/main.c -o main.o
emcc $F main.o $SRC $P/psp/{ds_compat,input,compose,guide,net_psp,rec,tune}.c $P/psp/web/plat_web.c -o dsfl.html --shell-file $P/psp/web/shell.html --no-entry \
  -sMINIFY_HTML=0 -sASYNCIFY -sASYNCIFY_STACK_SIZE=131072 -sTOTAL_STACK=1048576 -sINITIAL_MEMORY=67108864 -sSINGLE_FILE=1 -sENVIRONMENT=web -sEXPORTED_RUNTIME_METHODS=UTF8ToString --embed-file data/dsfl@/dsfl
