# Makefile for the RoboPlay application 

TARGET := ROBOPLAY

include ../../config.env

# Additional C flags
CFLAGS += \
	-I ../platform/dos2_functions/include \
	-I ../platform/dos2_mapper/include \
	-I ../platform/vdp_text80/include \
	-I ../platform/keyboard/include \
	-I ../support/config/include \
	-I ../support/page_mapping/include \
	-I ../text_ui/include \
	-I ../players/include \
	-I ../timers/include \
	-I ../msx_devices/include \
	-I ../player_host/include \

# Output binary names
IHX := $(OUTPUT)/$(TARGET).ihx
COM := $(OUTPUT)/$(TARGET).COM

# Library paths
ifeq ($(OS),Windows_NT)
LIBS := \
	..\..\build\platform\platform.lib \
	..\..\build\support\support.lib \
	..\..\build\player_host\player_host.lib \
	..\..\build\msx_devices\msx_devices.lib \
	..\..\build\text_ui\text_ui.lib \
	..\..\build\timers\timers.lib
else
LIBS := \
	../../build/platform/platform.lib \
	../../build/support/support.lib \
	../../build/player_host/player_host.lib \
	../../build/msx_devices/msx_devices.lib \
	../../build/text_ui/text_ui.lib \
	../../build/timers/timers.lib
endif

DISKFILE := $(DISK)/$(TARGET).COM

# Modules used while the entry list is mapped in page 2, so they must end up
# below 0x8000. Objects are linked before library members, so take these out
# of the libraries and link them explicitly.
PINNED_DIR := $(OUTPUT)/pinned
PINNED_UI := $(PINNED_DIR)/dialog.rel $(PINNED_DIR)/entry_list.rel
PINNED_VDP := $(PINNED_DIR)/vdp_text80.z80.rel
PINNED_OBJS := $(PINNED_UI) $(PINNED_VDP)

.PHONY: all clean

# Default build
all: $(COM) | $(DISK)

ifeq ($(OS),Windows_NT)
	@copy $(COM) $(DISK)
else
	@cp $(COM) $(DISK)
endif

# Link step
$(COM): $(IHX)
	$(HEX2BIN) -e COM $<

$(IHX): $(OBJS_Z80) $(OBJS_C) $(PINNED_OBJS) $(LIBS)
	@mkdir -p $(dir $@)

	$(CC) \
		$(CFLAGS) \
		$(LDFLAGS) \
		$(LIBS) \
		--code-loc $(CODE) \
		--data-loc $(DATA) \
		-Wl-b_CODE_PAGE_1=0x4000 \
		$(OBJS_C) \
		$(OBJS_Z80) \
		$(PINNED_OBJS) \
		-o $@

# Extract the pinned objects from their libraries
$(PINNED_UI): ../../build/text_ui/text_ui.lib
$(PINNED_VDP): ../../build/platform/platform.lib

$(PINNED_OBJS):
	@mkdir -p $(PINNED_DIR)
	cd $(PINNED_DIR) && $(AR) x $(abspath $<) $(notdir $@)

# Compile C
$(OUTPUT)/%.rel: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT)/%.d: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -M $< | sed '1s|^[^:]*:|$(patsubst %.d,%.rel,$@):|' > $@

# Assemble Z80
$(OUTPUT)/%.rel: %.z80
	@mkdir -p $(dir $@)
	$(AS) -o $@ $<

-include $(OBJS_C:.rel=.d)

# Ensure disk directory exists
$(DISK):
ifeq ($(OS),Windows_NT)
	@if not exist $(DISK) mkdir $(DISK)
else
	mkdir -p $(DISK)
endif

# Clean
clean:
ifeq ($(OS),Windows_NT)
	@if exist $(OUTPUT) del /s/q $(OUTPUT)
	@if exist $(OUTPUT) rmdir $(OUTPUT)
	@if exist $(DISKFILE) del /q $(DISKFILE)
else
	rm -rf $(OUTPUT)
	rm -f $(DISKFILE)
endif