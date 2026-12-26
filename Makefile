# SPDX-License-Identifier: CC0-1.0
#
# SPDX-FileContributor: Antonio Niño Díaz, 2023-2026

export BLOCKSDS			?= /opt/blocksds/core
export BLOCKSDSEXT		?= /opt/blocksds/external

export WONDERFUL_TOOLCHAIN	?= /opt/wonderful
ARM_NONE_EABI_PATH	?= $(WONDERFUL_TOOLCHAIN)/toolchain/gcc-arm-none-eabi/bin/

# User config
# ===========

NAME		:= koboldland

GAME_TITLE	:= koboLdLand
GAME_SUBTITLE	:= Built with BlocksDS
GAME_AUTHOR	:= koboLdLand csapat
GAME_ICON	:= icon.gif

# A compile_commands.json file is created if this is set to 1
COMPDB		:= 0

# DLDI and internal SD slot of DSi
# --------------------------------

# Root folder of the SD image
SDROOT		:= sdroot
# Name of the generated image it "DSi-1.sd" for no$gba in DSi mode
SDIMAGE		:= image.bin

# Source code paths
# -----------------

SOURCEDIRS	:= source
INCLUDEDIRS	:= source content
GFXDIRS		:= graphics
BINDIRS		:= data
AUDIODIRS	:= audio
# List of folders to combine into the root of NitroFS:
NITROFSDIR	:=

# Defines passed to all files
# ---------------------------

DEFINES		:=

# Libraries
# ---------

# The network module needs an ARM7 core with dswifi. Wifi_InitDefault() hangs
# without it.
ARM7ELF		:= $(BLOCKSDS)/sys/arm7/main_core/arm7_dswifi_maxmod.elf

LIBS		:= -ldswifi9_noip -lmm9 -lnds9
LIBDIRS		:= $(BLOCKSDS)/libs/dswifi \
		   $(BLOCKSDS)/libs/maxmod \
		   $(BLOCKSDS)/libs/libnds

# Build artifacts
# ---------------

BUILDDIR	:= build/$(NAME)
ELF		:= build/$(NAME).elf
DUMP		:= build/$(NAME).dump
MAP		:= build/$(NAME).map
ROM		:= $(NAME).nds

# If NITROFSDIR is set, the soundbank created by mmutil will be saved to NitroFS
SOUNDBANKINFODIR	:= $(BUILDDIR)/maxmod
ifeq ($(strip $(NITROFSDIR)),)
    SOUNDBANKDIR	:= $(BUILDDIR)/maxmod
    MMUTIL_FLAGS    :=
else
    SOUNDBANKDIR	:= $(BUILDDIR)/maxmod_nitrofs
    MMUTIL_FLAGS    := -D
endif

# Tools
# -----

PREFIX		:= $(ARM_NONE_EABI_PATH)arm-none-eabi-
CC		:= $(PREFIX)gcc
CXX		:= $(PREFIX)g++
LD		:= $(PREFIX)gcc
OBJCOPY		:= $(PREFIX)objcopy
OBJDUMP		:= $(PREFIX)objdump
MKDIR		:= mkdir
RM		:= rm -rf

# Verbose flag
# ------------

ifeq ($(VERBOSE),1)
V		:=
else
V		:= @
endif

# Source files
# ------------

ifneq ($(BINDIRS),)
    SOURCES_BIN	:= $(shell find -L $(BINDIRS) -name "*.bin")
    INCLUDEDIRS	+= $(addprefix $(BUILDDIR)/,$(BINDIRS))
endif
ifneq ($(GFXDIRS),)
    SOURCES_PNG	:= $(shell find -L $(GFXDIRS) -name "*.png")
    INCLUDEDIRS	+= $(addprefix $(BUILDDIR)/,$(GFXDIRS))
endif
ifneq ($(AUDIODIRS),)
    SOURCES_AUDIO	:= $(shell find -L $(AUDIODIRS) -regex '.*\.\(it\|mod\|s3m\|wav\|xm\)')
    ifneq ($(SOURCES_AUDIO),)
        INCLUDEDIRS	+= $(SOUNDBANKINFODIR)
    endif
