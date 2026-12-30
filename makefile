# Entry makefile for RoboPlay

include config.env

.PHONY: all roboplay clean

all: roboplay

roboplay:
	+$(MAKE) -C src all

clean:
	+$(MAKE) -C src clean

ifeq ($(OS),Windows_NT)
	@if exist bin del /s/q bin
	@if exist bin rmdir bin
	@if exist build del /s/q build
	@if exist build rmdir build
else
	rm -rf bin
	rm -rf build
endif