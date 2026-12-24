# PSP-Live (test version)

PSP port of DS-FL by y2krazy (GPL-3.0).

## Building
With Docker, from the project's root folder:

    docker run --rm -v "$PWD":/work -w /work/psp pspdev/pspdev make

In PowerShell write `${PWD}` instead of `"$PWD"`. Or push the project to GitHub: the `psp`
workflow builds `EBOOT.PBP` and keeps it in the run's artifacts.

## Installing
You need a PSP with custom firmware.

1. Connect the PSP by USB and copy the `PSP` folder of the data package to the root of the Memory Stick.
2. Put `EBOOT.PBP` in `PSP/GAME/PSP-Live/`, next to the `data` folder.
3. Start PSP-Live from Game > Memory Stick.

## Controls
| Control | What it does |
|---|---|
| D-pad or analog nub | moves the pointer over the whole screen |
| Cross | clicks where the pointer is (held: drags knobs, notes, faders) |
| L + Cross, R + Cross | L + tap, R + tap (in the piano roll: delete, slide) |
| L + Circle, R + Circle | undo, redo |
| R or Square + D-pad | the DS-FL D-pad (scrolls the piano roll, turns the knob, changes pattern with Square) |
| Circle | closes the sampler or instrument window open over the rack |
| Circle / Triangle / Square | A / X / Y in the DS manual |
| START, SELECT | play / stop, pattern or song |

## Mixer effects
Every mixer channel and the master have **DIST** (distortion) and **COMP** (compressor), off
at 0. The order on a channel is: EQ, distortion, compressor, sidechain.

## Recording your voice (PSP-3000 and PSP Go)
1. In the rack press **+ Add** and pick **Voice**: a voice channel appears and the autotune
   window opens (tap the channel's waveform to open it again).
2. Set it up: autotune yes/no, key, scale, speed (instant = robot effect), amount, humanize
   (keeps your vibrato), transpose, formant, mix.
3. **RECORD** in the window, or the playlist's **REC** button: the song starts at the orange mark
   on the ruler and you see the take grow on a lane. **STOP** (or START) ends it. 60 seconds at most.

The voice becomes a clip in the playlist. If the playlist has no patterns yet, the current one is
placed for 8 bars so you have the beat underneath. The files are `data/samples/voice_NN.wav` (with
autotune) and `voice_NN_orig.wav` (the clean voice): when you change the settings later, the voice
is processed again from the clean one. A new take on the same channel replaces the clip (old files
stay); for another part add another Voice.

**Monitor** (on by default, in the voice window) sends the microphone straight to your headphones,
both before and during the take. It is the clean voice: autotune is applied after you stop. It only
works with headphones plugged in, so the speakers cannot howl.

You need the built-in microphone or a PSP headset with a microphone: phone headsets with a mic are
not read.

## D-pad and nub
- **D-pad**: the pointer disappears and an orange box jumps from one item to the next. **Cross**
  presses the lit one.
- **Nub**: brings back the free pointer.
- In an open list the D-pad stays inside the list; **Circle** closes it.
- With **Cross** held, the D-pad drags (knobs, faders, clips, notes).
- Past the edge of a list, the playlist or the piano roll, the view scrolls.
- **R** (or Square) + D-pad works as the DS D-pad.

## Menu and export
The **MENU** button at the bottom (or L + SELECT) opens File (save, open, rename), Look (themes,
colours), Setup and **Export**: a WAV of the mix, or stems, one WAV per channel in
`data/exports/<name>_stems_NN/`. Circle closes the menu.

## Look
Flat light grey with dark text (the Grey theme, default) and one colour per track; the font is Jost
(free, OFL licence). Pick other colour themes from Menu **Look**.

## In-app guide
The **?** button at the bottom right opens the full-screen guide: controls, shortcuts and numbered
screenshots. The pictures are in `psp/guide_shots.h` (full-size 480x272 captures); redo them
when the interface changes.

## Rack channels
- The highlighted channel is the one the two top buttons act on.
- **Sample**: opens the sounds. Cross listens, Cross again loads and goes back to the rack.
- **Remove** (twice), or **Circle** twice on the row: removes the channel. L + Circle undoes.

## Playlist
- **Cross** on an empty space places the chosen pattern.
- **Cross twice** on a clip opens it: a pattern in the piano roll, a voice in its window.
- **Circle** on a clip deletes it (L + Circle undoes).
- Holding Cross and moving the D-pad moves the clip.
- **Copy / Paste** at the top: select a clip, press Copy, then Paste and Cross where you want it
  (Paste again to finish).

## Screen
The button after the folder, in the bottom menu, switches layout; the choice is remembered.

- **One screen** (480x272): transport at the top, editor across the whole screen, instrument and
  knobs below, menu at the bottom.
- **Two joined screens**: the two DS screens side by side, in their original proportions.

Syrum opens full screen on the instrument's first page. **Triangle** (or L, R or the PARAMETERS
button) turns the page and shows every parameter; SYNTH goes back, EXIT or **Square** close it.

## Notes in the piano roll
Put the pointer on the grid: the D-pad jumps from cell to cell. **Cross** places the note, or
removes it if there is one. Holding Cross and moving the D-pad moves the note (from its end: it
stretches).

## Grid
The button left of the scale (`1/16`) tightens the grid: 1/16T, 1/32, 1/64, then back to 1/4. With
buttons: Square + up (finer) or down (wider). New notes last one cell.

## Scales in the piano roll
The button next to "Piano" (for example `C Chr`) picks root and scale: Chromatic, Major, Minor,
Dorian, Phrygian, Lydian, Mixolydian, Locrian and 19 more. Rows in the scale are lit; new notes, or
notes moved up and down, snap to the nearest note of the scale. Existing notes don't change.

## What's missing
The Wi-Fi page (file transfer, MP3 and SoundFont conversion). Copy files by USB: WAVs in
`data/samples/`, exports in `data/exports/`.

## Browser test
`web/build.sh PROJECT_FOLDER` (needs Emscripten and the data in `./data/dsfl`) produces a playable
page with the same screen and controls.

## PC test
`psp/test/build.sh /tmp/psphost` builds everything except `plat_psp.c` and runs the app with
simulated PSP controls (see `psp/test/host.c`).
