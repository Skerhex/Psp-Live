# Third-party notices

DS-FL is licensed under the GNU General Public License v3.0 (see `LICENSE`). It is built with, or
ships with, the following third-party pieces. Their full license texts are in `licenses/`.

## Linked into DS-FL.nds

| Component | Use | License | Text |
|---|---|---|---|
| [BlocksDS](https://github.com/blocksds/sdk) libnds, startup code and default ARM7 core | DS/DSi system library | Zlib | `licenses/libnds.txt`, `licenses/BlocksDS-zlib.txt` |
| FatFs (in libnds) | SD card file system | FatFs license (BSD-1-Clause style) | `licenses/FatFs.txt` |
| [Maxmod](https://github.com/blocksds/maxmod) | audio streaming | ISC | `licenses/maxmod.txt` |
| [DSWifi](https://github.com/blocksds/dswifi) | Wi-Fi | MIT | `licenses/DSWifi.txt` |
| lwIP (in DSWifi) | TCP/IP for the Wi-Fi page | BSD-3-Clause | `licenses/lwIP.txt` |
| [picolibc](https://github.com/picolibc/picolibc) | C library | BSD-3-Clause and other permissive licenses | `licenses/picolibc.txt` |
| [Jost](https://github.com/indestructible-type/Jost) | the name on the start screen, rasterised into `psp/title_data.h` (files in `assets/fonts/`) | SIL Open Font License 1.1 | `licenses/Jost-OFL-1.1.txt` |
| [Inter](https://github.com/rsms/inter) | the UI font, rasterised into `source/font_data.h` and `source/syrum/fonts.h`, and used by the Wi-Fi page | SIL Open Font License 1.1 | `licenses/Inter-OFL-1.1.txt` |
| [Montserrat](https://github.com/JulietaUla/Montserrat) | the Syrum wordmark, rasterised into `source/syrum/fonts.h` | SIL Open Font License 1.1 | `licenses/Montserrat-OFL-1.1.txt` |

## Shipped as data (release download only)

| Component | Use | License | Text |
|---|---|---|---|
| TimGM6mb SoundFont by Tim Brechbill | the General MIDI instrument bank (`dsfl/rompler/General MIDI/`), converted by `tools/sounds/gm.py` | GPL-2.0 | `licenses/GPL-2.0.txt` |

The General MIDI bank is built from `TimGM6mb.sf2` (Debian/Ubuntu package `timgm6mb-soundfont`,
upstream: MuseScore). Run `python3 tools/sounds/gm.py /usr/share/sounds/sf2/TimGM6mb.sf2 out` to rebuild it
byte for byte.
