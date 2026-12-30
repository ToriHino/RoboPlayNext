# RoboPlay version 3 for MSX

RoboPlay is a modular music player for MSX-DOS2. It plays music and register-log formats through the sound hardware available in an MSX system, with a text-mode file browser, device status, and an optional channel visualizer. The application is started through `ROBOPLAY.COM` and contains its own file browser. It needs no further command line options, settings can be modified through an .ini file, see the configuration chapter further below.

The application and its format players are separate: RoboPlay loads a small `.PLY` player module for each file type. Modules use a common interface, while the host selects the available hardware backends and provides file, memory, timing, and audio callbacks.

## Keyboard controls

### File browser

| Key | Action |
| --- | --- |
| `Up` / `Down` | Move the selection up or down one entry. |
| `Left` / `Right` | Scroll one page up or down (highlights the first or last visible entry). |
| `Home` | Jump to the top of the list. |
| `Enter` / `Space` | Open the selected drive or directory, or start playing the selected file. |
| `Backspace` | Go to the parent directory (`..`); ignored in the root directory. |
| `Q` | Quit RoboPlay back to MSX-DOS2. |

### During playback

| Key | Action |
| --- | --- |
| `Space` | Advance to the next song in the list. |
| `.` | Switch to the next subsong (when supported by the current song). |
| `,` | Switch to the previous subsong (when supported by the current song). |
| `Esc` | Stop playback and return to the file browser. |

Songs loop automatically until you press `Space` or `Esc`.

## Supported music formats by audio chip

The supported music formats are grouped below by their primary playback hardware. Some formats can also be played through another device by conversion. Companion sample files are listed separately; they are data used by a music player, not standalone songs.

### Moonsound - OPL1 (YM3526) / OPL2 (YM3812) / OPL3 (YMF262) / OPL4 (YMF278B)

| Extension | Format |
| --- | --- |
| `.ADL` | Westwood Studios ADL game music. |
| `.AGD` | HERAD Music System for Adlib Gold. |
| `.AMD` | AMUSiC Adlib Tracker modules. |
| `.D00` | EdLib packed AdLib modules. |
| `.DRO` | DOSBox Raw OPL register logs (versions 0.1 and 2.0). |
| `.HSC` | HSC AdLib Composer songs. |
| `.IMF` | id Software Music Format register streams. `.WLF` is also accepted as an IMF variant with 700 Hz replay. |
| `.IMS` | Iyagi Music Sound modules. |
| `.MBM` | MoonBlaster 1.4 songs; supports PSG drums and ADPCM sample data. |
| `.MFM` | MoonBlaster for MoonSound FM; supports USER, EDIT and RAW companion data. |
| `.MID` | Standard MIDI Files, rendered using OPL4 wavetable or FM. |
| `.MOD` | Amiga ProTracker modules (up to 24 channels). |
| `.MWM` | MoonBlaster for MoonSound Wave; supports USER and EDIT companion data. |
| `.PRO` | Tyfoon Pro-Tracker songs. |
| `.RAD` | Reality AdLib Tracker 1.x and 2.x modules. |
| `.RAW` | Rdos AdLib Capture register data. |
| `.ROL` | AdLib Visual Composer songs. |
| `.S3M` | ScreamTracker 3 modules (Adlib only). |
| `.SA2` | Surprise! Adlib Tracker v2 modules (supported file versions 8 and 9). |
| `.SDB` | HERAD Music System for Adlib (also packed as `.SQX` of `.HSQ` ). |
| `.SOP` | Note OPL3 Music Sequencer songs. |
| `.SSY` | Petscii Robots AdLib music (commonly distributed as `.ADL`). |
| `.VGM` | Video Game Music register logs. |
| `.ZSM` | Commander X16 ZSM music; its VERA PSG part is rendered through OPL4. |

### MSX-AUDIO — OPL1 + ADPCM (Y8950)

| Extension | Format |
| --- | --- |
| `.MBM` | MoonBlaster 1.4 songs using the original MSX-AUDIO ans MSX-MUSIC hardware. |
| `.MUS` | FAC SoundTracker 1.0, 2.0 and PRO songs using the original MSX-AUDIO hardware. |

