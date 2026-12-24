# Contributing

DS-FL was built with AI help, and there's plenty left to do. Any improvement is welcome, big or
small: a bug fix, a new instrument, better sounds, a cleaner screen, a port to another console. If
you're not sure where to start, open an issue and ask.

- **Bugs:** open an issue with your console (DSi, DSi XL, DS Lite), how you launch DS-FL
  (TWiLight Menu++ version), what you did and what happened. A photo of the screen helps.
- **Pull requests:** keep them small and focused. Follow `DESIGN.md` for anything on screen and include
  before/after screenshots from the simulator (`tests/build_sim.sh`, `tests/run_sim.sh`).
- **Checks:** `clang-format` must be clean and the tests in `.github/workflows/build.yml` must pass.
  The build has no warnings.
- **Sounds:** only add samples you made yourself or that are licensed for redistribution, and say where
  they come from.

By contributing you agree that your work is released under the GPL-3.0, like the rest of DS-FL.
