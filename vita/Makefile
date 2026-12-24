# Builds PSP-Live.vpk for the PS Vita. Needs VitaSDK (https://vitasdk.org): export VITASDK first.
TITLE_ID = PSPLIVE01
TITLE = PSP-Live
VERSION = 01.00
BUILD ?= build
# PUBLIC=1: no third-party sample kit inside (the plain sounds of the app), for downloads anyone can get
ifeq ($(PUBLIC),1)
DATA_ARGS = -a ../assets/kit-default=data/kit -a "../assets/kits-own-vita/Trap Nights=data/kits/Trap Nights" -a "../assets/kits-own-vita/Boom Bap Dust=data/kits/Boom Bap Dust" -a "../assets/kits-own-vita/Cold Plugs=data/kits/Cold Plugs"
else
DATA_ARGS = -a ../assets/kit-vita=data/kit -a "../assets/kits-own-vita/Trap Nights=data/kits/Trap Nights" -a "../assets/kits-own-vita/Boom Bap Dust=data/kits/Boom Bap Dust" -a "../assets/kits-own-vita/Cold Plugs=data/kits/Cold Plugs"
endif

SRCS = ../source/audio_ds.c ../source/analyze.c ../source/browser.c ../source/chop.c ../source/engine.c ../source/export.c ../source/gfx.c ../source/history.c ../source/instr.c ../source/main.c ../source/midi.c ../source/midi_import.c ../source/mixer.c ../source/panel.c ../source/params.c ../source/project.c ../source/qr.c ../source/share.c ../source/skin.c ../source/songs.c ../source/storage.c ../source/synthkit.c ../source/syrum/params.c ../source/syrum/presets.c ../source/syrum/synth.c ../source/syrum/ui.c ../source/syrum/hires.c ../source/syrum_host.c ../source/tutorial.c ../source/ui.c ../source/ui_ds.c ../source/ui_splash.c ../source/view_browser.c ../source/view_help.c ../source/view_kbd.c ../source/view_menu.c ../source/view_mixer.c ../source/view_pads.c ../source/view_piano.c ../source/view_playlist.c ../source/view_live.c ../source/perf.c ../source/view_plugin.c ../source/view_rack.c ../source/view_web.c ../source/vis.c ../source/wav.c ../source/wifi.c ../psp/ds_compat.c ../psp/rec.c ../psp/tune.c ../psp/input.c ../psp/compose.c ../psp/guide.c ../psp/intro.c ../psp/net_psp.c 
VSRC = plat_vita.c

PREFIX = $(VITASDK)/bin/arm-vita-eabi
CC = $(PREFIX)-gcc
CFLAGS = -O2 -Wall -std=gnu11 -funsigned-char -mfpu=neon -mfloat-abi=softfp -DDSFL_PSP -DDSFL_VITA -DDSFL_OUT48 -I../psp/include -I../psp -I../source
LIBS = -lSceDisplay_stub -lSceCtrl_stub -lSceTouch_stub -lSceAudio_stub -lSceAudioIn_stub -lSceLibKernel_stub -lSceSysmem_stub -lScePower_stub -lm
OBJS = $(addprefix $(BUILD)/,$(subst /,_,$(SRCS:.c=.o))) $(BUILD)/plat_vita.o

all: $(BUILD)/PSP-Live.vpk

$(BUILD)/main.dummy:
	@mkdir -p $(BUILD)
	@touch $@

define RULE
$(BUILD)/$(subst /,_,$(1:.c=.o)): $(1) | $(BUILD)/main.dummy
	$(CC) $(CFLAGS) $(if $(filter ../source/main.c,$(1)),-Dmain=dsfl_main) $(if $(filter ../psp/intro.c,$(1)),-O3 -ffast-math) -c $(1) -o $$@
endef
$(foreach s,$(SRCS),$(eval $(call RULE,$(s))))

$(BUILD)/plat_vita.o: plat_vita.c | $(BUILD)/main.dummy
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/eboot.elf: $(OBJS)
	$(CC) -Wl,-q -Wl,-z,nocopyreloc $(OBJS) $(LIBS) -o $@

$(BUILD)/eboot.bin: $(BUILD)/eboot.elf
	$(VITASDK)/bin/vita-elf-create $< $(BUILD)/eboot.velf
	$(VITASDK)/bin/vita-make-fself -c $(BUILD)/eboot.velf $@

$(BUILD)/param.sfo:
	$(VITASDK)/bin/vita-mksfoex -s TITLE_ID=$(TITLE_ID) -s APP_VER=$(VERSION) "$(TITLE)" $@

$(BUILD)/PSP-Live.vpk: FORCE $(BUILD)/eboot.bin $(BUILD)/param.sfo sce_sys/icon0.png sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/template.xml
	$(VITASDK)/bin/vita-pack-vpk -s $(BUILD)/param.sfo -b $(BUILD)/eboot.bin \
	  $(DATA_ARGS) \
	  -a sce_sys/icon0.png=sce_sys/icon0.png \
	  -a sce_sys/livearea/contents/bg.png=sce_sys/livearea/contents/bg.png \
	  -a sce_sys/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png \
	  -a sce_sys/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml $@

FORCE:
.PHONY: FORCE all clean

clean:
	rm -rf $(BUILD)
