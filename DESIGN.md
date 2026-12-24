# DS-FL design rules

Every screen is built from these rules. A screen that breaks one is a bug, the same as a crash.

## 1. The look
- Calm and game-like: dark slate windows, one warm accent (orange), flat colour, hard bevels.
  If a screen needs a paragraph to explain it, the layout is wrong.
- Logos and illustrations are made by the generators in `tools/` (`gen_logo.py`, `gen_splash_ds.py`).
  Never hand-edit the generated headers.

## 2. The grid (numbers live in `source/views.h`)
| | Value | Rule |
|---|---|---|
| Content column | x 8..247 (`COL_X`, `COL_W` 240) | everything on both screens aligns to it |
| Gap between boxes | 4 px (`GAP`) | 3 px only inside a row of equal boxes |
| Toolbar | 2 px margins; 1 px between boxes of a group; 3 px between groups | [PAT SNG] [play stop metro] [tempo time] [pattern] |
| Top-screen window | x 3, y 37, 250 x 150 (`TOP_W*`) | title bar, display, info line, knob row; nothing else |
| Knob cell | value / knob (r 8) / label, 47 px tall (`KC_UP` 23) | rows of 5 or 7 (or n <= 5), evenly spaced with `ui_col_cx` |
| Knob strip | `ui_deck` behind every row of cells | stacked rows touch edge to edge |

## 3. Components (use these, don't redraw them)
- `ui_topwin(name, kind)`: name left, kind right, both on the column's edges.
- `ui_info(y, left, colour, right)`: the one info line under a display.
- `ui_kcell` / `ui_top_knobs` (paged rows with dots) / `ui_deck` / `ui_group` (headings over slots).
- `ui_button` for every button, including toggles (PAT/SNG): the active one is the pressed style.
- `ui_fruit` at the left of every title bar; `ui_close` (radius 5) mirrors it on the right.
- `ui_panel` for displays (waves, curves, meters); text never sits inside a waveform.

## 4. Colour roles
- Orange (`C_ACCENT`) means selected / active / focused, and the playhead. Not decoration.
- Values and labels are white (`C_TEXT`). `C_TEXT_DIM` is only for disabled things.
- Every colour must survive all five themes (Classic, Dark, Game Boy, Candy, My Theme): build from the
  palette constants (`C_*`), never a one-off hex for a box or text.

## 5. Text
- Centre and right-align on the ink, never the advance: `gfx_text_c` / `gfx_text_r` do this. Centring
  boxes have an odd width when the thing they centre on is a single pixel (a knob's centre).
- At least 2 px between text and anything else.
- Short labels: DET, CUT, RES, VOL, not chopped words.
- One idea per line; the hint bar is the only place for instructions, and it stays short.

## 6. Checks for every change
1. `bash tests/build_sim.sh`, then `SKIN=n bash tests/run_sim.sh` for n = 0..4: 0 cut text and 0 overlaps
   in all five themes. Read `/tmp/sim/overlap.txt`, don't just count it. Rebuild the simulator before each
   run if the source changed.
2. `python3 tests/ui_audit.py`: measured centring and margins. 0 issues. Add a check for every new
   screen or component.
3. `clang-format --dry-run -Werror` is clean, the build has no warnings, and the host, mixer, web,
   MIDI import, bank and SoundFont tests pass (see `.github/workflows/build.yml`).
4. Look at every changed screen zoomed 3x, one at a time: equal margins, even rows, centred text,
   nothing touching, the same control looking the same everywhere.
5. Put before/after screenshots of every changed screen in the pull request.

## 7. Syrum
- The Syrum editor (`source/syrum/ui.c`) keeps its own look on purpose: the palette at the top of that
  file, its own fonts in `source/syrum/fonts.h`, and no DS-FL theme applied while it is open.
- Every widget is in one list per page, so the same list draws the page, routes the stylus and feeds the
  layout checks. Panels mirror around the centre of the screen.
- Text is centred on capital height inside its box. The simulator log ends with
  `syrum text off centre or touching its box: 0`; anything else is a bug.
- Everything outside the editor (rack row, top panel, menus) follows the DS-FL rules above.
