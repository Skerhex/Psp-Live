#!/bin/bash
set -e
cd "$(dirname "$0")/.."
SD=/tmp/simsd/dsfl
if [ -n "$SIMSD" ]; then
  rm -rf /tmp/simsd && mkdir -p /tmp/simsd && cp -r "$SIMSD" "$SD"
elif [ ! -d "$SD/rompler/General MIDI" ] || [ "$FRESH" = 1 ]; then
  rm -rf "$SD" && mkdir -p "$SD/midi"
  gcc -O2 -Isource tools/sounds/adpcm_enc.c -o /tmp/adpcm_enc
  python3 tools/sounds/gm.py "${GM_SF2:-/usr/share/sounds/sf2/TimGM6mb.sf2}" "$SD" > /dev/null
  gcc -std=gnu99 -O2 -Wno-format-truncation -Isource tests/midi_import_test.c source/midi_import.c source/engine.c source/project.c source/wav.c -lm -o /tmp/midi_import_test
  /tmp/midi_import_test "$SD" > /dev/null
  cp /tmp/type0_test.mid "$SD/midi/Demo A.mid" && cp /tmp/type0_test.mid "$SD/midi/Demo B.mid"
  mkdir -p "$SD/kits" && cp -r assets/kit "$SD/" && cp -r assets/kits/. "$SD/kits/"
fi
mkdir -p "$SD/midi"
[ -f "$SD/settings.txt" ] || printf 'skin=0\n' > "$SD/settings.txt"
sed -i "s/^skin=.*/skin=${SKIN:-0}/" "$SD/settings.txt"
mkdir -p /tmp/sim && rm -f /tmp/sim/*
timeout 900 /tmp/simbin > /tmp/sim/log.txt 2>&1 || true
sed -i "s/^skin=.*/skin=0/" "$SD/settings.txt"
echo "$(ls /tmp/sim/*.ppm | wc -l) screens in /tmp/sim; text cut short: $(sort -u /tmp/sim/cut.txt 2>/dev/null | wc -l) (see /tmp/sim/cut.txt); overlaps: $(cat /tmp/sim/overlap.txt 2>/dev/null | wc -l) (see /tmp/sim/overlap.txt)"
