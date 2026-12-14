#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# DATA is a list of directories containing data files
# INCLUDES is a list of directories containing header files
# GRAPHICS is a list of directories containing graphics files
# GFXBUILD is the directory where converted graphics files will be placed
#   If set to $(BUILD), it will statically link in the converted
#   files as if they were data files.
#
# NO_SMDH: if set to anything, no SMDH file is generated.
# ROMFS is the directory which contains the RomFS, relative to the Makefile (Optional)
# APP_TITLE is the name of the app stored in the SMDH file (Optional)
# APP_DESCRIPTION is the description of the app stored in the SMDH file (Optional)
# APP_AUTHOR is the author of the app stored in the SMDH file (Optional)
# ICON is the filename of the icon (.png), relative to the project folder.
#   If not set, it attempts to use one of the following (in this order):
#     - <Project name>.png
#     - icon.png
#     - <libctru folder>/default_icon.png
#---------------------------------------------------------------------------------
TARGET		:=	DPPtCompanion
APP_TITLE	:=	Diamond, Pearl and Platinum Companion
APP_DESCRIPTION	:=	Pokedex for Diamond, Pearl and Platinum
APP_AUTHOR	:=	HGSScompanion
BUILD		:=	build
SOURCES		:=	source
DATA		:=	data
INCLUDES	:=	include
GRAPHICS	:=	gfx
GFXBUILD	:=	$(BUILD)
ROMFS		:=	romfs
#GFXBUILD	:=	$(ROMFS)/gfx

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS	:=	-g -Wall -O2 -mword-relocations \
			-ffunction-sections \
			$(ARCH)

CFLAGS	+=	$(INCLUDE) -D__3DS__

CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++11

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS	:= -lcitro2d -lcitro3d -lctru -lm

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:= $(CTRULIB)


#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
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
PICAFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.v.pica)))
SHLISTFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.shlist)))
GFXFILES	:=	$(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.t3s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
#---------------------------------------------------------------------------------
	export LD	:=	$(CC)
#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------
	export LD	:=	$(CXX)
#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------

#---------------------------------------------------------------------------------
ifeq ($(GFXBUILD),$(BUILD))
#---------------------------------------------------------------------------------
export T3XFILES :=  $(GFXFILES:.t3s=.t3x)
#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------
export ROMFS_T3XFILES	:=	$(patsubst %.t3s, $(GFXBUILD)/%.t3x, $(GFXFILES))
export T3XHFILES		:=	$(patsubst %.t3s, $(BUILD)/%.h, $(GFXFILES))
#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------

export OFILES_SOURCES 	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES)) \
			$(PICAFILES:.v.pica=.shbin.o) $(SHLISTFILES:.shlist=.shbin.o) \
			$(addsuffix .o,$(T3XFILES))

export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES	:=	$(PICAFILES:.v.pica=_shbin.h) $(SHLISTFILES:.shlist=_shbin.h) \
			$(addsuffix .h,$(subst .,_,$(BINFILES))) \
			$(GFXFILES:.t3s=.h)

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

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

.PHONY: all clean cia release

#---------------------------------------------------------------------------------
# make cia : builds DPPtCompanion.cia (needs makerom and bannertool, see CIA-HOWTO.txt)
#---------------------------------------------------------------------------------
# version comes from source/version.h (VERSION_MAJOR/MINOR/MICRO are read from there)
VERSION_MAJOR := $(shell sed -n 's/.*APP_VER_MAJOR[[:space:]]*\([0-9]*\).*/\1/p' $(CURDIR)/source/version.h)
VERSION_MINOR := $(shell sed -n 's/.*APP_VER_MINOR[[:space:]]*\([0-9]*\).*/\1/p' $(CURDIR)/source/version.h)
VERSION_MICRO := $(shell sed -n 's/.*APP_VER_MICRO[[:space:]]*\([0-9]*\).*/\1/p' $(CURDIR)/source/version.h)

ifneq ($(shell [ "$(VERSION_MAJOR)" -le 63 ] && [ "$(VERSION_MINOR)" -le 63 ] && [ "$(VERSION_MICRO)" -le 15 ] && echo ok),ok)
$(error source/version.h: the CIA title version only holds MAJOR<=63, MINOR<=63, MICRO<=15)
endif
CIA_VER := $(shell echo $$(( ($(VERSION_MAJOR) << 10) | ($(VERSION_MINOR) << 4) | $(VERSION_MICRO) )))

