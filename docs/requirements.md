# DOOM as the OO-2's requirements engine

DOOM is a well-understood, demanding, deterministic workload. This document turns it into requirements for the next
stage of the OO-2 and its cards. Every requirement here says which part of DOOM's frame it takes off the 65816,
roughly how many cycles that is, and what it costs the card that would carry it. The numbers start as a **model**
(below). They are replaced by **measurements** as the port runs (PLAN, Phase B). None of this is decided: each
requirement goes to the owner, and becomes an oo-2, oodos or ooap issue only on the owner's word.

## How a requirement is proven

1. **Measure the software baseline.** The port runs in software first. A per-frame profile (oocc's `ooprof`, plus
   counters in the game) says where the cycles go, on fixed scenes: E1M1's start, `DEMO1`, and a busy E3 room.
2. **Model the feature in the emulator first.** The emulator implements a card's commands at a high level (HLE),
   so a new draw command is days of work in ooe-6502, not an RTL change. The port uses it behind the card's feature
   bit and keeps the software path for cards without it.
3. **Measure again.** The difference in frames per second, and in cycles per frame, is the requirement's case. It
   goes into the request with the scenes and the build.
4. **Then the hardware.** Only a feature that proved itself goes on to the card's spec (oo-2 `hw/design.md`) and
   its RTL. The emulator's model becomes the golden reference that the RTL is checked against, as the card's
   existing commands already are.

## The model of a frame (to be replaced by measurement)

These are estimates for a typical E1M1 view at full detail, 320×168, with the hot loops already in 65816 assembly.
The routines' costs are measured (S1, [findings §9](findings.md#9-measured-the-hot-loops-in-assembly-spike-s1)):
`FixedMul` 465-716 cycles, a 32-bit divide about 1,800, the column loop 58 cycles a pixel. How many of each a frame
needs is estimated until P1 profiles a frame. The span loop for floors isn't written yet; it is taken as the column
loop's cost. Columns are counted twice where a wall has an upper and a lower part.

