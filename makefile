
# Entry makefile for the RoboPlay project

# Root directory of the project
PROJECT_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))

# Common build configuration
BUILD_ROOT := $(PROJECT_ROOT)/build
DISK := $(PROJECT_ROOT)/msx

# Toolchain (resolved through PATH)
HEX2BIN := hex2bin
CC := sdcc
AS := sdasz80
AR := sdar

# Common compiler options
COMMON_CFLAGS := -mz80 --Werror --no-std-crt0 --opt-code-speed --max-allocs-per-node 50000

# Needed for crt0msx_msxdos_advanced
CODE := 0x0180

# Place global vars immediately after code
DATA := 0x0000

# Export common configuration to recursive Make invocations
export PROJECT_ROOT
export BUILD_ROOT
export DISK
export HEX2BIN
export CC AS AR
export COMMON_CFLAGS
export CODE DATA
export EXTRA_CFLAGS

.PHONY: all roboplay clean

all: roboplay

roboplay:
	+$(MAKE) -C src all

clean:
	+$(MAKE) -C src clean
	@rm -rf bin build
