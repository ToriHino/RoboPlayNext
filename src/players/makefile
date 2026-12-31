# Builds all subfolders into seperate player files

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
					--reserve-regs-iy \
          -I ./include \
          -I ../include \
          -I $(PROJECT_ROOT)/include \
					-I ../data/include \
					-I ../support/include

LDFLAGS := -L$(OUTPUT)


# Library paths
LIBS := ../../build/support/support.lib
SUPPORT_LIB := ../../build/support/support.lib

CODE := 0x4100
DATA := 0x0000

.DEFAULT_GOAL := all

upper = $(shell echo $(1) | tr '[:lower:]' '[:upper:]')
lower = $(shell echo $(1) | tr '[:upper:]' '[:lower:]')

RELS := $(foreach s,$(SOURCES_C),$(OUTPUT)/$(basename $(notdir $(s))).rel)
PLAYER_BASE_ASMFILES := $(foreach s,$(SOURCES_C),$(OUTPUT)/$(basename $(notdir $(s))).base.rel)
PLAYERS := $(foreach s,$(SOURCES_C),$(OUTPUT)/$(call upper,$(basename $(notdir $(s)))).PLY)
PLAYER_DISK := $(DISK)/PLAYERS
DISKFILES := $(foreach s,$(SOURCES_C),$(PLAYER_DISK)/$(call upper,$(basename $(notdir $(s)))).PLY)

$(foreach s,$(SOURCES_C),$(eval $(OUTPUT)/$(call upper,$(basename $(notdir $(s)))).PLY: $(OUTPUT)/$(basename $(notdir $(s))).rel))

.SECONDARY: $(PLAYER_BASE_ASMFILES)

.PHONY: all clean

all: $(PLAYER_BASE_ASMFILES) $(RELS) $(PLAYERS)

$(OUTPUT)/%.PLY: | $(PLAYER_DISK)
	@mkdir -p $(OUTPUT)
	@echo "$@:"
	@$(HEX2BIN) -e ply $(OUTPUT)/$(call lower,$*).ihx
	@mv $(OUTPUT)/$(call lower,$*).ply $(OUTPUT)/$(call lower,$*).tmp
	@mv $(OUTPUT)/$(call lower,$*).tmp $(OUTPUT)/$(call upper,$*).PLY
	@cp $(OUTPUT)/$(call upper,$*).PLY $(PLAYER_DISK)/$(call upper,$*).PLY

$(PLAYER_DISK):
	@mkdir -p $@

$(OUTPUT)/%.base.rel: include/player_base.z80
	@mkdir -p $(dir $@)
	$(AS) -o $@ $<

# Assembly files that sit next to a player source, e.g. src/mgs/mgs_asm.z80
define player_asm
$(OUTPUT)/$(basename $(notdir $1)).rel: $1
	@mkdir -p $$(@D)
	$$(AS) -o $$@ $$<

$(OUTPUT)/$(notdir $(patsubst %/,%,$(dir $1))).rel: $(OUTPUT)/$(basename $(notdir $1)).rel
endef
$(foreach s,$(SOURCES_Z80),$(eval $(call player_asm,$(s))))

$(OUTPUT)/%.rel: src/%/*.c $(OUTPUT)/%.base.rel $(SUPPORT_LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I./$(OUTPUT) $(LDFLAGS) $(LIBS) --code-loc $(CODE) --data-loc $(DATA) $< $(OUTPUT)/$*.base.rel $(filter-out %.base.rel,$(filter %.rel,$^)) -o $(OUTPUT)/$*.ihx

$(OUTPUT)/%.d: src/%/*.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I./$(OUTPUT) -M $< | sed '1s|^[^:]*:|$(patsubst %.d,%.rel,$@):|' > $@

-include $(RELS:.rel=.d)

clean:
	@rm -rf $(OUTPUT)
	@rm -f $(DISKFILES)