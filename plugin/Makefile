# Modified from the Makefile in Gen6CTRPFrameworkOverhauled (samaBR85, GPL-3.0),
# itself from Gen6CTRPluginFramework (biometrix76). See THIRD-PARTY.md.
.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR   ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

# Installed by `pacman -S libctrpf` from the ThePixellizerOSS package repo (see README).
CTRPFLIB ?= $(DEVKITPRO)/libctrpf
# 3gxtool turns the .elf into a .3gx; override with TOOL=/path/to/3gxtool if it isn't on PATH.
TOOL     ?= 3gxtool

PLGNAME  := usum-onescreen
PLGINFO  := $(PLGNAME).plgInfo

BUILD    := Build
INCLUDES := Includes
SOURCES  := Sources Sources/UI Sources/Screens

#---------------------------------------------------------------------------------
# Options for code generation
#---------------------------------------------------------------------------------

ARCH      := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS    := $(ARCH) -Os -mword-relocations \
             -fomit-frame-pointer -ffunction-sections -fdata-sections -fno-strict-aliasing \
             -Wall

CFLAGS    += $(INCLUDE) -D__3DS__

# The redesigned Stars menu (Select) and Options as HD screens. 1 (the
# default) needs the HD host: on a real 3DS Select keeps opening the
# CTRPF menu. `make SD_SETTINGS_MENU=0` keeps the old menus.
SD_SETTINGS_MENU ?= 1
CFLAGS    += -DSD_SETTINGS_MENU=$(SD_SETTINGS_MENU)


CXXFLAGS  := $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++17

ASFLAGS   := $(ARCH)

# Follower sized by its form's own height (Alolan Exeggutor, Zygarde 10%...). Off by default.
SD_FOLLOW_FORMS ?= 0
CXXFLAGS  += -DSD_FOLLOW_FORMS=$(SD_FOLLOW_FORMS)
LDFLAGS   := -T $(TOPDIR)/3gx.ld $(ARCH) -Os -Wl,--gc-sections,--strip-discarded,--strip-debug

LIBS      := -lctrpf -lctru
LIBDIRS   := $(CTRPFLIB) $(CTRULIB) $(PORTLIBS)

#---------------------------------------------------------------------------------
# No real need to edit anything past this point unless you need to add additional rules for different file extensions
#---------------------------------------------------------------------------------

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(TOPDIR)/$(PLGNAME)
export TOPDIR   := $(TOPDIR)
export VPATH    := $(foreach dir,$(SOURCES),$(TOPDIR)/$(dir)) $(foreach dir,$(DATA),$(TOPDIR)/$(dir))

export DEPSDIR  := $(TOPDIR)/$(BUILD)

CFILES          := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES        := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES          := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))

export LD       := $(CXX)
export OFILES   := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export INCLUDE  := $(foreach dir,$(INCLUDES),-I $(TOPDIR)/$(dir)) \
                   $(foreach dir,$(LIBDIRS),-I $(dir)/include) \
                   -I $(TOPDIR)/$(BUILD)

export LIBPATHS := $(foreach dir,$(LIBDIRS),-L $(dir)/lib)

.PHONY: $(BUILD) clean all

#---------------------------------------------------------------------------------

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(TOPDIR)/Makefile

#---------------------------------------------------------------------------------

clean:
	@echo Cleaning ...
	@rm -fr $(BUILD) $(OUTPUT).3gx $(OUTPUT).elf

re: clean all

#---------------------------------------------------------------------------------

else

DEPENDS := $(OFILES:.o=.d)

#---------------------------------------------------------------------------------
# Main targets
#---------------------------------------------------------------------------------

$(OUTPUT).3gx : $(OUTPUT).elf

$(OUTPUT).elf : $(OFILES)

#---------------------------------------------------------------------------------
# You need a rule like this for each extension you use as binary data
#---------------------------------------------------------------------------------

%.bin.o: %.bin
	@echo $(notdir $<)
	@$(bin2o)

#---------------------------------------------------------------------------------

%.3gx: %.elf
	@echo creating $(notdir $@)
	@$(TOOL) -s $(word 1, $^) $(TOPDIR)/$(PLGINFO) $@

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
