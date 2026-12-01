LIB := msx_devices.lib
EXTRA_CFLAGS += -I ../data/include
EXTRA_CFLAGS += -I ../support/include
EXTRA_CFLAGS += -I ../support/config/include
EXTRA_CFLAGS += -I ../support/page_mapping/include
EXTRA_CFLAGS += -I ../platform/slot-detection/include
EXTRA_CFLAGS += -I ../platform/opll_to_opl/include
EXTRA_CFLAGS += -I ../text_ui/include

include ../../config.env

TARGET := $(OUTPUT)/$(LIB)

.PHONY: all clean

all: $(TARGET)

# Build library
$(TARGET): $(OBJS_C) $(OBJS_Z80)
	$(AR) -rcD $@ $(OBJS_C) $(OBJS_Z80)

# Compile C sources
$(OUTPUT)/%.rel: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Assemble Z80 sources
$(OUTPUT)/%.rel: %.z80
	@mkdir -p $(dir $@)
	$(AS) -o $@ $<

# Generate header dependencies for the C sources.
$(OUTPUT)/%.d: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -M $< | sed '1s|^[^:]*:|$(patsubst %.d,%.rel,$@):|' > $@

-include $(OBJS_C:.rel=.d)

clean:
ifeq ($(OS),Windows_NT)
	@if exist $(OUTPUT) del /s/q $(OUTPUT)
	@if exist $(OUTPUT) rmdir $(OUTPUT)
else
	rm -rf $(OUTPUT)
endif