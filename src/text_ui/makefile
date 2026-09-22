LIB := text_ui.lib

EXTRA_CFLAGS += -I ../platform/dos2/include
EXTRA_CFLAGS += -I ../platform/vdp_text80/include
EXTRA_CFLAGS += -I ../platform/overlay/include
EXTRA_CFLAGS += -I ../overlays/include
EXTRA_CFLAGS += -I ../msx_devices/include
EXTRA_CFLAGS += -I ../player_host/include
EXTRA_CFLAGS += -I ../text_ui/include

include ../../config.env

TARGET := $(OUTPUT)/$(LIB)

.PHONY: all clean

all: $(TARGET)

# Build library
$(TARGET): $(OBJS_C) $(OBJS_Z80)
	rm -f $@
	$(AR) -rcD $@ $(OBJS_C) $(OBJS_Z80)

# Compile C sources
$(OUTPUT)/%.rel: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Assemble Z80 sources
$(OUTPUT)/%.rel: %.z80
	@mkdir -p $(dir $@)
	$(AS) -o $@ $<

-include $(OBJS_C:.rel=.d)

clean:
ifeq ($(OS),Windows_NT)
	@if exist $(OUTPUT) del /s/q $(OUTPUT)
	@if exist $(OUTPUT) rmdir $(OUTPUT)
else
	rm -rf $(OUTPUT)
endif
