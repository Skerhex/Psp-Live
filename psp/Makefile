# Builds EBOOT.PBP for PSP. Needs the PSPDEV toolchain: https://pspdev.github.io
TARGET = DSFL
OBJS = \
	../source/audio_ds.o \
	../source/analyze.o \
	../source/browser.o \
	../source/chop.o \
	../source/engine.o \
	../source/export.o \
	../source/gfx.o \
	../source/history.o \
	../source/instr.o \
	../source/main.o \
	../source/midi.o \
	../source/midi_import.o \
	../source/mixer.o \
	../source/panel.o \
	../source/params.o \
	../source/project.o \
	../source/qr.o \
	../source/share.o \
	../source/skin.o \
	../source/songs.o \
	../source/storage.o \
	../source/synthkit.o \
	../source/syrum/params.o \
	../source/syrum/presets.o \
	../source/syrum/synth.o \
	../source/syrum/ui.o \
	../source/syrum/hires.o \
	../source/syrum_host.o \
	../source/tutorial.o \
	../source/ui.o \
	../source/ui_ds.o \
	../source/ui_splash.o \
	../source/view_browser.o \
	../source/view_help.o \
	../source/view_kbd.o \
	../source/view_menu.o \
	../source/view_mixer.o \
	../source/view_pads.o \
	../source/view_piano.o \
	../source/view_playlist.o \
	../source/view_live.o \
	../source/perf.o \
	../source/view_plugin.o \
	../source/view_rack.o \
	../source/view_web.o \
	../source/vis.o \
	../source/wav.o \
	../source/wifi.o \
	ds_compat.o \
	rec.o \
	tune.o \
	input.o \
	compose.o \
	guide.o intro.o \
	net_psp.o \
	plat_psp.o

INCDIR = include . ../source
CFLAGS = -O2 -G0 -Wall -std=gnu11 -funsigned-char -DDSFL_PSP
LIBS = -lpspaudio -lpsphprm -lpsppower -lpspfpu -lm

BUILD_PRX = 1
PSP_FW_VERSION = 600
PSP_LARGE_MEMORY = 1

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP-Live
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG

PSPSDK := $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

# the start screen is all arithmetic per pixel
intro.o: CFLAGS += -O3 -ffast-math