endif

SOURCES_S	+= $(shell find -L $(SOURCEDIRS) -name "*.s")
SOURCES_C	+= $(shell find -L $(SOURCEDIRS) -name "*.c")
SOURCES_CPP	+= $(shell find -L $(SOURCEDIRS) -name "*.cpp")

# Compiler and linker flags
# -------------------------

DEFINES		+= -D__NDS__ -D__BLOCKSDS__ -DARM9

ARCH		:= -mthumb -mcpu=arm946e-s+nofp

SPECS		:= $(BLOCKSDS)/sys/crts/ds_arm9.specs

WARNFLAGS	:= -Wall

ifeq ($(SOURCES_CPP),)
	LIBS	+= -lc
else
	LIBS	+= -lstdc++ -lc
endif

INCLUDEFLAGS	:= $(foreach path,$(INCLUDEDIRS),-I$(path)) \
		   $(foreach path,$(LIBDIRS),-I$(path)/include)

LIBDIRSFLAGS	:= $(foreach path,$(LIBDIRS),-L$(path)/lib)

ASFLAGS		+= -x assembler-with-cpp $(INCLUDEFLAGS) $(DEFINES) \
		   $(ARCH) -ffunction-sections -fdata-sections \
		   -specs=$(SPECS)

CFLAGS		+= $(WARNFLAGS) $(INCLUDEFLAGS) $(DEFINES) \
		   $(ARCH) -Os -ffunction-sections -fdata-sections \
		   -specs=$(SPECS)

CXXFLAGS	+= $(WARNFLAGS) $(INCLUDEFLAGS) $(DEFINES) \
		   $(ARCH) -O2 -ffunction-sections -fdata-sections \
		   -fno-exceptions -fno-rtti \
		   -specs=$(SPECS)

LDFLAGS		+= $(ARCH) $(LIBDIRSFLAGS) -Wl,-Map,$(MAP) $(DEFINES) \
		   -Wl,--start-group $(LIBS) -Wl,--end-group -specs=$(SPECS)

# Intermediate build files
# ------------------------

OBJS_ASSETS	:= $(addsuffix .o,$(addprefix $(BUILDDIR)/,$(SOURCES_BIN))) \
		   $(addsuffix .o,$(addprefix $(BUILDDIR)/,$(SOURCES_PNG)))

HEADERS_ASSETS	:= $(patsubst %.bin,%_bin.h,$(addprefix $(BUILDDIR)/,$(SOURCES_BIN))) \
		   $(patsubst %.png,%.h,$(addprefix $(BUILDDIR)/,$(SOURCES_PNG)))

ifneq ($(SOURCES_AUDIO),)
    ifeq ($(strip $(NITROFSDIR)),)
        OBJS_ASSETS		+= $(SOUNDBANKDIR)/soundbank.c.o
    endif
    HEADERS_ASSETS	+= $(SOUNDBANKINFODIR)/soundbank.h
endif

OBJS_SOURCES	:= $(addsuffix .o,$(addprefix $(BUILDDIR)/,$(SOURCES_S))) \
		   $(addsuffix .o,$(addprefix $(BUILDDIR)/,$(SOURCES_C))) \
		   $(addsuffix .o,$(addprefix $(BUILDDIR)/,$(SOURCES_CPP)))

# Az alap DS memóriája szűk. A gyakran futó rajzolás és szimuláció
# marad sebességre optimalizálva, a többi C modul méretre fordul.
FAST_C := world_draw gfx creature fx camera net net_party explore hero arena panel ui
$(addprefix $(BUILDDIR)/source/,$(addsuffix .c.o,$(FAST_C))): CFLAGS += -O2

OBJS		:= $(OBJS_ASSETS) $(OBJS_SOURCES)

DEPS		:= $(OBJS:.o=.d)

# A legtöbbet számoló modulok ARM kódra fordulnak: Thumb módban az ARM946E-S nem
# tud 64 bites szorzást, ezért ott minden fx_mul és minden állandóval osztás
# könyvtári hívás. A többi marad Thumb, mert az kisebb, és jobban elfér a
# gyorsítótárban.
ARM_MODULES	:= baked bridges camera camps chart creature drawing effects fx gfx ground kobold kobold_head herds land list minimap nodes panel plan roads route shape slope ui voice ways world world_draw

