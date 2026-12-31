# Builds all subfolders into a single player_host.lib
LIB := player_host.lib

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
					-I ../support/include \
					-I ../support/config/include \
					-I ../support/flatmem/include \
					-I ../support/framework_path/include \
					-I ../support/page_mapping/include \
					-I ../msx_devices/include \
					-I ../players/include \
					-I ../timers/include \
					-I ../text_ui/include

LDFLAGS := -L$(OUTPUT)

# Target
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
	@rm -rf $(OUTPUT)