# RoboPlayNext Architecture

## Memory layout

The application is an MSX-DOS2 program. The Z80 address space is split into
four 16 KB CPU pages (0..3) managed by the MSX-DOS2 mapper; only pages 0, 1
and 2 are used by RoboPlay.

* **Page 0** — the resident part of the application. It is never swapped: it
  holds the main loop, the player host glue, the audio device write
  wrappers, the VDP text-80 helpers, and the visualizer's register-write log
  (`vis_log.c`: `vis_log_push`, `vis_log_mask`, `g_vis_log_buf`,
  `g_vis_log_wp`, `g_vis_idle`, `g_vis_log_end`, `g_vis_f_sid_tab`).
  Anything that must stay mapped while the player runs lives here.
* **Pages 1 and 2** — the non-resident part of the application. All of it is
  compiled with `#pragma codeseg CODE_PAGE_1`, which places it in the
  `CODE_PAGE_1` linker section; there is no longer a separate `CODE_PAGE_APP`
  section, and no need to divide functions between page 1 and page 2. This
  covers the entry list, the dialog UI, the visualizer hooks and renderer
  (`vis.c`: `vis_init`, `vis_reset`, `vis_tick`, `vis_off`), the replay
  (`vis_replay.c`), the chip hooks, the audio backend configuration, the
  device setup routines, and the layout builder (`vis_layout.c`, whose
  label strings are kept out of page 0 with `#pragma constseg CODE_PAGE_1`).
  Pages 1 and 2 also hold the player binary and its song data while they are
  playing.

Pages 1 and 2 are *always* callable from the main application: `player_host`
only swaps them internally to access the player and its song data, and swaps
them back to the application segments before returning. So from the
application's point of view pages 1 and 2 simply hold the non-resident parts
of RoboPlay itself.

## Page swapping

`page_mapping` (in `src/support/page_mapping`) owns the mapper handles:

| Handle | Purpose |
| --- | --- |
| `g_application_page_1` | application code segment (page 1) |
| `g_application_page_2` | application data segment (page 2) |
| `g_player_page` | player binary (page 1) |
| `g_song_page` | player song data (page 2) |
| `g_entry_list_page` | file/directory listing (page 2) |

Swaps happen around player calls, e.g. `player_host_update()`:

```c
page_mapping_activate_player_pages();   // put player on P1, song data on P2
bool updated = g_player_interface->update();
page_mapping_restore_application_pages(); // back to application P1/P2
```

While the player runs it writes to the audio chips through the device
wrappers in `src/msx_devices`. Those wrappers are resident (page 0) and call
the `VIS_*` macros, which append the interesting registers to a small RAM log
(`g_vis_log_buf`) instead of running the visualizer hooks immediately.

## Visualizer flow

The visualizer is enabled by default and can be disabled with
`Visualizer=0` in the `[General]` section of `ROBOPLAY.INI`. When disabled,
the app skips visualizer setup and per-tick updates; the register-log mask
remains clear, so audio writes do not enqueue visualizer events.

1. **Layout** — `vis_build_layout()` (in `src/text_ui/src/vis_layout.c`) maps
   the player's declared audio types to `vis_group_t` entries (slot ranges,
   channel counts, bar styles, labels) and ORs the matching chip bits into
   `g_vis_log_mask` so only the chips that are on screen get logged.
2. **Init** — `vis_init()` (page 1) draws the blank bars and resets
   `g_vis_log_wp`; `g_vis_log_mask` is already set by `vis_build_layout()`.
3. **Per tick** — `vis_tick()` (page 1) checks the log; if there is something
   to replay it calls `vis_replay()` (page 1) to run the chip hooks and then
   decays the levels and redraws. All of this runs while the application
   pages are mapped.
4. **Off** — `vis_off()` (page 1) blanks the area and disables logging.

The page swap in step 2/3 is the whole point of the log: instead of one swap
per register write there is at most one per tick, and `g_vis_idle` lets the tick
skip the swap entirely when nothing is decaying and nothing was logged.

## Resident vs. swapped

* **Resident** (page 0, never swapped): `vis_log.c` — `vis_log_push`,
  `g_vis_log_mask`, `g_vis_log_buf`, `g_vis_log_wp`, `g_vis_idle`, `g_vis_log_end`,
  `g_vis_f_sid_tab`. `vis_log_push` is called from the device wrappers while
  the player is mapped, so it must be resident. This is the only resident
  part of the visualizer; `vis_ctl.c` has been removed.
* **Non-resident** (`#pragma codeseg CODE_PAGE_1`, page 1/2, swapped out
  during player playback but always restored): `vis.c` (the renderer:
  `vis_init`, `vis_reset`, `vis_tick`, `vis_off`), `vis_replay.c`, all
  `vis_<chip>.c` hooks, `vis_hooks.c`, `entry_list.c`, `dialog.c`,
  `vis_layout.c` (with `#pragma constseg CODE_PAGE_1` for the label
  strings). These run only from the main loop, which runs while the
  application pages are mapped.