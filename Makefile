#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# Cowhop 3DS - unofficial fan port
#---------------------------------------------------------------------------------
TARGET		:=	cowhop
BUILD		:=	build
SOURCES		:=	source
DATA		:=	data_bin
INCLUDES	:=	source
GRAPHICS	:=	gfx
ROMFS		:=	romfs
GFXBUILD	:=	$(ROMFS)/gfx

APP_TITLE	:=	Cowhop
APP_DESCRIPTION	:=	Hop higher! (fan port)
APP_AUTHOR	:=	Cowbelly Studio / 3DS port
ICON		:=	icon.png

# Version: shown in the credits, stamped on the .cia, and the achievements' @version name
VER_MAJOR	:=	1
VER_MINOR	:=	0
VER_MICRO	:=	0
VERSION		:=	$(VER_MAJOR).$(VER_MINOR)$(if $(filter-out 0,$(VER_MICRO)),.$(VER_MICRO))

#---------------------------------------------------------------------------------
ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS	:=	-g -Wall -O2 -mword-relocations \
			-ffunction-sections \
			$(ARCH)

CFLAGS	+=	$(INCLUDE) -D__3DS__ -DAPP_VERSION=\"$(VERSION)\"

CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++11
ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

# Music decoders from devkitPro pacman (all optional; WAV always works):
#   OGG (the game's own radio tracks + your .ogg songs): pacman -S 3ds-libvorbisidec
#   MP3 (your .mp3 songs on the SD card):              pacman -S 3ds-mpg123
AUDIOLIBS :=
ifneq ($(wildcard $(PORTLIBS)/include/tremor/ivorbisfile.h),)
CFLAGS	+= -DHAVE_TREMOR
AUDIOLIBS += -lvorbisidec -logg
else
$(info [cowhop] Tremor not found in $(PORTLIBS): building WITHOUT the radio's own music. Install it with: pacman -S 3ds-libvorbisidec)
endif
ifneq ($(wildcard $(PORTLIBS)/include/mpg123.h),)
CFLAGS	+= -DHAVE_MPG123
AUDIOLIBS += -lmpg123
else
$(info [cowhop] mpg123 not found: .mp3 songs on the SD card are skipped. Install it with: pacman -S 3ds-mpg123)
endif
LIBS	:= -lcitro2d -lcitro3d $(AUDIOLIBS) -lctru -lm

LIBDIRS	:= $(PORTLIBS) $(CTRULIB)

#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
			$(foreach dir,$(GRAPHICS),$(CURDIR)/$(dir)) \
			$(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
PICAFILES	:=
SHLISTFILES	:=
GFXFILES	:=	$(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.t3s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export T3XFILES		:=	$(GFXFILES:.t3s=.t3x)
export OFILES_SOURCES 	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES))
export OFILES 		:=	$(OFILES_BIN) $(OFILES_SOURCES)
export HFILES		:=	$(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export ROMFS_T3XFILES	:=	$(patsubst %.t3s, $(GFXBUILD)/%.t3x, $(GFXFILES))
export _3DSXDEPS	:=	$(if $(NO_SMDH),,$(OUTPUT).smdh)

ifeq ($(strip $(ICON)),)
	icons := $(wildcard *.png)
	ifneq (,$(findstring $(TARGET).png,$(icons)))
		export APP_ICON := $(TOPDIR)/$(TARGET).png
	else
		ifneq (,$(findstring icon.png,$(icons)))
			export APP_ICON := $(TOPDIR)/icon.png
		endif
	endif
else
	export APP_ICON := $(TOPDIR)/$(ICON)
endif

ifeq ($(strip $(NO_SMDH)),)
	export _3DSXFLAGS += --smdh=$(CURDIR)/$(TARGET).smdh
endif

ifneq ($(ROMFS),)
	export _3DSXFLAGS += --romfs=$(CURDIR)/$(ROMFS)
endif

.PHONY: all clean cia achievements

all: $(BUILD) $(GFXBUILD) $(DEPSDIR) $(ROMFS_T3XFILES)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

$(BUILD):
	@mkdir -p $@

ifneq ($(GFXBUILD),$(BUILD))
$(GFXBUILD):
	@mkdir -p $@
endif

ifneq ($(DEPSDIR),$(BUILD))
$(DEPSDIR):
	@mkdir -p $@
endif

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).3dsx $(OUTPUT).smdh $(TARGET).elf $(GFXBUILD) $(TARGET).cia

# .cia (installs to the HOME Menu with FBI). Needs makerom + bannertool on your PATH
# or next to this Makefile: github.com/3DSGuy/Project_CTR (makerom) and
# a bannertool release (originally github.com/Steveice10/bannertool).
MAKEROM    ?= $(firstword $(wildcard ./makerom.exe ./makerom) makerom)
BANNERTOOL ?= $(firstword $(wildcard ./bannertool.exe ./bannertool) bannertool)

cia: all
	@echo building $(TARGET).cia ...
	@$(BANNERTOOL) makebanner -i cia/banner.png -a cia/banner.wav -o $(BUILD)/banner.bnr
	@$(BANNERTOOL) makesmdh -s "$(APP_TITLE)" -l "$(APP_DESCRIPTION)" -p "$(APP_AUTHOR)" -i $(ICON) -o $(BUILD)/icon.icn
	@$(MAKEROM) -f cia -o $(TARGET).cia -elf $(TARGET).elf -rsf cia/cowhop.rsf -icon $(BUILD)/icon.icn -banner $(BUILD)/banner.bnr -exefslogo -target t \
		-major $(VER_MAJOR) -minor $(VER_MINOR) -micro $(VER_MICRO)
	@echo built ... $(TARGET).cia "(version $(VERSION))"
	@NM=$(PREFIX)nm VERSION=$(VERSION) bash tools/make_achievements.sh $(TARGET).elf $(BUILD)/icon.icn

# 3DS Achievements list for this build (`make cia` does this too); see tools/make_achievements.sh
achievements: all
	@NM=$(PREFIX)nm VERSION=$(VERSION) bash tools/make_achievements.sh $(TARGET).elf $(BUILD)/icon.icn

$(GFXBUILD)/%.t3x	:	%.t3s
	@echo $(notdir $<)
	@tex3ds -i $< -o $@

#---------------------------------------------------------------------------------
else

$(OUTPUT).3dsx	:	$(OUTPUT).elf $(_3DSXDEPS)

$(OFILES_SOURCES) : $(HFILES)

$(OUTPUT).elf	:	$(OFILES)

%.bin.o	%_bin.h :	%.bin
	@echo $(notdir $<)
	@$(bin2o)

-include $(DEPSDIR)/*.d

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
