# Makefile for the RoboPlay application 

# Output directory
OUTPUT := $(BUILD_ROOT)/$(notdir $(CURDIR))

# Root source directory
SRC_ROOT := src

# Recursive wildcard
rwildcard = \
  $(foreach d,$(wildcard $1/*), \
    $(call rwildcard,$d,$2) \
    $(filter $(subst *,%,$2),$d))

# Find all source files recursively
SOURCES_C := $(call rwildcard,$(SRC_ROOT),*.c)
SOURCES_Z80 := $(call rwildcard,$(SRC_ROOT),*.z80)

# Convert to object paths inside build/
OBJS_C := $(patsubst %.c,$(OUTPUT)/%.rel,$(SOURCES_C))
OBJS_Z80 := $(patsubst %.z80,$(OUTPUT)/%.rel,$(SOURCES_Z80))

# Compiler options
CFLAGS := $(COMMON_CFLAGS) \
          -I ./include \
          -I ../include \
          -I $(PROJECT_ROOT)/include \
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
					-I ../player_host/include

LDFLAGS := -L$(OUTPUT)

# Target
TARGET := ROBOPLAY

# Output binary names
IHX := $(OUTPUT)/$(TARGET).ihx
COM := $(OUTPUT)/$(TARGET).COM

# Library paths
LIBS := \
	../../build/platform/platform.lib \
	../../build/support/support.lib \
	../../build/player_host/player_host.lib \
	../../build/msx_devices/msx_devices.lib \
	../../build/text_ui/text_ui.lib \
	../../build/timers/timers.lib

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
	@cp $(COM) $(DISK)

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
	mkdir -p $(DISK)

# Clean
clean:
	@rm -rf $(OUTPUT)
	@rm -f $(DISKFILE)
