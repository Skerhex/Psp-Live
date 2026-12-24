# PSP-Live for PS Vita

Same program as the PSP version, shown 2x on the 960x544 screen. The front touch screen moves and
presses the pointer; the buttons, the left stick and the d-pad work as on the PSP (L1/R1 = L/R).

Build: install VitaSDK, `export VITASDK=...`, then `make -C vita`. Result: `vita/build/PSP-Live.vpk`.

Files live in `ux0:data/PSP-Live/data` (samples, kits, projects, exports).
The Vita has no headphone sensor an app can read, so wear headphones when you use the monitor.
