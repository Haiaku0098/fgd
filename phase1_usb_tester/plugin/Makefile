.SUFFIXES:
.DEFAULT_GOAL := all
include $(PSL1GHT)/ppu_rules

BUILDDIR := $(CURDIR)/../build
TARGET := ../build/km_mapper
BUILD := ../build/vsh
CFLAGS := -O2 -Wall -Wextra -std=gnu99 -mcpu=cell $(MACHDEP) -DKM_VSH -I../include $(LIBPSL1GHT_INC)
LDFLAGS := $(MACHDEP) -nostdlib -Wl,-Map,$(TARGET).map
LIBPATHS := $(LIBPSL1GHT_LIB)
LIBS := -lusb -lio -llv2 -lvsh -lgcc
LD := $(CC)
SPRX_FLAGS := --pad
OFILES := $(addprefix $(BUILD)/,entry.o session.o hid.o mapper.o profile.o inputs.o virtual_pad.o)

.PHONY: all
all: $(TARGET).sprx

$(BUILD)/%.o: %.c Makefile
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.o: ../src/%.c Makefile
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(TARGET).prx: $(OFILES)

-include $(OFILES:.o=.d)
