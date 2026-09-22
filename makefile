# Entry makefile for RoboPlay

include config.env

# Default to parallel build if not already specified
ifndef MAKEFLAGS
MAKEFLAGS := -j4
endif

all: roboplay

release: bin/hex2bin
	$(MAKE) -C src

ifeq ($(OS),Windows_NT)
export PATH := $(PWD)\bin:$(PATH)
else
export PATH := $(PWD)/bin:$(PATH)
endif

ifeq ($(OS),Windows_NT)
bin\hex2bin.exe:
	if not exist bin mkdir bin
	if not exist hex2bin-2.0\bin\ mkdir hex2bin-2.0\bin
else
bin/hex2bin:
	mkdir -p tools/hex2bin-2.0/bin
	make -C tools/hex2bin-2.0
endif

roboplay: bin/hex2bin
	make -C src

.PHONY: all roboplay clean

clean:
	make -C tools/hex2bin-2.0 cleanall
	make -C src clean

ifeq ($(OS),Windows_NT)
	@if exist bin del /s/q bin
	@if exist bin rmdir bin
	@if exist build del /s/q build
	@if exist build rmdir build
else
	rm -rf bin
	rm -rf build
endif
