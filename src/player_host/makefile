include ../../config.env

LIB := player_host.lib

CFLAGS += -I ../platform/dos2_functions/include
CFLAGS += -I ../platform/dos2_mapper/include
CFLAGS += -I ../support/include
CFLAGS += -I ../support/config/include
CFLAGS += -I ../support/flatmem/include
CFLAGS += -I ../support/framework_path/include
CFLAGS += -I ../support/page_mapping/include
CFLAGS += -I ../msx_devices/include
CFLAGS += -I ../players/include
CFLAGS += -I ../timers/include
CFLAGS += -I ../text_ui/include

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

$(OUTPUT)/%.d: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -M $< | sed '1s|^[^:]*:|$(patsubst %.d,%.rel,$@):|' > $@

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
