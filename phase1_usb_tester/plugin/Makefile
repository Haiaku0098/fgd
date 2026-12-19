.SUFFIXES:
.DEFAULT_GOAL := all
include $(PSL1GHT)/ppu_rules

BUILDDIR := $(CURDIR)/../build
ifeq ($(PORTABLE),1)
TARGET := ../build/km_hid
BUILD := ../build/portable
else
TARGET := ../build/km_mapper
BUILD := ../build/vsh
endif
CFLAGS := -O2 -Wall -Wextra -std=gnu99 -mcpu=cell $(MACHDEP) -DKM_VSH -I../include $(LIBPSL1GHT_INC)
LDFLAGS := $(MACHDEP) -nostdlib -Wl,-Map,$(TARGET).map
LIBPATHS := $(LIBPSL1GHT_LIB)
LIBS := -lusb -lio -llv2 -lvsh -lgcc
LD := $(CC)
SPRX_FLAGS := --pad
OFILES := $(addprefix $(BUILD)/,entry.o hid.o hid_test.o mapper.o virtual_pad.o)
ifeq ($(PORTABLE),1)
CFLAGS += -DKM_PORTABLE
OFILES += $(BUILD)/portable.o
else
OFILES += $(addprefix $(BUILD)/,session.o profile.o inputs.o)
endif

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