$(patsubst %,$(BUILDDIR)/source/%.c.o,$(ARM_MODULES)): ARCH := -marm -mcpu=arm946e-s+nofp

# Targets
# -------

.PHONY: all bake clean dump dldipatch sdimage test

all: $(ROM)

ifneq ($(strip $(NITROFSDIR)),)
# Additional arguments for ndstool
NDSTOOL_ARGS	:= -d $(NITROFSDIR)

ifneq ($(SOURCES_AUDIO),)
    NDSTOOL_ARGS	+= -d $(SOUNDBANKDIR)
endif

# Make the NDS ROM depend on the filesystem only if it is needed
$(ROM): $(NITROFSDIR)
endif

# Combine the title strings
ifeq ($(strip $(GAME_SUBTITLE)),)
    GAME_FULL_TITLE := $(GAME_TITLE);$(GAME_AUTHOR)
else
    GAME_FULL_TITLE := $(GAME_TITLE);$(GAME_SUBTITLE);$(GAME_AUTHOR)
endif

$(ROM): $(ELF)
	@echo "  NDSTOOL $@"
	$(V)$(BLOCKSDS)/tools/ndstool/ndstool -c $@ \
		-7 $(ARM7ELF) -9 $(ELF) \
		-b $(GAME_ICON) "$(GAME_FULL_TITLE)" \
		$(NDSTOOL_ARGS)

$(ELF): $(OBJS)
	@echo "  LD      $@"
	$(V)$(LD) -o $@ $(OBJS) $(LDFLAGS)

$(DUMP): $(ELF)
	@echo "  OBJDUMP   $@"
	$(V)$(OBJDUMP) -h -C -S $< > $@

dump: $(DUMP)

# A játékszabályok tesztje a saját gépen fut, BlocksDS nem kell hozzá.
HOSTCC		?= cc
# A világ rajza: a tervrajztól a mezőkig.
WORLD_C		:= source/world.c source/load.c source/drawing.c source/shape.c source/plan.c source/land.c source/ways.c source/roads.c source/bridges.c source/baked.c source/delve_plan.c

# A gazda szabályai: minden, amire a net_party.c épít.
PARTY_C		= source/net_party.c source/knacks.c source/boons.c source/vows.c source/air.c source/elements.c source/traits.c source/grudge.c source/prizes.c source/waves.c source/mafia.c source/rovers.twl.c source/mafia_ties.c source/jobs.c source/errands.c source/wages.c source/rests.c source/stack.c source/lug.c source/maps_host.c source/carry.c source/den.c source/craft_net.c source/pets.c source/pals.c source/shops.c source/nodes.c source/camps.c source/packs.c source/hall.c source/delve.c source/trial.c source/corpses.c source/sets.c source/events.c source/feats.c source/search.c source/grades.c source/powers.c source/tame.c source/tame_data.c source/tavern.c source/casino.c source/roulette.c source/blackjack.c source/poker.c source/slots.c source/tricks.c source/boss.c source/journal.c source/regions.c $(WORLD_C) source/fx.c $(RULES_C)

RULES_C		:= source/breeds.c source/boon_data.c source/fates.c source/fate_table.c source/repute.c source/rover_ties.c source/bestiary.c source/lore.c source/ink.c source/maps.c source/orders.c source/combat.c source/content.c source/craft.c source/drop_table.c source/duties.c source/hall_id.c source/look.c source/loot.c source/parts.c source/trades.c source/paint.c source/rng.c \
		   source/skills.c source/stats.c

