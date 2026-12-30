# Entry makefile for RoboPlay

include config.env

.PHONY: all roboplay clean

all: roboplay

roboplay:
	+$(MAKE) -C src all

clean:
	+$(MAKE) -C src clean
	@rm -rf bin
	@rm -rf build
