# Builds all subfolders into a single support.lib
LIB := support.lib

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
					-I ../platform/dos2_mapper/include

LDFLAGS := -L$(OUTPUT)

# Target
TARGET := $(OUTPUT)/$(LIB)

# Proper recursive wildcard (Make's $(wildcard) does NOT support ** globbing,
# so */**/*.c only ever matches files exactly two directories deep).
rwildcard = $(wildcard $1$2) $(foreach d,$(wildcard $1*),$(call rwildcard,$d/,$2))

SOURCES_C   := $(call rwildcard,,*.c)
SOURCES_Z80 := $(call rwildcard,,*.z80)
SOURCES_S   := $(call rwildcard,,*.s)

# Convert to object paths inside build/.
# NOTE: each source type gets its own object suffix (.c.rel / .z80.rel / .s.rel)
# so a .c and .z80 file sharing the same base name never collide on the same output path.
OBJS_C   := $(patsubst %.c,$(OUTPUT)/%.c.rel,$(SOURCES_C))
OBJS_Z80 := $(patsubst %.z80,$(OUTPUT)/%.z80.rel,$(SOURCES_Z80))
OBJS_S   := $(patsubst %.s,$(OUTPUT)/%.s.rel,$(SOURCES_S))

.PHONY: all clean

all: $(TARGET)

# Build library
$(TARGET): $(OBJS_C) $(OBJS_Z80) $(OBJS_S)
	@mkdir -p $(dir $@)
	$(AR) -rcD $@ $(OBJS_C) $(OBJS_Z80) $(OBJS_S)

# Compile C sources
$(OUTPUT)/%.c.rel: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT)/%.c.d: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -M $< | sed '1s|^[^:]*:|$(patsubst %.d,%.rel,$@):|' > $@

# Assemble Z80 sources
$(OUTPUT)/%.z80.rel: %.z80
	@mkdir -p $(dir $@)
	$(AS) -o $@ $<

# Assemble S sources
$(OUTPUT)/%.s.rel: %.s
	@mkdir -p $(dir $@)
	$(AS) -o $@ $<

-include $(OBJS_C:.rel=.d)
-include $(OBJS_Z80:.rel=.d)
-include $(OBJS_S:.rel=.d)

clean:
	@rm -rf $(OUTPUT)
