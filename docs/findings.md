# Findings: DOOM, the OO-2 and the SDK

The research behind [../spec.md](../spec.md) and [../PLAN.md](../PLAN.md). It was gathered on 2026-12-18 from
`3rd_Party/DOOM` (id's release at `a77dfb96`), the OO-2 SDK 0.2.0, and the OOCS repos at their `origin/main`:
oo-2 `hw/design.md`, oodos's Programmer's Guide, oocc `doc/` and `spec/abi-65816.md`, and ooap `docs/` and
`contracts/host.md`. Each section says where its facts come from. Numbers marked **measured** came from the
emulator; everything else is from the documents.

## 1. The source

- **linuxdoom-1.10:** about 45,000 lines of C in about 60 modules. The game logic is `p_*`, `g_game`, `info` (4,670
  lines of tables) and `tables.c`. The renderer is `r_*`. The 2D screens are `v_video`, `st_*`, `hu_*`, `m_menu`,
  `wi_stuff`, `f_*` and `am_map`. The platform layer is `i_system`, `i_video`, `i_sound` and `i_net`: X11, OSS and
  sockets, all to be replaced. Sound in this release lives in a separate process (`sndserv/`); the port drops that
  process and writes its own `i_sound`.
- **It assumes 32-bit `int` everywhere.** `fixed_t` is `int` (`m_fixed.h`), and `FixedMul` and `FixedDiv` use
  `long long` (`m_fixed.c`). Angles are 32-bit unsigned values that are expected to wrap.
- **Static tables:** `finesine`, `finetangent` and `tantoangle` in `tables.c` come to about 64 KB on their own.
  `info.c`'s `states[]` and `mobjinfo[]` are large too. `MAXOPENINGS` is `SCREENWIDTH*64` shorts.
- **Zone heap:** 6 MB by default (`i_system.c`, `mb_used`). Allocations are tagged, and purgeable lumps are evicted
  when memory runs short.
- **Determinism:** `m_random` uses a table, the game logic runs on fixed 35 Hz tics, and the demo lumps in the WAD
  (`DEMO1`, `DEMO2`, `DEMO3`) replay exactly. **This is our strongest test oracle** (spec, "Verification").

## 2. The WAD

- **Registered DOOM v1.9.** 11,159,840 bytes, MD5 `1cd63c5ddff1bf8ce844237f580e9cf3`, 2,194 lumps, 27 maps (E1M1
  to E3M9). Kept in the team's private assets bucket, never in the repo
  ([BUILD.md](BUILD.md#the-wad)).
- **11 lumps are larger than 64 KB:**
  - The full-screen pictures: `TITLEPIC`, `HELP1`, `HELP2`, `CREDIT`, `WIMAP0-2`, `VICTORY2`, `PFUB1` and `PFUB2`,
    at 66,888 to 68,168 bytes each.
  - Two `SIDEDEFS` lumps, at 67,560 and 62,280 bytes.
  - These collide with the 64 KB object limit (section 4).
- **Sound effects:** 122 DMX lumps, 1.2 MB in all. 120 are at 11,025 Hz and 2 at 22,050 Hz. The largest is
  `DSSPIDTH` at 33,880 bytes. That is over the sound card's 32 KB playback limit (section 6).
- **Music:** 45 MUS lumps (`D_*`), 853 KB in all, the largest 59,535 bytes. `GENMIDI` holds the OPL instrument
  patches.

## 3. The CPU and its compiler (oocc 1.5)

- **Types:** `char` 8, `short` and `int` 16, `long` 32 bits. Pointers are 24 bits, stored in 4 bytes (LARGE model,
  which `-t oodos` always uses). `size_t` is 16 bits. **There is no `long long` and no `float`.**
- **No hardware multiply.** 32-bit `*`, `/` and `%` are shift-and-add runtime routines (oocc `libsrc/rt816.s`), at
  1,000 cycles or more each.
- **The optimiser** is a peephole pass per function. `long` arithmetic goes through runtime calls. Inline asm
  allows one instruction per `asm()`; `.s` files follow `spec/abi-65816.md`. The cycle-exact profiler is
  `util/profile/ooprof.py`.
- **The budget:** 10.23 MHz ÷ 35 Hz ≈ **292,000 cycles per game tic**. At 10 frames a second, a frame gets about 1M
  cycles.

## 4. Memory and files (OODOS 2.9)

- **One object per bank:** no C object may cross a 64 KB bank. `malloc` gives at most **65,529 bytes** per block.
  Static data (`DATA`, `RODATA`, `BSS`) together must fit in **one 64 KB bank**. **Measured:** a static 64,000-byte
  framebuffer overflows it and the link fails.
  The rule is oocc's spec (`spec/abi-65816.md` 9.3, "One object never crosses a bank"), still on oocc `main` (1.7,
  1.8 unreleased). The spec records the owner's direction that "data across banks is to be LARGE with `__far` on
  objects", but no release or issue schedules it (Gitea, 2026-12-18). If it lands, D2's lump-splitting gets simpler;
  nothing else in the plan changes.
- **Large memory:** `mem_alloc(pages, MAF_CROSS/MAF_BANK, …)` hands out pages across about 14.5 MB of free RAM. It
  never moves memory and returns 24-bit addresses. DOOM's zone can live here, one bank per block.
- **Code:** each function must fit in one bank. Several source files share `CODE` unless each is given its own
  segment with `--code-name`. A `.816` file holds at most 16 segments. With about 45k lines of C, segment placement
  is real work.
- **Stack:** 4 KB by default, 16 KB at most, in bank 0. DOOM's recursive BSP walk (`R_RenderBSPNode`) and its large
  locals need checking against that.
- **Files:** OOFS lengths are 32-bit, so an 11 MB WAD fits on a card volume. `fs_read` reads at most 65,535 bytes
  per call into one bank. Seeks are 32-bit. There are 32 file handles shared across the whole system. Read speed is
  not documented and must be measured (D0).

## 5. Video (the video card, `$93`)

- 640×480 at 60 Hz. 8 MB of card memory, named by handles. A 512 KB **aperture** maps surfaces the program holds:
  a write takes 1 cycle (posted), a read 2 to 4.
- **Layer types** that fit DOOM's 320-wide 8-bit frame:
  - **Tile layer** (type 2): 320×240, doubled in both directions to 640×480, with 8 bits per pixel and 16×16 tiles
    (`VCF_TILE16 | VCF_TILE8BPP`). Number the 300 tiles **column by column** (15 per column). Then each 16-pixel
    strip of the screen is a linear run with a pitch of 16 bytes, and a screen column becomes a constant stride-16
    walk. DOOM's column drawer wants exactly that. A frame is 76.8 KB. Two frames fit in the 1,024 tile numbers and
    the aperture, and a flip is a `vid_layer` call latched at vertical blank. **This is the plan's choice**; it needs
    a spike to confirm (S2).
  - **Bitmap 256** (type 3): 256×240, doubled. Simple and linear, but 64 columns too narrow.
  - **Bitmap 640** with software doubling: about 4× the writes. Rejected.
- **Palette:** 256 entries of 12-bit `$0RGB`, set with `vid_palset`, taking effect from the next line. `PLAYPAL`'s
  14 palettes (damage, pickup, radiation suit) are converted to 4 bits per channel at build time; each flash is one
  call.
- **Draw commands:** FILL, COPY, BLIT (with key and expand), DRAWLINE and DRAWTEXT. **None of them scales, textures
  or uses a colour map.** The card is an ECP5 with "a draw engine and a soft processor" and updatable firmware
  (oo-2 `hw/design.md` "Video"). ooap's `docs/design.md` "Game workloads" already foresees textured column and span
  commands for DOOM, "added one at a time during the ports", but they are not specified anywhere yet.

## 6. Sound (the sound card, revision 3)

- **Effects: native on the ES5503.**
  - `SAMPLE_LOAD` takes unsigned 8-bit samples at any recorded rate up to 65,535 Hz, which is exactly what a DMX
    lump holds once its header and padding are stripped.
  - `snd_fload` moves a sample by DMA from a file to the card, so it never passes through program RAM.
  - `PLAY` takes volume 0-255, pan 0-255, priority 0-3 and pitch in cents, and returns a voice. The card has
    **16 stereo voices**, shared with music.
  - Wave RAM is 128 KB, used as an LRU cache of the card's 8 MB store.
  - (oo-2 `hw/design.md` "Sound"; oodos Programmer's Guide ch. 9; the emulator's `sound_fw.cpp`.)
- **Gaps for DOOM:**
  - **There is no command to change a playing voice's volume, pan or pitch.** DOOM moves a sound's volume and
    separation every tic (`S_UpdateSounds`). The choices are to fix them at the start, or to ask for a
    `VOICE_SET` command ([requirements.md](requirements.md), A2).
  - **A program may hold only 32 sound objects** (oodos Programmer's Guide ch. 9, "Objects": handles
    `$0100-$011F`, `E_FULL` past them). Each sample is one object, and so are the effect table, a stream's ring and
    a note block. A sample effect has no start offset (oo-2 `hw/design.md`, "The sound bank's definitions"), so
    effects can't share one sample. DOOM has 108 effects. **The limit is OODOS's, not the card's:** the card
    takes loads until its store is full. Measured: the 33rd load is `E_FULL` with 99.6% of the store free
    ([reference/sound-objects.md](../reference/sound-objects.md)). Either pack samples, load them per level,
    or ask for more.
  - **Samples over 32 KB play only their first 32 KB** in the emulator. `DSSPIDTH` is 33,880 bytes.
- **Music: there is no FM and no MIDI.** The options are:
  1. **MUS rendered offline to a stream.** A host tool turns MUS into MIDI and plays it through an OPL3 emulator
     using `GENMIDI`, giving the AdLib sound. The game plays the result through the card's gapless stream (raw PCM
     or MP3, `STREAM_OPEN`/`STREAM_DATA`, fed by `snd_fload`). This is cheap for the CPU, and the stream's latency
     doesn't matter for music. **This is the plan's choice.**
  2. **MUS converted to note blocks** (`MUSIC_LOAD`). This allows at most 8 voices and has no pitch bend. It takes
     ES5503 voices away from the effects, and it needs an instrument sample set. Kept as a fallback.
  3. **MUS converted to a 4-channel MOD.** Too few voices. Rejected.

## 7. The OO-AP

- A microcoded array processor card with **16.16 fixed-point commands that match DOOM's `m_fixed.c` bit for bit**:
  FXMUL (about 30 cycles at 25 MHz), FXDIV and FXRECIP. Its jobs include VFXMUL, VFXDIV and VGATHER. Its design
  already sketches a `DOOM.MC` overlay with WALLCOLS, PLANEROWS and SPRITEPROJ jobs (ooap `docs/design.md`,
  "Game workloads").
- **It is not available yet:**
  - The emulator models only its scalar commands. JOB and UCLOAD answer `E_UNKNOWN`.
  - It is commented out of every `oo-2.machine`.
  - OODOS has no API for it.
  - Its microcode has only the kernel's skeleton.
  - The overlays wait on the owner (ooap's AP10), and DOOM is called a stretch goal there.
- One scalar command from the host costs about 11 µs, roughly 110 CPU cycles. That still beats a software FixedMul
  (below). It is worth having only as a later accelerator; the port must stand without it.
- **Since then (2026-12-25, #18):** SDK 0.6.0 carries the OO-AP's register map, with FXMUL, FXDIV and FXRECIP as
  scalar commands (`ooap/ooap.h`), and oocc's `ooap.h`, which takes the card through OODOS's group $15; the
  emulator fits its OO-AP behind a switch (kit oo2/0.15). So two of the points above no longer hold: it is
  in the machine file, and OODOS has its group. oocc's `ooap.h` has no 16.16 FixedMul of its own: a program drives
  the registers for one. See [requirements.md](requirements.md#p2-the-requirements-ranked)'s ranking, M1.
- **Since then (2026-12-26, #18):** in kit oo2/0.15 the emulator models the jobs, but not the overlays. Every overlay
  op ($80-$BF) answers `E_NOUCODE`: UCLOAD is ooap's overlay work (APE4). So the first point above now holds for
  UCLOAD and the overlays only. Of the jobs on 16.16, only VFXMUL, VFXDIV and VFXRECIP are exact, the C definitions on
  32-bit integers; VADD, VSUB, VCLAMP and the rest go through the card's float value, rounded under SINGLE and
  saturating, not wrapping as C's `int` does (the emulator's `ooap_jobs.cpp`). What DOOM would ask of the OO-AP is in
  [ooap-requests.md](ooap-requests.md).
- **Since then (2026-12-27, S4, #71):** a program can't reach the jobs under OODOS 2.14. Group `$15` gives the holder
  the scalar unit only, and JOB goes in the card's protocol ring, which the holder may not write (§35).

## 8. Measured: the first benchmark (spike S0)

`spikes/bench/bench.c`, built with `cl65 -t oodos -O -Oi` (SDK 0.2.0) and run by `oo2-test` in the emulator at the
machine's 10.23 MHz:

| What | Result | Per unit |
| --- | --- | --- |
| `FixedMul` in C, 16-bit partial products | 10,000 calls in 2,346 ms | ≈ 235 µs ≈ **2,400 cycles** per call |
| `R_DrawColumn` loop in C, 320 columns × 168 rows, a `long` frac step, colour-mapped | 1,007 ms | ≈ **190 cycles per pixel** |

**What it means:**

- In plain C, filling only the walls of a full 320×168 view takes about a second: **1 frame per second before any
  BSP, planes or sprites.**
- *(Estimates, which S1 measured: §9.)* A hand-written column loop was put at about 20-25 cycles a pixel, and
  `FixedMul` in assembly at about 250-400 cycles. Both were too optimistic.

**So the port is feasible, but only with assembly in the hot loops, low detail and a smaller view by default.** The
honest software-only target was put at about **5-10 frames a second** at reduced size on simple maps (S1 lowers it to about 2-4: §9), while the game logic
keeps its 35 Hz tics. The big wins after that are:

1. Textured column and span commands on the video card (R1). These take the pixel fill off the CPU.
2. The OO-AP for projection math (R3).

The spikes in [PLAN.md](../PLAN.md) measure each of these before we commit to it.

## 9. Measured: the hot loops in assembly (spike S1)

`spikes/s1/`, built and run as S0 was. Each routine gives exactly what its C reference gives, on every input
compared ([spikes/s1/README.md](../spikes/s1/README.md)).

| What | Cycles | Compared with C |
| --- | --- | --- |
| `FixedMul`, quarter squares from a 512 KB table | **465-716** a call (465 when one operand is under 65,536) | about 6× faster |
| `FixedDiv`, id's clamp, then bit by bit | **982** a call when \|b\| < 65,536, **1,774** above | about 12-22× faster |
| Column loop, full detail, a 24-bit fraction step (all the texel needs) | **58 a pixel** | about 3.6× faster |
| Column loop, low detail, one 16-bit store a pair | **63 a pair**, 31.5 a screen pixel | |

**What it means:**

- **The column loop costs 58 cycles a pixel, not 20-25.** The 65816's data bus is 8 bits wide, and stepping the
  fraction, 24 bits of it, costs about 29 of those cycles. The texel fetch, the colour map and the store cost the rest. A full
  view's walls, about 54,000 pixels, take about **0.3 s** at full detail, and about 0.17 s at low detail.
- **Per-column set-up costs more than the model said.** Each wall column has a `FixedMul` and a 32-bit divide
  (`dc_iscale`), about 2,600 cycles together. 320 columns cost about 0.8 M cycles. That is slightly low: S1's figures are the routines' bodies, without the call and return.
- **The software baseline is about 2-4 frames a second** before the game logic: about 2 at full view, about 3
  at low detail, and about 4 at a reduced view in low detail.
  The earlier 5-10 assumed the estimates above. The rebuilt frame model is in
  [requirements.md](requirements.md#the-model-of-a-frame).
- **So the requirements matter sooner than planned:**
  - The video card's column and span commands (V6-V9) would take about 60% of a frame off the CPU.
  - A fast multiply and divide (M1) would cut the set-up, the planes and the BSP walk, which take most of the rest.
- **Faster software is possible, but there isn't much left.** Self-modifying code with the step as immediates, or a
  texture layout built for the loop, might bring the column loop to about 40-45 cycles. A reciprocal table could
  halve the divide. Neither changes the conclusion.
- **`FixedMul`'s table is a 512 KB file,** `DOOM:/FXTAB.BIN`, read at start by `FS_READ` (DMA) in 300 ms. Made
  in C, it took 4.2 s.
- **linuxdoom's `double` `FixedDiv2` and exact integer division agree** past the clamp (S1's README). D3 can use
  the integer division without risk to the demos.

## 10. Measured: the tile-layer frame buffer (spike S2)

[spikes/s2/README.md](../spikes/s2/README.md) has the layout and the test.

- **The layout works as planned.** The screen is the tile layer, 320 × 240 doubled.
  - Each column of 15 tiles has a 4 KB slot of its own, so a screen column is one run of bytes 16 apart, and S1's
    column loop draws it unchanged.
  - A slot that would cross a bank is skipped, so no column ever does. The map can name any tile.
  - It was checked by 1,200 pixels across two buffers and a flip: two in every tile, chosen so that a map entry naming
    any wrong tile fails.
- **The aperture costs almost nothing extra.** A full 320 × 240 fill through it takes 439 ms, about 58 cycles a pixel;
  the same fill into RAM, in the same run, 435 ms, about 57. These are the emulator's timings.
- **The flip is one call,** `vid_layer`, under a millisecond. The card takes it at the next vertical blank, and until
  then the hidden buffer is still on the screen, so the next frame waits for the blank: up to 16.7 ms. A renderer
  slower than a frame always waits a little; at 2-4 frames a second, that is a few per cent.
- **Two rules for D5:**
  - Draw the next frame only after the flip's vertical blank (`vid_vsync`).
  - A buffer's slots are found when it is made, from the aperture address `vid_map` gives. The address holds only
    until a draw command names the surface, so a renderer that also draws with commands (the status bar, say) must
    map the surface again, and if the address has moved, find the slots again and rewrite the map.

## 11. Measured: reading the WAD (spike S3)

[spikes/s3/README.md](../spikes/s3/README.md) has the method and the check.

- **The WAD reads correctly on the OO-2.** It sits on a volume of its own, `WAD:`. The lump count, E1M1's lumps and
  three CRCs match the host's. One of the three, `TITLEPIC`, is over 64 KB and was read across a bank.
- **Speed, in the emulator:** opening takes 13 ms, the directory 22 ms, and E1M1's ten lumps 79 ms. Reading in
  sequence runs at about **1.8 MB/s**.
- **For D2:**
  - Load per level, as DOOM's zone does. The whole WAD would take about 6 s.
  - A lump over 64 KB is read in pieces that never cross a bank (`FS_READ` refuses one that does), and C reaches
    its bytes by address, not by pointer arithmetic.

## 12. 16-bit arithmetic: what can be narrowed

A review of id's source (from a Claude chat session, 2026-12-18), checked here against linuxdoom and S1's
measurements. Doom8088, which runs DOOM on 16-bit PCs, does much of this and is a reference (GPL-2.0, like
linuxdoom).

**Exact: no result changes, so the demos still sync.**
- **Angles:** the sine table's index uses only the top 13 bits of a 32-bit angle, so the top 16 are enough there.
  The player's turning is already 16-bit.
- **Sine and cosine:** never beyond ±65,535, so a 16-bit magnitude and a sign hold them.
- **Map vertices, lines and sector heights:** whole 16-bit numbers in the WAD.
- **Multiplies with one 16-bit side** cost less. S1's `FixedMul` already skips the zero halves: 465 cycles with
  one 16-bit side, against 716. A routine made for the case would skip its tests too.

**Lossy: some pixels change against linuxdoom.**
- **Columns in 7.9:** about 3% of wall pixels take the next texel, never more than one off. 7.9 also wraps at 128
  by itself, which is DOOM's `& 127`. 8.8 doubles the errors.
- **Spans in 6.10:** some floor and ceiling pixels change. The DOS version's assembly used 6.10, but linuxdoom's C
  steps each direction in full 16.16 (`r_draw.c`), and linuxdoom is the reference here.
- **Wall scale in 7.9,** where it's used in a multiply: wall edges move about 0.04 pixels on average.

**Must stay wide.**
- **Steppers across the screen** (`rw_scale`, `topfrac`, `bottomfrac`): their rounding adds up over as many as 320
  columns. In 8.8, wall edges were off by 5.5 pixels on average and 79 at worst.
- **The view position, object positions and momentum:** narrower would desync the demos.
- **`finetangent` near its ends, and some divides:** the values don't fit in 16 bits.

**The saving, against S1.** The review estimated 20 cycles a pixel saved by a 16-bit fraction step. S1's column
loop already steps only 24 bits, and the fraction can't stay in the accumulator because the texture and colour-map
look-ups need it. So a 7.9 loop would save about 7-10 of S1's 58 cycles a pixel: about 35-50 ms a frame at full
view. That is an estimate; D6 measures it.

**What the port does** (the owner, 2026-12-18; PLAN.md D3 and D6):
- the exact forms go in, in D3;
- the lossy column and span formats are a setting, only if D6 measures them worth it, and they retire when X2
  puts the columns and spans on the card;
- the card's draw commands are exact to linuxdoom's 16.16, so software and hardware frames match
  (requirements.md, Tier 2).

## 13. id's code on a host, and the demos (D1)

- **As released, linuxdoom-1.10 neither builds nor plays the WAD's demos:**
  - modern gcc refuses its implicit `int`s (`-std=gnu89` takes them);
  - the demos are v1.9's (version 109), and 1.10 refuses anything but 110;
  - two memory bugs crash it before the first tic. `IdentifyVersion` allocates `doomu.wad`'s path a byte short,
    and `sprnames` has no `NULL` at its end, which `R_InitSpriteDefs` looks for. AddressSanitizer found both.
- **On a 64-bit host there's more:** pointers kept in `int`s, and arrays of pointers sized `n*4`. The OO-2's
  pointers are 4 bytes, so `n*4` is right there, but `int` is 16 bits, so a pointer kept in one breaks there too.
  The fixes (`sizeof`, `intptr_t`, separate string defaults, `int32_t` for the WAD's 4-byte field) hold on both.
- **WAD structures with `int` fields** are 4 bytes in the WAD but 2 under oocc: `maptexture_t`'s `masked` (a
  `boolean`, an enum) and `patch_t`'s `columnofs`. They are D2's integer pass.
- **`char` must be signed.** `ticcmd_t`'s `forwardmove` and `sidemove` are plain `char`. On ARM `char` is unsigned,
  so a recorded `-40` became `216`, and the demo went wrong from its first tic. cc65, so oocc, also defaults to
  unsigned. The port makes those two fields `signed char`, and the host builds with `-funsigned-char`, as oocc
  does (§14).
- **The reference and the host build agree on every tic** of the three demos: 1,710, 2,347 and 3,863 tics. The
  reference is id's code with only the minimal patch, as a 32-bit x86 program; the host build is the port's code, on
  64-bit ARM. The checksum covers the random index and every object's position, angle, health and state.
- **The demos look in sync with v1.9:** each ends 2.2, 2.2 and 6.6 s after the player dies, where a recording would
  stop. A demo that desynced would rarely end so.
- **Left for later:** saves (`p_saveg.c`) still keep pointers in `int`s, so the host build can't save yet. That's
  D10's.

## 14. The integer pass (D2)

- **oocc can't warn of most narrowing.** It warns of a constant shift past an `int`'s width, but not of an `int32_t`
  stored in an `int`. clang's MSP430 target has oocc's widths (`int` 16 bits, `long` 32, `size_t` 16), and with
  `-Wconversion` it does warn. `make audit16` runs it over the game code. Narrowing into a `byte`, `char` or `short`
  is left out: it happens on the host too, as id meant.
- **What it found** that would have gone wrong on the OO-2:
  - `MF_DROPPED`, bit 17, passed as a `boolean` (16 bits): always false, so a dropped weapon gave full ammo;
  - item respawn times, the netbuffer checksum's flag bits and every tic counter cut to 16 bits. The counters
    (`gametic`, `maketic`, `I_GetTime`...) would wrap after 15.6 minutes;
  - `solidsegs`' sentinel `-0x7fffffff` becoming `1`;
  - the WAD directory's length, 35,104 bytes, going negative.
- **The review found what `-Wconversion` misses** (2026-12-19): 4 critical and 5 major bugs, each legal C that means
  something else at 16 bits. The player was pushed backwards (`forwardmove*2048` is 51,200), every texture column
  stepped wrongly (`(unsigned)rw_scale`), every screen wipe and some E1 textures corrupted the zone (sizes of 64,000
  and 32,768 that went negative), and E2M7's lines got a 40,304-byte block for 105,840 bytes. `audit16` now also
  reads clang's syntax tree (`tools/audit16/ast16.py`) for arithmetic done in a 16-bit `int` and then widened,
  explicit casts of a 32-bit value to `int` or `unsigned`, and `int op= long`. It also checks printf and `I_Error`
  formats (`%i` given a `long` prints the wrong number, and every number after it). Before the fixes it reported 98
  places; each is now fixed or reviewed.
- **Why compiling with oocc didn't catch them:** a compiler refuses what isn't C, and these are C. oocc warns only of
  a constant shift past an `int`'s width. It has no `-Wconversion`, no format checking, and an explicit cast is
  taken as meant. The host build has a 32-bit `int`, so it never runs the 16-bit meaning. A request to oocc for the
  warnings is C2 in [requirements.md](requirements.md).
- **Still unseen:** an `int` that only grows past 32,767 at run time (`texturecompositesize`, a sum of heights,
  reached 32,768; the review found it by reading the WAD). And clang's MSP430 pointers are 2 bytes, where oocc's are
  4, so `sizeof` of a pointer differs. D4's demos on the card are the proof of these.
- **oocc has no floating point**, not even in constant expressions. Only the automap used it, for constants; they are
  now the integers gcc folds them to.
- **oocc's `--signed-chars` can't be used:** the SDK's library is built for an unsigned `char`, and its headers
  check that. The port makes `ticcmd_t`'s moves `signed char` and keeps the default. The host builds with
  `-funsigned-char` so it has oocc's `char`: a plain-`char` move desyncs the first demo at tic 0.
- **id's renderer reads past a texture's data.** The demo tests now hash every frame drawn, not only the game state.
  One frame in each demo differed by a pixel from the 32-bit reference, on `main` too. A column draw reads up to
  127 bytes past the data; past a zone block's end that is the next block's header, whose pointers make the pixel
  depend on addresses. It came out three ways: x86, arm64, and arm64 with another link order. Floating point,
  undefined behaviour and global arrays were ruled out (an SSE reference, UBSan, AddressSanitizer). With 128 zeroed
  bytes after every block, in the port and the reference, every frame of the three demos matches.
- **id relies on zeroed padding in `visplane_t`.** As a static array the 128 visplanes started zeroed; `R_MakeSpans`
  reads the bytes around `bottom[]`, which id never writes. Allocated as blocks, they must be zeroed.

## 15. DOOM starts on the card (D2)

- **It links.** 339 KB of code in 6 of oodos.cfg's 14 code banks, 38 KB of the library's, and 65,024 of the data
  bank's 65,535 bytes (`f_finale`'s story text, 8 KB, is the first to move when room is needed). The SDK's library
  declares `open`, `read`, `lseek` and `write` but doesn't build them; `src/oo2/posix.c` puts them over OODOS's file
  calls. `SYSTEM:` can't hold the 492 KB program, so it runs from the WAD volume.
- **The card found what the host couldn't:**
  - `W_CheckNumForName` compared names as two `int`s through a union: at 2 bytes it compared bytes 0-1 and 2-3
    against each lump's 0-1 and 4-5, so no lump was ever found. `R_InitSpriteDefs` compared 2 of a sprite's 4
    letters, and `R_InitTextures` walked `TEXTURE1`'s 4-byte offsets 2 bytes at a time. `audit16` can't see a
    value read through a cast pointer.
  - `read` gives back an `int`: `FINESINE`'s 40,960 bytes came back as -24,576. `M_Read` and `M_Write` move a 32-bit
    length in 16 KB pieces.
  - **oocc's enums are a byte** where their values fit one, as cc65's are, so id's `boolean` was a byte:
    `animdefs`' end marker, -1, read 255 and `P_InitPicAnims` ran into the next table. oocc's `bool` is a typedef
    too, so it can't turn a non-zero value into 1 as C99's `_Bool` does. The port's `boolean` is a byte holding 0
    or 1 on both builds, with `(x) != 0` at each store that may hold another value; `audit16` models oocc's enums
    (`-fshort-enums`) and reports any such store, and `oocheck` fails on oocc's "comparison is always true/false".
    It found `segtextured`, texture numbers OR'd into a boolean.
  - With a 1-byte boolean on the host, AddressSanitizer found two more of id's: the mouse and joystick buttons were
    cleared by a pointer's size, past their arrays, and the status bar read `weaponowned` through an `int*`.
- **The host has the card's ceiling now.** A zone is a bank on both builds, so no block passes 65,304 bytes on the
  host either (`Z_MaxBlock`). Started plainly, the host stops on `TITLEPIC` (68,168 bytes), as the card does, and
  `-warp 2 7` on E2M7's `SIDEDEFS`; the demo tests (`-timedemo`) never reach either. D2's third pull request reads
  them in pieces, and adds a host run of the title loop so this kind of limit shows on the host. A recorded demo's
  buffer is cut to one block (`-record`), a shorter demo rather than an error.
- **The zone's eviction goes round all 96 zones**, as id's rover went round its one: a request tries the last zone
  that had room for free room only, then evicts zone by zone from there, starting each at its first block (id's
  search stops after one lap from the rover, so from part-way along it can't free a whole bank).
- **OODOS's memory runs are a budget:** 512 for every program and OODOS together. The port holds about 100 (the
  zone's 96 banks, `lines`, `segs`, the screens and a few of the heap's). oocc's `malloc` (1.5.0, `heap.c`) goes on
  to other banks when one is full, with no block over 65,529 bytes.
- **Saves:** id builds a save in `screens[1]+0x4000`, safe while the four screens were one block. Each is a block of
  its own since D2's first pull request, so a save over 47,616 bytes runs off it. D10 (#15) owns saves.
- **E1M1 and E2M7 load on the card to the reference's exact state,** and each draws the reference's exact first
  frame; the title page draws the reference's exact frame too. On the host, all 27 maps do (D2's third pull
  request). The title loop, the menus' help pages, the intermission and the finale draw their full-screen pictures
  from raw 64,000-byte images, decoded once from id's patches: exact, and a plain copy to draw.
- **DOOM is a bundle, `DOOM.APP`,** on a volume of its own (`GAMES:`), with its WADs inside. DOOM looked where the
  shell does, as EDIT.APP did, until #90: since then it asks OODOS 2.14 for its own path (`PROC_PATH`,
  requirement F3).
- **The stack:** 1,690 bytes below `main` at most so far (E1M1's load and first frame; the title 550, E2M7 682). The
  peak is `R_DrawSprite`'s clip arrays (1,280 bytes), not BSP depth: `R_RenderBSPNode` takes only 11 bytes a level,
  and the deepest BSP tree in E1-E3 is 22 levels. The stack is 3 KB, from 8. Not yet measured: a sprite re-read from
  the WAD while drawing, `I_Error`, sight checks, menus, saves, the intermission and the finale (D4). DOOM reports an
  overflow at exit, and the card's tests fail on it. The paint covers all but
  the stack's lowest ~500 bytes (its exact bottom isn't known: up to 512 bytes may be above `main`), so "overflow"
  means past the part surely painted: within 500 bytes of the end, or past it. Below that, OODOS's own guard word
  (2.3) ends a program that reaches its stack's bottom as a fault. Planted arrays of 2,800 and 3,200 bytes, filled,
  both fail the card's test; one written only at its two ends goes unseen, as a paint can't see bytes not written.
- **Berserk** counts up every tic in `powers[]`, an `int`: 16 bits under oocc wrap in 15.6 minutes and drop berserk
  at 31. `powers[]` is `int32_t`.
- **The data bank is full:** 3 KB of `d_main`'s path buffers went to 768 bytes (OODOS paths are at most 255
  characters) to make room for this pull request's code. `f_finale`'s text (8 KB) is the next to move out.

## 16. Fixed point in assembly, and where game logic's time goes (D3)

**S1's `FixedMul` and `FixedDiv` are in the OO-2 build** (`src/oo2/fixed.s`), checked by DOOMTEST on the card
against the C they replace (`m_fixed.c`, the host's code): every pair of 24 edge values, 10,000 pseudo-random pairs
each, and `FixedDiv`'s clamp boundary (`|a| >> 14` against `|b|`, and one either side), all equal. The only pairs
left out are those where the C stops with `I_Error`: `INT_MIN` divided by any `b` from -65,536 to 65,535. With them in, E1M1 and E2M7 still load and draw to the reference's exact state and frame. A
planted rounding fault (`FixedMul(1, -1)` gave 0), a stale table and a clamp off by one (`>` for `>=`) all fail
DOOMTEST. `DOOM.816` still links the C references, unused, in its code banks (about 1 KB, not the data bank).

| On the card, 10.23 MHz | Assembly | C |
| --- | --- | --- |
| `FixedMul`, a call (DOOMTEST, 2,000 calls, the call included) | ~780 cycles | ~3,990 |
| `FixedDiv`, a call, random pairs (many take the clamp's early return) | ~1,560 cycles | ~10,860 |
| `FixedDiv`, a call, none clamped (the full 32-step loop) | ~1,810 cycles | ~12,750 |
| **DEMO1, game logic only** (`-timedemo demo1 -nodraw`, 1,710 tics) | 455 s: **3.8 tics a second** | 532 s: 3.2 |

**Game logic is the problem, not only rendering.** At 3.8 tics a second a tic takes about 265 ms, 2.7 M cycles,
where 35 tics a second allows 290,000: about nine times too slow, before any drawing. On the host, DEMO1 makes
146,697 `FixedMul` and 38,374 `FixedDiv` calls: at the card's costs, 18 s of the 455 at most (every divide
unclamped), under 4%. In C they were 98 to 105 s, depending on how many divides clamp, against the 77 s saved: the
same size, though the mix in DEMO1 isn't measured. The rest is elsewhere. The host's call counts (gprof, `-nodraw`) point at:

| Function | Calls in DEMO1 | What it is |
| --- | --- | --- |
| `P_DivlineSide` | 1,178,612 | sight checks' line side test: two 32-bit multiplies in C, by oocc's general helper |
| `P_MobjThinker` | 426,053 | every thing, every tic |
| `R_PointOnSide` | 233,701 | the BSP side test (sight and `R_PointInSubsector`) |
| `PIT_CheckLine` | 113,896 | movement's line checks |
| `P_CrossSubsector` | 107,650 | sight checks |
| `PIT_CheckThing` | 61,525 | movement's thing checks |
| `P_BlockThingsIterator` | 58,250 | the blockmap's thing lists |
| `P_CheckSight` | 37,618 | from `A_Look` and `A_Chase` |

Call counts aren't time: what each costs on the 65816 decides. A profile on the card (sampling the program counter
through the emulator's monitor, which halts and prints it) would say where the 2.7 M cycles a tic go; it is the next
step for D3's second pull request. The sight checks are the first suspect: `P_DivlineSide`'s multiplies are of
16-bit values (`(dy >> FRACBITS) * (dx >> FRACBITS)`), which a 16-by-16 multiply gives exactly, far cheaper than a
general 32-bit one.

### The profile on the card, and `P_DivlineSide` (D3, pull request 2)

**How:** `tools/ooprof.py` (`make profile`) runs DEMO1 without drawing on the card. Every 100 ms of machine time it
stops the emulator, reads the program counter and the stack through the debugger, and names the function:
- **Where the code is:** OODOS puts each segment where it chooses, so the code around the first samples in a bank is
  matched against the `.816` file.
- **Which function:** the link's labels and module list name it. The labels give only exported functions, so a
  sample in a static one is named by its file.
- **Library routines:** a sample in an oocc helper is charged to the routine its caller's `JSL` names, read from the
  `.816`'s relocations. oocc's unexported `udiv32` follows `n816_mul32`, so before this its samples read as
  multiplies.

**Before** (S1's routines in, 5,174 samples, level load included):

| Share | Where | |
| --- | --- | --- |
| 32.0% | `n816_mul32`, called by `P_DivlineSide` (1,656 samples) | oocc's 32-bit multiply: a shift and add a bit of the multiplier, until it is 0, so a negative one takes 32 steps, about 1,400 cycles |
| 11.5% | `P_DivlineSide` | the sight check's side test, 1.18 M calls in DEMO1: 44% with its multiplies |
| 11.6% | `n816_mul32`, called by others | mostly oocc's 32-bit divide, named `n816_mul32` in this run (below) |
| 6.2%, 2.5% | `P_CrossSubsector`, `P_CrossBSPNode` | the rest of the sight check |

`P_DivlineSide`'s two products are of a fixed_t's top half (`x >> FRACBITS`): 16-bit values, so each fits 32 bits.
**It is now assembly** (`src/oo2/sight.s`): exact, id's quirk included (with `dy` 0 it compares `x`, not `y`, with
`node->y`). The products come from FixedMul's quarter-square table. DOOMTEST compares it with id's C on the card:
- edge points against nine kinds of line;
- 10,000 random cases;
- 1,000 points on a line by construction;
- products at their extremes, 2^30 and -(2^30 - 2^15), where `right - left` reaches ±(2^31 - 2^15). It can't
  overflow, so the assembly's overflow check is only a guard.

| On the card | Assembly | id's C |
| --- | --- | --- |
| `P_DivlineSide`, a call (DOOMTEST's loop: the call and the loop's indexing included) | ~840 cycles | ~3,780 |
| **DEMO1, game logic only** (1,710 tics) | 285 s: **6.0 tics a second** | 3.8, with PR 1's `FixedMul`/`FixedDiv` |

**After** (3,472 samples): what's left, and what it is.

| Share | Where | What it is |
| --- | --- | --- |
| 17.1% | `P_DivlineSide` | about 500 cycles a call in play, now assembly |
| 8.6%, 3.8%, 1.4% | `P_CrossSubsector`, `P_CrossBSPNode`, `P_CheckSight` | the rest of sight, in C |
| 8.0% | `n816_sdiv32` | `P_CheckSight`'s `sector - sectors`: a LARGE pointer difference divides by the structure's size, 32 steps; and `P_UpdateSpecials`'s `leveltime / anim->speed` |
| 4.4% | `n816_smod32` | `P_UpdateSpecials`'s `% anim->numpics` |
| 5.7% | `n816_mul16` | an index times a structure's size (`&nodes[bspnum]`): a loop over the multiplier's bits, for a constant |
| 5.0%, 3.4% | `P_MobjThinker`, `P_RunThinkers` | every thing, every tic |
| 4.5% | `n816_mul32` | `OO_LoadData` (the level's load) and `P_Move` |

**Sight is still about 40% of game logic.** The 32-bit divides and the multiplies by a constant (18%) are the
compiler's runtime doing general work for specific cases. These measurements are in oocc's code-generation packet,
section D. At 6.0 tics a second, game logic alone is about six times too slow for 35, before any drawing.

## 17. The demos on the card (D4)

- **The demos run in sync on the card.** With drawing off, all three match the reference on every tic in every
  game-state field: DEMO1 1,710 tics, DEMO2 2,347, DEMO3 3,863. Drawn in full, DEMO1 and DEMO2 matched on every tic
  and frame, and DEMO3 its first 2,845 tics before the run's time limit. The ten full-screen pictures match.
- **The test checksums were the slow part.** The emulator runs flat out, about 23 M cycles a second (2.3 times a
  10 MHz OO-2). FNV-1a, a 32-bit multiply a byte, cost about 107 M cycles a drawn frame, four times the frame's
  drawing (about 25.8 M), and about 7 M a headless tic. Fletcher's sum over 16-bit words, with no multiply, took the
  card tests from about 2 hours to about 40 minutes.
- **A smoke test in place of the whole demos drawn.** Each demo runs headless with drawing on in 4 windows of
  35 tics, the first from tic 0 and 3 at random tics from a printed seed. Two things carry over from frame to frame,
  and only these:
  - the wipe at a demo's start runs one frame before its first tic line, as the level is set up, and draws from
    `M_Random`. So a window from tic 0 draws that frame too;
  - the fuzz effect's position (`fuzzpos`, `r_draw.c`), which moves on with every fuzzy pixel drawn. A window after
    frames not drawn has the shimmer elsewhere than the reference's. With `fuzzpos` reset every frame in a scratch
    build, windowed frames matched fully drawn ones on every tic. So the windows are compared with the host build's
    windowed run, and the host is compared with the reference in full.
- **Drawing off changes only `M_Random`.** On the host, `-nodraw` matches the reference everywhere but `rnd`,
  `M_Random`'s index, which the screen wipe draws from. `-nodraw` skips the wipe. `P_Random`, which gameplay uses,
  matches everywhere.
- **A bug only the card could find.** DEMO2 went out of sync at tic 32: a monster didn't see the player.
  - `P_CheckSight` finds a pair of sectors' bit in the REJECT table with `pnum = s1*numsectors + s2`, in a 16-bit
    `int`. That passes 32,767 on any map with more than 181 sectors: E2M2 has 245, E3M5 268.
  - The host's `int` is 32 bits, so the host never overflows. `audit16` looks for 16-bit arithmetic that is then
    widened, and this product never is. Swapping the assembly routines back to C left the fault in place.
  - The fix: `pnum` and `bytenum` are `int32_t`, and the product is taken in 32 bits.
  - The other products of level counts index the blockmap, whose largest DOOM 1 grid is a few thousand cells.
  - It went into the oocc warnings packet as item 7.
- **The stack's deepest use** of 3,072 bytes:

  | Run | Bytes |
  | --- | --- |
  | DEMO1 headless | 1,059 |
  | DEMO2 headless | 1,257 |
  | DEMO3 headless | 745 |
  | DEMO1 to DEMO3, first 105 tics drawn | 1,691 |
  | DEMO1 smoke test, its last window with a cold cache (`-oopurge`) | 1,788 |
  | DEMO2 and DEMO3 smoke tests | 1,691 |
  | pages | 555 |

- **Two transcript faults in the tests, not the game:**
  - The headless emulator starts with Caps Lock on, so text typed over USB arrives case-inverted. It never mattered
    while DOOM matched options and lump names without regard to case. Each card test now presses Caps Lock once.
  - The emulator stops as soon as a `wait` matches, so its debugger lines can land mid-line. A test waits only for a
    line's last word (`realtics`) or for a line printed later (`stack: `).

## 18. SDK 0.3.0: OODOS 2.13 and oocc 1.10 (#41)

- **Nothing in DOOM changed for the new compiler** but one declaration (below). In the link's map, DOOM's code
  segments come to 339,657 bytes and oocc's library (LIBCODE) to 37,865, against 350,845 and 39,073 with SDK 0.2.0. All three demos, the title, both levels and the ten pages match as before.
- **Game logic is 12% faster:** DEMO1 with drawing off runs 1,710 tics in 8,967 realtics, 6.67 tics a second, against
  5.97 on SDK 0.2.0. The profile (DEMO1, `make profile`, level load included) against D3's:

  | Share | 0.2.0 (D3) | 0.3.0 |
  | --- | --- | --- |
  | `P_DivlineSide` (assembly) | 16.3% | 18.8% |
  | `P_CrossSubsector` | 9.2% | 9.5% |
  | `n816_mul16` | 5.6% | 6.0% |
  | `n816_mul32` | 4.5% | 5.8% |
  | `P_MobjThinker` | 5.0% | 5.4% |
  | `P_CrossBSPNode` | 4.1% | 4.8% |
  | `P_RunThinkers` | 3.5% | 3.9% |
  | `n816_sdiv32` | 8.5% | 3.2% |
  | `n816_smod32` | 4.7% | 2.5% |

  The divides fell to less than half; the rest grew as shares of a shorter run. `n816_mul32`'s time is mostly
  `OO_LoadData`'s, at the level's load.
- **COM1 is a terminal of its own** in OODOS 2.13, so what DOOM prints on the screen no longer reaches the card
  tests. `src/oo2/oosay.c` defines `printf` and `vprintf`, in place of the library's: each prints its text, and sends
  each whole line to COM1 as one `ESC _` string, which the screen never shows (the SDK's starter does the same). A
  line printed in pieces, as `I_Error`'s is, reaches COM1 whole, so a test's `fail Error: R_` can match it. As the
  names are the library's, id's files are unchanged and oocc still checks every call's format, which it does by name
  (renaming `printf` with `-D` turned that check off, and oocc takes a format attribute only on a function's first
  declaration, which is `stdio.h`'s). Tests wait for COM1's own prompt, `SYSTEM:/>`, check the screen's shell is at
  `GAMES:/>`, and end on the stack report's last word, as a `wait` stops the run where its text appears. The
  transcript keeps the `ESC _` and `ESC \`, which `tools/demosum.py` and the pages test take out.
- **What goes to stderr, `puts` or `putchar` doesn't reach COM1:** id's warnings to stderr, such as "Demo is from a
  different game version!", show on the screen only, so a card test that stops on one shows nothing on COM1. SDK
  0.4.0's debugging channel is the fix.
- **The headless emulator still starts with Caps Lock on.**
- **oocc 1.10's range check** (on by default) found id's savegame check, `if (length > SAVEGAMESIZE)`, which could
  never fire with `length` a 16-bit `int` (the warnings packet's item 5). `length` is now `int32_t`. The pointer
  difference it is set from is still 16 bits, as `savebuffer` is one 180,224-byte block: D10's (#15).
- **`-W +port32` is in `make oocheck`** (the owner, 2026-12-20). On the game code it warns at 70 lines, every one on
  audit16's reviewed list, and found nothing new; `oocheck` fails on one that isn't. audit16 stays: 11 lines it
  reports, port32 leaves alone by design (seven 16-bit `int`s stored in a byte-sized enum or boolean, four casts not
  widened again).
- **The screen's shell is ready 200-500 ms after COM1's prompt**, so each card test sleeps 1 s and checks the screen
  shows `GAMES:/>` before it types.

## 19. Game logic speed, PR 1 (#40)

- **`make profile` samples the tics only** (the owner, 2026-12-20): DOOM's `-oolevel` prints one line at the level's
  first frame, and `ooprof --start` waits for it. DEMO1's profile is then 2,562 samples of 100 ms, its 8,967
  realtics to within a frame; before, about a fifth was the level's load. On the tics alone the sight walk is 43%:
  `P_DivlineSide` 22.4%, `P_CrossSubsector` 11.9%, `P_CrossBSPNode` 6.2%, `P_CheckSight` 2.2%.
- **A sector keeps its index** (`secnum`, set in `P_LoadSectors`), so `P_CheckSight` no longer divides a pointer
  difference by the sector's size for every monster's sight check.
- **`P_UpdateSpecials` divides once an animation**, then steps the frame with a wrap: exactly id's
  `(leveltime/speed + i) % numpics`. Its divide and remainder samples fell from 98 to 28 (oocc's `n816_sdiv32` and `n816_smod32`, called from it).
- **A 32-by-16 divide in assembly didn't pay.** Long division a word at a time, which skips the high word when it is
  below the divisor, ran 2,000 of `P_UpdateSpecials`' divide-and-remainder pairs in 337 ms. oocc 1.10's unsigned C
  took 342 ms, and id's signed C 361. oocc's divide is already close to hand-written, so the gain was in dividing
  less often, not faster. The routine was dropped (the owner, 2026-12-20).
- **DEMO1's game logic: 7.01 tics a second** (2,439 samples), from 6.67. The sight walk is now 45%.


## 20. Input and the main loop (D7, #12)

- **Input** comes from OODOS's events (`in_open` with `INO_TAKE`, `in_read` each tic): `src/oo2/i_input.c`. Keys
  come as USB HID usages with press, release and the keyboard's repeats (`IEF_REPEAT`, dropped: DOOM wants presses
  and releases). Ctrl, Shift and Alt come in each event's modifiers. The mouse gives its movement and buttons per
  event; the driver adds up a tic's movement into one `ev_mouse`, scaled as id's X driver (4 times). With the
  default sensitivity, 512 counts across is a quarter turn exactly. Gamepads give a button mask; the D-pad and four
  buttons map to DOOM's keys.
- **One tic a frame by default** (id's `singletics`, as `-timedemo` runs). The card draws a frame in about 2.5 s of
  machine time, and runs game logic alone at about 40 tics a second on E1M1 without monsters. With id's catch-up,
  a frame would be followed by about 90 tics at once. One tic a frame is paced to 35 tics a second at most
  (outside `-timedemo`), so a quick frame never runs the game faster than real time (D7's review, D7-6).
- **id's renderer calls `NetUpdate` during a frame**, which reads the input and builds commands. With `singletics`
  those commands were thrown away, and the mouse's movement with them (key state survives in `gamekeydown`). So
  `NetUpdate` returns at once under `singletics` (`d_net.c`): it changes no game state.
- **A key tapped within one tic** would be lost: DOOM reads the keys held when it builds a tic. On the card a drawn
  frame is a tic of about a second, so any ordinary tap. The driver holds the release of a key, or of a mouse button,
  pressed in the same tic to the next tic. DOOMTEST checks it, tic by tic, with scripted events
  (`src/test/inputtest.c`): a test on the emulator couldn't. Its own key and click reach DOOM a tic apart unless
  the press lands mid-frame, and that depends on how long a frame takes, so such a test would stop testing anything
  once frames get faster.
- **The walk test** (`make walktest`): every leg ends against a wall or a barrel, so the holds can be generous,
  except a 300 ms step back past E1M1's first barrel. It runs in about a minute. Without Space, the player stays
  at the door (x 1519) and the check fails.

## 21. The screen (D5, #10)

- **On OODOS 2.15 and kit `oo2/0.15`,** which no SDK release carried then: a copy of SDK 0.3.0 with them in place.
  That work (oodos 704752a) was released as OODOS 2.14, and SDK 0.6.0 carries it and the kit (#61,
  [BUILD.md](BUILD.md#the-oo-2-sdk)). OODOS 2.13 passes any CONFIG byte through, so WIDE works on it with kit 0.15,
  but it refuses `VSF_BANK`. Its surfaces then land wherever they fit (a probe's at `$F0C800` and `$F1C200`), and a
  frame drawn by pointer stopped on the screen exactly where its surface crossed a bank. On 2.15 both frames map at a
  bank's start (`$F10000` and `$F30000`), pitch 320.
- **`src/oo2/i_video.c`:** the screen in the card's 640 × 480 mode; two 320 × 240 I8 `VSF_BANK` surfaces; layer 0
  bitmap 256 with `VCF_WIDE`, its vertical scroll 220, so DOOM's 200 rows show in the middle with 20 black rows
  (40 lines) above and below. `screens[0]` is the hidden surface: id draws straight into the card's memory.
- **The flip, then the card's copy.** `I_FinishUpdate` names the frame just drawn in `VID_LAYER`, waits for the
  vertical blank, then has the card COPY it into the other surface, which is hidden now. id draws the status bar
  and the view's border only when they change, so it needs the screen to keep the last frame. In the emulator 60
  copies of 320 × 200 took 20 ms (about a third of a millisecond each), and the flip waits for the next vertical
  blank: up to 16.7 ms, about 8 on average, small beside today's frames. Waiting for it also rounds each frame's
  time up to a whole blank, so `-timedemo`'s and the profile's figures from D5 on don't compare directly with
  earlier ones (D5's review, R4, accepted as a record).
- **The frame is mapped again after each copy:** a draw command that names a surface takes it back from the program,
  whose address then holds no longer (the Programmer's Guide, chapter 8, "The aperture"). The emulator happens to
  keep it, but a card may move it (D5's review, R1). V_Init's screen in RAM is freed once the card's replace it.
- **An error while DOOM holds the screen** closes the video before printing, so the message shows on the screen as
  well as on COM1 (R3).
- **id keeps the screen's address in three places,** which a flipped screen leaves pointing at the wrong surface:
  the renderer's row table (`ylookup`, made once per view size), the automap's `fb` (once per automap) and the
  wipe's `wipe_scr` (once per wipe). On the first run the status bar's panel, its face and the weapon were missing.
  Each now follows `screens[0]`: `R_SetupFrame` remakes the row table when the screen has moved, `AM_Drawer` and
  `wipe_ScreenWipe` take it every call (each marked `OO-2`).
- **The palette** goes through id's gamma table, as id's own drivers did; table 0 isn't identity (it adds 1 to each
  value). The card's entries are 12-bit, each component's top 4 bits.
- **Pixel checks** (`make videotest`). The host build draws the title, the main menu and E1M1's first frame (with
  its status bar), one tic a frame (`-oosingle`, which the card runs by default), and keeps each with its palette as
  shown (`-oohold N FILE`). The card runs DOOM with the same options and holds the same frame on the screen. Every
  one of the frame's 64,000 pixels matched the host's on E1M1. `tools/mkpixels.py` checks 48 points a frame, each a
  different colour from its four neighbours, as many colours as the frame has, and the two bars.
- **What `videotest` doesn't check: the double buffering.** Each held frame is the same as the one before it, and
  the copy leaves both surfaces the same, so a flip that never switched or a copy the wrong way round would pass.
  Either would show at once in play (tearing, or the frame before), so no guard was built for it (D5's review, R2;
  the owner, 2026-12-21, by the skill's rule for new guards).
- **Planted faults,** each caught: the picture a row off (vertical scroll 221) failed the title; no copy after the
  flip failed E1M1's status bar; the palette without the gamma table failed the title.
- **The full-screen pictures** (pull request 2). `tools/mkpages.py` makes each of the WAD's screens as the screen's
  64,000 bytes, in `DOOM.APP`, and `V_DrawPage` has the card load it into the frame's surface with `vid_fload`,
  then maps the frame again. It falls back to decoding from the WAD when the file is missing, or when a PWAD
  replaces the picture. A page loaded so took 123 ms, against 1.85 s decoded: about 15 times faster. The
  intermission maps (`WIMAP`) and the finale's `PFUB` pictures are still decoded; their surface on the card is D6's.
  Planted fault: one byte of `TITLEPIC.PG` changed, and the title's sum in `test/pages.test` changed.
- **The melt wipe.** id's melt moves every pixel on the CPU at every step: from the title into E1M1 it took 11.7 s
  in 3 steps, the columns jumping as each step covered several tics. Now the card draws it (`I_WipeKeep`,
  `I_WipeMelt`): the start and end screens in two more surfaces, and each step as COPY commands, one for each run
  of side-by-side columns at the same height, from the end screen above a column's edge and from the start screen,
  moved down, below it. `f_wipe.c` keeps id's 160 `M_Random` calls (the demos' `rnd` counts them) and the columns'
  arithmetic, and draws nothing itself on the card. The same wipe took 1,179 ms in 19 steps. id's melt runs on the
  tic clock, up to 15 tics before a column starts and about 27 for it to fall, so about 1.2 s on any machine: what
  PLAN.md's first rule of "under a second" couldn't meet (the owner, 2026-12-21, #10).
- **A page screen** (the title, the help screens, the finale's text) has id draw its picture every frame, so the
  last picture loaded stays in a third surface of the card's and is only copied onto the screen again (D5's review,
  F1). The title: 123 ms for its first frame's picture, 27 ms for each after (it was 123 ms every frame). The `.PG`
  files are the bundled `DOOM.WAD`'s pictures: another IWAD in `DOOM.APP` would need its own (F4).
- **The card's memory:** the two screens (320 × 240) and the three kept (320 × 200: the melt's start and end, and the
  last page), 345,600 bytes, allocated at start-up, so a card short of memory stops DOOM there (F2).
- **The melt with the menu open** differs from id's in one way: id leaves what the menu drew in a column not yet
  started or already done, and the card redraws every column at every step, so it shows no trace of the menu's
  earlier frames (F3).
- **The melt was checked once, by hand, not by a committed test** (the owner, 2026-12-21). A temporary build ran one
  tic a step, drew the title as the start screen, and held steps 10 and 25 on the host and the card; at 48
  points and at 4 rows across each column's edge (1,296 and 1,328 points) the card matched id's melt. Planted
  faults, each caught: the start screen a row off, and the end screen a row short. The melt's last frame, the
  level, is in `videotest`'s E1M1 frame: its status bar reaches the screen only through the melt's last step.
- **Caps Lock:** kit 0.15's USB card (firmware 1.2) has no Caps Lock of its own, and the headless emulator starts with
  it off, so the tests no longer press it.
- **The data bank** had 53 bytes too few for a 512-byte palette buffer, so it is on the heap.
  After pull request 2 the bank (`RODATA`, `DATA` and `BSS`, bank 3) ends at `$03FF16`: 233 bytes are left
  (D5's review, F7).


## 22. Game logic speed, PR 2: the sight walk in assembly (#40)

- **The walk is assembly** (`src/oo2/sight.s`): `P_CrossBSPNode` and `P_CrossSubsector`'s loop, calling the side test
  directly. A node is found by shifts and adds (52 bytes a node), not oocc's 16-bit multiply. The part after a
  two-sided line between different floors or ceilings is crossed stays id's C (`P_SightOpening`): it runs for few
  lines, and divides.
- **The side test skips its multiplies where the signs settle it:** left and right are each a product of two 16-bit
  factors, and when their signs differ, or a factor is 0, which is larger needs no product. That is exact.
- **The offsets the assembly reads** are checked when `p_sight.c` compiles (`OO_AT`). The first build caught one:
  oocc makes an enum one byte, so `line_t`'s `validcount` is at 51, not 52.
- **The check:** `-oosightcheck` runs id's C walk (with id's C side test) and then the assembly's on every sight
  check, each with its own `validcount`, and compares the result and both slopes. `test/sight.test` runs 5000 of
  DEMO2's checks (E2M2: its 2,268 segs pass their first bank), about a minute. It caught a planted fault (the wrong line flag for two-sided) at once, as a
  different top slope; DOOMTEST caught a planted fault in the sign shortcut.
- **DEMO1's game logic: 8.9 tics a second**, from 7.0 on main before it (1,927 samples, from 2,440). The walk, the
  side test included, fell from 1,074 samples to 600: it is now 31% of game logic, in one label
  (`_P_CrossBSPNode`, as `ooprof` names the routines inside it). Next: `P_MobjThinker` 8.5%, `P_RunThinkers` 5.7%,
  oocc's 16-bit multiply 4.4%.
- **The data bank** ends at `$03FF67`, 81 bytes more for `-oosightcheck`'s strings and counts: 152 bytes are left.

## 23. The game code checked by oocc alone (#50)

- **audit16 is retired.** It ran clang for the MSP430, which has oocc's integer widths, in a Docker image, from D2 to
  #50. It found the bugs behind nine of the D2 review's findings and 40 more places fixed in the integer pass
  (requirement C2). oocc 1.9's `-W +port32` does the same work in the compiler that builds the code, and has been in
  `make oocheck` since #41.
- **A second compiler disagrees on more than widths.** #40's checks on the sight walk's struct offsets failed under
  audit16's clang, which defines `__OOCC__` but has 2-byte pointers, so every offset after a pointer differed.
  Removing it was the owner's call: "why are we not just using OOCC for everything at this point?" (2026-12-22).
- **What moved to oocheck:**
  - The reviewed list, as `tools/oocheck/reviewed.txt`: 71 entries, each a line one of the 96 port32 warnings
    falls on, with its reason. Of audit16's 86 entries, two were the same lines listed twice, eleven are of the kinds
    below, and two were artefacts of clang's 2-byte pointers (a `ptrdiff_t` and a `uintptr_t`, 32 bits on oocc). An
    entry no warning matches now fails oocheck, as it failed audit16.
  - A warning is reviewed only by its own line, or by an earlier line of the same statement (the review of #50: a
    new warning on the line after a reviewed one passed under #41's three-line window), in the file it names.
  - printf and `I_Error` formats: oocc warns of a format that doesn't fit its argument and of too few arguments, by
    default; oocheck now fails on either, and `I_Error`'s format attribute applies under oocc. The game code has
    none. oocc doesn't warn of too many arguments or an unknown conversion.
- **What is no longer checked:** a value stored into a `boolean` (an `int`, a `long` or a constant out of range) or
  into a one-byte enum (an `int` or a constant out of range): seven such lines when audit16 was retired, each fixed
  or reviewed. And a narrowing cast not widened again (four): the cast says the narrowing is meant, but it still
  drops the high bits. port32 leaves both alone by design. The first is the port's own risk, as the host's enum is an
  `int`: requirement C5 asks oocc for it. oocc 1.13 warns of the enum stores (#61). Under `_Bool` a
  `boolean` store loses nothing, but a field meant to hold a third value is made 1, and no check finds that (§30).
- **Docker** is still needed by `make goldens`, which builds the reference in an i386 image.

## 24. The renderer: column drawers in assembly, low detail (D6, #11)

- **The column drawers are assembly** (`src/oo2/draw.s`): `R_DrawColumn` and `R_DrawColumnLow`, spike S1's loops at
  the screen's stride of 320, 16 rows unrolled. DOOMTEST compares each with id's C on 1,500 random columns, each
  at a random place on the screen. As a record, 200 full-height columns take 252 ms against the C's 801, and 273 ms against 1,081 in low detail.
- **id's low detail broke sprites.** linuxdoom's `R_DrawColumnLow` doubles the global `dc_x` in place, and
  `R_DrawVisSprite` loops on that global, calling the drawer once for each post. A sprite column of several posts
  doubled it again for each one, until id's range check stopped DOOM (`R_DrawColumn: 59 to 59 at 356`). The drawn
  profiles found it at every view size; E1M1's first frame has no such column. Both the C and the assembly now use
  `2 * dc_x` and leave `dc_x` alone, and DOOMTEST fails if either changes it.
- **id's low detail drew spectres and coloured sprites one pixel wide** in the view's left half: it kept full
  detail's fuzz and translated columns. Low detail made the default puts that in play, so `r_draw.c` has a low form
  of each, in C, as the review of D6 asked: DOOMTEST checks each against full detail's drawn at `2x` and `2x + 1`.
- **DEMO1 drawn in low detail** (`make profile-draw`, `-timedemo demo1`, 1,710 tics, a frame each), machine time:

  | View size | Time | Frames a second | Spans | Math | Column drawers | Walls | Sprites | Planes | BSP | Game logic |
  |---|---|---|---|---|---|---|---|---|---|---|
  | 10 | 3,479 s | **0.49** | 60% | 11% | 7% | 5% | 4% | 3% | 2% | 3% |
  | 8 | 2,428 s | **0.70** | 52% | 14% | 6% | 6% | 5% | 4% | 4% | 4% |
  | 6 | 1,714 s | **1.00** | 42% | 17% | 5% | 6% | 6% | 4% | 6% | 7% |

  The shares are of the samples the report names, by the routine sampled: game logic's own share is smaller than
  193 s of the total (below), as its calls to the math and to OODOS are counted there. "Math" is `FixedMul`,
  `FixedDiv` and oocc's 32-bit multiply and divide, whose largest callers are `R_RenderSegLoop` and `SlopeDiv`; "Planes" is `r_plane.c` without the spans. Game
  logic alone is 193 s of DEMO1 (§22), so drawing is about 1.9 s a frame at size 10, 1.3 at 8 and 0.9 at 6.
- **The spans are next.** `R_DrawSpanLow`, id's C, is 1.2 s of each frame at size 10: its texel index takes 32-bit
  shifts of 10 and 16 bits for every pixel, which oocc does a bit at a time. It is the one routine worth more than all
  the rest. The owner's ruling (2026-12-22) left it to C for D6, with the cards and the OO-AP to take it over; an
  assembly span loop, as S1's column loop, is the step before them. P3a made it (§32), and found linuxdoom's low
  detail drew each span twice as wide (§33).

## 25. Sound effects (D8, #13)

- **All of DOOM's effects are on the card from the start.** `SFX.BNK` (`tools/mksfx.py`) holds the 67 samples of
  the 68 effects DOOM's WAD has (683 KB; `chgun` plays the pistol's, and S_sfx's other 40 are DOOM II's). Each loads
  with `SND_FLOAD` straight from the file, and each effect is defined on its sample with `EFFECT_DEF`, numbered as
  `S_sfx` is: 67 of OODOS 2.13's 256 sound objects (requirement A1). `DSSPIDTH`, 33,840 bytes at 11,025 Hz, is
  resampled to 30,693 at 10,000, under the emulator's 32 KB (A3).
- **id's volume is 0 to 15,** not 0 to 127: linuxdoom passes `snd_SfxVolume` with DOS DOOM's `*8` commented out. The
  card's 0-255 is that times 17. **id's priority** is its normal 64 for every effect but a linked one, so nearly
  every effect plays at the card's priority 2.
- **When an effect has ended** comes from the card's `VOICE_DONE` and `VOICE_STOLEN`, which reach DOOM as input events
  (`INK_SOUND`), so `i_input.c` hands them to `i_sound.c`. A handle carries a serial of its voice's, so a voice the
  card has given to a new sound isn't taken for the old one. Events lost, to OODOS's full input queue (`IEF_LOST`,
  on whatever event comes next) or to the card's own ring (`SEV_LOST`), free every voice in DOOM's eyes.
- **The sound events share OODOS's 64-event input queue** with the keys and the mouse, so in a slow tic it fills
  sooner than before, and the overflow handling (every held key released) runs more often. Accepted in D8's review
  (D8-10): a lost key costs a re-press. A queue of its own for the card would end it, if it shows in play.
- **The counters:** each effect's starts, counted in `s_sound.c` before a channel is found, are the game's alone,
  and match the host's on all three demos (`make demotest`, `-oosfxsum`): 306, 238 and 286 starts. After that the
  builds part by design: the host's sound ends at once, the card's plays out. On the card every start was played,
  none refused or stolen, and none found its 8 channels full (`make demotest` requires none refused: a refusal is a
  lost sound; D8-3, accepted); 302, 233 and 272 had finished by the demo's end. A
  planted fault in the card's count, and one that made the card refuse every effect, each failed the test.
- **The data bank** had no room for the effects' tables (152 bytes were left): they are on the heap, and so is the
  test layer's 768-byte palette copy, which leaves 314 bytes.

## 26. Music (D9, #14)

- **What the WAD holds is a score, not sound.** It has 45 `D_` lumps (32 names, 853 KB): MUS, a compact MIDI-like
  list of notes, instrument changes, controllers and pitch bends at 140 ticks a second. It also has `GENMIDI`, 175
  FM instrument patches. On DOS, DMX played the score on the sound card's OPL chip (an OPL2 at 49,716 Hz, mono; an
  OPL3 in stereo with `DMXOPTION=-opl3`). 73 minutes of music in all.
- **Rendered on the host** (`tools/mkmusic/`). Chocolate Doom's DMX emulation, unchanged, plays each song on
  Nuked-OPL3 as DOOM 1.9 on an OPL3 card: 18 voices, each channel hard left, right or centre by its pan. Each song
  renders within 5 ms of its score's length, and the same on every run. All 32 take about 10 s on 24 cores. The
  loudest peak was 14,726 of 32,767, so every song is doubled, with none clipping. The owner listened to E1M1 as OPL2
  mono at 64 and 96 kbit/s and as OPL3 stereo at 96 and 128, and chose OPL3 at 128 kbit/s.
- **MP3 on the card:** `lame` makes 70 MB for the 32 songs. LAME's gapless header carries the encoder's delay and
  padding (576 samples, and the last frame's rest), and the card's decoder (minimp3 in the emulator) takes them
  off, so a song decodes to exactly its rendered length, and a loop has no gap. `GAMES.OOF` grows from 16 to
  128 MB.
- **The CPU moves no music, but DOOM waits for it.** `SND_FLOAD` reads the file by the SD card's DMA into OODOS's
  4 KB buffer, and moves each piece to the card by the sound card's DMA; the caller sleeps meanwhile (oodos
  `oodos2/kernel/fload.s`), and the call returns when the last piece is in. Measured on a quiet host, DEMO1
  (`-timedemo -nodraw`) took 7,084 realtics with music and 6,814 with `-nomusic`, each the same twice: **4.0%**,
  270 realtics over its 58 loads, **about 130 ms a 128 KB load** (about 1 MB/s from the SD card). The music plays
  16 KB/s, so in steady play that is about 1.7% of the time; the rest was the rings filling. A load that returned at
  once and said when it was done (F5) would make it nearly nothing: OODOS 2.18's `snd_fstart` is that load, in SDK
  0.13.0 (#97), not yet used.
- **Paced:** the card sends a NEED whenever its ring has room for a chunk, so the first 2 MB ring, and each loop's
  new one, asked for a load every tic: 16 loads, about 2 s of waits in 16 tics, a visible hitch (D9's review, D9-8).
  DOOM now answers at most one NEED a second (`Pace`, from `I_SubmitSound` every frame): eight times the rate the
  music plays at, so the ring still fills. Paced, DEMO1 took 7,064 realtics against 6,826 with `-nomusic`, each the same twice:
  **3.5%**, 52 loads, none refused, no underruns.
- **The level's load starves the first stream:** id starts the music at `P_SetupLevel`'s top (`S_Start`), before the
  level's lumps are read, and no NEED is answered until the first tic. With one chunk sent at the start, each demo
  had 1 underrun; with eight (64 s), none.
- **The card's streams** (the emulator's OO-2 path, `sound_fw_dp.cpp`): two at once, each with the ring
  `STREAM_OPEN` asks for (at least two chunks), from the 8 MB store. (Revision 3's path caps the ring at 4 MB and
  half the store free; D9 first read that one, and said so wrongly to the owner, corrected on #14.) At 128 kbit/s,
  two copies of a whole song fit in 8 MB, beside the effects, for 30 of the 32 songs: not E1M3 (4.4 MB) or E2M4
  (4.0 MB). So D9 feeds 128 KB chunks into 2 MB rings, and a loop is a second stream on the same file queued by
  `STREAM_NEXT`. A5 asks for the rest: looping on the card, and the full 32 MB.
- **Lost events** (D9's review, D9-1): a lost TRACK would have left DOOM holding a stream the card had closed, and
  the song would have stopped looping. After any loss DOOM asks each stream's state (`STREAM_STATUS`), lets go of
  one closed or played out, and queues the next pass if none is.
- **SDK 0.3.0's `snd_cmd` drops `STREAM_OPEN`'s handle** (0.6.0's, 0.9.0's and 0.10.0's too: its `osl_ptr` gets no place for
  A), so `i_sound.c` makes that call with `os_call` (F4; SDK 0.13.0's `snd_stream_open`, OODOS 2.18, gives it back,
  not yet used).
- **The counters:** the songs started, and a sum of their numbers, match the host's on all three demos (one song
  each, its number the sum: E1M5's, E2M2's and E3M5's). On the card each song played, and looped as it should: DEMO1
  fed 142 chunks (17.8 MB) and went round 5 times, DEMO2 168 (21.6 MB) and 7, DEMO3 206 (26.2 MB) and 9, with no
  underrun. A planted fault in the card's song count, and one that fed no chunk, each failed `make demotest`.

## 27. Saves and settings (D10, #15)

- **id's saves don't load exactly.** A game loaded from one parts from the game that was saved within a few tics,
  because the save leaves out state the game logic depends on:
  - the random index: loading sets the level up again (`G_InitNew`, which clears it), and the level's things draw
    random numbers as they spawn;
  - each thing's `target` (set to none on load) and `tracer` (kept as a stale pointer), the player's `attacker`,
    and each sector's `soundtarget`;
  - the think order: things are saved first and specials after, and both draw random numbers as they think;
  - the order of each sector's and each map block's things, which decides what a collision or splash damage meets
    first;
  - floor and ceiling heights, as whole units, and `floorz` and `ceilingz`, which the load takes from the thing's own
    sector where `P_CheckPosition` may have found another's;
  - a platform in stasis, left out, although the load takes one.

  The owner chose exact saves (2026-12-23): id's records stay, in id's order, and after their `0x1d` the port saves
  what they leave out (`P_ArchiveOO`). Targets and tracers are thing numbers in the things' own records, as their
  states are indices. The version string is the port's own (`version 109 ooc` on the card), so a PC DOOM save is
  refused rather than misread. A card's save holds oocc's layout (16-bit ints), so it won't load in PC DOOM, nor the other
  way: id's saves were never portable either.
- **Streamed:** id built a save whole in `screens[1]+0x4000`, which since D2 has room for 47,616 bytes; a save may be
  180 KB, and no object on the OO-2 is over 64 KB. A save is now written as it is made, through a 16 KB buffer, and
  read the same way (`P_SaveRoom`, `P_LoadRoom`). Whole 4-byte words go each time, so `PADSAVEP`'s padding, counted
  from the buffer's start, is the file's.
- **Sizes** (a record): on the card, E1M2's save at tic 500 is 61,276 bytes. On the host, with 64-bit pointers, the
  saves are 78 to 105 KB: E1M2 about 83 KB, DEMO2's E2M2 105 KB.
- **Where:** `SYSTEM:/Data/DOOM/`, made the first time it is asked for: the saves (`doomsav0.dsg`–`5`) and the
  defaults, `DOOM.CFG`, in id's format, written at quit and read at start. `GAMES:` stays read-only.
- **The data bank:** the save code overflowed it by 476 bytes. id's files each carry an RCS version string
  (`static const char rcsid[]`) that nothing reads, 2,826 bytes in 58 files; `tools/oo2link.py` now leaves them
  out at link time, with id's source unchanged.
- **The tests:**
  - `make savetest` (host): tools/mkdemo.py's scripted E1M2 run, saved at six tics and loaded at each, and DEMO1-3
    at their middle, on the host build and on it with a 1 KB buffer. Every tic from the load to the demo's end
    equals the straight run's: 32,064 tic lines. Saving changes nothing in the run that saves.
  - `make cardsavetest` (logic, the Done line): on the card, the E1M2 run saved at tic 500, then loaded and played
    to its end, in one boot, against the host: 1,500 tic lines match.
  - `make settingstest` (cards): through the menus, the screen one size smaller, the music one step quieter and a
    game saved as OOTEST, then quit; a second run has screen 8 and music 7 from `DOOM.CFG`, and the Load menu lists
    OOTEST.
  - Planted faults, each caught: on the host, P_Random's index not restored (the load's first tic differs), targets
    not restored (the next tic), and the last write's last bytes dropped (the load stops: "Bad savegame"); on the
    card, P_Random's index not restored, and the screen size not written to `DOOM.CFG`.
  - `-oodumpat T` (host) prints the whole game state at a tic, so two runs that part show the first field that
    differs. A straight and a loaded run's dumps are the same but for M_Random's index, which the load's screen wipe
    draws from and the checksums leave out.
- **Still not saved** (D10's review, D10-4 and D10-5), none of it in DOOM.WAD's single player:
  - fire flicker (sector type 17, `T_FireFlicker`), which id never saved either: it draws random numbers, so a load
    on a map with one would part from the game saved. No map in DOOM.WAD has one; DOOM II's and others' do;
  - switches waiting to flip back (`buttonlist`): after a load a pressed switch stays as it is;
  - DOOM II's boss brain's targets, and deathmatch 2's item respawn queue.
- **A save that fails is removed:** a write that fails stops the writing, and the file goes, as does a save over
  id's 180 KB (id: `I_Error`); the player sees "game not saved". A save cut short fails to load ("Bad savegame")
  rather than reading what isn't there. The version string names the machine (`ooc` the card's, `ooh` the
  host's), so neither loads the other's.
- **A save's time** (a record, `-oosaveat`'s `ms`): on the card E1M2's at tic 500 took 2,771 ms. Numbering each
  thing by a walk of the thinkers was a part of it; numbered once, sorted, and found by a binary search, it takes
  2,085 ms. Split on the card (2026-12-23, E1M2 at tic 500, 61,276 bytes, by `I_GetTime` in 1/35 s steps, in a
  one-off build that is not committed): **building the save about 1,086 ms (52%), `M_Write` 685 ms (33%, about
  89 KB/s), opening and closing the file 314 ms (15%).** The write is a third of it, so nothing is asked of OODOS
  now. id's DOOM pauses for a save too: this is one pause, when a slot is chosen.
- **`remove` is the port's:** the save code's `remove` first came from the SDK's library, whose `remove` calls its
  `unlink` and brings in its `close`, beside `src/oo2/posix.c`'s: a duplicate, and the link failed. `posix.c` now has
  `remove` too, over `fs_delete`. The library builds only `close` and `unlink` of the POSIX file calls, so
  `posix.c` stays until it builds the rest (requirement C6, the owner, 2026-12-23). oocc 1.13 (SDK 0.6.0) builds
  them all, each a module of its own, and `posix.c` went (#61).
- **Two things learnt about the card's tests:**
  - in `oo2-test`, `key down X` and `key up X` hold and release X, so `key down` alone presses nothing: the down
    arrow is `key down down`, then `key up down`;
  - a `wait` halts the machine where its text ends, so the debugger's lines can split a line DOOM is printing. A
    test waits for a line of its own after the one it reads (`oosettings: done`).

## 28. The software baseline (D11, #16)

- **Slow motion stays** (the owner, 2026-12-23, choice (a)): DOOM runs one tic a frame, id's `singletics`, paced to
  35 tics a second at most, as since D7 (§20). On the card a drawn frame takes 1 to 2 seconds (0.49 frames a second
  at view size 10, 0.70 at 8, 1.00 at 6, in low detail: §24), and game logic alone runs at about 9 tics a second
  (8.9 in DEMO1: §22). id's catch-up to real time (`-oorealtime`) would run seconds of game between two pictures, and
  a key held for one frame would carry the player far. So the game plays exactly, slowly: every tic is seen. Nothing
  changed in the code for it. The frame rate is the requirements' work (Phase B), not this unit's.
- **What the owner is given:** a card image for their own use (it carries the WAD, so it is never published), to play
  E1M1-E1M3 in the Mac app with sound and music (spec, "Verification", 5), with how to play it in docs/BUILD.md,
  "Playing it". Saves and `DOOM.CFG` go to `SYSTEM:/Data/DOOM/` (§27).
- **The build number,** the oocs way (oocs `docs/releases.md`, "Pre-release versions"): DOOM prints `One Off Doom
  baseline beta build 1` after id's banner, on the card and the host, from `doom/oobuild.h`. Every card handed to
  anyone has a build of its own, so two cards with one number are the same card; a later card raises the build
  first, by a one-line commit. `title.test` checks that the card prints the host's line. Once accepted, the baseline
  is tagged `baseline-1`.

## 29. The profile build (P1, part 1, #17)

- **The counting** is [profile.md](profile.md)'s method: `make PROFILE=1`, each part of requirements.md's table
  timed by OODOS's `TM_MS`, the timebase's milliseconds. `TM_TICKS` was the plan's word, but its tick is 10 ms, for
  the same call. Each tick of the clock goes to the part running, so the parts add up to the frame by construction;
  the check that they do (`tools/frameprof.py`) guards the printing and the reading, and B, the frames that end inside
  a part, guards the nesting. Planted faults, each caught: a part's time dropped (the parts added up to 4,796 of
  6,316), a fill's exit left out (B 4,888), a part missing from a line, and a log with no frames lines.
- **Byte for byte:** without `PROFILE=1` the macros are empty and `DOOM.816` is main's. The first try wasn't: id's
  `Z_ChangeTag` checks its block and names its line by `__LINE__` (`z_zone.h`), so a line added above a call in
  `g_game.c` or `r_plane.c` changed a constant in the code. After the review (P1-3), no probe has a line of its own,
  in any file, and `make oocheck` fails on one that does (`tools/oocheck.py --probes`): a line rule, not a compare
  with main's build, as it needs no second build and covers every file. A probe planted on its own line of
  `g_game.c` failed it, and that build differed from main's.
- **The counting's cost** (measured, SDK 0.3.0): a fill call's entry and exit, as the draw code makes them, cost
  about 2,690 cycles for a column and 2,640 for a span, about 1,150 in the fill and 1,500 in the part around it,
  where a bare entry and exit cost 2,240. The first count timed only the bare pair, and took nothing off: the review
  (P1-1) found the fill and its part read high. Now the calls of each fill are counted and the tool takes their cost
  off, in a row of its own: about 5% of the frame, and walls' cycles a pixel 30-50% lower than the first trial's,
  sprites' about 60%.
- **The review's other fixes** (#17, the owner's rulings, 2026-12-24): the sky is a fill of its own (it had been in
  the spans', and its drawer is about 13 times cheaper a pixel: 76 cycles against 980); the end line carries the totals, so a lost line fails the
  tool; a melt's frame is left out and counted, wherever it falls; a fill from a part with no fill of its own is a
  "bad fill" the tool fails on; the SDK's label can't come out empty; and the static category links the profile
  build and runs the tool's self-test.
- **The E3 scene** is E3M6's start: run from each E3 map's start on the host's profile build, turning a circle, it
  had 20 monsters and 89 sprites in view where the next had 8 and 34 (profile.md, "The scenes").
- **The build hosts couldn't build the card at P1:** the fleet's gate tool ran the profile card's build on a host, with an
  x86_64 SDK 0.3.0 and the kit 0.15 overlay (the same files as this machine's, by their sums) and the WAD synced. It
  compiled and linked, the code banks the same sizes as here, then stopped at the music: the gate's image has no
  `lame`. Met on 2026-12-28 (#86): heavy runs are jobs on the fleet's Actions runner, in the repository's own
  builder image, which has `lame` (docs/BUILD.md, "On the runner"); the fleet's gate tool is no longer used here.

## 30. SDK 0.6.0: oocc 1.13, and `boolean` a `_Bool` (#61)

- **The library's file calls** (requirement C6) replace `src/oo2/posix.c`; `read` and `write` give a 32-bit `ssize_t`,
  kept in one (`m_misc.c`, `m_menu.c`).
- **port32's new warning** (C5) found eleven stores into a one-byte enum in id's code, each fitting (reviewed in
  `tools/oocheck/reviewed.txt`), and one in the port's (`src/port/oodata.c`, a sprite number from the port's PWAD).
- **`typedef _Bool boolean`** (C3, the owner, 2026-12-25): each store is 0 or 1, so none can lose a flag in its low
  byte. Three of id's fields held a third value, which a `_Bool` makes 1:
  - `spriteframe_t.rotate`: -1, from `R_InitSprites`' memset, for a frame with no patches; now a `signed char`;
  - `animdef_t.istexture`: -1 ends the animations' table. As a `_Bool` the walk stops at the first texture, and only
    the flats animate. Now a `signed char`, and the host category checks the count (`tools/animcount.py`: 13 on the
    registered WAD);
  - `deathmatch`: 2 for `-altdeath`, in a demo's header and the net game's start too. Now an `int`, as
    `weaponowned` is.

## 31. `dirtybox` was 8 bytes, and `M_AddToBox` wrote 16 (#64)

- **The bug:** `v_video.c` declared `int dirtybox[4]`, and `V_MarkRect` passes it to `M_AddToBox`, which takes a
  `fixed_t*`. Under oocc that is 8 bytes written as four 32-bit values, so every `V_MarkRect` wrote the box's left
  and right edges into the 8 bytes after it. id's `int` was 32 bits, so id never saw it. Since D1; found by #61's
  review. Now `fixed_t dirtybox[4]`; the array is 16 bytes now, 8 more of the data bank.
- **What lay there:** the labels (`build/DOOM.lbl`) and `v_video.s`'s BSS put `usegamma` (2 bytes) right after
  `dirtybox`, then `oopages[0]` (its `lump`, 2 bytes, and `data`, 4). The left edge, the smallest x marked, went
  into `usegamma` and `oopages[0].lump`; the right edge, the largest, into `oopages[0].data`.
- **What it did,** read from the running card with the emulator's debugger (`fetch`): `oopages[0].data` became 319
  at the first frame, and `usegamma`, raised to 2 by F11, went back to 0 at the next mark left of x = 2 (here the
  view's border, redrawn under the quit menu; the automap, a page and the wipe mark from x = 0 too). So the gamma
  setting didn't hold on the card: a visible effect. A gamma read from `DOOM.CFG` would go the same way at the first
  mark (read from the code, not run). With the fix, the same run keeps it (2, then 3). `oopages[0]` looked taken by
  lump 0, which no page is, so the cache had 15 slots for its pages (10 in `DOOM.WAD`, and a page from DOOM.APP on
  the card is never cached there): no visible effect. The demos and goldens run at gamma 0, so no test saw it.
- **The check:** oocc warned of it, "Incompatible pointer conversion to 'long *' from 'int *'", and `make oocheck`
  only counted it. It fails on that warning now. The two at `V_MarkRect` were the only ones in the game code, and in
  all of `DOOM.816`'s 71 files. The rule covers id's game code only (`doom/*.c` but `doom/i_*.c`), not the port's
  own C (`doom/i_*.c`, `src/oo2`, `src/port`): extending it is issue 68.
- **Since #68** oocheck compiles the port's own C in `DOOM.816` too (11 files: `doom/i_main.c`, `src/oo2`'s seven,
  `src/port/oodata.c` and two of `host/`), with the fatal rules only, not port32. None trips a rule. A planted
  `int*` for a `fixed_t*` in `src/oo2/i_system.c` failed it, and was taken out.

## 32. The span drawers in assembly (P3a, #73)

- **`R_DrawSpan` and `R_DrawSpanLow` are assembly** (`src/oo2/draw.s`, beside the column drawers), id's step for
  step: the texel `((yfrac >> 10) & (63 * 64)) + ((xfrac >> 16) & 63)`, `ds_colormap[ds_source[spot]]`, both
  fractions stepped by `ds_xstep` and `ds_ystep`. id's C stays in `r_draw.c` as `R_DrawSpanC` and `R_DrawSpanLowC`,
  the reference, and draws a span id's RANGECHECK refuses, which stops DOOM with id's message, as the columns do.
- **What is stepped:** only bits 0-21 of each fraction decide the texel, and a carry runs only upwards, so each is
  stepped as far as that and no further (S1's rule for the columns):
  - x in two words, its high word masked to its 6 bits after every step;
  - y shifted left by 6, so its 6 bits are already where the texel's index wants them, bits 6-11 of its high word:
    the index is one AND and one OR. Its high word isn't masked, as its low 6 bits are y's fraction's bits 10-15.
  - The masked high word leaves the accumulator's high byte 0, so the 8-bit texel goes straight to an index.
- **The loop:** 16 pixels unrolled, entered at the pixel that leaves whole blocks, by a table of entries. The screen
  is reached through DBR set to the bank below dest's and offsets $FFF0 + i, as the 65816's absolute,X carries into
  the next bank: so X never goes below 0, whatever the span's start. About 91 cycles a step in the loop (96 in low
  detail, which stores each pixel twice), by the instruction count.
- **How exact:** DOOMTEST draws 1,000 random spans of each detail both ways, every length at every place on any
  row, steps of every size and sign, any starting fraction, random flats and colour maps, and compares the span's
  row, the row above and the two below, byte for byte, then the ds_ globals, then the two screens whole. They are
  the same. A flat is kept inside one bank, at the data bank or a bank's last 4,096 bytes: no object crosses a bank
  (§4), and id's C indexes within the bank, so a flat across one would read differently in the two (the first run
  of the test put one there, and failed on it).
- **The hand-off to id's C, at its edges** (A6, #74): a call id's `RANGECHECK` refuses goes to id's C, which calls
  I_Error. DOOMTEST's I_Error printed FAIL, so no case had tested the boundaries. It has an expected mode now, which
  longjmps back to the case, and each drawer, assembly and C, is run at the edges, each case's expectation read
  from `r_draw.c`, not from `draw.s`:
  - the columns, both details: `dc_x` 319, 320 and -1; `dc_yl` 0 and -1; `dc_yh` 199 and 200; `dc_yh` one less
    than `dc_yl`, which draws nothing, and two such with `dc_yl` -1 and `dc_x` 320, which return before the check,
    as id's count comes first; and 32-bit values with their high words set, which `draw.s` decides on: `dc_yh`
    65586 and 40000, `dc_yl` and `dc_yh` 65546 and 65556 (each refused), and `dc_yl` 100000 over `dc_yh` 150 (a
    count under 0: it returns);
  - the spans, both details: `ds_y` 199, 200, 201 and -1; `ds_x2` 319 and 320; `ds_x1` 0 and -1; `ds_x2` one less
    than `ds_x1`; `ds_x2` 32767; and `ds_x2 - ds_x1` past 16 bits, both ways. Those two are refused by another of
    id's tests (`ds_x1 < 0`, `ds_x2 >= 320`) whatever the subtraction gives, so they don't show `draw.s`'s overflow
    correction.
  - Then the two screens are compared whole, and a case that draws has its first pixel checked, set to another
    colour first. A failure names what failed: I_Error, the screens or the first pixel.
  - **What it shows:** each case reaches I_Error where id's check does, and not where it doesn't. A bound made too
    tight, sending a call id draws to the C, draws the same and isn't caught by this test: it costs only speed.
  - The low-detail column at `dc_x` 319 is let through by id's check, which tests the full width, and reads
    `columnofs[638]` and `[639]`, past its 320, as id's C does; the test's tables are one array, row after row, so
    it draws at the screen's columns 319 and 320, inside the screen. The low-detail span at `ds_x2` 319 reads
    `columnofs[0]` only and runs on by its count, 640 bytes, into the next row.
  - **`ds_y` 200** is id's own edge: `(unsigned)ds_y > SCREENHEIGHT` lets it through, one row past the screen, and
    `draw.s` does the same. The test's row tables have a 201st entry for it, row 200 of each screen's bank (at most
    row 203 with the view's offset, inside the bank and the screens' compare), and it draws there without I_Error.
  - Shown to fail: with the span's `cmp #SCREENWIDTH` made `SCREENWIDTH + 1`, DOOMTEST failed at `ds_x2` 320 (the
    assembly drew the span, the C stopped), then put back.
- **The cost,** DOOMTEST's timing at 10,227 cycles a ms, 200 spans each, from passing runs: the gate's for the first
  two rows, and for the third a run before the fix (§33) with the flat in the data bank:

  | Drawer | The assembly | id's C | Cycles a pixel, assembly | id's C |
  | --- | ---: | ---: | ---: | ---: |
  | `R_DrawSpan`, 320 pixels | 626 ms | 2,369 ms | 100 | 379 |
  | `R_DrawSpanLow`, 160 pixels (each drawn twice) | 351 ms | 1,585 ms | 112 | 507 |
  | `R_DrawSpanLow` with linuxdoom's count (§33) | 656 ms | 3,115 ms | 210 | 996 |

  A low-detail pixel is counted as the profile counts it, once for its two bytes. P1's 981-984 cycles a pixel was
  the last row's C. The assembly with the count fixed is 8.8 times faster than P1's 981-984 (8.9 against this
  test's 996): the two factors multiply, 2.0 from the count (996 to 507 in C) and 4.5 from the assembly (507 to
  112).
- **What the hardware will replace:** V8 (DRAWSPANS) takes the spans to the video card once it lands.

## 33. linuxdoom's low detail drew each span twice as wide (P3a, #73)

- **The bug:** linuxdoom's `R_DrawSpanLow` doubles `ds_x1` and `ds_x2` and takes its count after, so it draws
  2 × (ds_x2 − ds_x1) + 1 steps of two pixels from 2 × ds_x1: 4n − 2 bytes for a span of n, where 2n are its own.
  The floors and ceilings are drawn after the walls (`R_DrawPlanes` after the BSP's walk), so the extra bytes paint
  the plane over the walls to its right: 2n − 2 bytes past its own 2n, up to 318 (638 drawn in all), into the next
  row at the widest. DOS DOOM's assembly and
  Chocolate Doom take the count before the doubling.
- **Where it showed:** the OO-2 draws in low detail by default (D6), so every frame the owner played had it: in
  E1M1's first frame the pillars and walls left of the view's middle were covered by the ceiling and the water. No
  test saw it: the low-detail pixel test compares the card with the host build, which runs the same C, and the
  demos and the reference are drawn at full detail.
- **The fix:** `R_DrawSpanLowC` and the assembly take the count before the doubling (`/* OO-2 */` in `r_draw.c`).
  `ds_x1` and `ds_x2` are still left doubled, as id leaves them: `R_MapPlane` sets both before every span and
  nothing reads them after (the profile's count reads them before the call). Nothing committed changed: the
  low-detail pixel test is made from the host build at build time.
- **Only planes' pixels changed.** The host build was run in a scratch copy that records, for every pixel, which
  part drew it last (a wall's column, a sprite's or the weapon's, the sky's, or a plane's span), at low detail, on
  the first frame of seven levels, before the fix and after:

  | Level | Pixels changed | Their writer before | Their writer after: wall | plane |
  | --- | ---: | --- | ---: | ---: |
  | E1M1 | 2,222 | plane, every one | 2,010 | 212 |
  | E1M3 | 3,900 | plane, every one | 102 | 3,798 |
  | E1M7 | 992 | plane, every one | 992 | 0 |
  | E2M2 | 5,990 | plane, every one | 5,634 | 356 |
  | E2M7 | 7,008 | plane, every one | 3,222 | 3,786 |
  | E3M1 | 0 | (no plane in view) | 0 | 0 |
  | E3M6 | 384 | plane, every one | 308 | 76 |

  Every changed pixel was a plane's overrun before: after, it is the wall that was there (shown again), or the
  plane's own texel where one span had run over another's. No pixel a wall, sprite or the sky drew last changed,
  and none drawn by anything else. The frame before the fix was the uninstrumented build's, byte for byte.
- **What it gains:** low detail's spans draw half the steps: 996 cycles a pixel to 507 in C, and 210 to 112 in the
  assembly (§32).

## 34. The logic's hot paths in assembly (P3b, #73)

- **What is assembly,** to oocc's LARGE convention, each with id's C kept beside it as its reference and as the path
  for every case the assembly doesn't take:
  - **`P_RunThinkers` and `P_MobjThinker`** (`src/oo2/think.s`): the walk is id's, from `thinkercap.next` to
    `thinkercap`, freeing a thinker whose function is -1 and reading the next after the call. A mobj's thinker is
    taken in the walk with no call; any other function is called as oocc calls through a pointer. `P_MobjThinker`
    takes the common case: no momentum and no lost soul's flight, on its floor with no momentum up or down, and its
    tics neither 1 (a new state) nor -1, or -1 when no nightmare respawn is counted. Anything else goes to id's C,
    `P_MobjThinkerC` (`doom/p_mobj.c`), with nothing changed, so the slow cases are id's exactly. id's walk is kept as
    `P_RunThinkersC` (`doom/p_tick.c`).
  - **`R_PointOnSide` and `R_PointInSubsector`** (`src/oo2/point.s`): id's side test, the axis cases, the sign test,
    then the two `FixedMul`s; the walk down the nodes finds a node at 52 n bytes and a subsector at 8 n by shifts and
    adds, where the C called oocc's multiply. id's C is kept as `R_PointOnSideC` and `R_PointInSubsectorC`
    (`doom/r_main.c`).
  - **`P_BlockLinesIterator` and `P_CheckPosition`** (`src/oo2/blocks.s`): the block's bounds as unsigned compares,
    the blockmap's offset by a 16-bit multiply of shifts and adds, a line's address in its bank as `lines + (n << 6)`
    (§4: a line is padded to 64 bytes), `validcount` checked and marked, and the function called through a pointer.
    `P_CheckPosition` sets the `tm` globals and the box, finds the subsector, and walks the blocks as id's does,
    calling id's `P_BlockThingsIterator` with `PIT_CheckThing` and its own `P_BlockLinesIterator` with
    `PIT_CheckLine`. id's C is kept as `P_BlockLinesIteratorC` (`doom/p_maputl.c`) and `P_CheckPositionC`
    (`doom/p_map.c`). Every offset the assembly reads is checked by an `OO_AT` typedef in the C when it compiles.
  - **`P_UpdateSpecials`' animations** are stepped rather than divided, in C (below).
- **What stays id's C:** `PIT_CheckThing`, `P_BlockThingsIterator` and `PIT_CheckLine`, about 62 k cycles of DEMO1's
  tic at the start, 31 k at twice the speed, 3% of the tic, and 4 samples (about 1 k at twice the speed) in E3M6's fight (the owner, 2026-12-27, #73:
  "as recommended"; requirements.md, "The port's own work").
- **The gain** (profile.md, "P3b's figures"): DEMO1's tic from 1.197 M cycles to 0.992 M, 17.1% off; E3M6's from 1.125
  M to 1.029 M, 8.5%. The thinkers are 2.0 times faster, the point routines 3.5, the blockmap's routines 2.1 and the
  animations 2.0, in DEMO1.

### How each is shown to be id's

- **The owner's ruling** (2026-12-27, #73): a routine's proof is a planted fault caught by the existing tests; a
  compare mode is written only when that can't be shown, and the owner is asked first. The demos syncing on the card
  is already the proof the logic works (CLAUDE.md, "What verify means here"): a routine whose every result a demo
  depends on is shown by a fault the demos catch.
- **How it came to that:** the first two steps were written with compare modes, and step c's, `-ooblockcheck`, which
  ran id's C after the assembly on every `P_CheckPosition` and compared the two, failed twice on bugs in the check,
  not in the assembly:
  1. **`validcount` stepped twice:** C's replay started from the assembly's end, without `validcount` put back, and
     stepped it again, so the two noted counts always differed by 1. Fixed (put back before the replay), then:
  2. **A pickup between the two:** at DEMO3's tic 3000 the player's `PIT_CheckThing` picked up an item in the
     assembly's pass, which changed the player's flags before C's replay read them. A check that replays a routine
     with side effects has to undo them first, which is more code to check than the routine.
  The owner then ruled the check out of scope, and it was taken out.
- **What is kept:** `-oothinkcheck` and `-oopointcheck`, written before the ruling, each running id's C beside the
  assembly and stopping DOOM on the first difference (`Error: P_RunThinkers`, `P_MobjThinker`, `R_Point`). Their
  state is one block of the zone, as the profile build's data bank had no room for it. They run by hand, `make
  comparetest` (all three demos with both checks, about 32 minutes here), not in the gate (BUILD.md). All three
  demos passed it, about 2.1 million thinker steps among them (DEMO3 alone a million).
- **The nightmare respawn's branch is checked by hand:** no demo runs with `respawnmonsters` on, so the fast path's
  test for a monster's corpse (tics -1) at nightmare goes to id's C in none of them. One run of `-oothinkcheck` on the
  card covers it: tools/mkdemo.py's E1M2 run of 3,000 tics with its header's skill byte made 4 (nightmare, `-skill 5`),
  a scratch demo not committed. It passed on 12109fe's code (e18e991's, and the checks' shrunk zone block since
  a7db3c4): 800,000 thinker steps the same, and its 3,000 tics match the host build's (`tools/demosum.py --logic`). The branch made to ignore
  `respawnmonsters` was caught at `Error: P_M` (the thinker check's message) after 50,000 steps, and taken out. `-oopointcheck` last ran,
  in `make comparetest`, on 98818c8's code, before the block shrank.
- **The faults planted,** each caught and then taken out (the binary after was the clean one's):
  - `think.s`: a compare against 1 made 2: `comparetest` stopped at `Error: P_`.
  - `point.s`: a side's branch to 1 made a branch to 0: `comparetest` stopped at `Error: R_`.
  - `blocks.s`: `P_CheckPosition`'s upper block bound for the things made the box's own, without `MAXRADIUS`: DEMO1 out of sync at tic 335;
    `P_BlockLinesIterator` going on when the line's function says stop: DEMO1 out of sync at tic 108 (`make
    demotest`).
  - `P_UpdateSpecials`: a wrap to 1 rather than 0: `-ooanimtest` stopped at `P_AnimTest: animation 3 at leveltime 8:
    1, id's 0`.

### `P_UpdateSpecials` without a divide

- **id's frame** for an animation is `(leveltime / speed + i) % numpics`. #40 found it once an animation and stepped
  it over the pictures; P3b takes the divide out of a tic of play too.
- **Why it is exact:** each animation keeps the last leveltime seen, its remainder `r = leveltime % speed`, and its
  frame `k = (leveltime / speed + basepic) % numpics`. At leveltime one more than the last, as each tic of play is
  (`P_Ticker`), r steps, and at speed it goes to 0 and the quotient steps: so r stays the remainder. When the quotient
  steps, k steps with a wrap at numpics, since `(q + 1 + b) % n` is `((q + b) % n + 1) % n` when every term is 0 or
  more: leveltime counts up from 0, speed and numpics are 1 or more, basepic is a lump's number, so C's `%` is the
  mathematical remainder. Any other leveltime (the first seen, a level's start, a game loaded) divides, as id's did.
  So the frame is id's at every leveltime an `int32_t` holds, each tic or after any jump.
- **The test:** `-ooanimtest`, on the host only (the card's data bank has no room for it), in `make hosttest`:
  every animation, twice at each leveltime, over 0-4,000, 1,000,000-1,004,000, the last 4,000 an `int32_t` holds, a
  jump back to 1,234-5,678 as a game loaded does, and 0-100 as a new level: 430,274 frames of 13 animations, as id's.
  The code it runs is the card's C.

### "Other" is the music's feeding

P3b's start split P1's "other" (profile.md, "P1's "other", split"): 88-97% of it is the music's feeding, the
synchronous 128 KB `SND_FLOAD`s the card's stream asks for: 55.1 of E1M1's 58.3 ms a frame, 20.8 of DEMO1's 23.6 and
90.8 of E3M6's 93.9. That is the CPU waiting on a load, which A5 (#14: the song held and looped on the card) takes
away; the loop's own work, input and the sound effects are 0.02 M cycles a frame or less each.

## 35. The sight check on the OO-AP (spike S4, #71)

[spikes/s4/README.md](../spikes/s4/README.md) has the method, the check and every count. Each figure is marked
*measured* (a run), *derived* (computed from measured figures, with what it assumes) or *estimate* (resting on a figure
no one has measured).

- **A program can't send the OO-AP a job under OODOS 2.14,** so the job's round trip wasn't timed (*measured*: a probe
  on SDK 0.9.0, kit oo2/0.15, OODOS 2.14.1). With the emulator's `--ooap` the card is fitted, `AP_INFO` gives its
  firmware the host contract 0.2 and its feature byte 2 `OOAP_F_JOBS`, and `AP_OPEN` and `AP_CLOSE` work. But JOB is a
  command of the card's device protocol, sent in its ring with its operands in vector memory by handles, and OODOS's
  group `$15` gives the holder the scalar unit only: "its jobs, isn't a device in 2.14", and the holder "never writes
  ... the protocol's registers, from `+$080`" (the Programmer's Guide, chapter 7). `oo2-test` can't turn the switch on
  either: it runs the emulator without `--ooap`. So M6's latency stays an *estimate*, and M6 gains a need: a program's
  way to the job path at all, by OODOS or by the low-latency registers M6 proposes (ooap-requests.md, M6). The
  protocol's registers aren't driven from the program (the owner, 2026-12-27, #71): DOOM issue 80 (S4b) times it with oodos issue 272's OO-AP jobs for the holder and oocs issue 63's `oo2-test --ooap`, both delivered in SDK 0.13.0 (#97) and not yet used.
- **The overlay's walk is exact on the card's arithmetic, and on the fields of the layout it reads** (*measured*, on
  the host: a node's partition and children, a subsector, a seg, a line's points, flags, sides' sectors and mark, a
  sector's heights; a line's box and slope type and the blockmap are laid out but not read). The model,
  `P_CrossBSPNode`, `P_CrossSubsector`, `P_DivlineSide` and `P_SightOpening`'s slopes on M7's packed tables, cooked
  from the WAD's lumps, in wrapping 32-bit integers with FixedMul and FixedDiv as VFXMUL and VFXDIV, gave id's answer,
  both slopes and `sightcounts` on every sight check of the three demos: 37,618 in DEMO1, 48,403 in DEMO2 and 65,014 in
  DEMO3. Each part of the check was seen to fail, by a fault planted and then taken out: the answer (the side test's
  `right <= left`, DEMO1's 11,531st check), a slope alone (the top slope + 1, the 89th), `sightcounts` alone (a REJECT
  counted twice, the 3rd); and a demo cut short (an exit at 500 tics, no `timed` line).
- **The questions a tic** (*measured*, in tics of play; DEMO1 / DEMO2 / DEMO3):
  - sight: 22.0 / 20.6 / 16.8 checks, of which REJECT answers 22% / 43% / 20% on the CPU, so **17.2 / 11.8 / 13.5
    questions** reach the card; at most 34 / 38 / 33 in a tic;
  - a point's subsector: **15.5 / 14.3 / 6.0 walks** (`P_CheckPosition`'s, and `P_SetThingPosition`'s from
    `P_TryMove`, `P_SpawnMobj` and the rest; the respawns' and `G_CheckSpot`'s give none here), 8.8-9.4 nodes a walk;
  - the blockmap: 9.6 / 8.7 / 3.4 `P_CheckPosition`s, of which **8.1 / 7.9 / 3.0 reach the line pass**, BLOCKLINES's
    question: 1.5-1.8 cells and 5.7-9.3 lines tested a question, and 0.3-0.5 hits, at most 7. No question of the three
    demos had more than 8 hits, so M6's 18-byte reply never overflowed;
  - **in all, 40.8 / 34.1 / 22.4 questions a tic**, an upper bound: `P_TryMove`'s `P_SetThingPosition` walks the point its `P_CheckPosition` just walked, and the CPU has that answer already; P2 derived about 47 in DEMO1. P2's two derived counts, about
    12 subsector walks and about 13 box checks, measure 15.5 and 9.6.
- **What a sight question visits** (*measured*, on average; the most in one): 11.5-13.0 nodes (77), 2.5-3.7
  subsectors, 7.3-10.3 segs (174), 6.7-9.2 lines tested (145), 30.6-40.2 side tests (445), 1.1-1.4 lines crossed, and
  0.3-1.0 divides. So the overlay's walk is about 40 side tests in DEMO1: each a subtract pair, two 32-bit multiplies
  and a compare (M8.3).
- **The sector writes are few** (*measured*): 0.05-0.20 sectors' heights a tic changed between questions, written to
  the card before the next.
- **The waiting, at M6's latencies** (*derived*: the measured 40.8 questions a tic in DEMO1, an upper bound, the
  latency an *estimate*; so each figure here is an upper bound too): at most 1,427 questions a second at 35 tics, so 1.4% of the CPU's second at 10 µs a question, 7.1% at 50 and
  28.5% at 200: 0.004 / 0.021 / 0.083 M cycles a tic left on the CPU, where the stack has 0.005 / 0.024 / 0.096.
- **Vector memory, every map** (*measured* from the WAD's lumps, in M7's layout): all 27 maps fit the 256 KB. The
  largest is E2M7, 93.1 KB (162.9 KB left), then E2M2 87.3 and E1M6 78.7; the median map is 54.4 KB, and 16 of the 27 need under 56 KB. E3M6's
  blockmap is the largest, 21,418 bytes.
