# DOOM as the OO-2's requirements engine

DOOM is a well-understood, demanding, deterministic workload. This document turns it into requirements for the next
stage of the OO-2 and its cards. Every requirement here says which part of DOOM's frame it takes off the 65816,
roughly how many cycles that is, and what it costs the card that would carry it. The numbers started as a
**model**; P1 replaced its frame with **measurements** (below, and [profile.md](profile.md)), and the tiers' expected
effects are restated from them (PLAN, Phase B). The requirements' own rows still give the model's figures, and P2
ranks them by the measured ones ([P2: the requirements ranked](#p2-the-requirements-ranked)). None of this is
decided: each requirement goes to the owner, and becomes an oo-2, oodos or ooap issue only on the owner's word.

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

## The frame, measured (P1)

P1 measured the frame on the card ([profile.md](profile.md), SDK 0.6.0): the profile build counts the card's
millisecond clock into each part of the frame, on three fixed scenes, each drawn as the owner plays, in low detail
at view size 10, one tic a frame. The table is M cycles a frame (10.23 M a second), without the profile's test part
and its own counting, which profile.md's tables show apart; the share is of that frame.

| Part of the frame | What it does | E1M1's start | DEMO1, whole | E3M6, busy |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column drawers (assembly) and `R_DrawSpanLow` (C) | 21.19 (72.6%) | 13.78 (64.7%) | 13.46 (51.6%) |
| &nbsp;&nbsp;floors and ceilings | `R_DrawSpanLow`: 981-984 cycles a pixel | 20.32 (69.6%) | 12.22 (57.3%) | 11.71 (44.9%) |
| &nbsp;&nbsp;walls, sky, sprites | the column drawers: 79-159 cycles a pixel | 0.87 (3.0%) | 1.57 (7.3%) | 1.75 (6.7%) |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 3.02 (10.4%) | 2.17 (10.2%) | 2.54 (9.7%) |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 1.68 (5.7%) | 1.13 (5.3%) | 1.01 (3.9%) |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 1.45 (5.0%) | 0.98 (4.6%) | 2.31 (8.8%) |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 0.41 (1.4%) | 1.15 (5.4%) | 4.39 (16.8%) |
| **Status bar, HUD, flip** | `D_Display` but the view, and `I_FinishUpdate` | 0.42 (1.4%) | 0.52 (2.5%) | 0.39 (1.5%) |
| **Game logic** | `G_Ticker`, one tic | 0.14 (0.5%) | 1.15 (5.4%) | 1.02 (3.9%) |
| Other | the loop, input, sound | 0.87 (3.0%) | 0.43 (2.0%) | 0.95 (3.6%) |
| **The frame** | | **29.19 ≈ 2.85 s** | **21.32 ≈ 2.08 s** | **26.06 ≈ 2.55 s** |
| Frames a second | | 0.35 | 0.48 | 0.39 |

What it changes against the model it replaces (estimates for E1M1 at full detail, 320×168, about 5.6 M cycles of
rendering, 1.8 frames a second, with the spans taken at the column loop's 58-60 cycles a pixel):

- **The rendering is 20-28 M cycles a frame at low detail,** where the model had about 3.6 M (5.6 M at full detail):
  five to eight times, and most of it is the spans. `R_DrawSpanLow`, still C, costs 981-984 cycles a pixel, about
  17 times the model's figure, and is 45-70% of the frame. The column drawers, in assembly, are
  79-159 cycles a pixel, 1.4 to 2.7 times S1's 58 a pixel; P1 doesn't split out the rest (presumably the set-up a
  column).
- **The game logic,** the model's biggest unknown, is 0.14 M cycles a tic with the player standing in E1M1, 1.15 M in
  DEMO1 and 1.02 M in E3M6's fight. At 35 tics a second DEMO1's is about 40 M cycles a second, four times the CPU,
  before any drawing: the model's case of 0.3 M a tic, "the whole machine", is passed nearly four times over.
- **The set-up parts are larger than the model's,** at low detail: wall set-up 2.2-3.0 M (model 0.8 M at full
  detail), planes 1.0-1.7 M (0.7 M), BSP 1.0-2.3 M (0.6 M), and sprite projection up to 4.4 M in E3M6 (0.1 M).
- **Measured on SDK 0.6.0 (oocc 1.13);** against SDK 0.3.0's trial, oocc 1.13 moved the frame by under 1%
  (profile.md, "Against the trial").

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

**Expected effect (P1's figures, [profile.md](profile.md)):** V6-V9 take the pixel fill off the CPU: 13.8 M cycles
a frame in DEMO1, 21.2 M in E1M1's start and 13.5 M in E3M6, at low detail. The model had 3.3 M at full detail, and
about 1.65 M at low detail (half of it, as the model's fill halves there): on the same basis, low detail, **the
measurement moved it up about 8 to 13 times** (8.4 in DEMO1, 12.8 in E1M1, 8.2 in E3M6), nearly all of it the spans. The record writing, about 530-740 records a frame, stays the model's estimate of about 0.1 M: P1 doesn't
measure it. The frame falls from 21.3 M to about 7.6 M in DEMO1 (29.2 to 8.1 M in E1M1, 26.1 to 12.7 M in E3M6): about
**1.3 frames a second in DEMO1 and E1M1, and 0.8 in E3M6**, at view size 10, one tic a frame, the game logic in it.
The model said 5.6 M of rendering falling to 2.4 M, about 4 frames a second at full view and full detail, without the
game logic. The rendering left is measured at 6.1 M in DEMO1 (7.1 M in E1M1, 10.7 M in E3M6), 2.5 to 4.5 times the
model's 2.4 M, as the set-up, the planes and sprite projection that the CPU keeps are larger than modelled. On the
model's basis, rendering only, that is about **1.7 frames a second in DEMO1** (1.4 in E1M1, 1.0 in E3M6) against the
model's 4: **the measurement moved the frame rate down,** to about 1.7 rendering only, and 1.3 with the game logic. M1's effect on the set-up and the
planes (the model's "about 1 M: 10 frames a second") is not measured: P1's parts don't split out FixedMul and the
divides. The game logic is the floor below that: 1.15 M cycles a tic in DEMO1.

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

**Expected effect (P1's figures, [profile.md](profile.md)):** V10 takes off the wall set-up, up to 2.2 M cycles a
frame in DEMO1 (3.0 M in E1M1, 2.5 M in E3M6; the model said 0.4 M), less the seg's own set-up, which stays on the CPU
and which the part doesn't split out. V11 takes off the planes, 1.1 M (1.7 M, 1.0 M; the model said 0.5 M). V12 takes
`R_DrawSprite`'s clipping, which the sprite projection part holds together with `R_ProjectSprite` and the sort, which
stay. These figures are bounds: they take off all of wall set-up and all of the planes, though wall set-up also holds
`R_StoreWallRange`'s set-up a seg and `R_RenderMaskedSegRange`'s masked walls, which stay on the CPU, and they add
nothing for writing V10-V12's commands. So, with all of sprite projection kept, the CPU keeps the BSP walk, sprite
projection, the status bar and the flip: **at least 2.7 M cycles a frame of rendering in DEMO1** (2.3 M in E1M1, 7.1 M
in E3M6, where sprite projection alone is 4.4 M), where the model said about 0.8 M, so the measurement moved it up at
least three to nine times. With the game logic and the loop it is at least 4.2 M a frame in DEMO1: **at most about
2.4 frames a second** (3.1 in E1M1, 1.1 in E3M6), one tic a frame, where the model said **10-15 frames a second, set
by the CPU**: **the measurement moved it down** by at least four to six times in DEMO1, and about ten in E3M6. In play the 35 tics a second come first: DEMO1's game logic, at 1.15 M a tic, is about
40 M cycles a second, four times the CPU, whatever the card takes over. This is the SNES DOOM split, with the video
card in the SuperFX's place. Beyond it, the BSP walk itself could move to the card. That would be a GPU in the sense
of oo-2 issue 5, and it should wait until the measurements ask for it.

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

## P2: the requirements ranked

P2 (#18) ranks each open requirement by what it takes off the three scenes, against its cost. The figures are P1's
([profile.md](profile.md), "P1's figures on SDK 0.6.0"), and P2's split of a tic ("Where a tic goes (P2)"); an
estimate says so, and its basis is under the table. Each row's own text above is unchanged: the ranking is this
section. The owner picks from it. The script that computes it is kept outside the repo; its figures are all here.

**How to read it:**

- **What it takes off** is M cycles a frame, in E1M1's start / DEMO1 whole / E3M6's fight, from each scene's frame
  without the test part and the counting: 29.19 / 21.32 / 26.06 M, 0.35 / 0.48 / 0.39 frames a second. A second
  is 10.227 M cycles (10,227 a millisecond, as profile.md counts them).
- **Alone** is the frames a second with that requirement only; **stacked**, with it and every one ranked above it.
  Both are one tic a frame, as P1's scenes ran.
- **The logic at 35 tics a second** is, stacked, how many times the CPU's whole second the logic takes at DOOM's
  rate, which the game needs (spec.md, "Speed"): 35 tics' cycles over 10.227 M. Above 1, the CPU can't keep the
  game's time, whatever is drawn.
- **At the target** is the row's gain alone in DEMO1, in M cycles a second at 30 frames and 35 tics a second: a part
  of the frame times 30, a part of a tic times 35. It puts the frame's rows and the logic's on one measure.
- **Cost** is the row's own column; **OOGS** is the call the X-unit would use (below, "How the X-units drive the
  card").

**The order:** what others depend on comes first; then gain over cost, the gain at the target, so a cut to the logic
counts at 35 tics a second; a gain not known comes after those that are. V6 is first as V7, V8 and V10-V12 stand on
it, and V7 comes before the other video rows as V10 and V12 build on it and its loop is V8's. V11 follows V10, which
it needs. Among the rest, a cheap row with a smaller gain can come before a costly one with a larger.

### Ranked by speed

| Rank | # | What it takes off (M a frame) | Alone (frames a second) | Stacked | The logic at 35 tics a second, stacked (× the CPU) | At the target, DEMO1 (M a second) | Cost (the row's) | OOGS | Gain over cost |
| ---: | --- | --- | --- | --- | --- | ---: | --- | --- | --- |
| | P1 | | 0.35 / 0.48 / 0.39 | | 0.48 / 3.93 / 3.48 | | | | the frame as measured |
| 1 | **V6** textures resident | 0, alone | 0.35 / 0.48 / 0.39 | 0.35 / 0.48 / 0.39 | 0.48 / 3.93 / 3.48 | 0 | memory only; the cooking is a build tool's | **has it:** `gss_alloc`'s surfaces, loaded from the file by `gst_fload` (DMA) | No gain alone, at almost no cost: V7, V8 and V10-V12 stand on it. |
| 2 | **V8** DRAWSPANS | 20.27 / 12.17 / 11.66 | 1.15 / 1.12 / 0.71 | 1.15 / 1.12 / 0.71 | 0.48 / 3.93 / 3.48 | 365 | V7's loop, stepping in two directions | **new:** a draw list's spans (say `gsl_spans`) | The largest gain here, 45-70% of every frame (`R_DrawSpanLow`, C, 981-984 cycles a pixel), for one draw-engine loop. |
| 3 | **V7** DRAWCOLS | 0.82 / 1.52 / 1.70 | 0.36 / 0.52 / 0.42 | 1.26 / 1.34 / 0.81 | 0.48 / 3.93 / 3.48 | 46 | a texture-mapping loop in the draw engine | **new:** a draw list's columns, masked, fuzz and translated (say `gsl_columns`) | Small alone, as the column drawers are assembly already (79-159 cycles a pixel), but its loop is V8's, and V10 and V12 build on it. |
| 4 | **M1** fast multiply and divide (with **M2**, the OO-AP fitted) | 0.89 / 0.79 / 1.43, *an estimate*, the range's low end (high: 1.50 / 1.30 / 2.38) | 0.36 / 0.50 / 0.42 | 1.42 / 1.49 / 0.91 | 0.45 / 3.71 / 3.29 | 24 (high 39) | the OO-AP's register path. SDK 0.6.0 has most of it: the card's register map with FXMUL, FXDIV and FXRECIP as scalar commands (`ooap/ooap.h`), oocc's `ooap.h` taking the card by OODOS's group $15, and the emulator's OO-AP behind its switch (kit oo2/0.15). oocc's `ooap.h` has no 16.16 FixedMul of its own: the port would drive the registers. The card itself is M2's (oo-2 issue 1). | not OOGS's: `ooap/ooap.h` | 24-39 M a second at the target for a path mostly in the SDK, which X3 can try in the emulator now, and which measures the rendering's part. The tic's part is measured: 5.4% of a tic at the requirement's target of about 30 cycles a FixedMul; today's protocol path, about 11 µs (about 110 cycles), gives about 5.0%. |
| 5 | **V10** DRAWSEG | 3.02 / 2.17 / 2.54, *a bound* | 0.39 / 0.53 / 0.43 | 2.23 / 2.06 / 1.13 | 0.45 / 3.71 / 3.29 | 65 | the soft core, or a fixed-point pipeline; a divide a column | **new:** a seg's command, with the clip arrays kept between commands (say `gsl_seg`) | The largest set-up part, for the costliest command of Tier 3: a 32-bit divide a column in hardware. Stacked after M1, it takes the 87% of wall set-up M1 leaves. |
| 6 | **V11** DRAWPLANES | 1.67 / 1.13 / 1.01, *a bound* | 0.37 / 0.51 / 0.41 | 3.26 / 2.57 / 1.25 | 0.45 / 3.71 / 3.29 | 34 | V10's multipliers, 3 KB of tables | **new:** the planes from the card's visplanes (say `gsl_planes`) | Cheap on V10, which marks the visplanes it reads; of no use before it. |
| 7 | **V5** DRAWPATCH | 0.30 / 0.42 / 0.29, *a bound* | 0.35 / 0.49 / 0.40 | 3.61 / 2.87 / 1.29 | 0.45 / 3.71 / 3.29 | 13 | firmware, or draw-engine logic | **new:** a column-post patch with a translation (say `gsl_patch`); `gsl_keyed` today draws a keyed rectangle | 1-2% of a frame, cheap, and the menus, intermission and finale go with it. |
| 8 | **C4** cheaper runtime helpers | 0.01 / 0.07 / 0.07, *an estimate* | 0.35 / 0.48 / 0.39 | 3.62 / 2.93 / 1.30 | 0.42 / 3.46 / 3.07 | 2.6 | oocc only | – | 2.6 M a second at the target, 6.5% of the logic, at the compiler's cost alone, and every C program gains. By the same measure M5 gains six times as much, for a coprocessor holding the map. Its share of the rendering isn't split, and isn't counted. |
| 9 | **M5**, *candidate (new)*: the sight check off the CPU | 0 / 0.44 / 0.39, *an estimate* | 0.35 / 0.49 / 0.40 | 3.62 / 3.31 / 1.37 | 0.42 / 2.10 / 1.86 | 15 | a job on the OO-AP (its jobs wait on ooap's AP10), or the video card's soft core, either holding the map's nodes, subsectors, segs and lines | – | 15 M a second at the target: 38% of every tic in DEMO1, the largest cut to the logic in the table, which is what stands between the CPU and 35 tics a second. Costly: the map's structures go to the coprocessor. It overlaps M1: sight's fixed point is half of M1's tic part. |
| 10 | **F5** `SND_FLOAD` returning at once | 0.50 / 0.36 / 0.44, *an estimate* | 0.36 / 0.49 / 0.40 | 3.69 / 3.37 / 1.39 | 0.42 / 2.10 / 1.86 | 0.17 | OODOS: a flag and an event | – | 1.7% of every second of play, the music's loads (findings §26), for a small change to one call; a large share of today's slow frames, a small one at the target. A5 (a) takes the same waits away for music. |
| 11 | **V12** DRAWSPRITE | not known: at most 0.41 / 1.15 / 4.39, 0 counted | 0.35 / 0.48 / 0.39 | 3.69 / 3.37 / 1.39 | 0.42 / 2.10 / 1.86 | not known (at most 35) | builds on V7's masked variant | **new:** a scaled masked patch, clipped by the clip arrays (say `gsl_sprite`) | P1's sprite part holds `R_DrawSprite`'s clipping together with the projection and the sort, which stay. Cheap on V7 and V10; it would show in E3M6. |
| 12 | **V9** one command list a frame | 0 counted | 0.35 / 0.48 / 0.39 | 3.69 / 3.37 / 1.39 | 0.42 / 2.10 / 1.86 | 0 counted | firmware: the parser reads from SDRAM | **has it:** `gsl_init`, `gsl_submit(GSL_NOWAIT)` and `gsl_wait`. A list goes in one call once OODOS has its batched draw call (O2, OODOS 2.16), and a program gains it by relinking | Not measurable before V7 and V8 send commands; then it saves the ring's cost a command, and lets the CPU build a frame while the card draws the last. |
| 13 | **V4** a column scroll | 0 in the scenes | 0.35 / 0.48 / 0.39 | 3.69 / 3.37 / 1.39 | 0.42 / 2.10 / 1.86 | 0 | a table and an adder | **new:** `gsd_scroll` scrolls a whole layer; a table of 320 offsets is a new call | Only the melt wipe's frames, which P1 leaves out: cheap, and small. |
| 14 | **V13**, *candidate (new)*: the BSP walk and sprite projection on the card | 1.86 / 2.13 / 6.69, *a bound* | 0.37 / 0.53 / 0.53 | 8.81 / 8.60 / 6.55 | 0.42 / 2.10 / 1.86 | 64 | a GPU in the sense of oo-2 issue 5: the card walks DOOM's BSP and projects its things | **new:** a scene call | What the CPU still renders after Tier 3: 1.6-5.8 M a frame, sprite projection 3.8 M of it in E3M6. Tier 3's note said to wait until the measurements asked for it; they do now. The costliest row. |
| 15 | **M3** a second 65816 | the logic, onto the other CPU | – | 9.86 / 16.68 / 10.05 | 0.42 / 2.10 / 1.86, of its own CPU | 40 moved to the other CPU | oo-2 issue 11 | – | The frame becomes the larger of the two CPUs' shares; but the logic, on a CPU of its own, is still twice what one 65816 can run at 35 tics a second in DEMO1. |
| 16 | **M4**, *candidate (new)*: a faster CPU clock | every part, by the clock's ratio | – | – | divided by the ratio | all of it | the machine. WDC rates the W65C816S at 14 MHz, 1.4 times today's 10.23; beyond that, another part, or the CPU in an FPGA | – | The one row that shortens every part, the logic included. What 30 frames a second needs of it is below. |

**Where the figures come from:**

- **P1's rows** (profile.md, each scene's table, M cycles a frame): V8 is the "floors and ceilings" row; V7 the
  "walls", "sky" and "sprites" fill rows together; V10 "Wall columns: set-up"; V11 "Planes: spans"; V12's bound and
  half of V13 "Sprites: projection"; V13's other half "BSP and clipping"; V5 "Status bar, HUD" (the 2D part, the
  border and menus with it). The logic is each scene's "Game logic" row, one tic.
- **P2's tic** (profile.md, "Where a tic goes (P2)", 2,002 samples), by kind, each sample counted once:
  - **M1's tic part** is `FixedMul`'s 66 samples and `FixedDiv`'s 46 at about 30 cycles a call, M1's target, in
    place of 780 and 1,560-1,810: 5.4% of a tic (5.0% by today's 110 cycles).
  - **M5's** is all of sight, 761 samples, 38.0%: its own code 704 (`P_CrossBSPNode`, `P_CheckSight`,
    `P_SightOpening`, `P_InterceptVector2`, and `P_CheckSight`'s `n816_mul32`), and its fixed point 57 (`FixedDiv`
    39, `FixedMul` 18, from `P_InterceptVector2` and `P_SightOpening`): **an estimate**, a bound.
  - **M1 and M5 overlap** in those 57: M1, ranked first, takes them in the stack, and M5 takes what is left. With
    M5 first, M1's tic part would be 2.7%, about half.
  - **C4's** is three quarters of oocc's helpers' 173 samples, 8.6%: **an estimate** (the constant multiplies and
    divides by a constant are its cases, but not every call is one).
  - DEMO1's shares are applied to E3M6's tic (**an estimate**, E3M6 not sampled), and M5 to none of E1M1's, which
    has no monster in view.
- **M1's rendering part is an estimate, a range.** D6's sampling of DEMO1 drawn at view size 10 put "math"
  (`FixedMul`, `FixedDiv` and oocc's 32-bit multiply and divide) at 11% of the frame (findings §24, an older SDK):
  2.35 M of P1's 21.32. Its largest callers are `R_RenderSegLoop` and `SlopeDiv` (§24), and their math is mostly
  oocc's 32-bit divide (`n816_udiv32`: `dc_iscale = 0xffffffff / rw_scale`, and `SlopeDiv`'s divide), not
  `FixedDiv`. The 11% also holds the logic's own math, counted in the tic already: 202 of the tic's 2,002 samples,
  0.12 M at one tic a frame, taken off, which leaves 2.23 M. The range takes the tic's mix of the math (202
  samples): **low**, `FixedMul` only (66 of them), 0.73 M; **high**, `FixedMul` and `FixedDiv` (112), 1.24 M, as
  before less the logic's part. **The stack uses the low end:** 13.4% of DEMO1's four set-up parts (wall set-up,
  planes, BSP, sprite projection), and the same 13.4% of E1M1's and E3M6's. X3 measures it.
- **V7's and V8's records:** 0.05 M each, the model's 0.1 M a frame for both (Tier 2's note): **an estimate**.
- **F5:** 1.7% of the time in steady play (findings §26: one 128 KB load of about 130 ms each 8 s of music), taken
  as 1.7% of each frame, and 0.17 M a second at the target: **an estimate** from a measurement.
- **The bounds** take off the whole of a part where some of it stays on the CPU (V5, V10, V11, V13), and add nothing
  for writing the commands.
- **Full detail** is not measured: the scenes are low detail. The target is full view and full detail on E1M1, which
  doubles the columns: the pixels go to the card with V7 and V8, but the wall set-up a column (V10's) grows on the
  CPU until V10 takes it.

### The logic at 35 tics a second

Each scene's logic at 35 tics a second, against the CPU's 10.227 M cycles a second, before anything is drawn:

| After | DEMO1: M a tic | M a second | Of the CPU | E3M6: M a tic | Of the CPU | E1M1: M a tic | Of the CPU |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| P1, as measured | 1.147 | 40.1 | 3.93× | 1.018 | 3.48× | 0.140 | 0.48× |
| M1 | 1.085 | 38.0 | 3.71× | 0.963 | 3.29× | 0.132 | 0.45× |
| C4 | 1.010 | 35.4 | 3.46× | 0.897 | 3.07× | 0.123 | 0.42× |
| M5 (candidate) | 0.613 | 21.5 | 2.10× | 0.544 | 1.86× | 0.123 | 0.42× |
| M3 | the same, on a 65816 of its own | | 2.10× | | 1.86× | | 0.42× |

E1M1's start is the player standing, with no monster in view: its logic is light. In play the logic is DEMO1's or
E3M6's.

### Ranked by what they make possible

These are about quality, memory or the program's own code rather than speed, and are ranked by what they make
possible. None takes cycles off the scenes as P1 measured them.

| Rank | # | What it makes possible | Cost (the row's) | OOGS |
| ---: | --- | --- | --- | --- |
| 1 | **V2** 24-bit palette | DOOM's dark colours without the bands that 4 bits a channel give them. Seen in every frame. | the DACs take 24 bits; the shadow palette grows to 1 KB | **has the call:** `gsd_palette24` takes PLAYPAL's bytes, rounded to 12 bits today |
| 2 | **A5** music held and looped on the card, 32 MB | One load a song, at the level's start, and no waits after it (F5's 1.7%); several songs held. | the sound card's firmware, and its memory map | – |
| 3 | **A2** VOICE_SET | DOOM's positional sound, updated each tic as the listener moves. | the sound card's firmware | – |
| 4 | **C1** objects over 64 KB | `lines`, `segs` and the visplanes as plain arrays, not D2's chunks. What the chunks' macros cost isn't measured. | oocc | – |
| 5 | **A4** a MIDI-style synthesiser | DOOM's own music from 853 KB of MUS, not 70 MB of MP3, and no streams at all. | the sound card's firmware: an OPL emulation, or GM samples | – |
| 6 | **V3** brightness and gamma | Gamma and fades without rewriting the palette. A small gain: DOOM does both through the palette. | a multiplier and a table in the output path | **has the palette's:** `gsd_fade` fades by the palette today; the card's output stage is new |
| 7 | **A3** samples over 32 KB | One of DOOM's sounds, `DSSPIDTH`, whole. | the ES5503's tables, the firmware's cache | – |
| 8 | **F3** a program's own path | `DOOM.APP` found wherever it is installed. | OODOS | – |
| 9 | **F4** `snd_cmd` giving back the stream's handle | The port's own `os_call` for `STREAM_OPEN` goes. | the SDK's `os.lib` | **has it:** `gsn_stream_open` gives the handle, for a program through OOGS |

- **F1** (read speed) needs no ranking: S3 measured 1.8 MB/s (findings §11), so a level's 1-2 MB loads in about a
  second. It becomes a requirement only if that changes.
- **F2** (a load straight to the card from a file) looks met: SDK 0.6.0's `gst_fload` takes an open handle, from
  its position, a length and an offset into the surface, by OODOS's `VID_FLOAD`. To be checked when X2 loads V6's
  textures.

### Delivered, not ranked

**V1** (OODOS 2.14, used from D5), **A1** (OODOS 2.13, used from D8), **C2** (oocc 1.9), **C3** (oocc 1.13, used
from #61), **C5** (oocc 1.13), **C6** (oocc 1.13, used from #61).

### The port's own work

Not requirements: the port's code, with no cost to the platform. Each is for the owner to take or leave.

- **The span drawer in assembly.** `R_DrawSpanLow` is id's C, at 981-984 cycles a pixel; the column drawers in
  assembly are 79-159. At about 150 a pixel (**an estimate**: the columns' upper end, as a span steps in two
  directions) it takes 17.22 / 10.35 / 9.92 M off the frames: **0.85 / 0.93 / 0.63 frames a second** alone, most of
  what V8 gives, on today's machine. V8 makes it unneeded once it lands; until then it is the step before the cards
  (findings §24).
- **The 2D screens as keyed blits,** through OOGS today (`gsl_keyed`): the patches made into keyed surfaces on the
  card by a build tool. At most V5's 0.30 / 0.42 / 0.29 M, without its colour translation: **an estimate**.
- **"Other" split:** P1's "Other", the loop, input and sound, is 0.87 / 0.43 / 0.95 M a frame and isn't split. After
  the whole stack it is the largest part the CPU keeps in E1M1 and E3M6, and on its own more than a frame at 30
  frames a second (0.341 M). It is the next part to profile.
- **Fewer tics,** *a candidate for the owner to accept or strike:* the logic at less than 35 tics a second. It
  changes the game: the demos wouldn't sync, and spec.md says the logic always runs at 35. And it isn't enough:
  DEMO1's logic after M1, C4 and M5 is 0.613 M a tic, so even 17.5 tics a second is 10.7 M a second, about the
  whole CPU.

### How the X-units drive the card

The X-units drive the card through **OOGS**, the SDK's library for games (`gs.h`): its draw lists (`gsl_`), the
display (`gsd_`), surfaces (`gss_`) and transfers (`gst_`), not OODOS's `VID_` calls directly, as the port does now
(the owner, 2026-12-25, #18: "as recommended", answer 3). A requirement that needs a new card command asks for it
twice: the card's command, and the OOGS call that sends it. The OOGS column above says, for each video row, whether
SDK 0.6.0's OOGS (`gs/*.h`) has the call today or it is new: V6 and V9 have theirs, and V2 and V3 the palette's
side; V4, V5, V7, V8, V10, V11, V12 and V13 need new calls. The names given for new calls are placeholders, for
oogs to choose.

### What 30 frames a second takes

**No stack of these requirements reaches 30 frames a second.** At 30 frames and 35 tics a second the CPU has 0.341 M
cycles a frame, with 1.17 tics of logic in it; DEMO1's logic alone is 1.147 M a tic, 40 M cycles a second, 3.9 times
the CPU's 10.227 M, before anything is drawn. With every row ranked here, the candidates M5 and V13 included, the
CPU keeps in DEMO1 about 0.58 M a frame (the loop, input and sound 0.48, the flip 0.10) and 0.61 M a tic of logic:
**8.6 frames a second at one tic a frame** (8.8 in E1M1, 6.5 in E3M6), and at 35 tics a second the logic alone is
still 2.1 times the CPU (1.9 in E3M6; E1M1's standing player takes 42% of it, which leaves 5.7 frames a second).
Without the candidates and M3 the stack stops at 3.0 frames a second in DEMO1 (3.7 in E1M1, 1.3 in E3M6), with the
logic 3.5 times the CPU. To reach 30 at 35 tics a second, after the whole stack, the CPU must run about 39 M cycles a
second in DEMO1 (35 M in E1M1, 50 M in E3M6): **3.8 times today's clock** (3.5, 4.9), or with M3's second 65816
taking the logic, about 22 M a second on each, 2.1 times (3.0 in E1M1 and E3M6, where the rendering left is the
larger). Without V13 the clock needed is 9.2 times (8.2, 21.9). So the gap is the CPU itself: the logic, and the
parts of the frame left to it, need a CPU about four times today's (M4, of which a 65816 at its rated 14 MHz gives
1.4), or two at two to three times it (M3 and M4), on top of every card requirement here. **Which way the estimates
lean:** the bounds (V5, V10, V11 and V13 taking the whole of their parts, and nothing for writing commands), M1 at
its 30-cycle target rather than today's 110, and C4 cutting each case it covers to nothing favour the stack. C4's
share of the rendering not counted, M1's rendering part at its low end, the tic's shares (of the whole run's samples)
applied to `G_Ticker` alone, M5 leaving E1M1 out, and E3M6 using DEMO1's shares lean against it. Those that favour
the stack act on the large parts, the bounds on 1-7 M a frame; those against it act on a few percent of the logic
or a fraction of a million cycles. On balance the clock needed is more likely understated than overstated, and the
conclusion holds either way: no stack of the platform's requirements reaches 30, and closing the gap takes a CPU
several times today's, or the target changed.

## What a requirement is not

- Not a promise of the order the hardware is built in. The owner orders the work.
- Not a cut to DOOM's faithfulness. Every feature has the software path beside it, and the demos must sync either
  way.
- Not DOOM-only. Each one is written for any game or program that would use it (2D screens, textured spans,
  MIDI, a math unit), with DOOM as the measured case.
