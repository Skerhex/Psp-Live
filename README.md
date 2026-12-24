# DS-FL

A beat maker for the Nintendo DSi. Channel rack, piano roll, playlist, mixer, a wavetable synth and
my drum kits, all on a handheld from 2009. It runs as homebrew from TWiLight Menu++.

![DS-FL running in melonDS](docs/demo.gif)

I'm a producer and I wanted to make beats when I'm away from my PC, so I built the FL Studio
workflow I already know for the DSi I already had. It's inspired by FL Studio, but it isn't
affiliated with or endorsed by Image-Line.

## Download

Get `DS-FL-v1.0.0.zip` from [`builds/released`](builds/released) or the [releases](../../releases) page.

Inside is a `dsfl` folder that goes on your SD card (the app, three drum kits, the General MIDI
sounds and an empty samples folder) and a `HOW TO INSTALL.txt` with the same steps as below.

## Install

You need a DSi or DSi XL with [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu) and
about 40 MB free on the SD card. The General MIDI bank is a lot of small files, so it takes more
space than you'd expect. Leave room for your own sounds too.

1. Unzip `DS-FL-v1.0.0.zip`.
2. Copy the `dsfl` folder to the top of your SD card, next to the `_nds` folder.
3. Open TWiLight Menu++ and start `dsfl/DS-FL.nds`.

If it won't start, highlight DS-FL in TWiLight Menu++, press Y and set "Run in" to DSi mode.

Updating is the same thing: copy the new `dsfl` folder over the old one. Your songs, samples and kits
don't get touched.

It also runs on a DS or DS Lite with a flashcart, but you get less room for samples and no Syrum,
since Syrum needs the DSi's extra memory.

## What you can make beats with

Tap "+ Add" at the bottom of the channel rack to add a channel.

| Instrument | What it does |
|---|---|
| Sampler | Plays any WAV. One-shots, tempo-synced loops, or a slicer that chops a loop across the keys. |
| DS Synth | Two oscillators, a filter and an envelope. 36 presets (leads, pads, keys, plucks, basses, brass, FX). |
| Wave Draw | Draw one cycle of a waveform with the stylus and play it. You can start from a sine, saw, square, triangle, smooth or random shape. |
| DS Rompler | 47 sampled instruments built into the app: pianos, organs, guitars, basses, strings, winds, mallets and choirs. |
| General MIDI | All 128 General MIDI sounds (from TimGM6mb). Comes in the zip. |
| My SoundFonts | Your own `.sf2` files, sent over from the Wi-Fi page. |
| Syrum | A wavetable synth with its own full-screen editor and 42 presets. |

Every channel gets volume, pan, pitch (up to 24 semitones either way), fine tune and drive. Instrument
channels also get an arpeggiator.

### Syrum

Syrum is the big one. Two wavetable oscillators with up to 7 voices of unison each, 10 wavetables
plus any you draw yourself, a filter with 5 modes, two envelopes, two LFOs, distortion, delay, reverb
and chord pads. The 42 presets cover leads, basses (growls, wobbles, reese, riddim), pads, plucks,
bells, keys, chords and brass, plus an init patch to start from scratch.

To open it, add a Syrum channel. To get back into it later, select the channel and tap the swap
button in the dock, or hold the channel name and pick "Plugin window". It takes over both screens.

- L and R flip through the pages: OSC A, OSC B, FILTER, MOD, FX and GLOBAL.
- Up and Down change the preset. Left and Right move the keyboard up or down an octave.
- Play it on the touch keyboard, or turn on CHORDS on the GLOBAL page for chord pads.
- SELECT holds notes and B stops them. X swaps the screens so you can touch the top panels.
- START plays your beat while you tweak, and Y takes you back to DS-FL.
- SAVE on the GLOBAL page keeps a sound in one of 8 slots (stored in `dsfl/syrum/presets.bin`).

Each project saves its own Syrum sound, so opening an old beat brings its patch back.

Syrum works the DS harder than anything else in the app, so you get one live Syrum per project. If
you want a second one, render the first to audio and then add another.

## Render to audio

Hold a channel name and pick "Render to audio". DS-FL records that channel's patterns into a WAV and
swaps the instrument for a slicer that plays it back, one slice per pattern. The rendered channel
barely uses any CPU.

Volume, pan and the mixer insert still work after rendering. The sound, notes and effects of the
instrument itself are printed into the WAV. If you change your mind, pick "Unrender" on the same
channel and you get the instrument and its notes back. Rendered files are saved in `dsfl/bounces/`.

## Everything else

- Channel rack: up to 16 channels, 16 to 64 steps, rolls, a velocity graph, mute and solo.
- Piano roll: draw, move, resize and select notes. Slide notes for 808 glides. Copy and paste bars.
- Playlist: pattern clips and audio clips, a loop region, play from any bar, and track mute.
- Mixer: 8 inserts and a master, with 3-band EQ, tempo-synced delay, reverb and sidechain ducking.
  The master has a soft clipper.
- Pads: 16 drum pads, chord pads with an arpeggiator, and an XY pad for filter and delay throws. You
  can record from the pads with a count-in.
- Projects: as many songs as your card holds, autosave, undo and redo, and WAV export with a share
  card. File > New... starts you on a starter beat or a 10-step tutorial.
- MIDI import: turn a `.mid` into a project that uses your drum kit and the General MIDI sounds.
- Looks: five themes and a colour editor, spectrum and waveform visualizers, and picture help on
  every screen.

## The Wi-Fi page

This is how you move stuff between the DS and your phone or computer.

