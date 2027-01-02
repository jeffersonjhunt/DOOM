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
  five to eight times, and most of it is the spans. `R_DrawSpanLow`, then still C, cost 981-984 cycles a pixel, about
  17 times the model's figure, and was 45-70% of the frame (5-17% after P3a). The column drawers, in assembly, are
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
| **V3** | **Output brightness and a gamma table.** Filed as oo-2 issue 62 (2026-12-28). | DOOM's five gamma levels and any fade, with no palette rewrite. A small gain: DOOM already does gamma through the palette. | A multiplier and a 256-entry table in the output path. |
| **V4** | **A per-column vertical scroll on a layer** (a table of 320 offsets). Filed as oo-2 issue 63 (2026-12-28). | The melt wipe (`f_wipe`): the old screen on layer 1 slides down column by column, with no pixels moved. It also serves other games' column effects. | A table in block RAM, and one adder in the layer's fetch address. |
| **V5** | **DRAWPATCH:** draw a DOOM-style column-post image (transparent runs), unscaled, from card memory, with an optional colour translation. Filed as oo-2 issue 64 (2026-12-28). | The status bar, the HUD font, menus, intermission and finale pictures, all held on the card and drawn by command. The 2D screens then cost almost no CPU. | Firmware on the soft core, or draw-engine logic: posts are byte runs. |

### Tier 2: the big one, which takes the pixels off the CPU

