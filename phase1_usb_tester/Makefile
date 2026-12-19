.SUFFIXES:
.DEFAULT_GOAL := all

ifeq ($(strip $(PSL1GHT)),)
$(error Set PSL1GHT to the SDK root or run bash build_ubuntu.sh)
endif
include $(PSL1GHT)/ppu_rules

VERSION    := $(shell awk '/define KM_MAJOR / {a=$$3} /define KM_MINOR / {b=$$3} END {printf "%s.%s", a, b}' include/diagnostics.h)
TITLE      := PS3 K&M Mapper v$(VERSION)
APPID      := KMUSB0001
TARGET     := $(APPID)-v$(VERSION)
CONTENTID  := UP0001-$(APPID)_00-0000000000000000
ICON0      := $(CURDIR)/pkg/ICON0.PNG
PKGFILES   := $(CURDIR)/build/assets
BUILD      := build
SFOXML     := $(CURDIR)/$(BUILD)/sfo.xml
OUTPUT     := $(CURDIR)/$(TARGET)
CFLAGS     := -O2 -Wall -Wextra -std=gnu99 $(MACHDEP) -Iinclude -I$(PSL1GHT)/ppu/include
CFLAGS     += -MMD -MP
LDFLAGS    := $(MACHDEP) -Wl,-Map,$(BUILD)/$(TARGET).map
# Link PSL1GHT runtime before the compiler adds libc. Both use constructor
# priority 105. Reverse .ctors execution must initialize newlib's lock before
# globfile.o calls strdup(), otherwise the process aborts before main().
LIBS       := -lrsx -lgcm_sys -lsysutil -lio -lnet -lsysmodule -lm -lrt -llv2
OFILES     := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/*.c))

.PHONY: all clean pkg self name
name:
	@echo $(TARGET)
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
$(SFOXML): $(PS3DEV)/bin/sfo.xml Makefile include/diagnostics.h | $(BUILD)
	@sed 's/01\.00/0$(VERSION)/g' "$<" > "$@"

$(PKGFILES)/USRDIR/km_mapper.sprx: plugin/Makefile $(wildcard plugin/*.c plugin/*.h include/*.h) \
        src/mapper.c src/inputs.c src/profile.c src/virtual_pad.c data/USRDIR/FONT-LICENSE.txt
	@$(MAKE) -C plugin
	@mkdir -p $(@D)
	@cp build/km_mapper.sprx $@
	@cp data/USRDIR/FONT-LICENSE.txt $(@D)/

$(OUTPUT).pkg: $(ICON0) $(SFOXML) $(PKGFILES)/USRDIR/km_mapper.sprx

clean:
	@rm -rf $(BUILD) $(OUTPUT).elf $(OUTPUT).self $(OUTPUT).fake.self \
		$(TARGET).pkg $(TARGET).gnpdrm.pkg SHA256SUMS

-include $(OFILES:.o=.d)