### MSX-MUSIC — OPLL (YM2413)

| Extension | Format |
| --- | --- |
| `.BGM` | MuSICA, can also use PSG and SCC. Old and new layout supported. |
| `.MGS` | MGSDRV, can also use PSG and SCC, multiple versions supported. |
| `.PRO` | Tyfoon Pro-Tracker songs using the original MSX-MUSIC hardware. |
| `.SOK` | SokSoft Koustracker songs using the original MSX-MUSIC hardware. |

### Makoto - OPN (YM2203)

| Extension | Format |
| --- | --- |
| `.M` | PMD compiled music data intended primarily for OPN/YM2203. |
| `.OPI` | FMP music data for OPN/YM2203. |
| `.OZI` | FMP music data configured for PPZ/PPZ8 PCM playback; used with OPN as well as OPNA setups. |

### Makoto - OPNA (YM2608)

| Extension | Format |
| --- | --- |
| `.M2` | PMD compiled music data for OPNA/YM2608 (PMDB2 configuration). |
| `.OVI` | FMP music data for OPNA/YM2608, using its ADPCM capability. |
| `.OZI` | FMP music data configured for PPZ/PPZ8 PCM playback on an OPNA setup. |

PMD has other related variants, including `.MZ` (PMDPPZ) and `.M86` (PMD86/86-PCM). These are part of the wider PMD format family but are not listed as separate RoboPlay player modules in the current module list above.

#### OPN/OPNA companion sample files

These extensions identify sample banks referenced by some PMD/FMP songs. They are not music files and are not selected as player modules on their own. This is a reference to the wider PMD/FMP file ecosystem; the current RoboPlay player list does not by itself guarantee that every player variant loads every sample type listed here.

| Extension | Sample data | Typical use |
| --- | --- | --- |
| `.PVI` | ADPCM-origin sample data; can also be used as PCM data by PPZ8. | FMP ADPCM on OPNA, PMDB2, or PPZ/PPZ8 sample playback. The interpretation depends on the driver configuration. |
| `.PPC` | 4-bit ADPCM sample data. | PMDB2 playback through the OPNA ADPCM-B channel. |
| `.PZI` | 8-bit PCM sample data for PPZ8. | PMDPPZ and FMP PPZ/PPZ8 playback. |
| `.PPS` | SSGPCM sample data. | PPSDRV/PDR playback through SSG channels; separate from OPNA ADPCM-B. |
| `.P86` | 8-bit PCM sample data for the PC-9801-86 PCM system. | PMD86/P86DRV; requires the corresponding 86-board playback environment. |

`.PVI` is context-dependent: it is associated with OPNA ADPCM in some configurations and can also supply PCM samples to PPZ8. Do not infer the playback engine from the extension alone.

### SFG-01 / SFG-05 / SFG-05 mk II - OPM (YM2151) / OPP (YM2164)

| Extension | Format |
| --- | --- |
| `.MDX` | MXDRV music format for the Sharp X68000. |
| `.TFC` | TurboSound FM compiled music; originally targets two YM2203 chips. |
| `.ZSM` | Commander X16 ZSM music (the VERA PSG portion is handled through OPL4 in this player). |

### PSG — AY-3-8910

| Extension | Format |
| --- | --- |
| `.ASC` | ASC Sound Master for the ZX Spectrum (versions 0.xx and 1.xx). |
| `.BGM` | MuSICA, can also use OPLL and SCC |
| `.MGS` | MGSDRV, can also use OPLL and SCC |
| `.PT3` | ProTracker 3 / Vortex Tracker II modules (three-channel and supported six-channel playback). |

### Darky — dual AY-8930 ePSG

`.PT3` is also supported with six-channel playback distributed across the left, middle and right stereo positions. Darky can replace the regular PSG output path.

### SCC — Konami K051649

