.SUFFIXES:
.DEFAULT_GOAL := all

ifeq ($(strip $(PSL1GHT)),)
$(error Set PSL1GHT to the SDK root or run bash build_ubuntu.sh)
endif
include $(PSL1GHT)/ppu_rules

TARGET     := phase1_usb_tester
VERSION    := 1.10
TITLE      := PS3 K&M Mapper v$(VERSION)
APPID      := KMUSB0001
CONTENTID  := UP0001-$(APPID)_00-0000000000000000
ICON0      := $(CURDIR)/pkg/ICON0.PNG
PKGFILES   := $(CURDIR)/data
BUILD      := build
SFOXML     := $(CURDIR)/$(BUILD)/sfo.xml
OUTPUT     := $(CURDIR)/$(TARGET)
CFLAGS     := -O2 -Wall -Wextra -std=gnu99 $(MACHDEP) -Iinclude -I$(PSL1GHT)/ppu/include
CFLAGS     += -MMD -MP -DKM_VERSION='"$(VERSION)"'
LDFLAGS    := $(MACHDEP) -Wl,-Map,$(BUILD)/$(TARGET).map
# Link PSL1GHT runtime before the compiler adds libc. Both use constructor
# priority 105. Reverse .ctors execution must initialize newlib's lock before
# globfile.o calls strdup(), otherwise the process aborts before main().
LIBS       := -lrsx -lgcm_sys -lsysutil -lio -lm -lrt -llv2
OFILES     := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/*.c))

.PHONY: all clean pkg self
all self: $(OUTPUT).self
pkg: $(OUTPUT).pkg

$(BUILD):
	@mkdir -p $@

$(BUILD)/%.o: src/%.c Makefile | $(BUILD)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT).elf: $(OFILES)
	@echo "[LD] $@"
	@$(CC) $(LDFLAGS) $(OFILES) -L$(PSL1GHT)/ppu/lib $(LIBS) -o $@

# Keep ppu_rules' sprxlinker, signed SELF and NPDRM packaging recipes intact.
$(SFOXML): $(PS3DEV)/bin/sfo.xml Makefile | $(BUILD)
	@sed 's/01\.00/0$(VERSION)/g' "$<" > "$@"

$(OUTPUT).pkg: $(ICON0) $(SFOXML) data/USRDIR/FONT-LICENSE.txt

clean:
	@rm -rf $(BUILD) $(OUTPUT).elf $(OUTPUT).self $(OUTPUT).fake.self \
		$(TARGET).pkg $(TARGET).gnpdrm.pkg SHA256SUMS

-include $(OFILES:.o=.d)