1. In DS-FL press L + SELECT, then tap Wi-Fi in the File tab.
2. The DSi connects to the Wi-Fi network saved in its settings and shows an address and a QR code.
   The address is your own DSi's spot on your home network, so it'll be different for everyone.
3. Open that address on a phone or laptop connected to the same Wi-Fi.
   - Download your mix, the stems, the MIDI, the project file, or all of it as one ZIP.
   - Upload `.mid`, `.wav`, `.mp3`, `.m4a`, `.sf2` or `.dsfl` files. MIDI shows up in File > New...,
     WAVs in the browser and SoundFonts under + Add > My SoundFonts.
4. Press Done (or B) when you're finished. Music pauses while the page is open.

## Controls

| Button | What it does |
|---|---|
| START | Play / stop |
| L + START | Save |
| SELECT | Switch between pattern and song mode |
| L + SELECT | Main menu (File, Look, Settings, Help) |
| R + SELECT | Metronome |
| L + B / R + B | Undo / redo |
| L + X | Export a WAV (the pattern loop, or the whole song in song mode) |
| L + R | Next view |
| X | Next knob on the top screen |
| Left / Right | Turn that knob (hold R for bigger steps) |
| Y + Left / Right | Previous / next pattern |
| Up / Down | Select a channel, scroll the keys or move the cursor, depending on the view |
| A / B | Place / delete, or load / back, depending on the view |
| Y | Hear the selected channel |
| R + START | Change the visualizer |

On the touch screen, the dock along the bottom switches views and "?" opens help for whatever screen
you're on. The swap button turns the touch screen into big knobs for the thing you're editing, or
opens Syrum.

## Drum kits

Three of my Y2KRAZY kits come with it: Vol 1, Vol 2 and Young Money, 16 sounds each. Vol 1 is the
default kit, so it's what you hear in the starter beat and the tutorial.

Open the browser, tap Kits and pick one. "Load kit into rack" puts it on your channels and "Demo
loop" plays a quick beat made from that kit.

The kits are free to use in your own beats. Just don't resell them or reupload them as a kit.

## Using your own sounds

Samples: put WAVs in `dsfl/samples/` or send them from the Wi-Fi page. DS-FL opens 8, 16 and 24-bit
and float WAVs, mono or stereo, up to 48 kHz. If you want to save space, 16-bit mono at 22 to 32 kHz
is plenty, and short sounds load fastest. MP3 and M4A files have to come in through the Wi-Fi page.

Kits: make a folder at `dsfl/kits/<kit name>/` with your WAVs and a `kit.txt` that has one line per
sound:

```
01 Kick.wav|Kick|0
02 808.wav|808|60
```

That's the file, the channel name and the root key (0 for drums, 60 for an 808 tuned to C). "Load kit
into rack" uses the first 8 lines. Add a `demo.wav` to the folder if you want the "Demo loop" button
to play something.

SoundFonts: drop an `.sf2` on the Wi-Fi page. Your browser converts it, and the DS lists it
under + Add > My SoundFonts.

## What's in this repo

| Folder | What's in it |
|---|---|
| `builds/released/` | The release zip |
| `source/` | DS-FL itself, written in C |
| `source/syrum/` | The Syrum synth engine and its editor |
| `tools/` | Asset generators, the General MIDI bank builder and the release packager |
| `tests/` | Unit tests, plus a simulator that runs the real app on a PC and screenshots every screen |
| `assets/` | The drum kits that go in the zip |
| `docs/` | The install guide from the zip, and the demo GIF |

## Building it yourself

DS-FL builds with [BlocksDS](https://blocksds.skylyrac.net/) v1.25.0. Stick with that version for
now. Newer BlocksDS releases rewrote the Wi-Fi library, and the Wi-Fi page doesn't work with them yet.

```
make
```

That gives you `DS-FL.nds`. With Docker:

```
docker run --rm -v "$PWD":/work -w /work skylyrac/blocksds:slim-v1.25.0 make
```

On Windows, install BlocksDS through the Wonderful Toolchain and run `make` from its shell.

To build the General MIDI bank from the TimGM6mb SoundFont and package the release zip:

```
gcc -O2 -Isource tools/sounds/adpcm_enc.c -o /tmp/adpcm_enc
python3 tools/sounds/gm.py /usr/share/sounds/sf2/TimGM6mb.sf2 library   # needs numpy, scipy and ffmpeg
bash tools/package.sh v1.0.0
```

The tests run on a regular PC. `.github/workflows/build.yml` lists them all. `tests/build_sim.sh` and
`tests/run_sim.sh` run the actual app against fake DS hardware and save a picture of every screen.
`DESIGN.md` has the layout rules the screens follow. A new version heading at the top of `CHANGELOG.md` gets built and
published as a release when it lands on `main` (pushing a `v` tag works too).

## Made with AI, and open for you to improve

Yes, I used AI to build this. I came up with DS-FL, decided what every feature does and tested every
build on my own DSi. Claude wrote the code from my direction. Without it I wouldn't have been able
to make a DAW for a 2009 handheld, and now I can make beats wherever I am.

That also means it's far from perfect, and I'd love for people to take it further. Fork it, fix
what bugs you, add the instrument you wish it had, port it to something else, make it yours. If you
build something cool on top of it, open a pull request or just send it to me. `CONTRIBUTING.md` has
the basics.

## License

DS-FL is free software under GPL-3.0 (see `LICENSE`). Other people's code and assets used in it are
credited in `THIRD_PARTY_NOTICES.md`.

Made by y2krazy. Inspired by FL Studio, not affiliated with or endorsed by Image-Line.
