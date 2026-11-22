.SUFFIXES:

ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment. export PSL1GHT=<path to PSL1GHT>")
endif

include $(PSL1GHT)/ppu_rules

TARGET      := phase1_usb_tester
TITLE       := PS3 K&M USB Tester (Phase 1)
APPID       := KMUSB0001
CONTENTID   := UP0001-$(APPID)_00-0000000000000000

BUILD       := build
SOURCES     := src
INCLUDES    := include
PKGDIR      := pkg

CFLAGS      := -O2 -Wall -Wextra -std=gnu99 $(MACHDEP) $(INCLUDE)
LDFLAGS     := $(MACHDEP) -Wl,-Map,$(BUILD)/$(notdir $@).map

LIBS        := -lrsx -lgcm_sys -lsysutil -lio -lsysmodule -lm

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
OFILES      := $(addprefix $(BUILD)/,$(CFILES:.c=.o))

export OUTPUT   := $(CURDIR)/$(TARGET)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)

INCLUDE     := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
               -I$(PSL1GHT)/ppu/include \
               -I$(PORTLIBS)/include

LIBPATHS    := -L$(PSL1GHT)/ppu/lib -L$(PORTLIBS)/lib

.PHONY: all clean pkg self

all: $(BUILD) $(OUTPUT).self

$(BUILD):
	@[ -d $@ ] || mkdir -p $@

$(OUTPUT).elf: $(BUILD) $(OFILES)
	@echo "[LD]  Linking $@..."
	@$(CC) $(LDFLAGS) $(OFILES) $(LIBPATHS) $(LIBS) -o $@

$(OUTPUT).self: $(OUTPUT).elf
	@echo "[SELF] Generating $@..."
	@$(STRIP) $< -o $(BUILD)/$(TARGET)_stripped.elf
	@$(SELF_NPDRM) $(BUILD)/$(TARGET)_stripped.elf $@ $(CONTENTID)

pkg: $(OUTPUT).self
	@echo "[PKG] Packaging $(TARGET).pkg..."
	@mkdir -p $(BUILD)/pkg_root/USRDIR
	@cp $(OUTPUT).self $(BUILD)/pkg_root/USRDIR/EBOOT.BIN
	@cp $(PKGDIR)/ICON0.PNG $(BUILD)/pkg_root/ICON0.PNG
	@$(SFO) --title "$(TITLE)" --appid "$(APPID)" -f $(PSL1GHT)/bin/sfo.xml $(BUILD)/pkg_root/PARAM.SFO
	@$(PKG) --contentid $(CONTENTID) $(BUILD)/pkg_root $(TARGET).pkg
	@echo "[DONE] Created $(TARGET).pkg"

$(BUILD)/%.o: %.c
	@echo "[CC]  $<"
	@$(CC) $(CFLAGS) -c $< -o $@

clean:
	@echo "[CLEAN] Removing build artifacts..."
	@rm -rf $(BUILD) $(OUTPUT).elf $(OUTPUT).self $(TARGET).pkg