| Extension | Format |
| --- | --- |
| `.BGM` | MuSICA, can also use OPLL and PSG |
| `.MGS` | MGSDRV, can also use OPLL and PSG |
| `.SBM` | SCC Blaffer NT songs, including PSG drums. |
| `.SNG` | SCC Musixx songs. |

### SoundStar - SAA1099

| Extension | Format |
| --- | --- |
| `.ETC` | E-Tracker compiled songs. The player also accepts `.COP` and `.SAA` files, with or without embedded player code. |

### SID - 6581/8580 (PlaySoniq or MoonSound)

| Extension | Format |
| --- | --- |
| `.MUS` | COMPUTE!'s Enhanced Sidplayer, including sing along song text support. Dual-SID supported when using MoonSound. |

### External MIDI

| Extension | Format |
| --- | --- |
| `.MID` | Standard MIDI File sent to external MIDI hardware when `ExternalMIDI=1` selects `MID_EXT.PLY`. |

`.MUS` is content-detected and dispatched to the FAC or SID player as appropriate. The `.M3U` extension is used for playlists, not as a music format/player module.

## Audio chips and MSX hardware

Players declare logical audio types; the host maps each type to detected MSX hardware. The application probes hardware at startup and shows available and used devices in the UI.

| Player audio type | MSX device/backend | Mapping and notes |
| --- | --- | --- |
| PSG | Built-in PSG; optional second PSG; Darky | A single PSG uses the built-in chip unless Darky is detected. Dual PSG uses the second PSG; when Darky is detected, both register banks use its two ePSGs. Availability of a second standard PSG may be unknown. |
| OPL1 | MSX-AUDIO; MoonSound fallback | Prefers MSX-AUDIO. MoonSound can provide OPL2-compatible mode if MSX-AUDIO is absent. |
| OPL2 | MoonSound; MSX-AUDIO fallback | Prefers MoonSound in OPL2 mode, then falls back to MSX-AUDIO. `ConvertToStereo` can convert this type to dual OPL2. |
| Dual OPL2 / OPL3 | MoonSound | Requires MoonSound in OPL3 mode. |
| OPL4 FM / OPL4 Wave | MoonSound | Uses the MoonSound FM or Wave section. |
| OPLL | MSX-MUSIC | Uses the detected MSX-MUSIC OPLL. `PreferExternalOPLL` changes which slot locations are searched first. |
| OPM / OPP | SFG-01/05 | Uses the OPM or OPP chip on an SFG device. |
| ADPCM | MSX-AUDIO; MoonSound fallback | Prefers MSX-AUDIO, then uses MoonSound if available. |
| OPN / OPNA | Makoto | Uses the Makoto sound card. |
| MIDI | MSX-MIDI, MIDI-PAC, Music Module | Uses the first available backend in that order. `ExternalMIDI` selects the separate external-MIDI player for Standard MIDI files. |
| SAA1099 | SoundStar | Uses the SoundStar sound card. |
| SCC | Konami SCC | Uses the detected SCC device. |
| SID / dual SID | PlaySoniq; MoonSound fallback | Prefers PlaySoniq. If unavailable, MoonSound provides SID emulation on its OPL4 FM section. |

These are hardware backends, not guarantees that every module uses every listed audio type. Some types require specific hardware; when none is available, the host binds safe no-op callbacks and reports the missing device.

### Multi-device stereo

There is a special mode for modules that use multiple FM sources to create stereo (like MoonBlaster). When the MSX-AUDIO part is played over MoonSound, the FM output can be placed right or left (see PlaceOPL1 in the configuration chapter). Connecting the other source output (like MSX-MUSIC) to the other side only will bring the intended FM stereo, keeping the samples in the middle.

## Timing

RoboPlay drives player updates with a hardware timer that generates refresh ticks at the rate requested by the active player module (`get_refresh_rate()` / `update_refresh_rate()`). The host selects a single timer backend at startup and uses it for the whole session.

### Timer backend selection order

The host probes the following devices in priority order and uses the first one that is present:

