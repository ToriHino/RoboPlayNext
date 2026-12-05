# RoboPlay V3

RoboPlay is a modular music player for MSX-DOS2. It plays music and
register-log formats through the sound hardware available in an MSX system,
with a text-mode file browser, device status, and an optional channel
visualizer.

The application and its format players are separate: RoboPlay loads a small
`.PLY` player module for each file type. Modules use a common interface, while
the host selects the available hardware backends and provides file, memory,
timing, and audio callbacks.

## Build and run

The build uses SDCC and the Z80 assembler configured in [`config.env`](config.env).
Set `SDCC_LOCATION` there to the directory containing `sdcc`, `sdasz80`, and
`sdar`, then run:

```sh
make
```

The build places `ROBOPLAY.COM` under `msx/` and player modules under
`msx/PLAYERS/`. The sample configuration is [`msx/ROBOPLAY.INI`](msx/ROBOPLAY.INI).
Copy those files to an MSX-DOS2 system and run `ROBOPLAY`.

The current player modules cover: AMD, ASC, D00, DRO, ETC, HSC, IMF, IMS, MBM,
MDX, MFM, MID, MOD, MWM, MUS, PRO, PT3, RAD, RAW, ROL, S98, SA2, SBM, SNG,
SOP, SSY, TFC, VGM, and ZSM. `.MUS` files are dispatched to the FAC or SID
player based on the file contents. The external MIDI player is selected for
`.MID` when `ExternalMIDI=1`.

## Audio chips and MSX hardware

Players declare logical audio types; the host maps each type to detected MSX
hardware. The application probes hardware at startup and shows available and
used devices in the UI.

| Player audio type | MSX device/backend | Mapping and notes |
| --- | --- | --- |
| PSG | Built-in PSG; optional second PSG; Darky | A single PSG uses the built-in chip unless Darky is detected. Dual PSG uses the second PSG; when Darky is detected, both register banks use its two ePSGs. Availability of a second standard PSG may be unknown. |
| OPL1 | MSX-AUDIO; MoonSound fallback | Prefers MSX-AUDIO. MoonSound can provide OPL2-compatible mode if MSX-AUDIO is absent. |
| OPL2 | MoonSound; MSX-AUDIO fallback | Prefers MoonSound in OPL2 mode, then falls back to MSX-AUDIO. `ConvertToStereo` can convert this type to dual OPL2. |
| Dual OPL2 / OPL3 | MoonSound | Requires MoonSound in OPL3 mode. |
| OPL4 FM / OPL4 Wave | MoonSound | Uses the MoonSound FM or Wave section. |
| OPLL | MSX-MUSIC | Uses the detected MSX-MUSIC OPLL. `PreferExternalOPLL` changes which slot locations are searched first. |
| OPM | SFG-01/05 | Uses the OPM chip on an SFG device. |
| ADPCM | MSX-AUDIO; MoonSound fallback | Prefers MSX-AUDIO, then uses MoonSound if available. |
| MIDI | MSX-MIDI, MIDI-PAC, Music Module | Uses the first available backend in that order. `ExternalMIDI` selects the separate external-MIDI player for Standard MIDI files. |
| SAA1099 | SoundStar | Uses the SoundStar sound card. |
| SCC | Konami SCC | Uses the detected SCC device. |
| SID / dual SID | PlaySoniq; MoonSound fallback | Prefers PlaySoniq. If unavailable, MoonSound provides SID emulation on its OPL4 FM section. |

These are hardware backends, not guarantees that every module uses every
listed audio type. Some types require specific hardware; when none is
available, the host binds safe no-op callbacks and reports the missing device.

## Configuration

`ROBOPLAY.INI` is read from the same directory as `ROBOPLAY.COM`. If the file
is missing or unreadable, built-in defaults are used. Names are
case-insensitive; lines beginning with `;` or `#` are comments.

### `[General]`

All settings below are optional. Boolean values accept `1`/`0`, `true`/`false`,
`yes`/`no`, and `on`/`off`.

