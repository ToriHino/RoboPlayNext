# RoboPlay Memory Architecture

## 1. Overview

RoboPlay uses a banked memory architecture on MSX systems to allow the main application and independently loaded music players to share the available address space.

The architecture is based on three principles:

1. **Resident common code:** Shared functionality is permanently accessible in CPU page 0.
2. **Replaceable execution memory:** CPU pages 1 and 2 can be reassigned between the main application and a loaded player.
3. **Controlled execution transitions:** The common code manages memory mapping when entering and leaving player functions.

This allows the main application to use three pages of its address space (pages 0, 1 and 2), while a player operates in an isolated environment consisting of resident common code, its own executable code and its own working memory.

A temporary buffer at `0xC000–0xD000` is also shared between the loading process and the main application.

## 2. MSX memory layout

The MSX Z80 address space consists of four 16 KB pages:

| CPU page | Address range | Start address | End address |
|---|---|---:|---:|
| Page 0 | 0000–3FFF | 0x0000 | 0x3FFF |
| Page 1 | 4000–7FFF | 0x4000 | 0x7FFF |
| Page 2 | 8000–BFFF | 0x8000 | 0xBFFF |
| Page 3 | C000–FFFF | 0xC000 | 0xFFFF |

The physical memory mapped into these CPU address ranges can change through the memory mapper.

RoboPlay uses this mechanism to switch between the main application and individual player segments.

## 3. Main application memory layout

During normal application execution, the memory arrangement is:

| CPU page | Contents | Description |
|---|---|---|
| Page 0 | Common code | Shared RoboPlay functionality |
| Page 1 | Application code | Main application executable code |
| Page 2 | Application code/data | Additional application code and data |
| Page 3 | Application buffer | Includes the temporary 4 KB buffer at 0xC000–0xD000 |

Page 0 is permanently resident and remains accessible regardless of which application or player segment is mapped into pages 1 and 2.

Pages 1 and 2 normally contain the application's own executable code and associated data.

The application uses the temporary buffer at `0xC000–0xD000` during normal operation and while music is playing.

## 4. Player memory layout

Each RoboPlay player is compiled and loaded as an independent executable segment.

When a player is called, its memory segment is mapped into page 1. Its song data and working memory are mapped into page 2.

The resulting layout is:

| CPU page | Contents | Description |
|---|---|---|
| Page 0 | Common code | Shared RoboPlay functionality |
| Page 1 | Player code | Currently loaded player executable |
| Page 2 | Player data/RAM | Song data and player working memory |
| Page 3 | Outside player environment | Not used as the player's normal working-memory page |

The player therefore operates in an environment where:

- Page 0 contains the shared RoboPlay interface and common functionality.
- Page 1 contains the player's executable code.
- Page 2 contains its song data and working memory.

The player does not directly call application functions in pages 1 or 2.

All communication with the main application and shared functionality takes place through the common code in page 0.

This is an important architectural constraint: a player must remain independent of the application-specific implementation.

## 5. Temporary buffer

RoboPlay also uses a temporary buffer occupying:

`0xC000–0xD000` (4 KB).

The buffer has two different roles depending on the current execution phase:

### During player loading

Some players use the buffer as temporary working space during their loading process.

It is not part of the player's persistent executable or working-memory layout.

### During playback

The buffer is used by the main application.

The player itself uses page 2 for its song data and working memory, rather than treating the temporary page-3 buffer as its own working memory.

The buffer should therefore be considered a shared resource with phase-dependent ownership:

| Execution phase | Buffer ownership |
|---|---|
| Player loading | Temporary player-loading operations |
| Normal application execution | Main application |
| Music playback | Main application |

Any player that uses the buffer during loading must finish using it before the application resumes normal playback operation.

The buffer should be explicitly reserved in the memory layout so that neither the compiler nor linker can accidentally allocate unrelated data over it.

## 6. Memory switching and execution flow

### 6.1 Application calling a player

Player functions are accessed through a fixed interface.

Typical interface operations include:

- `load`
- `rewind`
- `update`

The application does not directly execute code in the player segment.

Instead, the call is routed through the common code in page 0.

The execution sequence is:

1. The application calls a player interface function in page 0.
2. Common code saves the current application memory mapping.
3. The player segment is mapped into page 1.
4. The player interface function is invoked.
5. The player executes using page 0, page 1 and page 2.
6. The player returns to the common code.
7. Common code restores the original application memory mapping.
8. Execution returns to the application.

### 6.2 Player calling common functionality

Players can call shared RoboPlay functions located in page 0.

For example, these may include:

- Stream and file access.
- Sound device access.
- Register-writing interfaces.
- Mapper operations.
- Other shared player services.

Because page 0 is always resident, these functions can be called without replacing the player code in page 1.

### 6.3 Common code temporarily accessing application code

Some shared functions may need to access functionality located in the application segment.

In this situation, common code can temporarily restore the application mapping in pages 1 and/or 2.

The sequence is:

