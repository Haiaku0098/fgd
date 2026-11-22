.SUFFIXES:

ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment. export PSL1GHT=<path to PSL1GHT>")
endif

include $(PSL1GHT)/ppu_rules

TARGET      := phase1_usb_tester
TITLE       := PS3 K&M USB Tester (Phase 1)
APPID       := KMUSB0001
CONTENTID   := UP0001-$(APPID)_00-0000000000000000
ICON0       := $(CURDIR)/pkg/ICON0.PNG
SFOXML      := $(PS3DEV)/bin/sfo.xml

BUILD       := build
SOURCES     := src
INCLUDES    := include

CFLAGS      := -O2 -Wall -Wextra -std=gnu99 $(MACHDEP) -I$(CURDIR)/include -I$(PSL1GHT)/ppu/include
LDFLAGS     := $(MACHDEP) -Wl,-Map,$(BUILD)/$(notdir $@).map

LIBS        := -lrsx -lgcm_sys -lsysutil -lio -lsysmodule -lm

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
OFILES      := $(addprefix $(BUILD)/,$(CFILES:.c=.o))

export OUTPUT   := $(CURDIR)/$(TARGET)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)

.PHONY: all clean pkg self

all: $(BUILD) $(OUTPUT).self

pkg: $(BUILD) $(OUTPUT).pkg

$(BUILD):
	@[ -d $@ ] || mkdir -p $@

$(OUTPUT).elf: $(BUILD) $(OFILES)
	@echo "[LD]  Linking $@..."
	@$(CC) $(LDFLAGS) $(OFILES) -L$(PSL1GHT)/ppu/lib $(LIBS) -o $@

$(BUILD)/%.o: %.c
	@echo "[CC]  $<"
	@$(CC) $(CFLAGS) -c $< -o $@

clean:
	@echo "[CLEAN] Removing build artifacts..."
	@rm -rf $(BUILD) $(OUTPUT).elf $(OUTPUT).self $(OUTPUT).fake.self $(TARGET).pkg $(TARGET).gnpdrm.pkg
