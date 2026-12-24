NAME          := DS-FL
GAME_TITLE    := DS-FL
GAME_SUBTITLE := Pocket beat lab
GAME_AUTHOR   := y2krazy
GAME_ICON     := icon.bmp

SOURCEDIRS    := source
INCLUDEDIRS   := source

ifeq ($(BLOCKSDS),)
  ifneq ($(wildcard /opt/wonderful/thirdparty/blocksds/core),)
    BLOCKSDS := /opt/wonderful/thirdparty/blocksds/core
  else
    BLOCKSDS := /opt/blocksds/core
  endif
endif

ARM7ELF       := $(BLOCKSDS)/sys/arm7/main_core/arm7_dswifi_maxmod.elf
LIBS          := -ldswifi9 -lmm9 -lnds9
LIBDIRS       := $(BLOCKSDS)/libs/maxmod $(BLOCKSDS)/libs/dswifi
CFLAGS        += -O2 -Wall
LDFLAGS       += -Wl,--defsym=__dtcm_data_size=7168

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