1. Player calls a common function in page 0.
2. Common code saves the player mapping.
3. Application memory is temporarily restored.
4. The required application functionality is executed.
5. The player mapping is restored.
6. Common code returns to the player.

This mechanism allows shared functionality to access application-specific functionality without requiring the player to know anything about the application's memory layout.

It also means that memory mapping operations can be nested.

The mapping state must therefore be preserved correctly at every transition.

## 7. Current implementation using SDCC

The current RoboPlay implementation uses SDCC and its `#pragma codeseg` directive to control code placement.

The compiler generates code into named code segments, which can subsequently be placed at the required addresses by the linker.

Conceptually, the current arrangement separates:

- Common code.
- Application code in page 1.
- Application code in page 2.

The player implementations are compiled separately and loaded into their designated memory segments.

The common code is kept resident in page 0 and provides the interface through which the application and players communicate.

### SDCC code placement

An illustrative example of the current approach is:

```c
#pragma codeseg COMMON_CODE

void roboplay_update(void)
{
    /* Common functionality */
}

#pragma codeseg APP_CODE

void application_update(void)
{
    /* Application functionality */
}
```

The actual segment names and linker configuration are defined by the RoboPlay build system.

The important characteristic is that code placement is controlled through SDCC-specific code segment directives.

The linker and binary-generation process must ensure that the resulting segments are placed at the correct CPU addresses and loaded into the appropriate physical mapper memory.

### Limitations of the current approach

The current implementation is tied to SDCC's segment mechanism.

This introduces compiler-specific dependencies:

- Source files use SDCC-specific pragmas.
- Segment placement depends on SDCC linker conventions.
- Assembly integration uses SDCC's assembler and calling conventions.
- The build system needs to understand SDCC's output and segment naming.

A migration to another compiler should preserve the underlying memory architecture without necessarily preserving these implementation details.

## 8. Proposed implementation using x80cc

The objective of an x80cc migration should be to preserve the existing RoboPlay memory architecture.

The runtime memory-switching mechanism does not need to be redesigned.

Instead, the main challenge is to reproduce the current code and data placement capabilities using x80cc's compiler and linker infrastructure.

### 8.1 Separate logical sections

The proposed design introduces explicit logical sections:

| Section | Address | Purpose |
|---|---:|---|
| `COMMON_CODE` | 0x0000 | Resident shared code |
| `COMMON_DATA` | Page 0 | Shared constants and data |
| `APP_CODE_P1` | 0x4000 | Application code in page 1 |
| `APP_CODE_P2` | 0x8000 | Application code in page 2 |
| `APP_DATA_P2` | 0x8000 | Application data in page 2 |
| `PLAYER_CODE` | 0x4000 | Player executable code |
| `PLAYER_DATA` | 0x8000 | Player song data and working memory |
| `TEMP_BUFFER` | 0xC000 | Shared 4 KB temporary buffer |

These are proposed logical section names, not existing x80cc features.

The physical mapper bank assigned to each section is determined by the RoboPlay memory manager and build configuration.

### 8.2 Compiler-level placement

Ideally, x80cc should support explicit section placement for functions and data.

For example, a hypothetical C23-style interface could look like:

```c
[[x80::section("COMMON_CODE")]]
void roboplay_update(void)
{
    /* Resident shared functionality */
}

[[x80::section("APP_CODE_P1")]]
void application_update(void)
{
    /* Application functionality */
}

[[x80::section("PLAYER_CODE")]]
void player_update(void)
{
    /* Player functionality */
}
```

This is illustrative syntax for a desired feature. It should not be assumed to be currently implemented by x80cc.

An alternative is to use separate source files and compiler-generated object sections, with placement performed by the linker.

The important requirement is that code and data placement must be independently controllable.

### 8.3 Linker and binary generation

The linker must be able to place different sections at overlapping CPU addresses in different physical mapper segments.

For example:

**Application build**

```text
COMMON_CODE  -> Page 0
APP_CODE_P1  -> Page 1
APP_CODE_P2  -> Page 2
APP_DATA_P2  -> Page 2
```

**Player build**

```text
COMMON_CODE  -> External references
PLAYER_CODE  -> Page 1
PLAYER_DATA  -> Page 2
```

The application and player are separate build targets.

The player build must not include another copy of the resident common code.

Instead, references to common functions must resolve to their fixed addresses in page 0.

The linker should also generate a map file containing:

- Section start addresses.
- Section sizes.
- Function addresses.
- Data addresses.
- External references.
- Memory usage and overflow information.

This is particularly important because different physical mapper segments can use the same CPU address range.

### 8.4 Common interface and ABI

The common player interface should remain independent of the compiler.

This is especially important when moving from SDCC to x80cc because the two compilers have different calling conventions.

x80cc documents a calling convention using registers HL, DE, BC and A for arguments, with results in A or HL.

The existing SDCC interface and assembly routines must therefore be checked and adapted.

A stable common interface could use fixed assembly entry points or a fixed-address jump table in page 0.

The player should depend only on this interface, not on application-specific functions or internal compiler-generated symbols.

This provides a stable boundary between independently compiled application and player binaries.

### 8.5 Assembly integration