| Part of the frame | What it does | Estimated cycles a frame | Share |
| --- | --- | --- | --- |
| **Pixel fill: walls, floors, sprites** | about 54,000 pixels plus sprite overdraw, at about 58-60 cycles each | ~3.3 M | ~58% |
| **Wall columns: set-up** | `R_RenderSegLoop`: per column, a texture offset (FixedMul), a scale step, `dc_iscale` (a 32-bit divide), clipping: about 2,600 cycles | ~0.8 M | ~14% |
| **Planes: spans** | `R_MakeSpans`/`R_MapPlane`: per span, a distance and two steps (FixedMul ×3-4), set-up | ~0.7 M | ~12% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine` (`R_PointToAngle`, SlopeDiv), solid-seg clipping | ~0.6 M | ~11% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, clip arrays | ~0.1 M | ~2% |
| **Status bar, HUD, flip** | redrawn parts only | ~0.1 M | ~2% |
| **Sum, rendering** | | **~5.6 M ≈ 0.55 s** | about 1.8 frames a second |
| **Game logic** | `P_Ticker` at 35 tics a second, whatever the frame rate | **unknown: D4 measures it** | |

At low detail the fill and the column set-up halve: about 3.6 M, 2.8 frames a second. With the view reduced as
SNES DOOM's was, about 2.4 M, 4 frames a second. These figures don't include the game logic.

The CPU has 10.23 M cycles a second. If the game logic needs 0.3 M cycles a tic, it costs 10.5 M a second, the whole
machine, before any drawing. **The game logic's cost is the model's biggest unknown, and it decides which
requirements come first.** D4 measures it before anything else is asked for.

## Requirements for the video card

The card has an ECP5-25 FPGA with 18×18 multipliers, a RISC-V-class soft core running the protocol, a draw engine,
32 MB of SDRAM fitted (8 MB used) at about 170 MB/s, and 40-280 of the SDRAM's 335 fetches a line left for drawing
after scan-out (oo-2 `hw/video-card-hw.md`). Its outputs (the ADV7123 and the TFP410) already take 24-bit colour.
The requirements are listed in tiers, cheapest first.

### Tier 1: small, cheap, and useful well beyond DOOM

| # | Feature | What DOOM gets | Card cost |
| --- | --- | --- | --- |
| **V1** | **In OODOS 2.14 and kit `oo2/0.15` (SDK 0.6.0); used from D5** (the owner, 2026-12-20 and 2026-12-21, #10): bitmap 256's WIDE bit (CONFIG bit 3) shows 320 pixels across, doubled; with a pitch of exactly 320 and bank-aligned placement in the aperture. **Bitmap 320, doubled:** an I8 layer of 320×240 (or 320×200, centred) shown at 2× in both directions. It is bitmap 256's twin at 320 wide. Plus a surface flag that allocates bank-aligned in the aperture. | A plain linear frame buffer of pitch 320, 64,000 bytes in one 64 KB bank of the aperture. 16-bit indexed stores, no tile layout, and the same layout as the host build's reference images. | Scan-out already doubles bitmap 256; only the width and the fetch count change (about 20 fetches a line). |
| **V2** | **A palette of 24-bit colour** (or 18-bit), beside the 12-bit one. | `PLAYPAL` and the 34 colour maps fade to black in small steps. At 4 bits a channel, the dark half of DOOM's lighting bands visibly. This is about quality, not speed. | The DACs already take 24 bits. The shadow palette grows from 512 bytes to 1 KB. |
| **V3** | **Output brightness** (the luminosity STAX is getting) **and a gamma table.** | DOOM's five gamma levels and any fade, with no palette rewrite. A small gain: DOOM already does gamma through the palette. | A multiplier and a 256-entry table in the output path. |
| **V4** | **A per-column vertical scroll on a layer** (a table of 320 offsets). | The melt wipe (`f_wipe`): the old screen on layer 1 slides down column by column, with no pixels moved. It also serves other games' column effects. | A table in block RAM, and one adder in the layer's fetch address. |
| **V5** | **DRAWPATCH:** draw a DOOM-style column-post image (transparent runs), unscaled, from card memory, with an optional colour translation. | The status bar, the HUD font, menus, intermission and finale pictures, all held on the card and drawn by command. The 2D screens then cost almost no CPU. | Firmware on the soft core, or draw-engine logic: posts are byte runs. |

### Tier 2: the big one, which takes the pixels off the CPU

| # | Feature | What DOOM gets | Card cost |
| --- | --- | --- | --- |
| **V6** | **Textures, flats and colour maps resident on the card.** Uploaded once per level (or once per game: the WAD's graphics are about 9 MB raw and less cooked, and 32 MB is fitted). Colour maps (34 × 256 bytes, 8.7 KB) live in block RAM. | Every command below names a texture by handle. No texture data crosses the bus per frame. | Memory only. The cooking (composite textures into column strips) is done by a build tool. |
| **V7** | **DRAWCOLS:** a batch of textured, colour-mapped vertical columns. Each record is x, y1, y2, a texture column, a 16.16 start and step, and a light level. Variants: masked (sprites, mid-textures), fuzz (spectres), translated (player colours). | It replaces `R_DrawColumn` and its variants: about 35-40% of the frame by the model. The CPU writes about 12-16 bytes a column into the ring instead of filling about 168 pixels. | A texture-mapping loop in the draw engine: one fetch from the texture, one look-up in the colour map, one write. At the draw engine's bandwidth, a 54,000-pixel view is well under a frame. |
| **V8** | **DRAWSPANS:** a batch of textured spans across a 64×64 flat. Each record is y, x1, x2, a 16.16 position and step in each direction, and a light level. | It replaces `R_DrawSpan`: the floors and ceilings. | The same loop, stepping in two directions. |
| **V9** | **One command list per frame:** commands written into a card-memory buffer, run by one command (CALL), with VSYNC and the flip at its end. | It cuts the ring's per-command cost when there are 600+ columns and spans a frame, and the CPU builds the next frame while the card draws this one. | Firmware: the parser reads from SDRAM instead of the ring. |

**Expected effect (model):** V6-V9 remove about 3.3 M cycles of pixel fill a frame and add about 0.1 M of record
writing. The rendering estimate falls from about 5.6 M to about 2.4 M a frame: roughly **4 frames a second at full
view and full detail**, or more with the other tiers. With M1 as well, the set-up and the planes shrink, and the
estimate is about 1 M: 10 frames a second. The game logic is the floor below that.

**Exact to linuxdoom (the owner, 2026-12-18).** V7, V8 and the Tier 3 commands step their textures exactly as
linuxdoom's C does: 16.16 positions and steps, 32-bit adds, the same masks (`& 127` for columns, `& 63` in each
direction for flats). Then the card's frames match the software renderer's pixel for pixel, and one set of pixel
tests covers both, as the OO-AP's FXMUL and FXDIV already match `m_fixed.c` bit for bit. A narrower format (7.9,
6.10) saves the CPU cycles, not the card, so the card has no reason to use one.

### Tier 3: the card renders the scene from DOOM's own structures

| # | Feature | What DOOM gets | Card cost |
| --- | --- | --- | --- |
| **V10** | **DRAWSEG:** one command per wall seg. It carries the seg's screen x range, its scale and the scale's step, its texture offset and distance, its heights, and its light. The card runs `R_RenderSegLoop` itself, against clip arrays (`ceilingclip` and `floorclip`, 320 entries each) that it keeps between commands. It marks visplane tops and bottoms in arrays of its own. | It removes the per-column set-up (FixedMul, the `dc_iscale` divide, clipping) and the column records: about another 0.4 M. | The soft core, or a small fixed-point pipeline on the FPGA's 18×18 multipliers. A 32-bit divide per column is the hard part: a reciprocal table plus a multiply. |
| **V11** | **DRAWPLANES:** once the walls are done, the card turns its visplane arrays into spans (`R_MakeSpans`) and draws them (`R_MapPlane`), using `yslope` and `distscale` tables and the view's angle and position. | It removes the planes: about 0.5 M. | The same multipliers, and about 3 KB of tables in block RAM. |
| **V12** | **DRAWSPRITE:** a scaled masked patch, clipped by the clip arrays as they stand after the walls. | It removes `R_DrawVisSprite`'s work. | It builds on V7's masked variant. |

**Expected effect (model):** with V10-V12 the CPU keeps the BSP walk, the seg clipping, sprite projection and the
game logic: about 0.8 M cycles a frame of rendering, less with M1. That is **10-15 frames a second, set by the CPU**. This is the
SNES DOOM split, with the video card in the SuperFX's place. Beyond it, the BSP walk itself could move to the card.
That would be a GPU in the sense of oo-2 issue 5, and it should wait until the measurements ask for it.

## Requirements for the CPU and the machine

| # | Feature | What DOOM gets | Where it could live |
| --- | --- | --- | --- |
| **M1** | **A fast multiply and divide**, reachable in about 20-40 CPU cycles a 16.16 FixedMul. The SNES had a multiplier in its I/O space; the OO-2 has none on the CPU card. | It takes FixedMul and FixedDiv everywhere, game logic included, from 465-716 cycles a FixedMul and 1,000-1,800 a divide (assembly, measured by S1) down to about 30. D3 measured game logic at 3.8 tics a second with S1's assembly (findings §16), so the logic is too slow, but most of its time is not in FixedMul. | **The OO-AP's register path:** operands written to its scalar registers, the result read back with /WAIT, with no ring and no reply event. Its 11 µs per call today is the protocol's, not the arithmetic's (1.2 µs). Or a small multiply/divide unit on a card. The north bridge is already tight in its CPLDs (oo-2 `hw/design.md`). |
| **M2** | **The OO-AP fitted and reachable** (oo-2 issue 1, APO2; ooap's APE6; OODOS's device group `$15`). | M1, and later the batch jobs (WALLCOLS, PLANEROWS, SPRITEPROJ) if the video card doesn't take that work (V10, V11). | Already on the roadmap. DOOM gives it a measured case. |
| **M3** | **A second 65816** (oo-2 issue 11, SMP). | The game logic on one CPU and the BSP walk on the other, about doubling what Tier 3 leaves. DOOM's split between tics and frames is clean, and a demo checks it. | Already an open issue. DOOM gives it a workload and a test. |

## Requirements for sound

| # | Feature | What DOOM gets | Where |
| --- | --- | --- | --- |
| **A1** | **Sound objects up to what the store holds**, not 32. **Delivered in OODOS 2.13** (SDK 0.3.0, oodos#150): 256 at once, `SND_OBJECTS`. The port builds with that SDK since #41, and D8 (#13) loads all 67 of DOOM's samples at its start: 67 objects. | All of DOOM's effects loaded at start, from one bank file: a `snd_fload` per sample, 67 of them, and an `EFFECT_DEF` per effect. | OODOS only: `SND_OBJECTS` in the kernel. The card has no such limit ([../reference/sound-objects.md](../reference/sound-objects.md)) |
| **A2** | **VOICE_SET:** change a playing voice's volume, pan and pitch. | DOOM's positional sound, updated every tic as the listener moves. | the sound card's firmware, `$36-$3F` |
| **A3** | **Samples over 32 KB** (in the emulator; check the card). | `DSSPIDTH`, 33,880 bytes, and other games' longer sounds. | the ES5503's table sizes, the firmware's cache |
| **A4** | **A MIDI-style synthesiser:** note-on/off, program, pitch bend and controllers per channel, played from instrument patches. Either OPL3-compatible FM (an OPL emulation in the card's firmware, given `GENMIDI`'s patches) or GM samples on the ES5503. | DOOM's music played live from its MUS lumps: 853 KB instead of tens of MB of rendered audio, with the original's sound, and any game's MIDI music. | the sound card's firmware: the card already mixes in software at 48 kHz |
| **A5** | **Music held and looped on the card, in a store of the full 32 MB** (the owner, 2026-12-23, #14): (a) a stream, or a loaded MP3, that loops on the card, as MOD playback already does; (b) the sound card's store raised from 8 MB to the full 32 MB fitted. | D9 plays each song as an MP3 stream of its own file (`DOOM.APP/D_NAME.MP3`, 44.1 kHz joint stereo at 128 kbit/s: 70 MB for 32 songs, the longest, E1M3, 4.4 MB). The data moves by DMA, but each 128 KB is one `SND_FLOAD` the program makes and waits for when the card asks (about 130 ms: DEMO1 is 4.0% slower with music, findings §26), and a loop opens and queues a second stream; two whole copies of a song don't fit in 8 MB for the two longest. With A5, a song is one load at the level's start and nothing after it; with 32 MB, several songs can be held at once. | the sound card's firmware (a loop flag on a stream or a loaded MP3), and its memory map |

## Requirements for the compiler

| # | Feature | What DOOM gets | Where |
| --- | --- | --- | --- |
| **C1** | **Objects and arrays over 64 KB:** indexing and pointer arithmetic that cross a bank, at least for a declared kind of pointer. oocc's pointer arithmetic stays in one bank, and `__far` on objects comes after 1.5. | `lines` (E2M7's 1,764 come to over 100 KB; five maps pass 64 KB) and `segs` (E2M2 and E2M7, up to 78 KB) as plain arrays, instead of chunked ones reached by macros (D2). Also the 84 KB of visplanes and other games' big tables. | oocc (its `spec/abi-65816.md`, §9.10) |

| **C2** | **Warnings for code ported from 32-bit machines** ([work packet](../reference/oocc-warnings-packet.md)). **Delivered in oocc 1.9** (SDK 0.3.0, oocc#120): on DOOM's game code, `-W +port32` warns at 70 lines, every one on audit16's reviewed list, and found nothing new; the 11 lines only audit16 reports store a 16-bit `int` in a byte (7) or are casts not widened again (4), which port32 leaves alone by design. The `pnum` overflow (item 7, D4) is not among them. In an opt-in group, `-W +port32`: (1) implicit narrowing of a 32-bit value into a 16-bit type; (2) arithmetic done in 16 bits and then widened; (3) a narrowing cast whose result is widened again; (6) `int op= long`. On by default: (4) printf format checking, including the `format` attribute, which oocc 1.5 refuses as an error; (5) a comparison the type's range decides, extending `const-comparison`. | The bugs behind nine of the D2 review's findings, and 40 more places fixed in the integer pass: all from the compiler that builds the code, instead of a second compiler with borrowed widths (`make audit16`), which the port then drops. Every C program ported from a 32-bit machine gains. | oocc |
| **C3** | **C99's `_Bool`:** a store into it gives 0 or 1, whatever the value (C99 §6.3.1.2). **Delivered in oocc 1.13** (SDK 0.6.0, oocc#176), **and used from #61:** `typedef _Bool boolean` (`doomtype.h`; the owner, 2026-12-25). Three of id's fields held a third value in a `boolean` and became an `int` or a `signed char` (findings §30). oocc 1.5's `bool` is `typedef unsigned char _Bool`, which keeps the low byte, and its enums are a byte where their values fit one, as cc65's are. | id's `boolean` is a byte holding 0 or 1, with `(x) != 0` written at each store that might hold something else, and no check finds one it misses since audit16 was retired (#50; C5). With a real `_Bool` it becomes `typedef _Bool boolean`, and a store that loses a flag can't happen. The owner, 2026-12-19: oocc is to become C99, perhaps short of `long long`, in a few releases; nothing to request. | oocc |
| **C4** | **Cheaper runtime helpers for common cases** ([work packet, section D](../reference/oocc-codegen-packet.md)). **Partly delivered in oocc 1.9 and 1.10** (SDK 0.3.0): a 16 x 16 to 32 multiply, the 16-bit multiply over the smaller operand, the divide's steps four to a pass; DEMO1's game logic went from 5.97 to 6.67 tics a second with no change to DOOM (#41). The 32-bit divides and `n816_mul16` from array indexing are still on the list: `long` multiplies of 16-bit values, divides by a constant or a 16-bit divisor (a LARGE pointer difference divides by the structure's size), and multiplies by a constant (array indexing). | Before `P_DivlineSide` was assembly, its calls to oocc 1.5's general multiply were 32% of DOOM's game logic; after it, the divide and 16-bit multiply helpers are still 18% (findings §16). DOOM now has `P_DivlineSide` in assembly; every C program gains from the rest. | oocc |
| **C5** | **A warning for a value stored into a one-byte enum or `boolean`** (in `-W +port32`). **Delivered in oocc 1.13** (SDK 0.6.0, oocc#175) for enums; a `boolean` has no rule of its own, and `typedef _Bool boolean` (C3, used from #61) makes each store 0 or 1. On DOOM's code it warns at 12 lines, listed on #61 for the owner. Enums stay a byte: DOOM doesn't take 1.13's `--int-enums` (oocc#173; the owner, 2026-12-25). On oocc an enum is a byte where its values fit one, and id's `boolean` is a byte; on a 32-bit machine both are an `int`. oocc 1.10 is silent on an `int`, a `long` or a constant out of range stored into a `boolean`, and on an `int` or a constant out of range stored into a one-byte enum (a `long` into one warns). Each keeps the low byte on the OO-2 alone. port32 leaves narrowing into a byte alone by design, as on the host; this kind is the exception, as the host loses nothing. C3 would cover `boolean`; this covers enums too. | The last check that needed a second compiler: clang's audit16 found seven `int` stores like these in DOOM, all fixed or reviewed, and was retired for oocc alone (#50). Until this lands, a new such line in DOOM goes unchecked. Every C program ported from a 32-bit machine gains. | oocc |
| **C6** | **The POSIX file calls built for OODOS:** `open`, `read`, `write`, `lseek`, `close`, `mkdir` and `remove`/`unlink`, on one set of descriptors. **Delivered in oocc 1.13** (SDK 0.6.0, oocc#174), each a module of its own, on stdio's descriptors; `read` and `write` give a 32-bit `ssize_t` (oocc#178). `src/oo2/posix.c` went in #61. SDK 0.3.0's library declares them all (`unistd.h`, `fcntl.h`) but builds only `close` and `unlink`, on its own descriptors, and its `remove` calls them. | id's code reads the WAD and writes saves, demos and its defaults with these calls. The port carries its own (`src/oo2/posix.c`, over OODOS's file calls), and D10's `remove` had to go there too: the library's pulled in its `close` beside the port's, and the link failed. With them in the library, `posix.c` goes. | oocc |

## Requirements for storage and the system

| # | Feature | Why |
| --- | --- | --- |
| **F1** | **Read speed is known and good:** `fs_read` of the WAD's lumps at a rate that loads a level in a few seconds. S3 measures it first; this becomes a requirement only if it is slow. | Level loads read about 1-2 MB of lumps. |
| **F3** | **A program's own path:** a call (or `PROC_SELF`'s answer) giving the running program the path it was run from, a `.816` or a bundle. OODOS gives none, so EDIT.APP and DOOM.APP each guess where their bundle is: `DOOM.APP` in the current folder, else in `SYSTEM:/System/Commands`. | `DOOM.APP` finds its WADs, and later its settings, wherever it is installed and however it was started (by path, from another folder). Every bundled program gains. |
| **F4** | **`snd_cmd` gives back `STREAM_OPEN`'s handle** (SDK 0.3.0's `lib/os.c`, and 0.6.0's still, passes no place for OODOS's A, so a C program loses the stream it opened). | D9 makes that one call through `os_call` itself (`src/oo2/i_sound.c`). A wrapper with an out argument, or a `snd_stream_open`, in the SDK's `os.lib` (oodos's `oodos2/lib/os.c`), ends that. |
| **F5** | **`SND_FLOAD` that returns at once,** with an event when the load is done (or a flag asking for it). | The load is DMA end to end, but the caller sleeps until it is in: about 130 ms for 128 KB of music, 4.0% of DEMO1 (findings §26). With it, a NEED costs DOOM one call, and the textures of V6 could load while a level runs. |
| **F2** | **A load straight to a card from a file**, for textures (`vid_fload` exists; check it takes a handle and an offset for many lumps from one file). | V6's per-level uploads go straight from the WAD volume to the video card by DMA, never through program RAM. |

## What a requirement is not

- Not a promise of the order the hardware is built in. The owner orders the work.
- Not a cut to DOOM's faithfulness. Every feature has the software path beside it, and the demos must sync either
  way.
- Not DOOM-only. Each one is written for any game or program that would use it (2D screens, textured spans,
  MIDI, a math unit), with DOOM as the measured case.
