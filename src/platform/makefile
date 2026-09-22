# RoboPlay platform library makefile
# Builds all subfolders into a single platform.lib

include ../../config.env

LIB := platform.lib

TARGET := $(OUTPUT)/$(LIB)

# Find all C and Z80 sources in subfolders recursively
SOURCES_C := $(wildcard */**/*.c)
SOURCES_Z80 := $(wildcard */**/*.z80)
SOURCES_S := $(wildcard */**/*.s)

# Also check current directory
SOURCES_C += $(wildcard *.c)
SOURCES_Z80 += $(wildcard *.z80)
SOURCES_S += $(wildcard *.s)

# Convert to object paths inside build/
OBJS_C := $(patsubst %.c,$(OUTPUT)/%.rel,$(SOURCES_C))
OBJS_Z80 := $(patsubst %.z80,$(OUTPUT)/%.rel,$(SOURCES_Z80))
OBJS_S := $(patsubst %.s,$(OUTPUT)/%.rel,$(SOURCES_S))

.PHONY: all clean

all: $(TARGET)

# Build library
$(TARGET): $(OBJS_C) $(OBJS_Z80) $(OBJS_S)
	@mkdir -p $(dir $@)
	$(AR) -rcD $@ $(OBJS_C) $(OBJS_Z80) $(OBJS_S)

# Compile C sources
$(OUTPUT)/%.rel: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Assemble Z80 sources
$(OUTPUT)/%.rel: %.z80
	@mkdir -p $(dir $@)
	$(AS) -o $@ $<

# Assemble S sources
$(OUTPUT)/%.rel: %.s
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