# One Off Doom: plan

The work in order. Each unit is one branch in its own worktree, taken through the `sdlc` skill's phases
([CLAUDE.md](CLAUDE.md)), and merged by the owner before the next unit starts. "Done" means what the unit's
verification shows, not what was written. Where a unit says *measure*, the number goes in the unit's PR; it is
reported, never pinned in a test. Where it says *ask*, stop and ask.

The spec is [spec.md](spec.md); the research and the first numbers are in [docs/findings.md](docs/findings.md).
Each unit has an issue on the DOOM board, which says where it stands, what it waits on, and the owner's decisions
(CLAUDE.md, "Where work is tracked").

## The shape of it

DOOM is two things here: a port, and **the OO-2's requirements engine** ([docs/requirements.md](docs/requirements.md)).
The port runs in software first, and is measured. Then the measurements say which features the cards and the machine
should get next. Each feature is modelled in the emulator, used by the port behind its feature bit, and measured
again before anything goes to hardware.

- **Phase A: software baseline (S1-S3, D0-D11).** A faithful port, playable, with sound, using only what the OO-2
  has today. Its target is the demos syncing and the game playable at a reduced view. Its other product is the
  per-frame profile. Built, and accepted by the owner on 2026-12-24 (D11; the tag `baseline-1`).
