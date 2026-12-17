TARGET = native_tyrian
ENGINE ?= $(NATIVE_ROOT)/out/external/opentyrian
SRCS = $(filter-out $(ENGINE)/src/video.c,$(wildcard $(ENGINE)/src/*.c))
OBJS = $(patsubst $(ENGINE)/src/%.c,engine_%.o,$(SRCS)) entry.o controls.o text_input.o native_video.o port_common.o port_keyboard.o port_psp.o
INCDIR = $(ENGINE)/src $(NATIVE_ROOT)/runtime/include $(PSPDEV)/psp/include/SDL2
ifeq ($(NATIVE_NUKED_OPL),1)
OBJS += nuked_opl3.o
INCDIR += $(NATIVE_ROOT)/out/external/nuked-opl3
endif
ifeq ($(NATIVE_FMOPL),1)
INCDIR += $(NATIVE_ROOT)/out/fmopl
endif
CFLAGS = -std=gnu11 -O2 -G0 -Wall -Wextra -MMD -MP -ffunction-sections -fdata-sections -DSDL_MAIN_HANDLED -DTARGET_PSP -DTYRIAN_DIR='"data"' -DOPENTYRIAN_VERSION='"dos2psp-624e2f2"'
CFLAGS += $(NATIVE_DIAGNOSTIC_FLAGS)
ifeq ($(NATIVE_NUKED_OPL),1)
CFLAGS += -DNATIVE_NUKED_OPL
endif
ifeq ($(NATIVE_FMOPL),1)
CFLAGS += -DNATIVE_FMOPL
endif
ifneq ($(NATIVE_TYRIAN_MUSIC),1)
CFLAGS += -DNATIVE_TYRIAN_MUSIC_OFF
endif
ifeq ($(SELFTEST),1)
CFLAGS += -DNATIVE_SELFTEST
OBJS += scenario.o probe_bot.o probe_input.o probe_path.o probe_path_vectors.o
endif
LDFLAGS = -Wl,--gc-sections -Wl,--wrap=SDL_PollEvent -Wl,--wrap=JE_main -Wl,--wrap=JE_mainGamePlayerFunctions -Wl,--wrap=SDL_OpenAudioDevice
LDFLAGS += -Wl,--wrap=SDL_CloseAudioDevice -Wl,--wrap=SDL_LockAudioDevice -Wl,--wrap=SDL_UnlockAudioDevice -Wl,--wrap=SDL_PauseAudioDevice -Wl,--wrap=SDL_Delay
ifneq ($(NATIVE_TYRIAN_2000),1)
OBJS += storage_probe.o
LDFLAGS += -Wl,--wrap=userFileOpen
endif
LDFLAGS += -Wl,--wrap=JE_operation -Wl,--wrap=SDL_StartTextInput -Wl,--wrap=SDL_StopTextInput -Wl,--wrap=fade_palette
ifeq ($(SELFTEST),1)
LDFLAGS += -Wl,--wrap=titleScreen -Wl,--wrap=gameplaySelect -Wl,--wrap=episodeSelect -Wl,--wrap=difficultySelect -Wl,--wrap=JE_loadScreen -Wl,--wrap=JE_itemScreen -Wl,--wrap=JE_saveGame -Wl,--wrap=JE_loadGame -Wl,--wrap=JE_pauseGame -Wl,--wrap=JE_endLevelAni
endif
LIBS = -lSDL2 -lGL -lpspvram -lpspgu -lpspaudio -lpspvfpu -lpsphprm -lpsppower -lm
BUILD_PRX = 1
PSP_LARGE_MEMORY = 0
EXTRA_TARGETS = EBOOT.PBP
ifeq ($(NATIVE_TYRIAN_2000),1)
PSP_EBOOT_TITLE = OpenTyrian2000
CFLAGS += -DNATIVE_TYRIAN_2000 -DPORT_PSP_QUEUED_SWAP
else
PSP_EBOOT_TITLE = DOS2PSP Tyrian V2
endif
PSPSDK := $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
-include $(OBJS:.o=.d)
engine_%.o: $(ENGINE)/src/%.c
	$(CC) $(CFLAGS) -Dmain=tyrian_main -c $< -o $@
ifneq ($(NATIVE_TYRIAN_2000),1)
engine_game_menu.o: $(ENGINE)/src/game_menu.c $(NATIVE_ROOT)/scripts/prepare_tyrian_menu.py
	python3 $(NATIVE_ROOT)/scripts/prepare_tyrian_menu.py $< tyrian_game_menu.c
	$(CC) $(CFLAGS) -c tyrian_game_menu.c -o $@
endif
ifeq ($(NATIVE_OPL_FLOAT),1)
engine_opl.o: $(NATIVE_ROOT)/out/tyrian-opl/opl_float.c
	$(CC) $(CFLAGS) -fsingle-precision-constant -c $< -o $@
endif
ifeq ($(NATIVE_NUKED_OPL),1)
engine_opl.o: $(NATIVE_ROOT)/games/tyrian/opl_nuked.c
	$(CC) $(CFLAGS) -c $< -o $@
nuked_opl3.o: $(NATIVE_ROOT)/out/external/nuked-opl3/opl3.c
	$(CC) $(CFLAGS) -c $< -o $@
endif
ifeq ($(NATIVE_FMOPL),1)
engine_opl.o: $(NATIVE_ROOT)/games/tyrian/opl_fmopl.c
	$(CC) $(CFLAGS) -c $< -o $@
endif
entry.o: $(NATIVE_ROOT)/games/tyrian/entry.c
	$(CC) $(CFLAGS) -c $< -o $@
native_video.o: $(NATIVE_ROOT)/games/tyrian/native_video.c
	$(CC) $(CFLAGS) -c $< -o $@
storage_probe.o: $(NATIVE_ROOT)/games/tyrian/storage_probe.c
	$(CC) $(CFLAGS) -c $< -o $@
scenario.o: $(NATIVE_ROOT)/games/tyrian/scenario.c
	$(CC) $(CFLAGS) -c $< -o $@
probe_bot.o: $(NATIVE_ROOT)/games/tyrian/probe_bot.c
	$(CC) $(CFLAGS) -c $< -o $@
probe_path_vectors.o: $(NATIVE_ROOT)/games/tyrian/probe_path_vectors.c
	$(CC) $(CFLAGS) -c $< -o $@
probe_path.o: $(NATIVE_ROOT)/games/tyrian/probe_path.c
	$(CC) $(CFLAGS) -c $< -o $@
probe_input.o: $(NATIVE_ROOT)/games/tyrian/probe_input.c
	$(CC) $(CFLAGS) -c $< -o $@
controls.o: $(NATIVE_ROOT)/games/tyrian/controls.c
	$(CC) $(CFLAGS) -c $< -o $@
text_input.o: $(NATIVE_ROOT)/games/tyrian/text_input.c
	$(CC) $(CFLAGS) -c $< -o $@
port_keyboard.o: $(NATIVE_ROOT)/runtime/common/port_keyboard.c
	$(CC) $(CFLAGS) -c $< -o $@
port_common.o: $(NATIVE_ROOT)/runtime/common/port_common.c
	$(CC) $(CFLAGS) -c $< -o $@
port_psp.o: $(NATIVE_ROOT)/runtime/psp/port_psp.c
	$(CC) $(CFLAGS) -c $< -o $@
