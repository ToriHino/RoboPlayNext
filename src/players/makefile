include ../../config.env

CFLAGS += \
  --reserve-regs-iy \
	-I ./include \
	-I ../include \
	-I ../data/include \
	-I ../support/include

# Library paths
ifeq ($(OS),Windows_NT)
LIBS := ..\..\build\support\support.lib
SUPPORT_LIB := ..\..\build\support\support.lib
else
LIBS := ../../build/support/support.lib
SUPPORT_LIB := ../../build/support/support.lib
endif

CODE := 0x4100
DATA := 0x0000

.DEFAULT_GOAL := all

upper = $(shell echo $(1) | tr '[:lower:]' '[:upper:]')
lower = $(shell echo $(1) | tr '[:upper:]' '[:lower:]')

HEX2BIN := ../../tools/hex2bin-2.0/bin/hex2bin

RELS := $(foreach s,$(SOURCES_C),$(OUTPUT)/$(basename $(notdir $(s))).rel)
PLAYER_BASE_ASMFILES := $(foreach s,$(SOURCES_C),$(OUTPUT)/$(basename $(notdir $(s))).base.rel)
PLAYERS := $(foreach s,$(SOURCES_C),$(OUTPUT)/$(call upper,$(basename $(notdir $(s)))).PLY)
PLAYER_DISK := $(DISK)/PLAYERS
DISKFILES := $(foreach s,$(SOURCES_C),$(PLAYER_DISK)/$(call upper,$(basename $(notdir $(s)))).PLY)

$(HEX2BIN):
	$(MAKE) -C ../../tools/hex2bin-2.0

$(foreach s,$(SOURCES_C),$(eval $(OUTPUT)/$(call upper,$(basename $(notdir $(s)))).PLY: $(OUTPUT)/$(basename $(notdir $(s))).rel $(HEX2BIN)))

.SECONDARY: $(PLAYER_BASE_ASMFILES)

.PHONY: all clean

all: $(PLAYER_BASE_ASMFILES) $(RELS) $(PLAYERS)

$(OUTPUT)/%.PLY: | $(PLAYER_DISK)
ifeq ($(OS),Windows_NT)
	@mkdir $(OUTPUT)
	@..\..\tools\hex2bin-2.0\bin\hex2bin -e ply $(OUTPUT)\$(call lower,$*).ihx
	@ren $(OUTPUT)\$(call lower,$*).ply $(call upper,$*).PLY
	@copy $(OUTPUT)\$(call upper,$*).PLY $(subst /,\,$(PLAYER_DISK))
else
	@mkdir -p $(OUTPUT)
	../../tools/hex2bin-2.0/bin/hex2bin -e ply $(OUTPUT)/$(call lower,$*).ihx
	mv $(OUTPUT)/$(call lower,$*).ply $(OUTPUT)/$(call upper,$*).PLY
	cp $(OUTPUT)/$(call upper,$*).PLY $(PLAYER_DISK)/$(call upper,$*).PLY
endif

$(PLAYER_DISK):
ifeq ($(OS),Windows_NT)
	@if not exist $(subst /,\,$@) mkdir $(subst /,\,$@)
else
	mkdir -p $@
endif

$(OUTPUT)/%.base.rel: include/player_base.z80
	@mkdir -p $(dir $@)
	$(AS) -o $@ $<

$(OUTPUT)/%.rel: src/%/*.c $(OUTPUT)/%.base.rel $(SUPPORT_LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I./$(OUTPUT) $(LDFLAGS) $(LIBS) --code-loc $(CODE) --data-loc $(DATA) $< $(OUTPUT)/$*.base.rel -o $(OUTPUT)/$*.ihx

$(OUTPUT)/%.d: src/%/*.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I./$(OUTPUT) -M $< | sed '1s|^[^:]*:|$(patsubst %.d,%.rel,$@):|' > $@

-include $(RELS:.rel=.d)

clean:
ifeq ($(OS),Windows_NT)
	@if exist $(OUTPUT) del /s/q $(OUTPUT)
	@if exist $(OUTPUT) rmdir $(OUTPUT)
	@if exist $(PLAYER_DISK) del /s/q $(DISKFILES)
else
	rm -rf $(OUTPUT)
	rm -f $(DISKFILES)
endif