# A táborok, a lelőhelyek és a nagytérkép kiszámolása. A tájat, a fajokat vagy a
# műhelyeket érintő változás után kell, a data/world.bin a repóba kerül.
# A szabadban álló lakók helye a town.c táblájából: melléjük nem sütünk szörnytábort.
FOLK_SPOTS	= LC_ALL=C sed -nE 's/^ +\{ "[^"]+", ([0-9]+), ([0-9]+),.*/{ \1, \2 },/p' source/town.c > build/folk_spots.h
BAKE		= $(HOSTCC) -std=gnu11 -O2 -ffp-contract=off -Wall -Wextra -Ibuild -Itools -Isource -Icontent \
		-o build/bake tools/bake.c tools/walk.c tools/escape.c source/slope.c tools/lay.c source/journal.c source/regions.c source/nodes.c source/packs.c source/fx.c $(WORLD_C) $(RULES_C) -lm
bake:
	@$(MKDIR) -p build
	$(V)$(FOLK_SPOTS)
	$(V)$(BAKE)
	$(V)./build/bake data/world.bin

test:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/rules_test tests/rules_test.c $(RULES_C)
	$(V)./build/rules_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/look_test tests/look_test.c source/gear.c $(RULES_C)
	$(V)./build/look_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Itools/preview -Isource -Icontent \
		-o build/grip_test tests/grip_test.c source/grip.c source/fx.c -lm
	$(V)./build/grip_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/net_party_test tests/net_party_test.c source/wire.c $(PARTY_C)
	$(V)./build/net_party_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/depth_test tests/depth_test.c $(PARTY_C)
	$(V)./build/depth_test
	$(V)$(HOSTCC) -std=gnu11 -O1 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Isource -Icontent \
		-o build/delve_test tests/delve_test.c source/journal.c source/packs.c source/regions.c $(WORLD_C) source/fx.c $(RULES_C)
	$(V)./build/delve_test
	$(V)$(HOSTCC) -std=gnu11 -O2 -Wall -Wextra -Werror -g -Itests/stub -Isource -Icontent \
		-o build/solo_test tests/solo_test.c source/prefs.c source/save.c source/names.c source/wire.c $(PARTY_C)
	$(V)./build/solo_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Isource -Icontent \
		-o build/tips_test tests/tips_test.c source/tips.c
	$(V)./build/tips_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Isource -Icontent \
		-o build/quests_test tests/quests_test.c source/journal.c source/packs.c source/regions.c $(WORLD_C) source/fx.c $(RULES_C)
	$(V)./build/quests_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Itests/stub -Isource -Icontent \
		-o build/daily_test tests/daily_test.c source/daily.c $(RULES_C)
	$(V)./build/daily_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Isource -Icontent \
		-o build/renown_test tests/renown_test.c source/renown.c $(PARTY_C)
	$(V)./build/renown_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/journey_test tests/journey_test.c source/wire.c $(PARTY_C)
	$(V)./build/journey_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/live_test tests/live_test.c source/wire.c $(PARTY_C)
	$(V)./build/live_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Isource -Icontent \
		-o build/breeds_test tests/breeds_test.c source/dialog.c source/dialog_text.twl.c source/wire.c $(PARTY_C)
	$(V)./build/breeds_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Itests/stub -Isource -Icontent -o build/flight_test tests/flight_test.c source/ride.c source/slope.c source/wire.c $(PARTY_C)
	$(V)./build/flight_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/boss_test tests/boss_test.c source/sing.c $(PARTY_C)
	$(V)./build/boss_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O2 \
		-fsanitize=address,undefined -Itests/stub -Isource -Icontent \
		-o build/craft_test tests/craft_test.c source/craft_game.c source/fx.c $(RULES_C)
	$(V)./build/craft_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Itests/stub -Isource -Icontent \
		-o build/quest_game_test tests/quest_game_test.c source/fx.c source/rng.c -lm
	$(V)./build/quest_game_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Itests/stub -Isource -Icontent \
		-o build/dialog_test tests/dialog_test.c source/prefs.c source/vows.c source/air.c source/mafia_ties.c source/jobs.c source/errands.c source/shops.c source/craft_work.c source/packs.c source/pocket.c source/corpses.c source/nodes.c source/dialog.c source/dialog_text.twl.c source/talk.c source/folk.c source/quests.c source/prowl.c source/renown.c source/daily.c source/prizes.c source/town.c source/town_talk.twl.c source/marks.c source/journal.c source/regions.c $(WORLD_C) source/fx.c $(RULES_C)
	$(V)./build/dialog_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/save_test tests/save_test.c source/mafia_ties.c source/jobs.c source/errands.c source/packs.c source/save.c source/names.c source/carry.c source/den.c source/journal.c source/tame_data.c source/regions.c $(WORLD_C) source/fx.c $(RULES_C)
	$(V)./build/save_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Itests/stub -Isource -Icontent \
		-o build/radio_test tests/radio_test.c source/prefs.c source/save.c source/names.c source/wire.c $(PARTY_C)
	$(V)./build/radio_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O2 \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/slots_test tests/slots_test.c source/slots.c source/rng.c
	$(V)./build/slots_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O1 \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/casino_test tests/casino_test.c source/casino_felt.c source/wire.c $(PARTY_C)
	$(V)./build/casino_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/music_test tests/music_test.c source/songs.c $(PARTY_C)
	$(V)./build/music_test