| # | Feature | What DOOM gets | Card cost |
| --- | --- | --- | --- |
| **V6** | **Textures, flats and colour maps resident on the card.** Uploaded once per level (or once per game: the WAD's graphics are about 9 MB raw and less cooked, and 32 MB is fitted). Colour maps (34 × 256 bytes, 8.7 KB) live in block RAM. | Every command below names a texture by handle. No texture data crosses the bus per frame. | Memory only. The cooking (composite textures into column strips) is done by a build tool. |
| **V7** | **DRAWCOLS:** a batch of textured, colour-mapped vertical columns. Each record is x, y1, y2, a texture column, a 16.16 start and step, and a light level. Variants: masked (sprites, mid-textures), fuzz (spectres), translated (player colours). | It replaces `R_DrawColumn` and its variants: about 35-40% of the frame by the model. The CPU writes about 12-16 bytes a column into the ring instead of filling about 168 pixels. | A texture-mapping loop in the draw engine: one fetch from the texture, one look-up in the colour map, one write. At the draw engine's bandwidth, a 54,000-pixel view is well under a frame. |
| **V8** | **DRAWSPANS:** a batch of textured spans across a 64×64 flat. Each record is y, x1, x2, a 16.16 position and step in each direction, and a light level. | It replaces `R_DrawSpan`: the floors and ceilings. | The same loop, stepping in two directions. |
| **V9** | **One command list per frame:** commands written into a card-memory buffer, run by one command (CALL), with VSYNC and the flip at its end. Filed as oo-2 issue 65 (2026-12-28). | It cuts the ring's per-command cost when there are 600+ columns and spans a frame, and the CPU builds the next frame while the card draws this one. | Firmware: the parser reads from SDRAM instead of the ring. |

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
| **V10** | **DRAWSEG:** one command per wall seg. It carries the seg's screen x range, its scale and the scale's step, its texture offset and distance, its heights, and its light. The card runs `R_RenderSegLoop` itself, against clip arrays (`ceilingclip` and `floorclip`, 320 entries each) that it keeps between commands. It marks visplane tops and bottoms in arrays of its own. Filed as oo-2 issue 69 (2026-12-28). | It removes the per-column set-up (FixedMul, the `dc_iscale` divide, clipping) and the column records: about another 0.4 M. | The soft core, or a small fixed-point pipeline on the FPGA's 18×18 multipliers. A 32-bit divide per column is the hard part: a reciprocal table plus a multiply. |
| **V11** | **DRAWPLANES:** once the walls are done, the card turns its visplane arrays into spans (`R_MakeSpans`) and draws them (`R_MapPlane`), using `yslope` and `distscale` tables and the view's angle and position. Filed as oo-2 issue 70 (2026-12-28). | It removes the planes: about 0.5 M. | The same multipliers, and about 3 KB of tables in block RAM. |
| **V12** | **DRAWSPRITE:** a scaled masked patch, clipped by the silhouettes (`sprtopclip`, `sprbottomclip`) of the drawsegs in front of it, with the masked segs behind it drawn first, between the sprites, as `R_DrawSprite` does. Filed as oo-2 issue 71 (2026-12-28). | It removes `R_DrawVisSprite`'s work. | It builds on V7's masked variant. |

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
| **M1** | **A fast multiply and divide**, reachable in about 20-40 CPU cycles a 16.16 FixedMul. The SNES had a multiplier in its I/O space; the OO-2 has none on the CPU card. | It takes FixedMul and FixedDiv everywhere, game logic included, from 465-716 cycles a FixedMul and 1,000-1,800 a divide (assembly, measured by S1) down to about 30. D3 measured game logic at 3.8 tics a second with S1's assembly (findings §16), so the logic is too slow, but most of its time is not in FixedMul. | **The OO-AP's register path:** operands written to its scalar registers, the result read back with /WAIT, with no ring and no reply event. Its 11 µs per call today is the protocol's, not the arithmetic's (1.2 µs). Or a small multiply/divide unit on a card. The north bridge is already tight in its CPLDs (oo-2 `hw/design.md`). **Delivered, not yet used:** the north bridge's multiply and divide unit (chipset revision 7, kit oo2/0.17), reached by oocc 1.17's `-muldiv` and OOGS's `gsf_mul` and `gsf_div` (`gs/gsf.h`), in SDK 0.13.0 (#97); the next unit moves FixedMul and FixedDiv onto it. |
| **M2** | **The OO-AP fitted and reachable** (oo-2 issue 1, APO2; ooap's APE6; OODOS's device group `$15`). | M1, and later the batch jobs (WALLCOLS, PLANEROWS, SPRITEPROJ) if the video card doesn't take that work (V10, V11). | Already on the roadmap. DOOM gives it a measured case. |
| **M3** | **A second 65816** (oo-2 issue 11, SMP). | The game logic on one CPU and the BSP walk on the other, about doubling what Tier 3 leaves. DOOM's split between tics and frames is clean, and a demo checks it. | Already an open issue. DOOM gives it a workload and a test. |
| **M3.1** | **One program on both CPUs:** a call that starts a second thread of the calling program on the other CPU, from an entry point in its code with a stack of its own, in the program's own memory and banks, with its own direct page; a way to wait for it and to end it; and a lock the two share (one of the card's LOCK0-LOCK3 for the program's use, or a kernel lock or semaphore call; one handover a tic, so hundreds of cycles a call is fine). With CPU 1 absent or off, the call runs the thread on CPU 0, or says there is no second CPU so the program runs both parts itself: either, if documented. And whether a thread on CPU 1 may make OODOS calls, or only compute (DOOM's logic needs only memory; `Z_Malloc` is the port's own). Filed as oodos issue 264, threads (#1). **Delivered in OODOS 2.17** (`TH_START` to `TH_WAKE`, `th_*`, in SDK 0.13.0's `os.h`, #97; a thread runs on either CPU; the issue itself still shows open), not yet used by the port: X6 (#77) has its threads, but a test on two CPUs still waits on the platform: `oo2-test` has no `--cpu1` (oocs issue 62), and kit oo2/0.17 keeps CPU 1 off by default until OODOS's stress on two CPUs is accepted (oodos issue 253). | M3 for DOOM: its logic on CPU 1 and its frame, input and sound on CPU 0, on the same game state in its own memory, tic N+1's logic beside tic N's frame, from a snapshot or a handover (X6, #77). OODOS 2.16's two-CPU stage (oodos issues 252 and 253) runs two programs at once and leaves a program choosing its CPU out of scope; two programs can't share DOOM's state, so without this the second CPU gives DOOM nothing. Today the logic is about 0.1 s of DEMO1's 1 s frame (about 1.0 to 1.1 frames a second); once the video card takes the drawing, the logic sets the pace. The demos must still sync: the logic's tics, and its `P_Random` draws, keep their order. | oodos: a thread call and a lock. Done when a program can start a thread on CPU 1 that writes into its memory, the two hand over through the lock, and the same program runs correctly with CPU 1 off. |

## Requirements for sound

| # | Feature | What DOOM gets | Where |
| --- | --- | --- | --- |
| **A1** | **Sound objects up to what the store holds**, not 32. **Delivered in OODOS 2.13** (SDK 0.3.0, oodos#150): 256 at once, `SND_OBJECTS`. The port builds with that SDK since #41, and D8 (#13) loads all 67 of DOOM's samples at its start: 67 objects. | All of DOOM's effects loaded at start, from one bank file: a `snd_fload` per sample, 67 of them, and an `EFFECT_DEF` per effect. | OODOS only: `SND_OBJECTS` in the kernel. The card has no such limit ([../reference/sound-objects.md](../reference/sound-objects.md)) |
| **A2** | **VOICE_SET:** change a playing voice's volume, pan and pitch. Filed as oo-2 issue 66 (2026-12-28). | DOOM's positional sound, updated every tic as the listener moves. | the sound card's firmware, `$36-$3F` |
| **A3** | **Samples over 32 KB** (in the emulator; check the card). Filed as oo-2 issue 67 (2026-12-28). | `DSSPIDTH`, 33,880 bytes, and other games' longer sounds. | the ES5503's table sizes, the firmware's cache |
| **A4** | **A MIDI-style synthesiser:** note-on/off, program, pitch bend and controllers per channel, played from instrument patches. Either OPL3-compatible FM (an OPL emulation in the card's firmware, given `GENMIDI`'s patches) or GM samples on the ES5503. Filed as oo-2 issue 68 (2026-12-28). | DOOM's music played live from its MUS lumps: 853 KB instead of tens of MB of rendered audio, with the original's sound, and any game's MIDI music. | the sound card's firmware: the card already mixes in software at 48 kHz |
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
| **F3** | **A program's own path:** a call (or `PROC_SELF`'s answer) giving the running program the path it was run from, a `.816` or a bundle. **Delivered in OODOS 2.14** (`PROC_PATH`, `struct proc_path`, in `os.h` since SDK 0.4.0; OODOS 2.16's EDIT and Basic find their bundles by it), **and used from #90:** `I_BundleDir` takes DOOM's bundle as its program file's folder (`GAMES:/DOOM.APP/COMMAND.816` gives `GAMES:/DOOM.APP`). Before it, EDIT.APP and DOOM.APP each guessed where their bundle was: `DOOM.APP` in the current folder, else in `SYSTEM:/System/Commands`. | `DOOM.APP` finds its WADs, and later its settings, wherever it is installed and however it was started (by path, from another folder). Every bundled program gains. |
| **F4** | **`snd_cmd` gives back `STREAM_OPEN`'s handle** (SDK 0.3.0's `lib/os.c`, and 0.6.0's, 0.9.0's and 0.10.0's still, passes no place for OODOS's A, so a C program loses the stream it opened). Filed as oodos issue 284 (2026-12-29). **Delivered in OODOS 2.18** (`snd_stream_open`, in SDK 0.13.0, #97), not yet used by the port. | D9 makes that one call through `os_call` itself (`src/oo2/i_sound.c`). A wrapper with an out argument, or a `snd_stream_open`, in the SDK's `os.lib` (oodos's `oodos2/lib/os.c`), ends that. |
| **F5** | **`SND_FLOAD` that returns at once,** with an event when the load is done (or a flag asking for it). Filed as oodos issue 285 (2026-12-29). **Delivered in OODOS 2.18** (`snd_fstart`: `SND_FLOAD` with `SLF_NOWAIT`, its end a `SEV_LOADED` event; in SDK 0.13.0, #97), not yet used by the port. | The load is DMA end to end, but the caller sleeps until it is in: about 130 ms for 128 KB of music, 4.0% of DEMO1 (findings §26). With it, a NEED costs DOOM one call, and the textures of V6 could load while a level runs. |
| **F2** | **A load straight to a card from a file**, for textures (`vid_fload` exists; check it takes a handle and an offset for many lumps from one file). | V6's per-level uploads go straight from the WAD volume to the video card by DMA, never through program RAM. |

## P2: the requirements ranked

P2 (#18) ranks each open requirement by what it takes off the three scenes, against its cost. The figures are P1's
([profile.md](profile.md), "P1's figures on SDK 0.6.0"), and P2's split of a tic ("Where a tic goes (P2)"); an
estimate says so, and its basis is under the table. Each row's own text above is unchanged: the ranking is this
section. The owner picks from it. The script that computes it is kept outside the repo; its figures are all here.
After the owner's direction of 2026-12-25 (#18), the ranking also holds the port's own work on the logic, sight and
collision on the OO-AP's array side (M5), and the OO-AP's own requirements (M6-M8), and its conclusion separates the
port's part from the platform's and states what is left on the CPU at its 10.23 MHz.

**The owner's decisions on it** (2026-12-26, #18), on two recommendations of the coordinator: "as recommended, start the
assembly work after P2".

- **One Off Doom 1.0 reports its frame rate rather than requiring one:** it is the whole game on the SDK of the day.
  30 frames a second, the measure this ranking's "At the target" and "What 30 frames a second takes" use, is a later
  release's target.
- **The next unit after P2 is the port's own assembly work** (PLAN.md, P3): the span drawer first, then the logic's
  hot paths, the first two rows of the stack below. Both are done (#73): the span drawer (P3a), 0.95 / 1.00 / 0.66
  frames a second, measured; and the logic's hot paths (P3b), 0.205 M cycles off DEMO1's tic and 0.096 M off E3M6's,
  measured ("The port's own work", below).

**How to read it:**

- **What it takes off** is M cycles a frame, in E1M1's start / DEMO1 whole / E3M6's fight, from each scene's frame
  without the test part and the counting: 29.19 / 21.32 / 26.06 M, 0.35 / 0.48 / 0.39 frames a second. A second
  is 10.227 M cycles (10,227 a millisecond, as profile.md counts them).
- **Alone** is the frames a second with that row only; **stacked**, with it and every row above it. Both are one tic
  a frame, as P1's scenes ran.
- **The logic at 35 tics a second** is, stacked, how many times the CPU's whole second the logic takes at DOOM's
  rate, which the game needs (spec.md, "Speed"): 35 tics' cycles over 10.227 M. Above 1, the CPU can't keep the
  game's time, whatever is drawn.
- **At the target** is the row's gain alone in DEMO1, in M cycles a second at 30 frames and 35 tics a second: a part
  of the frame times 30, a part of a tic times 35. It puts the frame's rows and the logic's on one measure.
- **Cost** is the row's own column; **OOGS** is the call the X-unit would use (below, "How the X-units drive the
  card").

**The order:** the stack starts from the port's own work, which needs nothing of anyone, and the platform's rows stack
on it. Among those, what others depend on comes first; then gain over cost, the gain at the target, so a cut to the
logic counts at 35 tics a second; a gain not known comes after those that are. V6 is first as V7, V8 and V10-V12 stand
on it, and V7 comes before the other video rows as V10 and V12 build on it and its loop is V8's. V11 follows V10, which
it needs, and M6-M8 come just before M5, which stands on them and on ooap's overlay work (APE4, in kit oo2/0.17's
emulator from SDK 0.13.0, #97, not yet used). Among the rest, a cheap row with a smaller gain can come before a
costly one with a larger. M3, the second 65816, came last by this rule, as
what is left when the port and the rest of the platform have done what they can. The owner's picks (below) put it
second, after P3, as the dual-816 card is coming: its row now stands after the port's, and the rows below it still stack
on one CPU, so their figures are unchanged.

### The owner's picks

**The owner, 2026-12-26 (#18): "as recommended"**, on the coordinator's four recommendations, which the owner
accepted:

1. **Accepted as requirements:** M5 (widened to sight and collision), M6, M7, M8 and V13.
2. **The order:** P3, the port's assembly work; two CPUs (M3), once kit oo2/0.16 and OODOS 2.16 land (both in SDK
   0.10.0, #89; M3.1's threads, OODOS 2.17's, in SDK 0.13.0, #97); M1; the video card's Tier 2 (V6-V8); the OO-AP set in
   [ooap-requests.md](ooap-requests.md); Tier 3 (V10-V12); V13.
3. **"Fewer tics" is struck.**
4. **How the requests reach the other repos:** as ready-to-file text on #1, for the owner to file. The OO-AP's go
   after the owner's review with the OO-AP's designer; the video card's are checked against oo-2's existing issues
   first.

Since then: the OO-AP's requests were filed as ooap issues 22-28, on the owner's word; M3.1 was already oodos issue
264; and the video card's V3, V4, V5, V9, V10, V11 and V12 and the sound card's A2, A3 and A4 were filed on the
owner's word as oo-2 issues 62-71 (2026-12-28; each row names its issue).

### Two CPUs (M3)

The owner, 2026-12-26 (#18): "you are getting dual CPUs soon with a 2x speed increase on the backplane and pauseless
DMA." The design (oo-2 issue 55, the dual-816 CPU card's spec, and oo-2 issue 56, kit oo2/0.16, in the emulator
from SDK 0.10.0 as its `--cpu1`; OODOS 2.16, 0.10.0's card, runs it, two programs at once; one program on both CPUs,
which DOOM needs, is OODOS 2.17's: M3.1, oodos issue 264, delivered in SDK 0.13.0's OODOS 2.18 card, #97):

- two W65C816S at 10.23 MHz, sharing RAM with no wait;
- DMA no longer stops the CPUs;
- CPU 1's I/O and aperture reads cost more than CPU 0's (4 cycles against 2, when the backplane is free);
- CPU 1 is off by default until OODOS's stage for two CPUs is accepted.

**The split it suggests for DOOM:** CPU 0, nearer the cards, keeps the frame, input and sound; CPU 1 runs the logic,
which touches only RAM. **The open design question for the unit (X6):** DOOM draws from the live game state, so
overlapping tic N+1's logic with tic N's frame needs a snapshot of what the frame reads, or a handover between the
two, with the demos still in sync. The backplane's speed and the DMA that no longer pauses aren't modelled here: they
are measured again on kit oo2/0.16, in the emulator from SDK 0.10.0 (#89).

### Ranked by speed

| Rank | # | What it takes off (M a frame) | Alone (frames a second) | Stacked | The logic at 35 tics a second, stacked (× the CPU) | At the target, DEMO1 (M a second) | Cost (the row's) | OOGS | Gain over cost |
| ---: | --- | --- | --- | --- | --- | ---: | --- | --- | --- |
| | P1 | | 0.35 / 0.48 / 0.39 | | 0.48 / 3.93 / 3.48 | | | | the frame as measured |
| port | **The span drawer in assembly**, *done, P3a* | 18.44 / 11.11 / 10.47, *measured* (estimate 17.22 / 10.35 / 9.92) | 0.95 / 1.00 / 0.66 | 0.95 / 1.00 / 0.66 | 0.48 / 3.93 / 3.48 | 333 (estimate 311) | the port's own: `R_DrawSpan` and `R_DrawSpanLow` in assembly, with their C references and a compare test, and low detail's count fixed (findings §32-33) | – | The frame rate twice over and more, on today's machine (profile.md, "P3a's figures"). V8 makes it unneeded once it lands. |
| port | **The logic's hot paths in assembly**, *done, P3b* | 0.02 / 0.21 / 0.10, *measured* in DEMO1 and E3M6 (E1M1's start not measured: the estimate's 0.02; estimate 0.02 / 0.19 / 0.17) | 0.35 / 0.48 / 0.39 | 0.95 / 1.02 / 0.66, on P3a's measured frames | 0.40 / 3.22 / 3.16 | 7.2 (estimate 6.6) | the port's own: `P_RunThinkers`, `P_MobjThinker`, `R_PointOnSide`, `R_PointInSubsector`, `P_BlockLinesIterator` and `P_CheckPosition` in assembly, each with its C reference, and `P_UpdateSpecials` without a divide (findings §34) | – | A sixth of DEMO1's tic, a twelfth of E3M6's, with no one else's work; the demos check it (profile.md, "P3b's figures"). |
| 1 | **M3** a second 65816, also at 10.23 MHz: picked second, after P3 | the logic, onto the other CPU | – | 0.86 / 1.04 / 0.68, on the port's work | 0.40 / 3.28 / 2.91, of its own CPU | 33.5 moved to the other CPU after the port's work (13.8 at the end of the stack) | oo-2 issue 11, and the dual-816 card (oo-2 issues 55 and 56: kit oo2/0.16), with one program on both CPUs in OODOS 2.17 (M3.1, oodos issue 264) | – | The frame becomes the larger of the two CPUs' shares. The owner's picks put it second, after P3, as the dual-816 card is coming (above, "Two CPUs"). The rows below stack on one CPU, as before; with M3, the full stack's figures are in "What 30 frames a second takes". After every row the logic on a CPU of its own is still a third more than one 65816 runs at 35 tics a second in DEMO1. |
| 2 | **V6** textures resident | 0, alone | 0.35 / 0.48 / 0.39 | 0.86 / 0.95 / 0.64 | 0.40 / 3.28 / 2.91 | 0 | memory only; the cooking is a build tool's | **has it:** `gss_alloc`'s surfaces, loaded from the file by `gst_fload` (DMA) | No gain alone, at almost no cost: V7, V8 and V10-V12 stand on it. |
| 3 | **V8** DRAWSPANS | 20.27 / 12.17 / 11.66 | 1.15 / 1.12 / 0.71 | 1.15 / 1.14 / 0.72 | 0.40 / 3.28 / 2.91 | 365 | V7's loop, stepping in two directions | **new:** a draw list's spans (say `gsl_spans`) | The largest gain here, 45-70% of every frame (`R_DrawSpanLow`, C, 981-984 cycles a pixel), for one draw-engine loop. Stacked on the port's span drawer it takes what that leaves, 1.8-3.1 M a frame by the estimate, 1.2-2.2 M as P3a measured it. |
| 4 | **V7** DRAWCOLS | 0.82 / 1.52 / 1.70 | 0.36 / 0.52 / 0.42 | 1.27 / 1.37 / 0.82 | 0.40 / 3.28 / 2.91 | 46 | a texture-mapping loop in the draw engine | **new:** a draw list's columns, masked, fuzz and translated (say `gsl_columns`) | Small alone, as the column drawers are assembly already (79-159 cycles a pixel), but its loop is V8's, and V10 and V12 build on it. |
| 5 | **M1** fast multiply and divide (with **M2**, the OO-AP fitted) | 0.89 / 0.79 / 1.43, *an estimate*, the range's low end (high: 1.50 / 1.30 / 2.38) | 0.36 / 0.50 / 0.42 | 1.42 / 1.54 / 0.92 | 0.37 / 3.07 / 2.72 | 24 (high 39) | the OO-AP's register path. SDK 0.6.0 has most of it: the card's register map with FXMUL, FXDIV and FXRECIP as scalar commands (`ooap/ooap.h`), oocc's `ooap.h` taking the card by OODOS's group $15, and the emulator's OO-AP behind its switch (kit oo2/0.15). oocc's `ooap.h` has no 16.16 FixedMul of its own: the port would drive the registers. The card itself is M2's (oo-2 issue 1). | not OOGS's: `ooap/ooap.h` | 24-39 M a second at the target for a path mostly in the SDK, which X3 can try in the emulator now, and which measures the rendering's part. The tic's part is derived, from measured samples at an assumed cycle count: 5.4% of a tic at the requirement's target of about 30 cycles a FixedMul; today's protocol path, about 11 µs (about 110 cycles), gives about 5.0%. What the port would ask of the path: [ooap-requests.md](ooap-requests.md), M1. |
| 6 | **V10** DRAWSEG | 3.02 / 2.17 / 2.54, *a bound* | 0.39 / 0.53 / 0.43 | 2.24 / 2.14 / 1.15 | 0.37 / 3.07 / 2.72 | 65 | the soft core, or a fixed-point pipeline; a divide a column | **new:** a seg's command, with the clip arrays kept between commands (say `gsl_seg`) | The largest set-up part, for the costliest command of Tier 3: a 32-bit divide a column in hardware. Stacked after M1, it takes the 87% of wall set-up M1 leaves. |
| 7 | **V11** DRAWPLANES | 1.67 / 1.13 / 1.01, *a bound* | 0.37 / 0.51 / 0.41 | 3.29 / 2.69 / 1.27 | 0.37 / 3.07 / 2.72 | 34 | V10's multipliers, 3 KB of tables | **new:** the planes from the card's visplanes (say `gsl_planes`) | Cheap on V10, which marks the visplanes it reads; of no use before it. |
| 8 | **V5** DRAWPATCH | 0.30 / 0.42 / 0.29, *a bound* | 0.35 / 0.49 / 0.40 | 3.64 / 3.03 / 1.32 | 0.37 / 3.07 / 2.72 | 13 | firmware, or draw-engine logic | **new:** a column-post patch with a translation (say `gsl_patch`); `gsl_keyed` today draws a keyed rectangle | 1-2% of a frame, cheap, and the menus, intermission and finale go with it. |
| 9 | **C4** cheaper runtime helpers | 0.01 / 0.07 / 0.07, *an estimate* | 0.35 / 0.48 / 0.39 | 3.65 / 3.09 / 1.33 | 0.35 / 2.84 / 2.52 | 2.6 | oocc only | – | 2.6 M a second at the target, 6.5% of the logic, at the compiler's cost alone, and every C program gains. By the same measure M5 gains eight times as much, for a coprocessor holding the map. Its share of the rendering isn't split, and isn't counted. |
| 10 | **M6**, *new, accepted 2026-12-26*: the OO-AP's low-latency path for a small job | 0, alone: M5 stands on it | 0.35 / 0.48 / 0.39 | 3.65 / 3.09 / 1.33 | 0.35 / 2.84 / 2.52 | 0 (it sets M5's) | ooap and the OO-AP's host interface: a job, or a job-like command, sent and answered through the scalar registers or a doorbell, without the ring and the reply event; or OODOS's group $15 giving the program the card's ring directly | – | M5 asks the card 40.8 questions a tic in DEMO1, *measured* by S4 (#71; P2 derived about 47), an upper bound, each answered before the game goes on, at most 1,427 a second at 35 tics: at 200 µs a question that is at most 28.5% of the CPU's second in waiting, at 50 µs 7.1%, at 10 µs 1.4% (*derived*). The latency decides M5's gain, and isn't measured: under OODOS 2.14 a program can't send the card a job at all, as group $15 gives it the scalar unit only (findings §35), so M6 also asks for the program's way to the job path. DOOM issue 80 (S4b) times it once oodos issue 272 (OO-AP jobs for the holder) and oocs issue 63 (an `oo2-test` option for the OO-AP) land. The request: [ooap-requests.md](ooap-requests.md), M6. |
| 11 | **M7**, *new, accepted 2026-12-26*: vector memory for DOOM's largest level and working space | 0, alone: M5 stands on it | 0.35 / 0.48 / 0.39 | 3.65 / 3.09 / 1.33 | 0.35 / 2.84 / 2.52 | 0 | the OO-AP's memory: at least the 256 KB it has | – | The largest map, E2M7, needs 93.1 KB in a packed layout for sight and the blockmap's lines, the things staying on the CPU (*measured* by S4 for all 27 maps, from the WAD's lumps, below; S4's sight model reads sight's fields of it exactly): the 256 KB fits every map with room, 162.9 KB left in E2M7. More, as the OO-AP can still grow, would hold the level nearer id's own layout (its lumps alone are 184 KB) and REJECT beside it, with less cooking. The request: [ooap-requests.md](ooap-requests.md), M7. |
| 12 | **M8**, *new, accepted 2026-12-26*: the ops M5 would otherwise build from many | 0, alone: M5 stands on them | 0.35 / 0.48 / 0.39 | 3.65 / 3.09 / 1.33 | 0.35 / 2.84 / 2.52 | 0 | exact 32-bit add, subtract and signed compare in the 16.16 format, wrapping as C's `int` does and never saturating: a requirement, as kit oo2/0.15's and 0.16's VADD and VSUB on `OOAP_FMT_FIXED` go through the card's float value, rounded under SINGLE and saturating, and only VFXMUL, VFXDIV and VFXRECIP are exact. Then, as overlay ops ($80-$BF, by UCLOAD) or built in: a side test exactly as id's (`P_DivlineSide`, `R_PointOnSide`, `P_PointOnLineSide`, shortcuts included); a box-on-line-side test (`P_BoxOnLineSide`); a BSP walk (sight's, and a point's subsector) | – | Each of DOOM's tests is a handful of multiplies, subtracts and a sign. The job set's multiplies are exact (VFXMUL); its subtract, compare and clamp work on the float value, so VCLAMP can give a sign, but of a rounded difference, and where C's subtract wraps the card's saturates. So a test as today's jobs isn't exact, and as several jobs and a read-back it would cost M6's latency each time. One exact op a test keeps a question to one round trip. The requests: [ooap-requests.md](ooap-requests.md), M8. |
| 13 | **M5**, *new, accepted 2026-12-26*: sight and collision on the OO-AP's array side | 0 / 0.56 / 0.50, *an estimate*, at 50 µs a question (10 µs: 0 / 0.58 / 0.52; 200 µs: 0 / 0.49 / 0.43) | 0.35 / 0.49 / 0.40 | 3.65 / 3.56 / 1.40 | 0.35 / 1.34 / 1.19 (10 µs: 1.28; 200 µs: 1.59, DEMO1) | 20 (10 µs: 20; 200 µs: 17) | a microcode overlay and vector jobs on the OO-AP, with the level's static geometry in its vector memory (M6-M8), and ooap's overlay work (APE4): kits oo2/0.15 and 0.16 answered every overlay op with `E_NOUCODE`, and kit oo2/0.17 runs them (SDK 0.13.0, #97), not yet used; below, "M5 in detail" | – | Sight is 38% of a tic and movement and collision 18%: the logic's two largest parts, and what stands between the CPU and 35 tics a second. Costly: an overlay to write and check bit for bit, and the level's geometry cooked for the card. S4 (#71) modelled the overlay's walk on the host, on M7's layout in the card's exact arithmetic: id's answer on every sight check of the three demos; the job path couldn't be reached from a program (findings §35). The overlay path: [ooap-requests.md](ooap-requests.md). |
| 14 | **F5** `SND_FLOAD` returning at once | 0.50 / 0.36 / 0.44, *an estimate* | 0.36 / 0.49 / 0.40 | 3.72 / 3.63 / 1.43 | 0.35 / 1.34 / 1.19 | 0.17 | OODOS: a flag and an event | – | 1.7% of every second of play, the music's loads (findings §26), for a small change to one call; a large share of today's slow frames, a small one at the target. A5 (a) takes the same waits away for music. |
| 15 | **V12** DRAWSPRITE | not known: at most 0.41 / 1.15 / 4.39, 0 counted | 0.35 / 0.48 / 0.39 | 3.72 / 3.63 / 1.43 | 0.35 / 1.34 / 1.19 | not known (at most 35) | builds on V7's masked variant | **new:** a scaled masked patch, clipped by the drawsegs' silhouettes (say `gsl_sprite`) | P1's sprite part holds `R_DrawSprite`'s clipping together with the projection and the sort, which stay. Cheap on V7 and V10; it would show in E3M6. |
| 16 | **V9** one command list a frame | 0 counted | 0.35 / 0.48 / 0.39 | 3.72 / 3.63 / 1.43 | 0.35 / 1.34 / 1.19 | 0 counted | firmware: the parser reads from SDRAM | **has its calls:** `gsl_init`, `gsl_submit(GSL_NOWAIT)` and `gsl_wait`. The card's command that runs a list held in card memory (CALL) doesn't exist yet, and OODOS's batched draw call (O2) is oodos issue 200: OODOS 2.16 shipped without it, and the issue is open with no milestone (2026-12-29). A list goes in one call once OODOS has it, and a program gains it by relinking | Not measurable before V7 and V8 send commands; then it saves the ring's cost a command, and lets the CPU build a frame while the card draws the last. |
| 17 | **V4** a column scroll | 0 in the scenes | 0.35 / 0.48 / 0.39 | 3.72 / 3.63 / 1.43 | 0.35 / 1.34 / 1.19 | 0 | a table and an adder | **new:** `gsd_scroll` scrolls a whole layer; a table of 320 offsets is a new call | Only the melt wipe's frames, which P1 leaves out: cheap, and small. |
| 18 | **V13**, *new, accepted 2026-12-26*: the BSP walk and sprite projection on the card | 1.86 / 2.13 / 6.69, *a bound* | 0.37 / 0.53 / 0.53 | 8.98 / 10.52 / 7.47 | 0.35 / 1.34 / 1.19 | 64 | a GPU in the sense of oo-2 issue 5: the card walks DOOM's BSP and projects its things | **new:** a scene call | What the CPU still renders after Tier 3: 1.6-5.8 M a frame, sprite projection 3.8 M of it in E3M6. Tier 3's note said to wait until the measurements asked for it; they do now. The costliest row. |

**No faster clock.** The owner, 2026-12-26 (#18): "We cant get a faster clock, 10mhz is it for the forseable future,
so stop asking for a faster 816." The 65816 stays at 10.23 MHz, so no requirement asks for a faster one; the
candidate M4, a faster clock, is struck. M3, a second 65816 at the same clock, stays.

**Two rows left out of the whole stack** (*derived*: the stack's model run with every row but that one, one tic a
frame). With every row, DEMO1 makes 10.52 frames a second (7.47 in E3M6, 8.98 in E1M1) and its logic is 1.34 times
the CPU (1.19, 0.35). Without M5: 7.29 frames a second (5.84; 8.98, as M5 is left out of E1M1 anyway), the logic
2.84 times the CPU (2.52; 0.35). Without M1: 10.26 (7.40, 8.95), the logic 1.45 times (1.29, 0.37).

### M5 in detail: sight and collision on the OO-AP's array side

**What the OO-AP had** (SDK 0.6.0, `ooap/ooap.h` the same in 0.9.0 and 0.10.0, host contract 0.2): 256 KB of vector memory
(`OOAP_MEMSIZE` 4), in 8-byte slots; vector jobs over it, among them VFXMUL, VFXDIV and VFXRECIP (16.16, as
`m_fixed.c`), VADD, VSUB, VCLAMP, VDOT, SAXPY, VMIN and VMAX with the index, and VGATHER (D = T[A]), with strides,
packed 4-byte elements (two a slot) and a 16.16 format (`OOAP_FMT_FIXED`); and microcode overlays, job operations
$80-$BF loaded by UCLOAD. A job goes by the device protocol, a ring and a reply; a scalar command by the registers,
about 11 µs (findings §7). **SDK 0.13.0** (#97) vendors ooap-0.7 instead (host contract 0.4, firmware 0.3): 1 MB of
vector memory, a 44-byte JOB, VMUL and VDIV on FIXED in place of VFXMUL and VFXDIV, the format deciding the
arithmetic, and a direct mode of sixteen vector registers; OODOS 2.18 gives the holder the jobs, UCLOAD (`AP_UCLOAD`,
`AP_UCFLOAD`) and the direct mode. Delivered, not yet used.

**What the emulator ran of it** (kit oo2/0.15 and 0.16, the emulator's OO-AP source, `ooap_jobs.cpp`, unchanged since 2026-12-19 in SDK 0.10.0's emulator): the jobs, but not the
overlays. Every overlay op answered `E_NOUCODE` ("UCLOAD is APE4's": ooap's overlay work). Of the jobs on 16.16, only
VFXMUL, VFXDIV and VFXRECIP were exact, the C definitions on 32-bit integers. VADD, VSUB, VCLAMP, VMIN, VMAX and VGATHER
loaded each element into the card's float value and stored it back: rounded to 24 bits under SINGLE, and saturating,
not wrapping, where a result passed 32 bits. **Kit oo2/0.17's emulator** (SDK 0.13.0, #97) models OO-AP 0.7: UCLOAD and
the overlay ops on the microcode engine (firmware 0.3), the 44-byte JOB, the direct mode, and host 0.4's FixedDiv,
with an answer where id's code has none. Delivered, not yet used; whether its adds and compares on FIXED are now exact
(host 0.4 says the format decides the arithmetic) is for the unit that uses them to check.

**The two forms:**

- **(a) Vector jobs over the candidates.** Movement's check (`P_CheckPosition`, through `P_BlockLinesIterator` and
  `P_BlockThingsIterator` to `PIT_CheckLine` and `PIT_CheckThing`) tests the mover's box against the lines and things
  in the blockmap cells it covers. id's `P_BoxOnLineSide` picks its test by the line's `slopetype`. For a horizontal
  line it compares the box's top and bottom with the line's y, and for a vertical one the box's right and left with
  its x, each a strict `>` or `<`, flipped when the line's dx or dy is negative. For a sloped line it takes
  `P_PointOnLineSide` at two corners chosen by the slope: top-left and bottom-right for a positive one, top-right and
  bottom-left for a negative one. The box crosses the line when the two sides differ. The lines are static, so they
  live on the card: the CPU sends the box and the cells' line lists, VGATHER fetches each line's point, deltas and
  slope type, and the test runs for each line: VSUB and VFXMUL make `P_PointOnLineSide`'s two products, and their
  difference's sign is the side. The things move every tic, so their positions go with the query, not in vector
  memory: VSUB of each against the mover, and a compare with the sum of radii. As jobs this needs M8's exact
  subtract and compare. **Form (a) is exact only if the CPU** replays the card's hits in id's order (the cells', and
  each cell's list in the blockmap's order); skips the lines already seen in this check (`validcount`, as
  `P_BlockLinesIterator` does, so a line in two cells counts once); and stops at the first failure, as id's iterators
  do, so no later line or thing has its side effects. With each hit it then does what id does: the floor and
  ceiling heights, `spechit`, a missile's damage. Sight's own walk crosses the segs of the subsectors the BSP walk
  visits, so as jobs it needs the walk first: form (b) suits it better. **The OO-AP requests settle on one form for
  movement** ([ooap-requests.md](ooap-requests.md), "The overlay path"): the card walks the blockmap's lines itself
  (BLOCKLINES), with `PIT_CheckLine`'s box reject (non-strict compares against the line's `bbox`) before
  `P_BoxOnLineSide`, and answers the hit lines in id's order; the things' test stays on the CPU in the first version.
- **(b) A microcode overlay that walks the BSP.** The nodes, subsectors, segs, lines and sectors of the level are
  held in vector memory; one overlay op runs `P_CheckSight`'s walk (`P_CrossBSPNode`, `P_CrossSubsector`, the side
  test and `P_SightOpening`'s slopes) for two things and answers yes or no. The same walk, to a point, answers
  `R_PointInSubsector` for movement. The sectors' floor and ceiling heights change as the movers run (they are
  thinkers too), so the CPU writes a sector's heights to the card when they change, in order. It needs UCLOAD and
  overlays in the emulator (ooap's APE4), which kits 0.15 and 0.16 didn't have; kit 0.17 has them (SDK 0.13.0, #97),
  not yet used.

**What a level holds** (*measured* by S4 for all 27 maps, [spikes/s4](../spikes/s4/README.md): the counts from the WAD's lumps, the layout proposed in
[ooap-requests.md](ooap-requests.md), M7, where each record's fields are; a KB is 1,024 bytes): nodes 16 bytes (the
partition line in map units, the two children), subsectors 4, segs 4 (the line, the side), lines 32 (the two points
and the box in map units, the flags, the two sectors, the slope type, the walks' mark), sectors 8 (floor and
ceiling, 16.16); and the blockmap as it is in the WAD. REJECT and the things stay on the CPU.

| Map | Nodes | Subsectors | Segs | Lines | Sectors | Blockmap | Sight's tables | All | The map's lumps, raw |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| E2M7, the largest | 817 | 818 | 2,438 | 1,764 | 323 | 10,248 B | 83.1 KB | 93.1 KB | 183.8 KB |
| E2M2 | 724 | 725 | 2,268 | 1,610 | 245 | 12,382 B | 75.2 KB | 87.3 KB | 166.7 KB |
| E1M6 | 605 | 606 | 1,862 | 1,352 | 250 | 15,804 B | 63.3 KB | 78.7 KB | 148.5 KB |

The other 24 maps are in S4's README; the median map is 54.4 KB, and 16 of the 27 need under 56 KB. S4's sight model
reads this layout, cooked from the lumps, and gives id's answer on every sight check of the three demos (findings
§35): its nodes, subsectors, segs and sectors, and the lines' points, flags, sides' sectors and mark. A line's box
and slope type and the blockmap are laid out and sized, not read: S4 counted the line pass on id's structures.

So **every level fits the 256 KB in a packed layout,** the largest with 162.9 KB left for the overlay's working space
and the queries (M7). id's own layout on the OO-2 doesn't: its `lines` alone pass 100 KB in E2M7 (C1). The raw
lumps would fit, but they are not what the walk reads.

**The sync constraint.** The answers must be id's bit for bit, and come in id's order: a monster checks against
positions that thinkers earlier in the same tic have moved, and against sectors the movers have changed. So the base
case is one question at a time, the CPU waiting for each answer, and its latency decides the gain. A batch is only
for questions whose order provably doesn't matter: the box tests of one `P_CheckPosition` against static lines, for
one. Kit 0.15's and 0.16's VADD and VSUB on 16.16 saturate where C's `int` wraps (above), so exact 32-bit add, subtract and
compare are M8's requirement.

**The questions a tic, and the gain** (DEMO1, profile.md's samples; the counts as marked):

| Part | Its samples, of 2,002 | M cycles a tic now | Questions a tic | Now a question | Left on the CPU at 10 / 50 / 200 µs a question |
| --- | ---: | ---: | ---: | ---: | --- |
| Sight, form (b) | 761 (38.0%) | 0.436 | 22.0 checks, **measured** (37,618 `P_CheckSight` calls in DEMO1, gprof on the host, findings §16; the game is the same tic for tic); **17.2 questions past REJECT, measured** by S4, most 34 in a tic | 19,800 cycles, about 1.9 ms | 0.002 / 0.011 / 0.045 M |
| A point's subsector, form (b) | 151 (7.5%): `R_PointInSubsector` 47, its `R_PointOnSide` 58, its `n816_mul16` 46 | 0.087 | **15.5, measured** by S4 (every caller, most 61 in a tic; 8.8 nodes a walk); P2 derived about 12 from `R_PointOnSide`'s 233,701 host calls, 88% of them from `R_PointInSubsector` | about 7,200 cycles | 0.001 / 0.006 / 0.025 M |
| The blockmap's box tests, form (a) | half of 221 (11.0%): the iterators, `P_CheckPosition`, `PIT_CheckLine`, `PIT_CheckThing`; half is the pure test, **an estimate**, the rest id's side effects, which stay | 0.063 | **8.1 line passes, measured** by S4, of 9.6 `P_CheckPosition`s (most 32 in a tic; 9.3 lines tested and 0.5 hits a pass, at most 7); P2 derived about 13 from 58,250 `P_BlockThingsIterator` host calls | about 4,900 cycles | 0.001 / 0.007 / 0.027 M |
| **M5 in all** | 1,023 of 2,002 taken | 0.586 | about 47; **at most 40.8, measured** by S4, an upper bound | | 0.005 / 0.024 / 0.096 M: M5 takes 0.58 / 0.56 / 0.49 M off a tic. At S4's counts, at most 0.004 / 0.021 / 0.083 M (*derived*), 0.58 / 0.57 / 0.50 M off |

The two derived counts are rough, and should agree: each `P_CheckPosition` makes one subsector walk
(`R_PointInSubsector`), so about 13 checks a tic make at least 13 walks, against the 12 derived from `R_PointOnSide`'s
calls. S4 counted both (findings §35): 9.6 checks and 15.5 walks a tic, the walks more as `P_SetThingPosition` walks
too (from `P_TryMove`, `P_SpawnMobj` and the rest). So S4's 40.8 is an upper bound: `P_TryMove`'s `P_SetThingPosition` walks the point its `P_CheckPosition` just walked, and the CPU has that answer already. The stack below keeps P2's counts: S4's move M5's cut by 0.01 M a tic at
most, and leave the ranking as it is. The latency is still an estimate: S4 couldn't time a job (findings §35); DOOM issue 80 (S4b) times it with oodos issue 272's OO-AP jobs for the holder (OODOS 2.18) and oocs issue 63's `oo2-test --ooap`, both delivered in SDK 0.13.0 (#97) and not yet used.

Even at 200 µs a question, sight on the card keeps most of its gain: a check now costs the CPU about 1.9 ms. The
smaller questions are where latency bites: at 200 µs the subsector walk and the box tests lose a quarter to nearly
half of what they would save. The stack uses 50 µs.

### The logic at 35 tics a second

Each scene's logic at 35 tics a second, against the CPU's 10.227 M cycles a second, before anything is drawn:

| After | DEMO1: M a tic | M a second | Of the CPU | E3M6: M a tic | Of the CPU | E1M1: M a tic | Of the CPU |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| P1, as measured | 1.147 | 40.1 | 3.93× | 1.018 | 3.48× | 0.140 | 0.48× |
| The port's hot paths in assembly, 2× | 0.958 | 33.5 | 3.28× | 0.850 | 2.91× | 0.117 | 0.40× |
| *As measured* (P3b; the rows below stack on the 2× row) | 0.942 | 33.0 | 3.22× | 0.922 | 3.16× | not measured | |
| M1 | 0.896 | 31.4 | 3.07× | 0.795 | 2.72× | 0.109 | 0.37× |
| C4 | 0.831 | 29.1 | 2.84× | 0.738 | 2.52× | 0.101 | 0.35× |
| M5, 50 µs a question | 0.393 | 13.8 | 1.34× | 0.349 | 1.19× | 0.101 | 0.35× |
| M3 | the same, on a 65816 of its own | | 1.34× | | 1.19× | | 0.35× |

Over the range, the hot paths at 2× to 4× and M5's questions at 10 to 200 µs, DEMO1's logic ends at 1.08 to 1.59 times
the CPU (4× and 10 µs; 2× and 200 µs). What is left of it then is mostly the thinkers' own code, at half its C cost,
OODOS's 6.4%, and the 12% spread over some 80 small functions. E1M1's start is the player standing, with no monster in
view: its logic is light, and M5 is left out of it. In play the logic is DEMO1's or E3M6's.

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
| 8 | **F4** `snd_cmd` giving back the stream's handle | The port's own `os_call` for `STREAM_OPEN` goes. | the SDK's `os.lib` | **has it:** `gsn_stream_open` gives the handle, for a program through OOGS |

- **F1** (read speed) needs no ranking: S3 measured 1.8 MB/s (findings §11), so a level's 1-2 MB loads in about a
  second. It becomes a requirement only if that changes.
- **F2** (a load straight to the card from a file) looks met: SDK 0.6.0's `gst_fload` takes an open handle, from
  its position, a length and an offset into the surface, by OODOS's `VID_FLOAD`. To be checked when X2 loads V6's
  textures.

### Delivered, not ranked

**V1** (OODOS 2.14, used from D5), **A1** (OODOS 2.13, used from D8), **C2** (oocc 1.9), **C3** (oocc 1.13, used
from #61), **C5** (oocc 1.13), **C6** (oocc 1.13, used from #61), **F3** (OODOS 2.14, used from #90).

### The port's own work

The port's code, with no cost to the platform. The first two are in the stack above, as its first rows; the rest
are not counted. Each is for the owner to take or leave.

- **The span drawer in assembly: done (P3a, #73), measured.** `R_DrawSpanLow` was id's C, at 981-984 cycles a
  pixel; the column drawers in assembly are 79-159. The estimate was about 150 a pixel (the columns' upper end, as a
  span steps in two directions), 17.22 / 10.35 / 9.92 M off the frames, 0.85 / 0.93 / 0.63 frames a second. **As
  measured** (profile.md, "P3a's figures"): 104-105 cycles a pixel, 18.44 / 11.11 / 10.47 M off the frames, **0.95 /
  1.00 / 0.66 frames a second**. It beats the estimate because P3a also fixed linuxdoom's low-detail count, which
  drew each span twice as wide (findings §33): the assembly alone is about 210 a pixel at that count, worse than the
  estimate, and the fix halves it. V8 makes it unneeded once it lands (findings §32).
  - **The rest of the stack:** each row below was stacked on the estimate's frame. The measured frame is 0.06-0.13 s
    shorter in each scene (1.05 / 1.00 / 1.52 s against 1.18 / 1.08 / 1.59), so the rows below would each stack a
    little higher; nothing they take off changes, and their order stands (not re-ranked here). V8 has less left to
    take: the spans' fill is now 2.17 / 1.31 / 1.24 M a frame, against the 3.10 / 1.87 / 1.79 M the estimate left.
- **The logic's hot paths in assembly: done (P3b, #73), measured.** The estimate, before: `P_MobjThinker` and
  `P_RunThinkers` (288 samples), `R_PointInSubsector` with its `R_PointOnSide` and its 16-bit multiply (151), and the
  blockmap's iterators, `P_CheckPosition`, `PIT_CheckLine` and `PIT_CheckThing` (221): 660 of the tic's 2,002 samples,
  33%, at 2× (the stack's) to 4× from what assembly gave elsewhere (findings §16, §22, §24), 0.19 M (0.28 at 4×) off
  DEMO1's tic. **As measured** (profile.md, "P3b's figures"), DEMO1's tic went from 1.197 M cycles to **0.992 M,
  0.205 M off (17.1%)**, and E3M6's from 1.125 M to **1.029 M, 0.096 M off (8.5%)**:
  - **In assembly:** the thinkers, 2.0 times faster than id's C (175 k cycles a tic to 86 k in DEMO1); the point
    routines, 3.5 times (95 k to 28 k); `P_BlockLinesIterator` and `P_CheckPosition`, 2.1 times (83 k to 39 k). And
    `P_UpdateSpecials`, found to be 2.8% of the tic at P3b's start, steps its animations rather than divide, in C:
    2.0 times (34 k to 17 k). Each figure is good to about ±15% (findings §34).
  - **Left in id's C:** `PIT_CheckThing`, `P_BlockThingsIterator` and `PIT_CheckLine`, 62 k cycles of DEMO1's tic at
    P3b's start. At twice the speed they would have taken about 31 k more off, 3% of the tic, and about 1 k in E3M6's
    fight (4 samples), where they hardly run. They were left out for that (the owner, 2026-12-27, #73: "as recommended"):
    `PIT_CheckThing` picks things up and does damage, so it is the hardest to show exact, and the check that tried to
    replay it was what failed (findings §34).
  - **The frame rate today** moves little: the logic is one tic of a frame of 10 M cycles or more. By the
    arithmetic (the scenes not run again), DEMO1's frame goes from 1.00 frames a second to about 1.02, E3M6's stays
    at 0.66, and E1M1's start, where the player stands and the logic is 0.14 M a tic, at 0.95. The rows below stack
    on the estimate's frame, as after P3a: the measured row takes 0.02 M more off DEMO1's frame and 0.07 M less off
    E3M6's, so their figures stand (not re-ranked here).
  - **For X6, the logic on its own CPU (M3):** there the logic's tic is the game's speed. A 65816 at 10.23 MHz has
    0.292 M cycles a tic at 35 tics a second; DEMO1's tic of 0.992 M runs at **10.3 tics a second** on a CPU of its
    own (8.5 at P3b's start), and E3M6's at 9.9 (9.1), each still about 3.4-3.5 times short of 35. These rest on the
    sampled tic (`make profile` and `make profile-e3`), whose E3M6 figure still holds about 0.16 M of `-oosum`'s tic
    lines' printing; the "3.2 times the CPU" elsewhere rests on the drawn scenes' `G_Ticker` (P1's 1.147 M and
    1.018 M) less the measured gain, 0.942 M and 0.922 M against 0.292 M. The frame's CPU
    keeps the 1.0 frames a second above, so with two CPUs the frame, not the logic, sets the frame rate until
    the rendering is about ten times faster; the logic's own rate sets how fast the game's time runs. What is left
    of the logic is mostly the sight walk, in assembly already (558 of DEMO1's 1,658 samples), which M5 would take.
- **Fewer or cheaper sight checks, kept exact:** id calls `P_CheckSight` from `P_CheckMeleeRange` and
  `P_CheckMissileRange` (both in `A_Chase`, before it attacks); from `P_LookForPlayers` (a monster's look, in
  `A_Look`, and in `A_Chase` when it has no target); from `A_Look` for an ambusher's sound target; from `A_Chase` in a
  netgame (not in the demos); from the refires, `A_CPosRefire` and `A_SpidRefire`; from `A_Fire` (the arch-vile's
  flame, between the arch-vile and its victim) and `A_VileAttack`; and from `PIT_RadiusAttack` (an explosion, each
  thing in range). Each starts with the REJECT table's lookup, which answers some pairs at once; its share in the
  demos is **not measured**. One `A_Chase` can check the same pair twice in a tic: when the target is in melee range
  but out of sight, `P_CheckMeleeRange` checks and fails, and `P_CheckMissileRange` checks again, with nothing moved
  between. A cache of the last answer catches that, exactly. Any other cache is exact only for the same two things,
  unmoved, with no sector on the way changed, in the same tic. In DEMO1 a tic makes 22 checks; how many repeat is
  not measured (a count on the host would say). **No estimate:** not counted.
- **The 2D screens as keyed blits,** through OOGS today (`gsl_keyed`): the patches made into keyed surfaces on the
  card by a build tool. At most V5's 0.30 / 0.42 / 0.29 M, without its colour translation: **a bound**, not counted.
- **"Other" split:** P1's "Other", the loop, input and sound, is 0.87 / 0.43 / 0.95 M a frame. After the whole stack
  it is most of the frame the CPU keeps, and on its own more than a frame at 30 frames a second (0.341 M). **Split at
  P3b's start** (profile.md, "P1's "other", split"): 88-97% of it is the music's feeding, the CPU waiting on its
  synchronous 128 KB loads (55.1 / 20.8 / 90.8 ms a frame of 58.3 / 23.6 / 93.9), which A5 (#14) takes away; the
  loop's own work, input and the sound effects are 0.02 M a frame or less each (findings §34).
- **Fewer tics** (the logic at less than 35 tics a second) is struck: the owner, 2026-12-26 (#18), "as recommended".

### How the X-units drive the card

The X-units drive the card through **OOGS**, the SDK's library for games (`gs.h`): its draw lists (`gsl_`), the display
(`gsd_`), surfaces (`gss_`) and transfers (`gst_`), not OODOS's `VID_` calls directly, as the port does now (the owner,
2026-12-25, #18: "as recommended", answer 3). A requirement that needs a new card command asks for it in three places:
the card's command; OODOS, whose `VID_DRAW` and `SND_CMD` pass only the commands they list; and the OOGS call that sends
it. A new feature of the video card also needs a new byte in its DP_FEATURES, whose byte 2 has been full since firmware
1.1. The OOGS column above says, for each video row, whether SDK 0.6.0's OOGS (`gs/*.h`) has the call today or it is
new: V6 has its calls, V9 its program's calls but not the card's command (CALL), and V2 and V3 the palette's side; V4,
V5, V7, V8, V10, V11, V12 and V13 need new calls. The names given for new calls are placeholders, for oogs to choose.

### What 30 frames a second takes

30 frames a second is a later release's target, not 1.0's (the owner's decisions, above), and the 65816 stays at
10.23 MHz ("No faster clock", above): this is what the stack reaches there, and what is still in the way.
**At 30 frames and 35 tics a second the CPU has 0.341 M cycles a frame,** with 1.17 tics of logic in it. As
measured, DEMO1's logic alone is 1.147 M a tic, 40 M cycles a second, 3.9 times the CPU's 10.227 M. That is id's C
as oocc compiles it, not, as we understand it, the 65816's limit: the SNES's DOOM, on a 65816 at a lower clock, was,
to our understanding, a reimplementation in assembly, with a Super FX 2 in the cartridge doing most of the work, and
a smaller view with floors and ceilings left untextured; and it didn't keep id's demos in sync, which this port must
(spec.md). The figures split it three ways: the port's part, the platform's, and what is left at 10.23 MHz:

- **What the port can do itself:** the span drawer and the logic's hot paths in assembly, both done (P3, #73). The
  estimate took DEMO1 from 0.48 to 0.95 frames a second (0.86 in E1M1, 0.64 in E3M6), and its logic from 3.9 to 3.3
  times the CPU (3.0 at 4×). **As measured, DEMO1 goes to about 1.02 frames a second** (0.95 in E1M1, 0.66 in E3M6),
  and its logic to 3.2 times the CPU (3.2 in E3M6; the scenes' `G_Ticker` less the measured gain). "Other" is split: it is the music's feeding, which A5 takes away
  ("The port's own work").
- **What it needs of the platform:** the video card's tiers (V6-V12, and the new V13), the OO-AP (M1, and the
  new M5-M8), oocc (C4) and OODOS (F5). With all of them on the port's work, DEMO1 makes **10.5 frames a second
  at one tic a frame** (9.0 in E1M1, 7.5 in E3M6). Without the new rows it stops at 3.1 (3.7, 1.4). At 35 tics a
  second the logic is then **1.3 times the CPU** in DEMO1 (1.1 to 1.6 over the range of the estimates; 1.2 in E3M6),
  M5's cut doing most of that; E1M1's standing player takes 35% of it, which leaves 6.4 frames a second.
- **What the full stack reaches at 10.23 MHz** (*derived*: the stack's model, every row above, at 0.5 and 50 µs):

  | | E1M1 | DEMO1 | E3M6 |
  | --- | ---: | ---: | ---: |
  | One 65816, one tic a frame | 8.98 fps | 10.52 fps | 7.47 fps |
  | One 65816, 35 tics a second | 6.44 fps | doesn't fit: the logic alone is 1.34 times the CPU | doesn't fit: 1.19 times |
  | With M3, one tic a frame | 9.86 fps | 17.66 fps | 10.02 fps |
  | With M3, 35 tics a second | 9.86 fps | doesn't fit: the logic's CPU makes at most 26 tics a second | doesn't fit: 29 tics a second |
  | Short of 30 frames at 35 tics, one 65816 | 24.4 M cycles a second | 20.9 M | 32.6 M |
  | Short of it with M3: the frame's CPU, the logic's | 20.9 M, 0 | 7.1 M, 3.5 M | 20.4 M, 2.0 M |

  What the CPU still runs at 30 frames and 35 tics is, in DEMO1, the logic's remainder, 13.8 M cycles a second;
  "Other", 14.4 M, 0.48 M a frame (P1's 0.43, less F5's cut, and the 0.10 M of command records V7 and V8 add), the
  one part no one has split; and the flip, 3.0 M. Nothing else of the frame is left. In E1M1 and E3M6 "Other" is
  27.8 M. With P1's "Other" at nothing and the records kept, a bound, one 65816 is still 9.5 M short in DEMO1 and
  7.8 M in E3M6, and E1M1's start just fits; with M3 the frame's CPU fits in all three, and what is short is the
  logic's, by 3.5 M in DEMO1 and 2.0 M in E3M6.

So **at 10.23 MHz the full stack doesn't reach 30 frames a second at 35 tics,** and in DEMO1 and E3M6 the logic
alone doesn't fit a 65816, even one of its own (M3): DEMO1's ends at 1.1 to 1.6 times the CPU (1.3 in the stack,
1.2 in E3M6). What would close the gap are the next requirements to find, not figures yet: more of what is left moved
off the CPU, that is the logic's remainder (the thinkers, OODOS's share, and the small functions), "Other" (the
loop, input and sound) and the flip; and, to name them, the port's own profile of "Other" and of the remaining
logic, which comes first.

**Which way the estimates lean:** the bounds (V5, V10, V11 and V13 taking the whole of their parts, and nothing for
writing commands), M1 at its 30-cycle target rather than today's 110, C4 cutting each case it covers to nothing, and M5
taking all of sight favour the stack. C4's share of the rendering not counted, M1's rendering part at its low end, the
hot paths at 2×, the tic's shares (of the whole run's samples, OODOS's music waits among them) applied to `G_Ticker`
alone, M5 leaving E1M1 out, and E3M6 using DEMO1's shares lean against it. M5's query counts, but sight's, are derived,
and its 50 µs a question is the range's middle; S4 (#71) counts the questions and measures the job path's round trip.
Those that favour the stack act on the large parts of the frame, the bounds on 1-7 M; those against it act mostly on the
logic, where the remainder above is what decides. On balance the frame the CPU keeps is more likely larger than shown,
and the logic's remainder more likely smaller (the hot paths at 2×, the shares counting OODOS's music in the tic): the
conclusion holds either way, as the gap at 10.23 MHz is in the logic's remainder and "Other", and S4 and a profile of
"Other" are what would size it. "Other" is now split (P3b's start): the music's feeding, 88-97% of it.

## What a requirement is not

- Not a promise of the order the hardware is built in. The owner orders the work.
- Not a cut to DOOM's faithfulness. Every feature has the software path beside it, and the demos must sync either
  way.
- Not DOOM-only. Each one is written for any game or program that would use it (2D screens, textured spans,
  MIDI, a math unit), with DOOM as the measured case.