| Setting | Default | Description |
| --- | --- | --- |
| `ConvertToStereo` | `0` | Convert a player's OPL2 declaration to dual OPL2 on MoonSound. |
| `StereoDetune` | `0` | Right-chip OPL2 detune, clamped to `-32..32`. |
| `PercussionToWave` | `0` | Route MSX-MUSIC percussion to MoonSound Wave when the required devices are present. |
| `ExternalMIDI` | `0` | For `.MID` files, load `MID_EXT.PLY` instead of `MID.PLY`. |
| `PreferExternalOPLL` | `0` | Search external MSX-MUSIC slot locations before the regular slot search. If none is found, the regular search is still performed. |
| `DisableVisualizer` | `0` | Set to `1` to skip visualizer setup and updates. |
| `StartupDrive` | empty | Initial drive letter (`A`–`P`). Empty keeps the current drive. |
| `StartupFolder` | empty | Initial directory on the selected/current drive. |
| `HideKnownExtension` | `0` | Hide file-list entries whose extension is listed in `[KnownExtensions]`. |

The older `Visualizer` setting is also accepted with the opposite polarity:
`Visualizer=1` enables the visualizer and `Visualizer=0` disables it. Prefer
`DisableVisualizer` in new configurations.

### `[ExtensionMappings]`

Each `EXT=PLAYER` entry maps a file extension to a player extension, with a
maximum of 16 mappings. The native player is tried first; the mapping is used
if its player module is not found. For example, `WLF=IMF` tries `WLF.PLY` and
then falls back to `IMF.PLY`.

### `[KnownExtensions]`

List non-playable companion-file extensions as keys, for example
`MBK=1`. The value is ignored. Up to 16 extensions can be listed; they are
hidden only when `HideKnownExtension=1`.

## Creating a player module

Player modules are built from `src/players/src/<name>/` and installed as
`PLAYERS/<NAME>.PLY`. The shared ABI and audio convenience macros are in
[`player_interface.h`](src/players/include/player_interface.h); the common
binary header and entry table are provided by
[`player_base.z80`](src/players/include/player_base.z80).

Implement the player entry points declared in `PLAYER_INTERFACE`:

```c
const char *get_player_info(void);
const char *get_song_title(void);
const char *get_song_author(void);
const char *get_song_description(void);
uint8_t get_subsongs(void);
float get_refresh_rate(void);
bool load(const char *file_name);
void rewind(uint8_t subsong);
bool update(void);
```

The host calls `load()` first, then reads metadata and builds the visualizer
layout, then calls `rewind()` before playback. `update()` advances one tick and
returns whether playback continues. Return a valid refresh rate from
`get_refresh_rate()` and call `update_refresh_rate()` if it changes during
playback.

In `load()`, declare every audio type the module will use by calling
`use_audio_type()`. Do this before returning success: the host selects and
binds hardware during loading, and the visualizer layout is based on those
declarations. Use the interface's file callbacks rather than direct DOS I/O.
Open, read, seek, and close files through the interface; close an opened file
when finished. Use `file_read_to_segment()` for loading data directly into
the active song segment. The interface also supplies register-write and
audio callbacks for supported types, with read/status callbacks where
applicable, plus optional message display through `set_message()`.

### Address space and memory

The MSX memory mapper has four 16 KiB pages. Page 1 and page 2 are overlaid by
the player and its current song-data segment during playback.

| Address range | Page | Player-related use |
| --- | --- | --- |
| `0000–3FFF` | 0 | Resident application/host code and system memory; required resident entry points remain available while the player is mapped. |
| `4000–7FFF` | 1 | Player module. The interface/header begins at `0x4000`; player C code starts at `0x4100`. A module is limited to `0x4000` bytes. |
| `8000–BFFF` | 2 | Active 16 KiB song-data segment; `SONG_BASE` is `0x8000`. |
| `C000–FFFF` | 3 | Remains mapped, but contains host/system buffers. Treat it as reserved. |

Obtain segment 0 with `memory_get_initial_segment()`. Allocate additional
16 KiB segments with `memory_allocate_segment()` and switch the visible data
window with `memory_activate_segment()`. Keep segment indices and reactivate
the right segment before reading or accessing its contents. The host can only
map one song-data segment at a time.

Every player binary begins with the `ROBOPLAYER` signature and interface
version. Keep the shared header and function-table layout unchanged; the
player makefile supplies it automatically. See
[`docs/architecture.md`](docs/architecture.md) for the application-wide page
mapping, host callbacks, and visualizer lifecycle.