# A teszteknél a szabályokhoz tartozik, mint a skills.c
RULES_C		+= source/talents.c

# Külön szabály, hogy a fenti hosszú lista ne változzon miatta.
test: test-talents
.PHONY: test-talents
test-talents:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O1 \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/talents_test tests/talents_test.c source/skill_text.c $(PARTY_C)
	$(V)./build/talents_test

test: test-calling
.PHONY: test-calling
test-calling:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/calling_test tests/calling_test.c $(PARTY_C)
	$(V)./build/calling_test
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Isource -Icontent \
		-o build/fates_test tests/fates_test.c $(PARTY_C)
	$(V)./build/fates_test

test: test-bestiary
.PHONY: test-bestiary
test-bestiary:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/bestiary_test tests/bestiary_test.c $(PARTY_C)
	$(V)./build/bestiary_test

test: test-camera
.PHONY: test-camera
test-camera:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
		-Itests/stub -Isource -Icontent \
		-o build/camera_test tests/camera_test.c source/fx.c -lm
	$(V)./build/camera_test

test: test-folk
.PHONY: test-folk
test-folk:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
		-Itests/stub -Isource -Icontent \
		-o build/folk_test tests/folk_test.c source/folk.c source/fx.c -lm
	$(V)./build/folk_test

test: test-paint-ui
.PHONY: test-paint-ui
test-paint-ui:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Itests/stub -Isource -Icontent \
		-o build/paint_ui_test tests/paint_ui_test.c source/paint_ui.c source/gear.c source/fx.c $(RULES_C)
	$(V)./build/paint_ui_test

test: test-chart
.PHONY: test-chart
test-chart:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O1 \
		-fsanitize=address,undefined -Itests/stub -Isource -Icontent \
		-o build/chart_test tests/chart_test.c source/prefs.c source/town.c source/town_talk.twl.c source/marks.c source/folk.c source/names.c source/craft_work.c source/pocket.c source/dialog.c source/dialog_text.twl.c source/talk.c source/quests.c source/agenda.c source/prowl.c source/renown.c source/daily.c $(PARTY_C)
	$(V)./build/chart_test

test: test-ink
.PHONY: test-ink
test-ink:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/ink_test tests/ink_test.c $(PARTY_C)
	$(V)./build/ink_test

test: test-glide
.PHONY: test-glide
test-glide:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g \
		-fsanitize=address,undefined -Isource \
		-o build/glide_test tests/glide_test.c source/glide.c
	$(V)./build/glide_test

test: test-slope
.PHONY: test-slope
test-slope:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O1 \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/slope_test tests/slope_test.c source/slope.c source/regions.c $(WORLD_C) source/fx.c source/packs.c source/nodes.c $(RULES_C)
	$(V)./build/slope_test

test: test-rests
.PHONY: test-rests
test-rests:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O1 \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/rests_test tests/rests_test.c $(PARTY_C)
	$(V)./build/rests_test

test: test-arrive
.PHONY: test-arrive
test-arrive:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O1 \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/arrive_test tests/arrive_test.c source/arrive.c $(PARTY_C)
	$(V)./build/arrive_test

test: test-mafia
.PHONY: test-mafia
test-mafia:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O1 \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/mafia_test tests/mafia_test.c $(PARTY_C)
	$(V)./build/mafia_test

