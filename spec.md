# One Off Doom: specification

What the port is, and how we know it works. Where [PLAN.md](PLAN.md) and this file disagree, this file wins and the
plan gets fixed. Facts about the machine are in [docs/findings.md](docs/findings.md).

## What it is

- **The program:** `DOOM`, a bundle (`DOOM.APP`) for OODOS 2.13 or later, built with the OO-2 SDK. It plays the
  registered DOOM v1.9 IWAD, episodes 1-3, from the card.
- **Faithful game logic.** Same tics, same random table and same physics, so the WAD's demos play back exactly as
  they do on linuxdoom. This is the hard requirement, and it is how the port is tested.
- **The renderer** is DOOM's own algorithm (BSP, segs, visplanes, masked sprites, colour maps), at 320×200 logical
  resolution. The view size can be set, and low detail is the default. Cutting features to get speed (flat-shaded
  floors, no light diminishing) is allowed only as a menu option, never in place of the real thing.
- **Sound:** the 108 effects on the sound card's ES5503, positioned by volume and pan. All are loaded at the start
  once OODOS allows more than 32 sound objects, which the owner has put in OODOS 2.13 (2026-12-18); per level until
  then. **Music:** every `D_*` song,
  with the AdLib (OPL) sound, rendered at build time from the WAD and streamed.
- **Input:** a USB keyboard (DOOM's default keys), mouse turning, and a gamepad if one is fitted.
- **Out of scope for 1.0:** network and multiplayer (`i_net`), DOOM II and PWADs, and the shareware IWAD. The code
  should keep shareware working if it costs nothing.

## The screen

- **Default:** the tile layer at 320×240 with 8 bits per pixel, doubled to 640×480. The 16×16 tiles are numbered
  column-major, so a screen column is a stride-16 run ([findings §5](docs/findings.md#5-video-the-video-card-93)).
  DOOM's 320×200 sits inside it, letterboxed, with 20 rows of the border colour above and below. Two frame buffers
  are flipped at vertical blank.
- **The palette:** `PLAYPAL`'s 14 palettes, quantised to 12 bits at build time. A flash is one `vid_palset`.
- **The 2D screens** (title, menus, status bar, intermission, finale, automap) are drawn by DOOM's `V_` routines into
  the same buffer. Card commands (FILL, COPY) may replace the copies where they measure faster.

## Rules of the platform

- **Integers:** a type that holds a 32-bit quantity is `int32_t` or `uint32_t` (or `fixed_t`/`angle_t`), never
  `int`. `int` is 16 bits here. A 16-bit `int` is used only where the value is proven to fit, and the hot loops
  rely on that.
- **No object over 64 KB.** Static data together must fit in one bank. Large tables go on the heap or in `mem_alloc`
  banks. The 11 lumps over 64 KB are split or re-cut at build time.
- **Hot loops are assembly** (`.s`, oocc's ABI). Each one keeps its C version as a reference, and a test compares
  the two. The loops are `FixedMul`, `FixedDiv`, `R_DrawColumn`, `R_DrawSpan`, `R_DrawFuzzColumn` and the
  translated column.
- **Nothing from the WAD is committed** (README, "The game data"). Tools read the WAD from `private/` and write into
  `build/`.
- **Requests, not patches:** when the port needs something from OODOS, a card or the emulator, it writes a request
  on this repo's issue for the need and stops for the owner (CLAUDE.md, "Where things are").

## Speed

- **The target is 30 frames a second** at full view and full detail on E1M1 (the owner, 2026-12-18), reached by
  moving onto the OO-2's new capabilities (PLAN, Phase C). The software baseline (Phase A) reaches what it can,
  at a reduced view by default, and reports it.
- The game logic always runs at DOOM's 35 tics a second, whatever the frame rate.

## Verification

1. **Demo sync (the oracle).** A host build of the ported game logic, in plain C with no `I_` video or sound, plays
   `DEMO1`-`DEMO3` and writes one checksum per tic. The checksum covers the players' and every mobj's x, y, z,
   angle, health and state, plus `prndindex`. The goldens come from **unmodified linuxdoom-1.10** built for 32-bit
   and run headless. The OO-2 build plays the same demos and prints its checksums on COM1, and `oo2-test` compares
   them. If any tic differs, the run fails.
2. **Pixels.** `oo2-test`'s `pixel` and `screen` checks on fixed frames: the title, a menu, and E1M1's first frame
   of `DEMO1` at a set view size. The reference images come from the host build's renderer. Every check samples
   points whose colours differ (CLAUDE.md, "What verify means here").
3. **Sound.** Tests can't hear. The game counts what it started (effects per id, songs) and prints the counts.
4. **Speed is measured, not pinned:** frames a second and the time spent in each part of a frame, reported in each
   unit's PR (spec rule of the OOCS repos).
5. **Acceptance:** the owner plays E1M1 through E1M3 in the Mac app with sound, then accepts the port.