- **Phase B: requirements (P1, P2, the port's assembly P3, and the spike S4).** The measurements turn requirements.md's
  model into numbers. The owner picks the features to pursue, and each becomes an issue in its own repo.
- **Phase C: accelerated (X-units).** The chosen features, modelled in ooe-6502 and used by the port. Release 1.0
  (X7) is the whole game on the SDK of the day, its frame rate reported, not required; **30 frames a second at full
  view on E1M1** (the owner, 2026-12-18) is a later release's target, with the demos still syncing. The coordinator
  recommended the split and the owner accepted, 2026-12-26 (#18): "as recommended, start the assembly work after P2".

In plain C on the 10 MHz 65816, the pixel fill alone comes to about one frame a second (findings §8). So Phase A
measures first, makes the game logic exact before the renderer (so the demos test everything after), and writes the
hot loops in assembly.

```
Phase A   S1 S2 S3 ─> D0 ─> D1 ─> D2 ─> D3 ─> D4 (demos sync, headless; logic measured)
                                           ├─> D7 input ─> D5 video ─> D6 renderer + profile ─> playable
                                           └─> D8 effects ─> D9 music ─> D10 menus/saves ─> D11 accepted
Phase B   P1 (profile the scenes) ─> P2 (requirements with numbers) ─> the owner picks ─> P3 (the port's assembly)
                                                                                      └─> S4 (sight on the OO-AP)
Phase C   (after P3) X6 two CPUs ─> X3 math unit ─> X2 Tier 2 video ─> X8 OO-AP array side ─> X4 Tier 3 video
          ─> X9 the scene on the card ─> X7 release; X1 Tier 1 video and X5 sound as their features land
```

## Spikes (before D0, each a throwaway in `spikes/`, results recorded in findings)

- **S0 — Cost of C.** *Done 2026-12-18:* `FixedMul` is about 2,400 cycles in C, and the column loop about 190
  cycles a pixel (findings §8).
- **S1 — The hot loops in assembly.** Write `FixedMul`, `FixedDiv` and a column loop (stride 16, colour-mapped) in
  ca65 for oocc's ABI.
  - **Measure:** cycles per call and per pixel. Use the profiler and `tm_ms`.
  - **Done:** each matches its C version on 10,000 random inputs, and its speed is reported.
  - *Measured 2026-12-18:* `FixedMul` 465-716 cycles, `FixedDiv` 982-1,774, the column loop 58 cycles a pixel
    (31.5 at low detail), all exact (findings §9).
- **S2 — The tile-layer frame buffer.**
  - Allocate two 320×240 8-bpp surfaces of 16×16 tiles, numbered column-major, and map them with `vid_map`.
  - Draw a test pattern with S1's column loop, flip at vertical blank, and set a 256-colour palette.
  - **Measure:** a full-frame column fill, and a flip.
  - **Done:** `pixel` checks on the pattern pass, sampling points of different colours across tile boundaries.
  - *Measured 2026-12-18:* a full fill 439 ms (58 cycles a pixel; 57 into RAM); the flip, one `vid_layer`, under a
    millisecond, then up to a frame for the vertical blank (findings §10).
- **S3 — Reading the WAD.**
  - Put `DOOM.WAD` on its own OOFS volume (`WAD.OOF`, `--file` and `MOUNT`).
  - Read the directory, then read lumps with `fs_read` into heap blocks.
  - **Measure:** the open time, the read speed in KB/s, and the time to read E1M1's lumps.
  - **Done:** the lump count and a CRC of three lumps match the host's.
  - *Measured 2026-12-18:* open 13 ms, the directory 22 ms, about 1.8 MB/s in sequence, E1M1's lumps 79 ms
    (findings §11).

## D0 — Scaffold

- A `Makefile` modelled on oocs `examples/starter` and stax:
  - `OO2SDK`, with the version pinned in the README;
  - `cl65 -t oodos -O`, with warnings as errors;
  - `make wad`, which fetches from the private bucket into `private/` and checks the MD5;
  - `make card`, which builds the OODOS card plus `WAD.OOF`;
  - `make run`, `make test` and `make clean`.
- `tools/` in `python3 -I`, standard library only where possible.
- `test/doom.test`: boot, run `DOOM`, wait for `doom: ready`.
- **Done:** `make clean test` passes from a fresh clone that has only the SDK and `private/DOOM.WAD`.

## D1 — Import, the reference build and the host build

The owner, 2026-12-18, on issue 6: "as recommended" (the reference build in Docker; the integer pass to D2; `char`
signed everywhere).

- **Commit 1:** linuxdoom-1.10 copied into `doom/` **unchanged**. The licence stays beside it, and THIRD-PARTY.md is
  updated. Every change after that shows as a diff against id's code.
- **The reference build** (`make goldens`): id's code with only `tools/ref/ref.patch` (v1.9's version, and id's
  two memory bugs), and the headless I_ layer in `host/`. It is built and run as a 32-bit x86 program in Docker,
  the platform id wrote it for. It writes each demo's per-tic checksums to `build/goldens/`, never committed.
- **The host build** (`make host`): `doom/` with the port's changes, built natively with `-fsigned-char`. The 64-bit
  fixes (`intptr_t`, `sizeof`, the string defaults) are correct on the OO-2 too.
- **Done:** `make hosttest` matches the goldens on every tic of `DEMO1`-`DEMO3` (spec, "Verification", 1).

## D2 — Memory and code layout on the OO-2

In three pull requests (the owner, 2026-12-18, on #7):

1. **The integer pass.** oocc's `int` is 16 bits; id's code assumed 32.
   - What needs 32 bits becomes `int32_t` or `uint32_t`, keeping id's exact behaviour: `fixed_t`, `angle_t`, map
     units before `<< FRACBITS`, tic counters, sizes, and the fields and locals that hold them. Speed is D6's.
   - `FixedMul` and `FixedDiv` are 32-bit-only C (S1's), on the host too, so the host tests what the card runs.
   - `ticcmd_t`'s moves are `signed char`, and the host builds with `-funsigned-char`, oocc's `char` (the owner,
     2026-12-18, on #7). The SDK's library is built for an unsigned `char`, so oocc's `--signed-chars` can't be used.
   - oocc has no floating point: the few float constants become the integers gcc folds them to.
   - **Checks:** `make oocheck` (every game file compiles with oocc, with no error and no warning of lost bits; since
     #68 the port's own C in `DOOM.816` too, with the fatal rules only) and
     `make audit16` (clang, with oocc's widths, finds each 32-bit value stored in a 16-bit `int`; each is widened or
     listed with why it fits; retired in #50, when oocc's own `-W +port32` took its place). Neither sees an `int` that only counts past 32,767 at run time: D4's demos on the
     card are the proof.
   - The demo tests compare every frame drawn as well as the game state. Every zone block has 128 zeroed bytes
     after it, in the port and the reference, because id's column drawers read past a texture's data (the owner,
     2026-12-19, on #7).
   - The 128 visplanes (84 KB) are a block each, reached by a table, and the four screens are a block each.
2. **The OO-2 build links, and DOOM starts on the card** (the owner, 2026-12-19, on #7).
   - **The zone** is id's 6 MB as 96 zones of a bank each (`I_ZoneBase(n)`, from `mem_alloc`); `Z_Malloc` tries
     them in turn, and a block never crosses a bank. The host cuts its 6 MB the same way, so its demos test it.
   - **Static data off the data bank:** id's tables and `info.c`'s states and things are a port PWAD,
     `OODOOM.WAD`, written by `tools/mkoowad.c` from id's own source and read at start (`src/port/oodata.c`); an
     action is stored as its number. The renderer's big arrays and `alloca`'s blocks come from the heap or the zone.
   - **Arrays over 64 KB:** `lines` and `segs` are each one block of whole banks (`I_AllocBig`), an element at a
     power-of-two step, so none crosses a bank, reached only by `LINE`, `SEG`, `LINENUM` and `SEGNUM` (`oocheck`
     refuses `lines[i]`). A request to oocc for objects over 64 KB is C1 in
     [docs/requirements.md](docs/requirements.md).
   - **The OO-2's layer** (`src/oo2/`): memory, time (`tm_ms`), one player, and the POSIX file calls id's code
     uses, over OODOS's (the SDK's library declares them but doesn't build them).
   - **Code banks:** `tools/oo2link.py` packs each file's code into a bank: 339 KB in 6 of the 14. The data bank
     holds 65,024 of its 65,535 bytes.
   - **On the card,** DOOM ran as `WAD:/DOOM` from the WAD volume (`SYSTEM:` has no room for 492 KB); from PR 3 it is
     a bundle, `DOOM.APP`.
   - **Done:** the card's test, made from the host's start-up (`tools/mkboottest.py`), sees DOOM through `R_Init`
     and `ST_Init`, reading the port PWAD to the host's checksum.
3. **E1M1 loads on the card** (the owner, 2026-12-19, on #7).
   - **Lumps over a zone block:** `W_ReadLumpPart` reads part of a lump. `P_LoadSideDefs` reads `SIDEDEFS` 512 at a
     time (E2M7's is 67,560 bytes). The 10 full-screen pictures (66,888 to 68,168 bytes, all 320×200 and opaque)
     are decoded once into a raw 64,000-byte image, cached in the zone (`V_DrawPage`, `V_CachePage`); the decoder
     refuses a page that isn't 320×200 and opaque, so each draws as id's did.
   - **DOOM.APP** (the owner, 2026-12-19): the card carries DOOM as an OODOS bundle with its WADs inside, on
     `GAMES:`; DOOM finds it by its own path, which OODOS 2.14 gives (`PROC_PATH`, from
     #90; F3 in [docs/requirements.md](docs/requirements.md)).
   - **Tests:** the reference build records all 27 maps' state at load and a tic later, with the first frame, and
     the title loop's page. The host matches all of them (`make hosttest`); the card matches E1M1, E2M7 and the
     title (`make test`).
   - **The stack:** DOOM paints it at start and reports its deepest use at exit. E1M1's load and first frame took
     1,690 bytes below `main`; `R_RenderBSPNode` takes 11 bytes a level, and the deepest tree (E2M4, E3M6: 22, by
     `tools/bspdepth.py`) is 3 deeper than E1M1's. With 512 above `main` and 25%: 3 KB. D4 measures it in play.

## D3 — Fixed point and tables in assembly

- S1's `FixedMul`/`FixedDiv` go into the build. `SlopeDiv` and `R_PointToAngle` follow if they measure hot.
- **The exact 16-bit forms** (findings §12): a `FixedMul` for one 16-bit factor (angles and sines, map values),
  sine and cosine as a 16-bit magnitude and a sign, angles kept to their top 16 bits where only those are used.
  Each changes no result, so the demos stay in sync.
- Each has a C reference, and a test program (`DOOMTEST`) that compares the two on 10,000 inputs on the card.
- **Measure:** game-logic tics a second on `DEMO1`, headless.
- **Done:** DOOMTEST passes on the card.
- **In two pull requests** (the owner, 2026-12-19, on #8):
  1. **S1's routines in** (`src/oo2/fixed.s`; `m_fixed.c`'s C is their reference, `FixedMulC` and `FixedDivC` under
     oocc, and the host's code). `FXTAB.BIN`, FixedMul's 512 KB table, is in `DOOM.APP`, read at start into eight
     banks, and refused if missing, short or stale. `DOOMTEST.816` sits beside `DOOM.APP` on the test card. Measured:
     game logic went from 3.2 to 3.8 tics a second (findings §16): FixedMul and FixedDiv were about a fifth of it.
  2. **What the measurements show is worth it,** exactly. The profile on the card (`make profile`,
     `tools/ooprof.py`) put 44% of game logic in `P_DivlineSide`, the sight check's side test, and its two
     multiplies by oocc's general helper. It is in assembly (`src/oo2/sight.s`), with id's C as its reference in
     DOOMTEST: game logic went from 3.8 to 6.0 tics a second (findings §16). The 16-bit forms above are left to D6
     (the owner, 2026-12-19): game logic spends little time there.

## D4 — Demos sync on the OO-2 (headless)

- Run `-timedemo demo1` with no rendering on the card, printing a checksum each tic on COM1.
- `test/demosync.test` compares the checksums with the goldens for all three demos.
- **Measure:** the logic's tics a second. If the logic alone can't hold 35 Hz, *ask*: the owner chooses between
  more assembly in `p_*` and accepting slow-motion play.
- **Done:** all three demos match the goldens, tic for tic, on the card.
- **As built** (the owner, 2026-12-19 and 2026-12-20, #9):
  - **The checksums** are Fletcher's over 16-bit words, with no multiply. FNV-1a's 32-bit multiply a byte cost about
    107 M cycles a drawn frame on the card, four times the frame's drawing.
  - `make demotest` (the logic category: 26 minutes of the 34 that issue 45's gate took) is a **smoke test**:
    - each demo runs headless (`-nodraw`) and is drawn only in windows of 35 tics (`-oodraw`): from tic line 0, with
      the screen wipe, and at 3 random tic lines from a seed it prints (`tools/smoke.py`; `SEED=` runs it again);
    - DEMO1's last window is drawn with a cold cache (`-oopurge`), which reads every picture from the WAD again;
    - `tools/demosum.py --logic` compares every tic with the reference to the demo's end, every field but `rnd`
      (`M_Random`'s index, which the wipes draw from) and `fb`;
    - `tools/demosum.py --draw` compares every field of every tic, and the frames in the windows, with the host
      build's run with the same windows. The fuzz effect's position (`r_draw.c`'s `fuzzpos`) carries from frame to
      frame, so a window after frames not drawn can't match the reference's frames; `make hosttest` checks the host
      build against the reference in full, every frame.
  - **Pages:** the ten full-screen pictures, each drawn alone (`-oopage`), against the reference. It was part of
    `make demotest` until issue 45 moved it to the screen category, as `make pagetest`.
  - `make demotest-full` draws the whole demos, every frame against the reference, about 2.5 to 3 hours (73 minutes
    at D11, as three emulators side by side): before the software baseline (D11) and the release (X7) are accepted
    (the owner, 2026-12-20).
  - **The one full check for D4,** with the old checksums: DEMO1 and DEMO2 drawn in full matched on every tic and
    frame, and DEMO3 its first 2,845 of 3,863 tics before the 4-hour limit then.
  - **Speed:** game logic can't hold 35 Hz (6.0 tics a second, D3). The owner chose (4a, revised): keep the game
    exact; do the game-logic items of #40, which survive any new hardware; keep the renderer in plain C plus S1's
    column loop, measure it, and turn its profile into requirements for the video card and the OO-AP rather than
    hand-optimise loops they would take over. Slow motion is decided at D11.

## D5 — Video and the 2D screens

On OODOS 2.14 and kit `oo2/0.15`: bitmap 256's WIDE bit (320 pixels across, doubled), a pitch of exactly 320 and
`VSF_BANK` surfaces (the owner, 2026-12-20 and 2026-12-21, #10; requirement V1). Two pull requests (the owner,
2026-12-21): the driver and the pixel checks, then the pages and the wipe.

- `i_video` on the card: two 320×240 surfaces in the WIDE layer, centred by its vertical scroll. DOOM draws straight
  into the hidden one (`screens[0]` points at it), and none of id's drawing changes.
  - `I_FinishUpdate` flips the surfaces at vertical blank, then the card copies the frame shown into the hidden one
    (its COPY), as id expects the screen to keep the last frame (the owner, 2026-12-21);
  - `I_SetPalette` writes id's palette, through the gamma table, as the card's 12-bit entries.
- The title, menus, status bar, intermission, finale and automap.
- **The full-screen pictures** drawn onto the screen load on the card with `vid_fload`, a DMA load from their file
  on the card's volume, and never pass through program RAM (the owner, 2026-12-18, on #7). Of DOOM.WAD's ten, five
  do: `TITLEPIC`, `CREDIT`, `HELP1`, `HELP2` and `VICTORY2`, each 64,000 bytes once cooked (`NAME.PG` in `DOOM.APP`,
  `tools/mkpages.py`). `I_LoadPage` loads one into a surface of its own, keeps the last one loaded, and has the card
  COPY it onto the screen. The other five are decoded from the WAD on the CPU, into a 64,000-byte image in the zone
  (`V_CachePage`): the intermission maps (`WIMAP0`-`WIMAP2`), copied into `screens[1]`, and `PFUB1` and `PFUB2`,
  which the bunny scroll draws from column by column. A picture from a PWAD is decoded too.
- **The melt wipe** (`f_wipe`) is drawn by the card: the screens before and after are kept in two more surfaces,
  and each step is COPY commands, column by column. id's code still moves the columns and makes its `M_Random`
  calls. It runs at id's pace, about 42 tics (1.2 s) on any machine (the owner, 2026-12-21, #10).
- **Done:** pixel checks on the title, the main menu and the status bar pass against the host build's images.

## D6 — The renderer

- `R_DrawColumn`, `R_DrawSpan`, the fuzz column and the translated column, in assembly, over the tile layout.
- Low detail is the default, and the view size is set by `screenblocks` as in DOOM.
- **One exact renderer** (the owner, 2026-12-18): it matches linuxdoom pixel for pixel, and the pixel tests run
  on it. The steppers that run across the screen (`rw_scale`, `topfrac`, `bottomfrac`) stay 32-bit.
- **A lossy setting, only if it measures:** 7.9 columns and 6.10 spans, as a variant of the inner loops (like low
  detail), never a second renderer. D6 times it against the exact loop. It goes in only if the gain is worth it,
  is off for the pixel tests, and retires when X2 puts the columns and spans on the card.
- **Measure:** frames a second, and per-frame time in the BSP walk, the walls, the planes and the sprites. Use E1M1
  and `DEMO1`, at each of three view sizes.
- **Done:** E1M1's first `DEMO1` frame matches the host renderer's image at the sampled points, and a full `DEMO1`
  `-timedemo` run finishes. Its frames a second are reported.
- **As built** (the owner, 2026-12-22, #11, by the 4a ruling at D4):
  - D5 drew to a linear screen (pitch 320, each frame at a bank's start), not the tile layout, so S1's loops run at
    a stride of 320.
  - Only the column drawers are in assembly (`src/oo2/draw.s`): `R_DrawColumn` and `R_DrawColumnLow`, which draw
    the walls, the sky and the sprites. id's C is their reference; DOOMTEST compares the two. The spans, the fuzz
    column and the translated column stay in C: the cards and the OO-AP are to take them over.
  - The lossy setting was not built: 4a keeps the renderer exact, and X2 would retire it.
  - Low detail is the default on the OO-2 (`detaillevel` 1). The tests draw at full detail against the reference
    (`-oodetail 0`), and videotest checks one low-detail frame against the host's.
  - Low detail no longer doubles `dc_x` in place: id's did, once per sprite post, and stopped DOOM. And it has its
    own fuzz and translated columns, in C: id's used full detail's, one pixel wide.
  - `DEMO1` drawn in low detail (`make profile-draw`): **0.49 frames a second at view size 10, 0.70 at 8 and 1.00 at
    6**. The spans, still C, are 42-60% of it (findings §24).

## D7 — Input and the main loop

- `I_StartTic` from `in_read` events: keys (HID to DOOM's codes), the mouse and the gamepad.
- Tics from `tm_ms`, at 35 Hz, with DOOM's own catch-up.
- **Done:** an `oo2-test` script walks forward from E1M1's start, opens the first door, and checks the player's
  position, which the game prints.
- **The game is playable** at this point. Make an image for the owner (CLAUDE.md, "How to work").
- **As built** (the owner, 2026-12-20, issue 12):
  - Built before D5 and D6, while D5 waited on OODOS 2.15.
  - **One tic a frame on the card by default** (id's `singletics`), not the catch-up above: while the machine is
    slower than 35 tics a second, the catch-up would run seconds of game between two pictures. `-oorealtime` gives
    DOOM's own catch-up, for when the hardware is fast enough.
  - Gamepads, simply: the D-pad as the arrows, and four buttons as fire, use, run and strafe. The mouse is on, as
    id's default.
  - The Done line is `make walktest`. The input driver is checked in DOOMTEST with scripted events
    (`src/test/inputtest.c`); a tap test on the emulator was built and removed, as it depended on a frame's time.

## D8 — Sound effects

- `tools/mksfx.py` turns the DMX lumps into one bank file of raw samples plus an effect table. It handles
  `DSSPIDTH` being over 32 KB by resampling or trimming.
- **Loading:** OODOS 2.13 raises the 32-object limit (the owner, 2026-12-18). On 2.13 and later, all 108 effects
  load once at the start. Before 2.13, the effects the level's things can make are loaded per level, at most 29,
  and the rest are skipped and counted. The check is `SND_OBJECTS` at build time, and `E_FULL` at run time.
- `I_StartSound` maps to `PLAY`:
  - volume ×2;
  - separation → pan;
  - pitch → cents;
  - priority squeezed to 0-3.
- `I_UpdateSoundParams` is a no-op until the card can change a playing voice (requirements.md, A2).
- **Done:** the effect counters that `DEMO1` prints match the host build's.
- **As built** (the owner, 2026-12-22, #13):
  - `SFX.BNK` in `DOOM.APP` holds the 67 samples of DOOM's 68 effects (`chgun` plays the pistol's); the other 40
    of `S_sfx` are DOOM II's. All of them load once, at the start. `DSSPIDTH` is resampled to 10,000 Hz to fit
    under 32 KB.
  - id's volume is 0 to 15 (`snd_SfxVolume`; linuxdoom drops DOS DOOM's ×8), so it is scaled by 17 to the card's
    0-255, not doubled.
  - id passes its normal priority, 64, for every effect but a linked one, so nearly every effect plays at the
    card's 2.
  - `snd_channels` is 8 on the OO-2. `I_SoundIsPlaying` follows the card's `VOICE_DONE` and `VOICE_STOLEN`, which
    reach DOOM with its input events.
  - The counters match the host's where only the game decides them: each effect's starts before a channel is found
    (`-oosfxsum`), checked in `make demotest` on all three demos.
  - The per-level loading before OODOS 2.13 was dropped: an older OODOS has too few sound objects for the bank,
    the load fails, and DOOM runs silent and says why.
  - Sound events lost (OODOS's full input queue, or the card's `SEV_LOST`) free every voice in DOOM's eyes.

## D9 — Music

- `tools/mkmusic.py`:
  - MUS → MIDI;
  - MIDI → OPL3 (an emulator on the host, using `GENMIDI`);
  - then 22,050 Hz 8-bit PCM, or MP3, into `build/` and onto `WAD.OOF`.
- `I_PlaySong` opens a stream; `NEED` events are answered with `snd_fload`. Loops use `STREAM_NEXT`.
- **Done:** every song starts at its map, and the counters show it. The owner listens in the Mac app.
- **As built** (the owner, 2026-12-23, #14):
  - `tools/mkmusic/` renders each song with Chocolate Doom's DMX emulation (unchanged) on Nuked-OPL3, as DOOM 1.9
    played it on an OPL3 card (`DMXOPTION=-opl3`): 18 voices, in stereo. MUS is turned into MIDI in memory, as
    Chocolate Doom does, and its driver plays that on the chip at 44,100 Hz, ×2 in level. `tools/mkmusic.py`
    encodes each with `lame` as `DOOM.APP/D_NAME.MP3`: joint stereo, 128 kbit/s, with LAME's gapless header.
    That is 32 songs and 70 MB, so `GAMES.OOF` is 128 MB. The owner chose OPL3 at 128 kbit/s by ear, over OPL2
    mono at 64 or 96.
  - The card decodes the MP3 itself, and the data moves by DMA (SD → OODOS's buffer → the card), so the CPU only
    makes the calls, but waits for each (about 130 ms; DEMO1 is 4.0% slower with music: F5). Each NEED is
    answered with one `SND_FLOAD` of 128 KB, at most one a second; eight are sent at the song's start, because id
    starts the music before the level loads. A loop is a second stream on the same file, queued with
    `STREAM_NEXT`.
  - The whole song held on the card, loaded once and looped there, waits on requirement A5 (looping on the card, the
    32 MB store). The SDK's `snd_cmd` (0.3.0 to 0.13.0) loses `STREAM_OPEN`'s handle, so that call is raw (F4;
    0.13.0's `snd_stream_open` gives it back, not yet used).
  - In `make demotest`, the songs started (and a sum of their numbers) match the host's, and the card must play as
    many and load at least one chunk.

## D10 — Menus, saves and settings

- Save and load games to `SYSTEM:/Data/DOOM/` (or the WAD volume, *ask*). The defaults file is `DOOM.CFG`.
- **Done:** a save made in E1M2 loads and plays on with the same checksums as the uninterrupted run.
- **As built** (the owner, 2026-12-23, #15):
  - Saves and `DOOM.CFG` go to `SYSTEM:/Data/DOOM/`, made on first use; `GAMES:` stays read-only.
  - **Exact saves:** id's records, in id's order, then what they leave out (findings §27): the random indexes, the
    think order, the sectors' and blocks' thing lists, targets, tracers, attackers and sound targets as thing
    numbers, and whole heights. A save is written and read through a 16 KB buffer, up to id's 180 KB.
  - `make savetest` (host), `make cardsavetest` (logic: the Done line, on the card) and `make settingstest`
    (cards: the menus, `DOOM.CFG` and the Load menu). The E1M2 run is tools/mkdemo.py's, as the WAD has no demo
    of it.

## D11 — Release of the software baseline

- The owner plays E1M1-E1M3 in the Mac app with sound (spec, "Verification", 5).
- A card image for the owner's own use only. **No public release that carries the WAD.**
- Before the owner accepts it: `make demotest-full`, every frame of the three demos against the reference (D4).
- **As built** (the owner, 2026-12-23 and 2026-12-24, #16):
  - **Slow motion stays** (a): one tic a frame, id's `singletics`, at most 35 a second, as since D7. The card draws
    0.49-1.00 frames a second and runs game logic at about 9 tics a second (findings §22, §24), so id's catch-up to
    real time would run seconds of game between pictures. No code change; the reasons are findings §28.
  - **The acceptance card has a beta build number,** the oocs way (oocs `docs/releases.md`, "Pre-release
    versions"): DOOM prints `One Off Doom baseline beta build 1` after id's banner, on the card and on the host.
    `doom/oobuild.h` holds the version and the build; a later card raises the build first, by a one-line commit.
    `title.test` waits for the host's line on the card, so the two agree.
  - **The save's time is split** (findings §27): building the save is half of its 2.1 s and the write a third, so
    nothing is asked of OODOS now.
  - **The gate:** the full gate (`make gate`) from clean on main at 5ad962b passed, 45.5 min; this branch's
    `make check` passed every category its change selects (all but unit, which it doesn't touch), 38.5 min.
  - **demotest-full:** `make demotest-full` on the same image: DEMO1 1,710, DEMO2 2,347 and DEMO3 3,863 tics match,
    each drawn in full; run as three emulators side by side on a build host, 73 min (about 3 hours one after
    another).
  - **After acceptance,** the tag `baseline-1`.

# Phase B: requirements

## P1 — The profile

- A build option (`make PROFILE=1`) that counts cycles per part of the frame: BSP, wall set-up, pixel fill, planes,
  sprites, 2D, the flip, and the game logic per tic. The parts are requirements.md's table. Counting uses the
  timebase (`tm_ticks`), printed on COM1 every N frames; `ooprof` gives the routine-level view.
- Three fixed scenes: E1M1's start, a full `DEMO1` `-timedemo`, and a busy E3 room loaded from a save.
- **Done:** the profile of each scene is in `docs/profile.md`, and requirements.md's model is replaced by it.
- **As built** (#17):
  - The clock is OODOS's `TM_MS`, the timebase's 1 ms, not `tm_ticks`, whose tick is 10 ms (the owner accepted it,
    2026-12-24). The parts are nested, so they add up to the frame; the fill calls' own counting is timed at the
    start and taken off; frames with a melt are left out. `tools/frameprof.py` writes each scene's table.
  - Two parts: part 1 (PR #58) built the counting, the scenes and the tool, with a trial on SDK 0.3.0; part 2
    measured on SDK 0.6.0 (oocc 1.13), once it carried oocc 1.13 (#61), and oocc 1.13 moved the frame under 1%.
  - **The figures** (low detail, view size 10, one tic a frame): E1M1's start 0.35 frames a second, DEMO1 whole
    0.48, E3M6's fight 0.39. The floors' and ceilings' spans (`R_DrawSpanLow`, C, about 980 cycles a pixel) are
    45-70% of the frame; the game logic is 0.14 to 1.15 M cycles a tic. requirements.md's model of a frame is
    replaced by them.

## P2 — Requirements with numbers

- For each requirement in requirements.md: the cycles it would take off each scene, from P1, and its expected frames
  a second. Rank by gain over the card's cost.
- *Ask:* the owner picks which to pursue and in what order. Each one picked becomes an issue in oo-2, oodos, ooap or
  ooe-6502, written by its template and linking requirements.md.
- **Done:** the owner's picks are recorded in requirements.md, quoted and dated.
- **As built** (#18):
  - The ranking is in [docs/requirements.md](docs/requirements.md#p2-the-requirements-ranked), and P2's split of a tic
    in [docs/profile.md](docs/profile.md) ("Where a tic goes (P2)"): sight 38% of DEMO1's tic, movement and collision
    18%, from 2,002 samples of DEMO1 without drawing on SDK 0.6.0.
  - The port's own work stacks first; the platform's rows on it. With every row, DEMO1 makes about 10.5 frames a
    second at one tic a frame, and its logic is 1.3 times the CPU at 35 tics: the logic's remainder and "Other" are
    what is left (estimates; the stack's model is kept outside the repo, its figures in requirements.md).
  - The owner struck a faster clock (M4) and "fewer tics", accepted M5-M8 and V13, and picked the order: P3, two
    CPUs, M1, Tier 2, the OO-AP set, Tier 3, V13 (2026-12-26).
  - What the port would ask of the OO-AP is written out in [docs/ooap-requests.md](docs/ooap-requests.md), for the
    owner's review with its designer; the video card's requests go to #1 as text checked against oo-2's issues.

## P3 — The port's own assembly work (#73)

- **The next unit after P2,** before S4 runs or alongside it: the coordinator's recommendation, accepted by the
  owner, 2026-12-26 (#18): "as recommended, start the assembly work after P2". Two parts, each its own pull request
  (the owner, 2026-12-26, #73: "as recommended"): P3a the span drawers, P3b the logic's hot paths.
- **First the span drawer:** `R_DrawSpanLow` in assembly. id's C is 981-984 cycles a pixel; at about 150 (an
  estimate, the column drawers' upper end) it takes DEMO1 from 0.48 to about 0.93 frames a second
  ([docs/requirements.md](docs/requirements.md), "The port's own work").
- **Then the logic's hot paths:** `P_MobjThinker`, `P_RunThinkers`, the blockmap's iterators, `P_CheckPosition`,
  `PIT_CheckLine`, `PIT_CheckThing`, `R_PointInSubsector` and `R_PointOnSide`, 33% of DEMO1's tic; at twice the C's
  speed (an estimate) they take 0.19 M cycles off a tic.
- Each routine keeps its C reference and a test that compares the two; the demos sync on the card with each. For
  P3b the owner narrowed the test (2026-12-27, #73): a routine's proof is a planted fault caught by the existing
  tests, and a compare mode is written only when that can't be shown, with the owner asked first.
- **What the hardware will replace:** V8 (DRAWSPANS) takes the span drawer's work once it lands; M5, if it lands,
  takes the subsector walk and the box tests to the OO-AP; the thinkers stay on the CPU.
- **Done:** both in, each compared with its C reference, the demos syncing, and the profile before and after
  reported (P1's scenes and P2's split of a tic).
- **As built, P3a** (#73):
  - `R_DrawSpan` and `R_DrawSpanLow` in assembly (`src/oo2/draw.s`), id's C kept as `R_DrawSpanC` and
    `R_DrawSpanLowC`, which draw a span out of range. Each fraction is stepped as far as it decides the texel, and
    DOOMTEST shows the two the same, byte for byte, on 1,000 random spans of each detail (findings §32), and,
    since #74, every drawer at its range check's edges reaching I_Error where id's check does, and not where it
    doesn't (a bound made too tight, sending a call id draws to the C, draws the same and isn't caught: it costs
    only speed).
  - linuxdoom's low-detail span drawer took its count after the doubling and drew each span twice as wide, over the
    walls to its right, in every low-detail frame. Both drawers count first now, as DOS DOOM's (the owner,
    2026-12-26, #73: "as recommended"; findings §33).
  - **The figures** (profile.md, "P3a's figures"): the span drawer 104-105 cycles a pixel against id's 981-984;
    E1M1's start 0.95 frames a second (P1 0.35), DEMO1 whole 1.00 (0.48), E3M6's fight 0.66 (0.39). The floors and
    ceilings are 5-17% of the frame, from 33-66%.
- **As built, P3b** (#73), **and P3 done:**
  - First a fresh profile: P2's split of DEMO1's tic again, E3M6's fight split the same way (`make profile-e3`), and
    P1's "other" split, which is the music's feeding (profile.md, "P3b's starting profile").
  - In assembly, id's C kept beside each as its reference and for every case it doesn't take: `P_RunThinkers` and
    `P_MobjThinker`'s common case (`src/oo2/think.s`), `R_PointOnSide` and `R_PointInSubsector`
    (`src/oo2/point.s`), `P_BlockLinesIterator` and `P_CheckPosition` (`src/oo2/blocks.s`). `P_UpdateSpecials`
    steps its animations rather than divide, in C, exact at every leveltime (findings §34).
  - `PIT_CheckThing`, `P_BlockThingsIterator` and `PIT_CheckLine` stay id's C: about 3% of DEMO1's tic at twice the
    speed, next to nothing in E3M6 (the owner, 2026-12-27, #73: "as recommended").
  - **The tests:** each routine shown by a planted fault the demos or `-ooanimtest` caught; `-oothinkcheck` and
    `-oopointcheck` kept for `make comparetest`, by hand (docs/BUILD.md). The blockmap's compare mode was dropped
    after two bugs in the check itself (the owner, 2026-12-27, #73; findings §34).
  - **The figures** (profile.md, "P3b's figures"): DEMO1's tic from 1.197 M cycles to 0.992 M, 17.1% off; E3M6's
    from 1.125 M to 1.029 M, 8.5% off. The thinkers 2.0 times faster, the point routines 3.5, the blockmap's 2.1,
    the animations 2.0. The frame rate moves little (DEMO1 about 1.02 frames a second, from 1.00); on a CPU of its
    own the logic would run 10.3 tics a second in DEMO1, from 8.5 (requirements.md, "The port's own work").
  - P1's scenes were not run again for P3b, so the frame rates are from P3a's frames less the tic's gain.

## S4 — The sight check on the OO-AP (spike, #71)

- A spike after P2, towards DOOM's sight check (`P_CheckSight`) and movement's checks on the OO-AP (M5). P2 measured
  the sight check at 38% of DEMO1's tic, and the ranking's figure for moving it is an estimate (the owner,
  2026-12-25, #18: "I think we are missing a lot of potental with the Array Processor part of the OOAP, specificly
  with sight checks and movement and collision."). The emulator of kits oo2/0.15 and 0.16 (behind its switch) ran the
  OO-AP's jobs but not its overlays: every overlay op answered `E_NOUCODE`, as ooap's overlay work (APE4) hadn't landed;
  and only its multiply, divide and reciprocal were exact on 16.16 (findings §7). Kit oo2/0.17's (SDK 0.13.0, #97) runs
  OO-AP 0.7: UCLOAD and the overlay ops on the microcode engine, the 44-byte JOB and the direct mode, delivered, not yet
  used. So S4 did what could be done then:
  1. **The job path's round trip:** a job of exact ops (VFXMUL) sent and answered on the emulator's OO-AP, timed from
     the program, split into the job's arithmetic and the cost of getting it onto the card and back.
  2. **The overlay's walk, modelled on the host:** the BSP walk an overlay would run, on the packed layout
     requirements.md assumes, checked against id's C on every sight check of the three demos, bit for bit (as
     `-oosightcheck` checks the assembly), with the questions a tic counted (sight's, the subsector walks, the box
     tests) and what the largest map takes in vector memory.
  3. **The gaps, as needs on #1:** exact 32-bit add, subtract and compare in the 16.16 format; UCLOAD and overlays in
     the emulator; the latency of a small job ([docs/ooap-requests.md](docs/ooap-requests.md)), ready to file with
     ooap.
- **Done:** the three above, reported on #71: the round trip's time and its split, the model's bit-for-bit check and
  its counts, and the needs written on #1.
- **As built** (2026-12-27, #71; the owner's "as recommended" on the plan's four questions; [spikes/s4](spikes/s4/README.md),
  findings §35):
  - **The job's round trip was not run.** A program can't send the OO-AP a job under OODOS 2.14: group `$15` gives
    the holder the scalar unit only, and JOB is a command of the card's device protocol, in its ring, which the
    holder may not write (the Programmer's Guide, chapter 7). The switch works, and the card says JOB works
    (`OOAP_F_JOBS`). The owner, 2026-12-27 (#71), "as recommended": the protocol's registers aren't driven from
    the program, and the round trip moved to DOOM issue 80 (S4b), which waits on oodos issue 272 (OO-AP jobs for the
    holder) and oocs issue 63 (an `oo2-test` option for the OO-AP): both are in SDK 0.13.0 (OODOS 2.18's jobs,
    `oo2-test --ooap`; #97), so S4b no longer waits.
  - **The overlay's walk, modelled on the host** (`spikes/s4/sightmodel.c`, a host build of its own, not DOOM.APP's):
    on M7's packed layout, cooked from the WAD's lumps, in the card's exact 32-bit arithmetic, it matched id's C on
    every sight check of the three demos (37,618, 48,403 and 65,014), answer, slopes and `sightcounts`, each seen
    to fail by a planted fault.
  - **The questions a tic, measured:** in DEMO1 17.2 sight questions past REJECT (of 22.0 checks), 15.5 subsector
    walks and 8.1 line passes: at most 40.8 a tic (an upper bound: some walks repeat a point just walked), where
    the stack assumed about 47.
  - **Vector memory, every map:** all 27 fit the 256 KB; the largest, E2M7, takes 93.1 KB.
  - The needs were filed as ooap issues 22-28 by the coordinator, on the owner's word (2026-12-27, #1: "file the
    request with ooap"). S4's figures are in ooap-requests.md and in those issues.

# Phase C: accelerated

**The owner, 2026-12-18:** get it working now, then migrate slowly as the OO-2 gains capabilities, as a real-world
test of the system. So Phase C is not one block: each X-unit starts when its capability lands in the SDK (or in the
emulator, for a feature being modelled).

**The owner, 2026-12-20:** the port plays from the SDK that its release 1.0 ships with, and on later ones, not on
every SDK from 0.2.0: "It will play from whatever version we ship release 1.0 of OODOOM forward. I would guess 0.5 or
0.6 given the roadmaps. It will almost certainly require the OOAP and Video Card enhancements to be "playable"". Until
then each unit builds on the SDK pinned in the README, and moves to a new one as its own unit (as #41 did for 0.3.0).

**The owner, 2026-12-26** (#18), accepting the coordinator's recommendation: "as recommended, start the assembly work
after P2". One Off Doom 1.0 is the whole game on the SDK of the day, with its frame rate reported rather than required;
30 frames a second moves to a later release. The aim stays as many frames a second as the hardware of the day gives.

Each X-unit is the port's side of a feature the owner picked. The feature itself (its spec text, its emulator model)
is the other repo's work, done there by its own process. Each unit:

- uses the feature behind its card's feature bit, keeping the software path;
- passes the same demo-sync and pixel tests with the feature on and off;
- reports the profile before and after.

**The order, the owner's picks** (2026-12-26, #18: "as recommended", on the coordinator's recommendations;
[docs/requirements.md](docs/requirements.md), "The owner's picks"): after P3, the port's assembly work, the units
below run X6, X3, X2, X8, X4, X9, then X7. X1 and X5 aren't ranked by speed and go as their features land. Each
starts when its capability is in an SDK.

- **X6 — Two CPUs (M3):** the dual-816 card (oo-2 issue 55; kit oo2/0.16 in oo-2 issue 56), with OODOS 2.17, whose
  threads run one program on both CPUs (oodos issue 264; OODOS 2.16's stage runs two programs at once). It starts
  when kit oo2/0.16 and OODOS 2.17 are in an SDK (#77): kit oo2/0.16 is in SDK 0.10.0 (#89), and OODOS 2.17's threads,
  which run on either CPU (`TH_START`), in 0.13.0's OODOS 2.18 card (#97). A test on two CPUs still waits on the
  platform: `oo2-test` has no `--cpu1` (oocs issue 62), and kit oo2/0.17 keeps CPU 1 off by default until OODOS's
  stress on two CPUs is accepted (oodos issue 253). The split: CPU 0 keeps the frame, input and sound; CPU 1 runs the
  logic, which touches only RAM. Its first design question: DOOM draws from the live game state, so
  overlapping tic N+1's logic with tic N's frame needs a snapshot or a handover, with the demos still in sync.
- **X3 — The math unit (M1, M2):** FixedMul and FixedDiv through the north bridge's multiply and divide unit (kit
  oo2/0.17, oocc's `-muldiv`, OOGS's `gsf_mul` and `gsf_div`, in SDK 0.13.0, #97; the next unit) beside the OO-AP's
  registers.
- **X2 — Tier 2 video (V6-V9):** textures on the card, DRAWCOLS, DRAWSPANS, command lists. The big one.
- **X8 — The OO-AP's array side (M5-M8):** sight and collision on the card, by the set in
  [docs/ooap-requests.md](docs/ooap-requests.md), after the owner's review with the OO-AP's designer.
- **X4 — Tier 3 video (V10-V12):** DRAWSEG, DRAWPLANES, DRAWSPRITE. The CPU keeps only the BSP walk and the logic.
- **X9 — The scene on the card (V13):** the BSP walk and sprite projection on the video card.
- **X1 — Tier 1 video (V1-V5):** a bitmap 320 layer, 24-bit palette, gamma and brightness, column scroll for the
  wipe, DRAWPATCH for the 2D screens.
- **X5 — Sound (A1-A4):** all effects loaded, positional updates, live music from MUS.
- **X7 — Release 1.0:** the owner plays E1-E3 with sound and music, at the frame rate the hardware of the day gives,
  which is recorded, not required (the owner, 2026-12-26, above). Before the owner accepts it: `make demotest-full`
  (D4). 30 frames a second is a later release's target.