test: test-rovers
.PHONY: test-rovers
test-rovers:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -g -O1 \
		-fsanitize=address,undefined -Isource -Icontent \
		-o build/rovers_test tests/rovers_test.c source/rover_text.twl.c source/save.c source/names.c source/wire.c $(PARTY_C)
	$(V)./build/rovers_test

# A repóban lévő data/world.bin a mostani tájhoz és fajokhoz készült-e.
test: test-baked
.PHONY: test-baked
test-baked:
	@$(MKDIR) -p build
	$(V)$(FOLK_SPOTS)
	$(V)$(BAKE)
	$(V)./build/bake build/world.bin
	$(V)cmp build/world.bin data/world.bin || (echo "A data/world.bin régi: make bake" && false)

# Minden küldetéshely, tábor és lelőhely elérhető-e gyalog.
test: test-walk
.PHONY: test-walk
test-walk:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -O2 -Wall -Wextra -Werror -Itools -Isource -Icontent \
		-o build/walk_test tests/walk_test.c tools/walk.c tools/escape.c source/slope.c source/journal.c source/regions.c source/nodes.c source/packs.c source/fx.c $(WORLD_C) $(RULES_C)
	$(V)./build/walk_test

# Minden út és híd járható-e végig, ugrás nélkül, mindkét irányba.
test: test-road
.PHONY: test-road
test-road:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -O2 -Wall -Wextra -Werror -Itools -Isource -Icontent \
		-o build/road_test tests/road_test.c tools/lay.c source/slope.c source/regions.c source/nodes.c source/packs.c source/journal.c source/fx.c $(WORLD_C) $(RULES_C) -lm
	$(V)./build/road_test

# A küldetések útja: a mutatott nyomon, ugrás nélkül oda is lehet-e érni.
test: test-route
.PHONY: test-route
test-route:
	@$(MKDIR) -p build
	$(V)$(HOSTCC) -std=gnu11 -O2 -Wall -Wextra -Werror -Isource -Icontent \
		-o build/route_test tests/route_test.c source/route.c source/trail.c source/footing.c source/slope.c source/regions.c source/nodes.c source/packs.c source/journal.c source/fx.c $(WORLD_C) $(RULES_C)
	$(V)./build/route_test

clean:
	@echo "  CLEAN"
	$(V)$(RM) $(ROM) $(DUMP) build $(SDIMAGE) compile_commands.json

sdimage:
	@echo "  MKFATIMG $(SDIMAGE) $(SDROOT)"
	$(V)$(BLOCKSDS)/tools/mkfatimg/mkfatimg -t $(SDROOT) $(SDIMAGE)

dldipatch: $(ROM)
	@echo "  DLDIPATCH $(ROM)"
	$(V)$(BLOCKSDS)/tools/dldipatch/dldipatch patch \
		$(BLOCKSDS)/sys/dldi_r4/r4tf.dldi $(ROM)

ifeq ($(COMPDB),1)
# Add an additional dependency to the "all" rule
all: compile_commands.json

compile_commands.json: $(OBJS)
	@echo "  MERGE   compile_commands.json"
	$(V)$(WONDERFUL_TOOLCHAIN)/bin/wf-compile-commands-merge $@ $(patsubst %.o,%.cc.json,$^)
endif

# Rules
# -----

ifeq ($(COMPDB),1)

$(BUILDDIR)/%.s.o : %.s
	@echo "  AS      $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CC) $(ASFLAGS) -MMD -MP -c -MJ $(patsubst %.o,%.cc.json,$@) -o $@ $<

$(BUILDDIR)/%.c.o : %.c
	@echo "  CC      $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CC) $(CFLAGS) -MMD -MP -c -MJ $(patsubst %.o,%.cc.json,$@) -o $@ $<

$(BUILDDIR)/%.arm.c.o : %.arm.c
	@echo "  CC      $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CC) $(CFLAGS) -MMD -MP -marm -mlong-calls -c -MJ $(patsubst %.o,%.cc.json,$@) -o $@ $<