| Priority | Backend | Hardware | Notes |
| --- | --- | --- | --- |
| 1 | MoonSound | OPL4 (YMF278B) | Uses the two OPL timers. Preferred when a MoonSound is installed. |
| 2 | MSX-AUDIO | Y8950 | Uses the two OPL-compatible timers on the MSX-AUDIO chip. |
| 3 | Makoto | YM2203 / YM2608 | Uses the timer flags on the OPN/OPNA. |
| 4 | SFG | YM2151 (OPM) or YM2164 (OPP) | Uses the OPM (SFG-01/05) or OPP (SFG-05 mark II) status timer flags. |
| 5 | VDP | TMS9918 / V9938 / V9958 | Final fallback. Polls the frame-interrupt flag (bit 7 of VDP status register 0). Always available on every MSX. |

OPM and OPP have different behavior for Timer B, so detection of chip type is used here.

If none of the sound-chip timers is present the VDP is used automatically.

The device that is currently providing the timer is shown in the main dialog with a stopwatch icon after its name.

### Behaviour of each backend

* **Sound-chip timers (MoonSound, MSX-AUDIO, Makoto, SFG)**\
  These can be programmed to the exact refresh rate (in tenths of a hertz) requested by the player. The host writes the timer registers once, then polls the corresponding status-flag bits. Interrupts remain disabled for the whole playback loop so that timing is purely polled.

* **VDP (last resort)**\
  The VDP produces one interrupt flag per video frame (approximately 50 Hz on PAL machines, 60 Hz on NTSC). The rate is fixed by the video standard and cannot be reprogrammed. When the VDP backend is active the host simply polls status register 0; a read of the register also clears the flag, which serves as the timer-reset operation.\
  Players that request a refresh rate that is not a simple multiple or divisor of the frame rate will still run, but the effective tick rate is quantised to the nearest whole number of frames.

## Configuration

`ROBOPLAY.INI` is read from the same directory as `ROBOPLAY.COM`. If the file is missing or unreadable, built-in defaults are used. Names are case-insensitive; lines beginning with `;` or `#` are comments.

### `[General]`

All settings below are optional. Boolean values accept `1`/`0`, `true`/`false`, `yes`/`no`, and `on`/`off`.

| Setting | Default | Description |
| --- | --- | --- |
| `ConvertToStereo` | `0` | Convert a player's OPL2 declaration to dual OPL2 on MoonSound. |
| `StereoDetune` | `0` | Right-chip OPL2 detune, clamped to `-32..32`. |
| `PlaceOPL1` | `Default` | Place the output of OPL1 to `Left`, `Right` or `Default`. Used for multiple device stereo in players that support it. |
| `PercussionToWave` | `0` | Route MSX-MUSIC percussion to MoonSound Wave when the required devices are present. |
| `ExternalMIDI` | `0` | For `.MID` files, load `MID_EXT.PLY` instead of `MID.PLY`. |
| `PreferExternalOPLL` | `0` | Search external MSX-MUSIC slot locations before the regular slot search. If none is found, the regular search is still performed. |
| `DisableVisualizer` | `0` | Set to `1` to skip visualizer setup and updates. |
| `StartupDrive` | empty | Initial drive letter (`A`–`P`) to select at startup. Empty keeps the current drive. |
| `StartupFolder` | empty | Initial directory to select at startup on the selected/current drive. |
| `HideKnownExtension` | `0` | Hide file-list entries whose extension is listed in `[KnownExtensions]`. |

### `[ExtensionMappings]`

Each `EXT=PLAYER` entry maps a file extension to a player extension, with a maximum of 16 mappings. The native player is tried first; the mapping is used if its player module is not found. For example, `WLF=IMF` tries `WLF.PLY` and then falls back to `IMF.PLY`.

### `[KnownExtensions]`

List non-playable companion-file extensions as keys, for example `MBK=1`. The value is ignored. Up to 16 extensions can be listed; they are hidden only when `HideKnownExtension=1`.

## Build and run

RoboPlay is built using a Docker development image containing the required toolchain, including SDCC 4.6.0, the Z80 assembler, and Hex2bin 2.0. This ensures consistent builds across development machines without requiring the toolchain to be installed locally.

**Build the Docker image**