x80cc uses sjasmplus and conventional Zilog assembly syntax.

It supports:

- Separate `.asm` files compiled alongside C sources.
- GCC-style extended inline assembly.
- Explicit C declarations for fixed-address routines.

This is useful for retaining the existing low-level RoboPlay mapper and hardware routines.

The existing assembly routines can initially be preserved, with their calling conventions adapted where necessary.

### 8.6 Avoid automatic bank switching

Although x80cc has a `[[x80::bank(n)]]` feature for its ZX Spectrum banking support, I would not use that mechanism directly for RoboPlay.

RoboPlay already has explicit and controlled memory switching through its resident common code.

Automatic bank switching would introduce unnecessary complexity and could interfere with nested memory mapping.

The preferred design is:

- Explicit mapper switching in common code.
- No automatic bank switching for player calls.
- Direct calls from player code to resident common functions.
- Explicit restoration of the previous mapping before returning.

## 9. Proposed memory ownership rules

The following rules should be maintained regardless of the compiler.

| Resource | Application | Player |
|---|---|---|
| Page 0 | Shared common code | Shared common code |
| Page 1 | Application code | Player code |
| Page 2 | Application code/data | Song data and working memory |
| Page 3 temporary buffer | Application-owned during playback | Not part of normal player execution |
| Player interface | Called through common code | Implements interface |
| Application functions | Directly accessible | Accessible only through common code and controlled mapping |

Additional requirements:

1. Common code must never depend on code that is currently replaced by a player segment.
2. Player code must never directly call application functions in pages 1 or 2.
3. All player-to-application communication must pass through common code.
4. Memory mappings must be restored correctly after every call.
5. Nested mapping operations must preserve the previous mapping state.
6. Player data and working memory must remain available for the entire player execution.
7. The temporary buffer must not overlap player data or executable sections.
8. Compiler-generated constants, jump tables and helper functions must be placed in valid memory regions.
9. The stack and interrupt handling must remain valid throughout memory switching.

## 10. Recommended migration approach

The migration should be performed in stages.

### Stage 1: Establish the memory layout

Document all existing SDCC code segments and their linker addresses.

Identify:

- Common code.
- Application code in pages 1 and 2.
- Player code.
- Player data.
- Application data.
- Temporary buffer.
- Stack and other reserved memory.

Generate a complete SDCC linker map as a baseline.

### Stage 2: Test x80cc code generation

Compile a small test application containing:

- A resident common function.
- An application function.
- A player function.
- A shared constant.
- A player-specific constant.

Verify the generated assembly and calling conventions.

### Stage 3: Implement section placement

Investigate whether x80cc's existing output and linker infrastructure can support the required named sections.

If necessary, introduce a small linker or post-processing step that places the generated sections into the correct memory regions.

The preferred long-term solution is native linker support for independently placeable sections.

### Stage 4: Port the common interface

Port the resident common functions first.

Keep the existing player interface and memory-switching mechanism intact.

Verify that a player can be entered, executed and returned from without disturbing the application mapping.

### Stage 5: Port an individual player

Choose a relatively simple player and compile it independently.

Verify:

- Its executable code is placed in page 1.
- Its data and working memory are placed in page 2.
- Its common function references resolve correctly.
- It does not depend on application code.
- The application mapping is restored after every player call.

### Stage 6: Validate the complete system

Test the following scenarios:

- Normal application execution.
- Player loading using the temporary buffer.
- Player initialization.
- Rewind and update calls.
- Player calls to common functionality.
- Common functionality temporarily accessing application code.
- Nested mapping operations.
- Application execution after player calls.
- Repeated player loading and unloading.

Finally, compare generated code size and playback performance against SDCC.

## 11. Conclusion

RoboPlay's memory architecture is fundamentally independent of SDCC.

SDCC currently provides the code-segment mechanism used to place code into the correct memory regions, but the actual runtime architecture is implemented through explicit mapper management and the resident common interface.

The x80cc migration should preserve this architecture rather than introduce a new banking model.

The most suitable long-term solution would provide:

1. Independently placeable code and data sections.
2. Multiple output segments with overlapping CPU address ranges.
3. Separately linked application and player binaries.
4. Fixed-address references to resident common functionality.
5. Explicit runtime memory switching controlled by RoboPlay.

This would allow RoboPlay to retain its existing player architecture while gaining the benefits of x80cc's C23 compiler and code generation.

---

## References

- [x80cc compiler discussion and documentation](https://www.msx.org/forum/msx-talk/development/x80cc-a-new-c23-compiler-already-builds-msx-cartridges-faster-than-sdcc)
- [x80cc GitHub repository](https://github.com/CityAceE/x80cc)
- [SDCC Compiler User Guide](https://sdcc.sourceforge.io/doc/sdccman.pdf)
- [SDCC MSX banking implementation](https://github.com/retrodeluxe/sdcc-msx)

**Implementation status:** The SDCC architecture described here reflects the current RoboPlay design. The x80cc section-placement and linker integration are proposed migration work, not assumed existing compiler functionality.