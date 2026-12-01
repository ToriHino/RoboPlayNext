# RoboPlay platform library makefile
# Builds all subfolders into a single support.lib

include ../../config.env

CFLAGS += -I ../platform/dos2_functions/include
CFLAGS += -I ../platform/dos2_mapper/include

LIB := support.lib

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
ifeq ($(OS),Windows_NT)
	@if exist $(OUTPUT) del /s/q $(OUTPUT)
	@if exist $(OUTPUT) rmdir $(OUTPUT)
else
	rm -rf $(OUTPUT)
endif