The image only needs to be built once, or whenever the toolchain configuration changes:

```sh
./docker/build-image.sh
```

Use `--no-cache` to force a complete rebuild of the image:

```sh
./docker/build-image.sh --no-cache
```

**Build RoboPlay**

Run the build script from the project root:

```sh
./docker/build.sh
```

The script automatically detects the available CPU cores and enables parallel compilation.

**Clean build files**

To remove generated build files:

```sh
./docker/build.sh clean
```

**Clean and rebuild**

Run the commands separately to avoid parallel clean/build operations:

```sh
./docker/build.sh clean
./docker/build.sh
```

**Visual Studio Code**

For Visual Studio Code tasks are provided, so `CTRL+SHIFT+B` will invoke the build. 

To start a clean build:
```sh
- Press Ctrl+Shift+P.
- Select Tasks: Run Task.
- Choose make: clean (Docker).
```

**Build output**

The build places `ROBOPLAY.COM` under `msx/` and player modules under `msx/PLAYERS/`. The sample configuration is [`msx/ROBOPLAY.INI`](msx/ROBOPLAY.INI). Additional data files are placed under `msx/DATA/`.

Copy all contents of the `msx` folder to an MSX-DOS2 system and run `ROBOPLAY`.

The Docker build script mounts the project directory into the container, so generated files remain available in the host project. No local SDCC installation or toolchain configuration is required.

## Creating a player module

Player modules are built from `src/players/src/<name>/` and installed as `PLAYERS/<NAME>.PLY`. The shared ABI and audio convenience macros are in [`player_interface.h`](src/players/include/player_interface.h); the common binary header and entry table are provided by [`player_base.z80`](src/players/include/player_base.z80).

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

The host calls `load()` first, then reads metadata and builds the visualizer layout, then calls `rewind()` before playback. `update()` advances one tick and returns whether playback continues. Return a valid refresh rate from `get_refresh_rate()` and call `update_refresh_rate()` if it changes during playback.

In `load()`, declare every audio type the module will use by calling `use_audio_type()`. Do this before returning success: the host selects and binds hardware during loading, and the visualizer layout is based on those declarations. Use the interface's file callbacks rather than direct DOS I/O. Open, read, seek, and close files through the interface; close an opened file when finished. Use `file_read_to_segment()` for loading data directly into the active song segment. The interface also supplies register-write and audio callbacks for supported types, with read/status callbacks where applicable, plus optional message display through `set_message()`.

### Player responsibilities

A player module must return a sensible value from `get_refresh_rate()` (and call `update_refresh_rate()` if the rate changes later). The host converts that value to the units expected by the selected timer backend and programs the hardware accordingly. When the VDP is the active backend the player should ideally request a rate that matches the machine’s frame rate for the most accurate timing.

### Address space and memory

The MSX memory mapper has four 16 KiB pages. Page 1 and page 2 are overlaid by the player and its current song-data segment during playback.

| Address range | Page | Player-related use |
| --- | --- | --- |
| `0000–3FFF` | 0 | Resident application/host code and system memory; required resident entry points remain available while the player is mapped. |
| `4000–7FFF` | 1 | Player module. The interface/header begins at `0x4000`; player C code starts at `0x4100`. A module is limited to `0x4000` bytes. |
| `8000–BFFF` | 2 | Active 16 KiB song-data segment; `SONG_BASE` is `0x8000`. |
| `C000–FFFF` | 3 | Remains mapped, but contains host/system buffers. Treat it as reserved. |

Obtain segment 0 with `memory_get_initial_segment()`. Allocate additional 16 KiB segments with `memory_allocate_segment()` and switch the visible data window with `memory_activate_segment()`. Keep segment indices and reactivate the right segment before reading or accessing its contents. The host can only map one song-data segment at a time.

Every player binary begins with the `ROBOPLAYER` signature and interface version. Keep the shared header and function-table layout unchanged; the player makefile supplies it automatically. See [`docs/architecture.md`](docs/architecture.md) for the application-wide page mapping, host callbacks, and visualizer lifecycle.