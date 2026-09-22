LIBRARIES := platform text_ui
SUBDIRS   := $(LIBRARIES) application

.PHONY: all clean $(SUBDIRS)

# Build everything: libraries first, then overlays, application, and players in parallel
all: $(LIBRARIES) application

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