$(BUILDDIR)/%.cpp.o : %.cpp
	@echo "  CXX     $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CXX) $(CXXFLAGS) -MMD -MP -c -MJ $(patsubst %.o,%.cc.json,$@) -o $@ $<

$(BUILDDIR)/%.arm.cpp.o : %.arm.cpp
	@echo "  CXX     $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CXX) $(CXXFLAGS) -MMD -MP -marm -mlong-calls -c -MJ $(patsubst %.o,%.cc.json,$@) -o $@ $<

else

$(BUILDDIR)/%.s.o : %.s
	@echo "  AS      $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CC) $(ASFLAGS) -MMD -MP -c -o $@ $<

$(BUILDDIR)/%.c.o : %.c
	@echo "  CC      $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

$(BUILDDIR)/%.arm.c.o : %.arm.c
	@echo "  CC      $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CC) $(CFLAGS) -MMD -MP -marm -mlong-calls -c -o $@ $<

$(BUILDDIR)/%.cpp.o : %.cpp
	@echo "  CXX     $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(BUILDDIR)/%.arm.cpp.o : %.arm.cpp
	@echo "  CXX     $<"
	@$(MKDIR) -p $(@D)
	$(V)$(CXX) $(CXXFLAGS) -MMD -MP -marm -mlong-calls -c -o $@ $<

endif

$(BUILDDIR)/%.bin.o $(BUILDDIR)/%_bin.h : %.bin
	@echo "  BIN2C   $<"
	@$(MKDIR) -p $(@D)
	$(V)$(BLOCKSDS)/tools/bin2c/bin2c $< $(@D)
	$(V)$(CC) $(CFLAGS) -MMD -MP -c -o $(BUILDDIR)/$*.bin.o $(BUILDDIR)/$*_bin.c

# A kaszinó két textúrája a DSi többletmemóriájába kerül, lásd source/casino_door.h.
$(BUILDDIR)/%.png.o $(BUILDDIR)/%.h : %.png %.grit
	@echo "  GRIT    $<"
	@$(MKDIR) -p $(@D)
	$(V)$(BLOCKSDS)/tools/grit/grit $< -ftc -W1 -o$(BUILDDIR)/$*
	$(V)$(CC) $(CFLAGS) -MMD -MP -c -o $(BUILDDIR)/$*.png.o $(BUILDDIR)/$*.c
	$(if $(findstring casino_,$*),$(V)$(OBJCOPY) --prefix-alloc-sections=.twl $(BUILDDIR)/$*.png.o)
	$(V)touch $(BUILDDIR)/$*.png.o $(BUILDDIR)/$*.h

ifneq ($(SOURCES_AUDIO),)

$(SOUNDBANKINFODIR)/soundbank.h: $(SOURCES_AUDIO)
	@echo "  MMUTIL  $^"
	@$(MKDIR) -p $(SOUNDBANKDIR)
	@$(MKDIR) -p $(SOUNDBANKINFODIR)
	$(V)$(BLOCKSDS)/tools/mmutil/mmutil $^ -d $(MMUTIL_FLAGS) \
		-o $(SOUNDBANKDIR)/soundbank.bin -h $(SOUNDBANKINFODIR)/soundbank.h

ifeq ($(strip $(NITROFSDIR)),)
$(SOUNDBANKDIR)/soundbank.c.o: $(SOUNDBANKINFODIR)/soundbank.h
	@echo "  BIN2C   soundbank.bin"
	$(V)$(BLOCKSDS)/tools/bin2c/bin2c $(SOUNDBANKDIR)/soundbank.bin \
		$(SOUNDBANKDIR)
	@echo "  CC.9    soundbank_bin.c"
	$(V)$(CC) $(CFLAGS) -MMD -MP -c -o $(SOUNDBANKDIR)/soundbank.c.o \
		$(SOUNDBANKDIR)/soundbank_bin.c
endif

endif

# All assets must be built before the source code
# -----------------------------------------------

$(SOURCES_S) $(SOURCES_C) $(SOURCES_CPP): $(HEADERS_ASSETS)

# Include dependency files if they exist
# --------------------------------------

-include $(DEPS)
