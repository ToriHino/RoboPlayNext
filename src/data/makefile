# Build the data files and copy them to the MSX data folder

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
          -I $(PROJECT_ROOT)/include

LDFLAGS := -L$(OUTPUT)

# Target
DATA_DISK := $(DISK)/DATA

INSTALLED := $(addprefix $(DATA_DISK)/,YRW801.DAT WAVES.DAT STANDARD.BNK)

all: $(INSTALLED)

# Copy a data file to the MSX data folder, only when it has changed
$(INSTALLED): $(DATA_DISK)/%: $(OUTPUT)/% | $(DATA_DISK)
	@cp $< $@

# Create the MSX data folder before copying assets
$(DATA_DISK):
	@mkdir -p $@

# Build the YM2413 instrument data and convert it to a binary data file
$(OUTPUT)/YRW801.DAT: src/yrw801.c $(OUTPUT)/yrw801_index.rel $(OUTPUT)/YRW801.DAT.d
	$(CC) $(CFLAGS) $(LDFLAGS) $< $(OUTPUT)/yrw801_index.rel --code-loc 0x8102 -o $(OUTPUT)/YRW801.IHX
	$(HEX2BIN) -e DAT $(OUTPUT)/YRW801.IHX

# Build the wave data and convert it to a binary data file
$(OUTPUT)/WAVES.DAT: src/waves.c $(OUTPUT)/wave_patches.rel $(OUTPUT)/WAVES.DAT.d
	$(CC) $(CFLAGS) $(LDFLAGS) $< $(OUTPUT)/wave_patches.rel --code-loc 0x8000 -o $(OUTPUT)/WAVES.IHX
	$(HEX2BIN) -e DAT $(OUTPUT)/WAVES.IHX

# Copy the standard instrument bank to the build output
$(OUTPUT)/STANDARD.BNK: STANDARD.BNK
	@cp $< $@

# Ensure the output directory exists before building any generated files
$(OUTPUT)/YRW801.DAT $(OUTPUT)/WAVES.DAT $(OUTPUT)/STANDARD.BNK: | build

# Assemble Z80 source files and compile C source files into relocatable objects
$(OUTPUT)/%.rel: src/%.z80
	$(AS) -o $@ $<

$(OUTPUT)/%.rel: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT)/YRW801.DAT.d: src/yrw801.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -M $< | sed '1s|^[^:]*:|$(OUTPUT)/YRW801.DAT:|' > $@

$(OUTPUT)/WAVES.DAT.d: src/waves.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -M $< | sed '1s|^[^:]*:|$(OUTPUT)/WAVES.DAT:|' > $@

-include $(OUTPUT)/YRW801.DAT.d $(OUTPUT)/WAVES.DAT.d

# Create the data output directory
build:
	@mkdir -p $(OUTPUT)

# Remove generated data build files
.PHONY: all build clean
clean:
	@rm -rf $(OUTPUT)
	@rm -f $(DATA_DISK)/YRW801.DAT $(DATA_DISK)/WAVES.DAT $(DATA_DISK)/STANDARD.BNK