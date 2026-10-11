include ../../config.env

# Build the data files and copy them to the MSX data folder
DATA_DISK := $(DISK)/DATA

all: build $(OUTPUT)/YRW801.DAT $(OUTPUT)/WAVES.DAT $(OUTPUT)/X16.DAT $(OUTPUT)/STANDARD.BNK | $(DATA_DISK)
ifeq ($(OS),Windows_NT)
	@copy $(OUTPUT)\*.DAT $(subst /,\,$(DATA_DISK))
	@copy $(OUTPUT)\STANDARD.BNK $(subst /,\,$(DATA_DISK))
else
	cp $(OUTPUT)/*.DAT $(DATA_DISK)
	cp $(OUTPUT)/STANDARD.BNK $(DATA_DISK)
endif

# Create the MSX data folder before copying assets
$(DATA_DISK):
ifeq ($(OS),Windows_NT)
	@if not exist $(subst /,\,$@) mkdir $(subst /,\,$@)
else
	mkdir -p $@
endif

# Build the YM2413 instrument data and convert it to a binary data file
$(OUTPUT)/YRW801.DAT: src/yrw801.c $(OUTPUT)/yrw801_index.rel
	$(CC) $(CFLAGS) $(LDFLAGS) $< $(OUTPUT)/yrw801_index.rel --code-loc 0x8102 -o $(OUTPUT)/YRW801.IHX
ifeq ($(OS),Windows_NT)
	@$(HEX2BIN) -e DAT $(OUTPUT)\YRW801.IHX
else
	$(HEX2BIN) -e DAT $(OUTPUT)/YRW801.IHX
endif

# Build the wave data and convert it to a binary data file
$(OUTPUT)/WAVES.DAT: src/waves.c $(OUTPUT)/wave_patches.rel
	$(CC) $(CFLAGS) $(LDFLAGS) $< $(OUTPUT)/wave_patches.rel --code-loc 0x8000 -o $(OUTPUT)/WAVES.IHX
ifeq ($(OS),Windows_NT)
	$(HEX2BIN) -e DAT $(OUTPUT)\WAVES.IHX
else
	$(HEX2BIN) -e DAT $(OUTPUT)/WAVES.IHX
endif

# Build the X16 conversion table and convert it to a binary data file
$(OUTPUT)/X16.DAT: src/x16.c $(OUTPUT)/x16_convtable.rel
	$(CC) $(CFLAGS) $(LDFLAGS) $< $(OUTPUT)/x16_convtable.rel --code-loc 0x8000 -o $(OUTPUT)/X16.IHX
ifeq ($(OS),Windows_NT)
	$(HEX2BIN) -e DAT $(OUTPUT)\X16.IHX
else
	$(HEX2BIN) -e DAT $(OUTPUT)/X16.IHX
endif

# Copy the standard instrument bank to the build output
$(OUTPUT)/STANDARD.BNK: STANDARD.BNK
ifeq ($(OS),Windows_NT)
	@copy $< $(subst /,\,$@)
else
	cp $< $@
endif

# Ensure the output directory exists before building any generated files
$(OUTPUT)/YRW801.DAT $(OUTPUT)/WAVES.DAT $(OUTPUT)/X16.DAT $(OUTPUT)/STANDARD.BNK: | build

# Assemble Z80 source files and compile C source files into relocatable objects
$(OUTPUT)/%.rel: src/%.z80
	$(AS) -o $@ $<

$(OUTPUT)/%.rel: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

# Create the data output directory
build:
ifeq ($(OS),Windows_NT)
	@mkdir $(OUTPUT)
else
	mkdir -p $(OUTPUT)
endif

# Remove generated data build files
.PHONY: all build clean
clean:
ifeq ($(OS),Windows_NT)
	@if exist $(OUTPUT) del /s/q $(OUTPUT)
	@if exist $(OUTPUT) rmdir $(OUTPUT)
	@if exist $(DATA_DISK)\YRW801.DAT del $(DATA_DISK)\YRW801.DAT
	@if exist $(DATA_DISK)\WAVES.DAT del $(DATA_DISK)\WAVES.DAT
	@if exist $(DATA_DISK)\X16.DAT del $(DATA_DISK)\X16.DAT
	@if exist $(DATA_DISK)\STANDARD.BNK del $(DATA_DISK)\STANDARD.BNK
else
	rm -rf $(OUTPUT)
	rm -f $(DATA_DISK)/YRW801.DAT $(DATA_DISK)/WAVES.DAT $(DATA_DISK)/X16.DAT $(DATA_DISK)/STANDARD.BNK
endif