cia: all
	@command -v makerom >/dev/null 2>&1 || { echo "makerom not found - see CIA-HOWTO.txt"; exit 1; }
	@command -v bannertool >/dev/null 2>&1 || { echo "bannertool not found - see CIA-HOWTO.txt"; exit 1; }
	@bannertool makebanner -i banner.png -a audio.wav -o $(BUILD)/banner.bnr
	@echo "title version value: $(CIA_VER)  ($(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_MICRO))"
	@makerom -f cia -o $(TARGET).cia -target t -elf $(TARGET).elf -rsf app.rsf -icon $(TARGET).smdh -banner $(BUILD)/banner.bnr -exefslogo -ver $(CIA_VER) -DAPP_VERSION_MAJOR=$(VERSION_MAJOR)
	@sh tools/setver.sh $(TARGET).cia $(CIA_VER)
	@echo built $(TARGET).cia version $(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_MICRO)
	@mkdir -p $(CURDIR)/../application && cp -f $(TARGET).cia $(CURDIR)/../application/ && echo "copied $(TARGET).cia to ../application"

#---------------------------------------------------------------------------------
# make release : builds the .3dsx and .cia, then creates (or updates) the GitHub
# release "v<version>" and uploads both files. Also pushes your commits to GitHub first
# (git push origin HEAD), so the tag lands on the pushed commit. Needs git and the GitHub CLI (gh) signed in.
#---------------------------------------------------------------------------------
export PATH := $(PATH):/c/Program Files/GitHub CLI
RELEASE_VER := $(shell sed -n 's/.*APP_VERSION[[:space:]]*"\([0-9.]*\)".*/\1/p' $(CURDIR)/source/version.h)
ifneq ($(RELEASE_VER),$(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_MICRO))
$(error source/version.h: APP_VERSION "$(RELEASE_VER)" does not match APP_VER_MAJOR/MINOR/MICRO $(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_MICRO))
endif
release: cia
	@command -v gh >/dev/null 2>&1 || { echo "gh (GitHub CLI) not found - install it and run: gh auth login"; exit 1; }
	@git diff --quiet HEAD -- || echo "note: uncommitted changes are not pushed or released - commit them first if they belong in v$(RELEASE_VER)"
	@echo "pushing to GitHub..."
	@git push origin HEAD
	@gh release view v$(RELEASE_VER) >/dev/null 2>&1 || gh release create v$(RELEASE_VER) --title "v$(RELEASE_VER)" --notes "DPPt Companion v$(RELEASE_VER). See CHANGELOG.txt."
	@gh release upload v$(RELEASE_VER) $(TARGET).3dsx $(TARGET).cia --clobber
	@echo released v$(RELEASE_VER)

#---------------------------------------------------------------------------------
all: $(BUILD) $(GFXBUILD) $(DEPSDIR) $(ROMFS_T3XFILES) $(T3XHFILES)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
	@mkdir -p $(CURDIR)/../application && cp -f $(TARGET).3dsx $(CURDIR)/../application/ && echo "copied $(TARGET).3dsx to ../application"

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

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).3dsx $(TARGET).cia $(OUTPUT).smdh $(TARGET).elf $(GFXBUILD)

#---------------------------------------------------------------------------------
$(GFXBUILD)/%.t3x	$(BUILD)/%.h	:	%.t3s
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@tex3ds -i $< -H $(BUILD)/$*.h -d $(DEPSDIR)/$*.d -o $(GFXBUILD)/$*.t3x

#---------------------------------------------------------------------------------
else

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).3dsx	:	$(OUTPUT).elf $(_3DSXDEPS)

$(OFILES_SOURCES) : $(HFILES)

$(OUTPUT).elf	:	$(OFILES)

#---------------------------------------------------------------------------------
# you need a rule like this for each extension you use as binary data
#---------------------------------------------------------------------------------
%.bin.o	%_bin.h :	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)

#---------------------------------------------------------------------------------
.PRECIOUS	:	%.t3x %.shbin
#---------------------------------------------------------------------------------
%.t3x.o	%_t3x.h :	%.t3x
#---------------------------------------------------------------------------------
	$(SILENTMSG) $(notdir $<)
	$(bin2o)

#---------------------------------------------------------------------------------
%.shbin.o %_shbin.h : %.shbin
#---------------------------------------------------------------------------------
	$(SILENTMSG) $(notdir $<)
	$(bin2o)

-include $(DEPSDIR)/*.d

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
