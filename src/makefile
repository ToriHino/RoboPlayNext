LIBRARIES := platform support text_ui timers msx_devices player_host
SUBDIRS   := $(LIBRARIES) application players

.PHONY: all clean $(SUBDIRS)

# Build everything: libraries first, then  application and players in parallel
all: $(LIBRARIES) application players

# Both 'application' and 'players' depend on the libraries,
# but are independent of each other — they can build in parallel.
application: $(LIBRARIES)
players: $(LIBRARIES)

# Generic rule for each subdir
$(SUBDIRS):
	$(MAKE) -C $@

# Clean everything
clean:
	for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir clean; \
	done