LIBRARIES := platform support text_ui timers msx_devices player_host
SUBDIRS   := $(LIBRARIES) data application players

.PHONY: all clean $(SUBDIRS)

# Build libraries and data, then application and players in parallel
all: $(LIBRARIES) data application players

# Application and players depend on the libraries, but are independent of
# each other and the data build.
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