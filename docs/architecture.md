# RoboPlayNext Architecture

## Runtime and memory model

RoboPlayNext runs as an MSX-DOS2 program. The Z80 address space has four
16-KB pages. The application mapper switches pages 1 and 2; pages 0 and 3
remain mapped while player pages are active.

* **Page 0** — resident application code, including the main loop, player-host
  callbacks, timer and device-write wrappers, and `vis_log_push()`. This code
  remains available while the player is mapped.
* **Pages 1 and 2** — the application segments hold the `CODE_PAGE_1` section
  and application data while the UI is active. `CODE_PAGE_1` is linked at
  `0x4000` and spans both pages; its name does not mean it is confined to P1.
  The section contains the dialog and entry-list UI, configuration and device
  setup, audio backend selection, and visualizer renderer and hooks. P2 is
  reused for three mutually exclusive mappings: the application segment
  (including any continuation of `CODE_PAGE_1`), the dedicated entry-list
  segment while browsing, or the player's active data segment during
  playback. P1 holds the player binary during playback. Player memory callbacks
  can change which data segment is active.
* **Page 3** — remains mapped. Fixed-address buffers at `0xC000` are shared by
  the configuration reader, player metadata, and visualizer register log.
  These buffers overlap, so changes to their use or lifetime must account for
  the alias. Visualizer level/rate/floor arrays are at `0xB000` in page 2.

The linker places ordinary application code at `0x0180` and the
`CODE_PAGE_1` section at `0x4000` (see `src/application/makefile`). Only
resident code can run while the player segments occupy pages 1 and 2; host
entry points restore the application pages before calling UI or visualizer
code.

## Page mapping

`src/support/page_mapping` stores the mapper handles and provides the page
switching helpers:

| Handle | Purpose |
| --- | --- |
| `g_application_page_1` | Original application segment on page 1 |
| `g_application_page_2` | Original application segment on page 2 |
| `g_player_page` | Player binary on page 1 |
| `g_song_page` | Initial player data segment on page 2 |
| `g_player_data_page` | Current player data segment on page 2 |
| `g_entry_list_page` | File and directory entries on page 2 |

`page_mapping_init()` saves the application segments and allocates the player,
song, and entry-list segments. The dialog maps the entry-list segment while it
builds or draws entries, then restores application page 2. Player-host calls
map the player and its current data segment, invoke the player, and restore
the application pages. Restoring after a player call also remembers the
player's current page-2 segment, which may have changed through the memory
callbacks.

## Playback and audio devices

At startup, `main()` initializes mapping, loads `ROBOPLAY.INI`, and starts the
application. The player host detects available devices and resets them. When a
player declares an audio type, `player_host_audio` selects and binds the
appropriate hardware backend to the player's interface callbacks.

If Darky is detected, both PSG callbacks are routed to its two ePSG chips;
otherwise they use the built-in PSG and, when requested, the optional second
PSG. Darky's reset routine also sets its master levels and default left/middle/
right (ABC) channel routing.

The playback loop calls the player with its pages mapped, restores the
application pages, then handles the visualizer and keyboard. Timers control
the playback cadence. When playback stops, the host resets the devices and
releases player memory.

## Visualizer

The visualizer is enabled by default. Set `DisableVisualizer=1` in the
`[General]` section of `ROBOPLAY.INI` to skip visualizer setup and per-loop updates.
With it disabled, no layout is built and the visualizer log mask remains
clear, so audio writes do not enqueue visualizer events. The INI parser accepts
the MSX-DOS CRLF line endings used by the distributed file. The previous
`Visualizer` option is still accepted with its original polarity.

Set `PreferExternalOPLL=1` to prefer an external OPLL over an internal one
when both are available. If no external OPLL is found, the internal device is
used if present.

Set `StartupDrive` to a logged-in drive letter (`A`-`P`) and `StartupFolder`
to a directory on that drive to choose the initial file browser location.
Either value may be left empty; an empty drive uses the current drive and an
empty folder uses that drive's current directory. Unavailable settings leave
the browser at its previous location and display a message. The drive and
directory RoboPlay was launched from are restored when it exits.

When enabled:

1. `vis_build_layout()` in `src/text_ui/src/vis_layout.c` maps the player's
   declared audio types and selected backends to on-screen channel groups. It
   sets the log mask for the chips represented in the layout.
2. `vis_init()` in `src/text_ui/src/visualizer.c` draws the initial bars and
   resets the per-song visualizer state.
3. While player pages are active, resident device wrappers use the `VIS_*`
   macros in `src/text_ui/include/vis_hooks.h` to filter writes and append
   relevant register events to the fixed-address log. They do not call the
   page-1 visualizer hooks from the player context.
4. After the application pages are restored, `vis_tick()` replays logged
   events through the chip hooks, decays channel levels, and redraws changed
   bars. Replay and rendering are implemented in `visualizer.c`; there is no
   separate replay source file.
5. `vis_off()` clears the display and disables logging after playback.

The log batches relevant writes for processing from the application context.
`vis_tick()` rate-limits redraw work and skips replay when there are no pending
writes and no bars to decay.
