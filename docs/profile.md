# The profile (P1)

Where a frame's time goes on the card, part by part: the parts of [requirements.md](requirements.md)'s model of a
frame, measured. P1 replaces that model with these figures, and P2 ranks the requirements by them.

**Status: part 1 (#17).** The counting, the three scenes and the tool are built, and each scene has had a short
trial run on SDK 0.3.0 to show that the counting works and the parts add up. **The trial's figures below are not
P1's figures.** Those wait for the SDK that brings oocc 1.13, whose code generation changes them (the owner,
2026-12-24, #17): part 2 measures the three scenes there, writes their figures here, and replaces requirements.md's
model.

## The method

- **`make PROFILE=1`** builds `build/prof/DOOM.816`: DOOM with `OO_PROFILE`, which turns on the counting
  (`src/port/ooprof.h`, `src/port/ooprof.c`). Without it every counting macro is empty and the plain build is the
  same `DOOM.816`, byte for byte.
- **The clock is the card's timebase,** read through OODOS's `TM_MS`: the north bridge's millisecond counter, as the
  kernel's mirror holds it. OODOS's tick (`TM_TICKS`) is 10 ms, ten times coarser, for the same call. A millisecond
  is 10,227 cycles of the 65816 at 10.23 MHz (oo-2 `hw/design.md`, "The timebase"), and the tables give cycles by
  that rate.
- **Every point that enters or leaves a part** reads the clock and adds the time since the last point to the part
  that was running. So each tick of the clock is counted once, in one part, and the parts add up to the frame's
  time exactly; what no part claims is "other". A part's figure is how many of the clock's ticks fell in it, which is
  as good as sampling the program a thousand times a second: close over a scene's frames, rough for one frame.
- **The parts are nested,** each the time spent in it but not in a part entered inside it:

  | Part | Entered at | So it holds |
  | --- | --- | --- |
  | game logic | `G_Ticker` | a tic: the things, the specials, the status bar's and HUD's tickers, a level's load |
  | BSP and clipping | `R_RenderPlayerView` | the view's set-up, `R_RenderBSPNode`, `R_AddLine`, the solid and pass clipping |
  | wall set-up | `R_StoreWallRange`, `R_RenderMaskedSegRange` | the wall's scales and steps, `R_RenderSegLoop`'s columns, `R_GetColumn`, masked walls |
  | planes | `R_DrawPlanes` (from the view) | `R_MakeSpans`, `R_MapPlane`'s distances and steps, the flats' loads |
  | sprite projection | `R_AddSprites` (in the BSP's walk), `R_DrawMasked` | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clip arrays, the weapon's set-up |
  | pixel fill | each call of the column or span drawer | walls' columns, the spans and the sky's columns, sprites' and the weapon's columns, each kept apart |
  | 2D | `D_Display` | the status bar, the HUD, the menus, the view's border: the frame but the view and the flip |
  | the flip | `I_FinishUpdate` (`src/oo2/i_video.c`) | the frame shown, the wait for the vertical blank, the card's copy |
  | test | `-oosum`'s checksums, `-ooloadat`'s load | the test options' work, and the profile's own count of each view, kept out of the parts |
  | other | the main loop | input, sound and music, the melt wipe, the loop itself |

- **Where the counting is in id's code:** one include, in `doomdef.h`, and a macro at each point above, marked
  `OO-2` (`d_main.c`, `g_game.c`, `r_main.c`, `r_segs.c`, `r_plane.c`, `r_things.c`), plus the port's flip
  (`src/oo2/i_video.c`), the end at `I_Error` (both `i_system.c`) and the test options (`host/i_video_host.c`).
  `g_game.c` and `r_plane.c` keep every line where it was: their `Z_ChangeTag` checks print their line number
  (`__LINE__`), so a moved line would change the plain build.
- **Its own cost:** each entry and exit is a call of `TM_MS`, timed at the start (2,000 pairs) and printed. The
  tables give the entries and exits a frame and their share of the frame. Most are the fill's, two for each column
  or span drawn, so the fill's cycles a pixel include them.
- **What it prints** (`-ooprof N S`): a line every N frames, from the level's frame S on (2, so a level's load and
  its wipe are left out), and one at the end for the frames left:
  `ooprof frames F tics K time T other .. logic .. bsp .. wall .. planes .. sprites .. fillwall .. fillplane ..
  fillsprite .. 2d .. flip .. test .. probes P pixwall .. pixplane .. pixsprite .. nsprites .. nmonsters .. nsegs ..
  nplanes .. bad B`. B counts a frame that ended inside a part, or a part left that was never entered: 0, or the
  nesting is wrong.
- **The tool,** `tools/frameprof.py`, sums a scene's lines into its table below (`--doc docs/profile.md --scene
  NAME`). It fails on a log without the start line, a frames line or the end line, on a line with a field missing or
  unknown, on parts that don't add up to the frames' time, and on B not 0.
- The host build has the counting too (`make build/prof/host/doom`, by the host's clock in microseconds), to try a
  scene quickly; its times are the host's, not the card's.

## The scenes

Each is fixed and runs the same every time: `make scene-NAME` builds the profile build's card
(`build/prof/doom.img`), runs the scene on it headless, and writes its table here. Every scene is drawn in low
detail at view size 10, as the owner plays (`-oodetail 1 -ooblocks 10`), one tic a frame, with sound and music on.
`TRIAL=1` marks a table a trial; `SCENEQUIT=N` ends DEMO1 after N frames, for a trial.

- **E1M1's start** (`make scene-e1m1`): `-warp 1 1`, the player standing at the start, 35 frames from the level's
  second. The view every E1M1 player sees first: no monsters in view, much floor and ceiling.
- **DEMO1, whole** (`make scene-demo1`): `-timedemo demo1`, E1M5, 1,710 tics drawn, about an hour of the card's
  time. Play: walking, fighting, doors, the views changing every frame.
- **A busy E3 room, from a save** (`make scene-e3`): **E3M6, Mount Erebus, on ultra-violence, from its start,** where
  the view takes in the island below: about 85 sprites, 20 of them monsters, 39 wall segments and 22 planes a frame.
  - **Why this room:** E3's nine maps were each run from their start on the host's profile build, turning a full
    circle (`nsprites`, `nmonsters`). E3M6's start had the most in view by far: 20 monsters and 89 sprites at its
    best angle, where the next best, E3M2's, had 8 and 34, and the rest 6 monsters or fewer. A monster in view is
    a sprite to project and draw and a thing to think, so it loads the parts the other two scenes load least.
  - **The run** (`tools/mkdemo.py --e3`, a script, as D10's E1M2 run is): the player turns about 31 degrees right
    (to that best angle), fires the pistol twice, which wakes the monsters, and stands while they come on, to tic
    line 185.
  - **The save:** the card plays the run without drawing and saves at tic line 150 (`-oosaveat`), then plays it
    again from that save (`-ooloadat`), drawn and counted, to the run's end: 35 tics with the monsters awake and
    the player alive, of which the first two (the load, and the wipe it forces) are left out, so 33 frames counted.
    Both runs' tic lines must match the host's run of the same script (`tools/savetest.py --card`), so the scene is
    the same every time, and the counting changes nothing in the game. The save is made by the card in the same boot, as `make cardsavetest`'s is, as a save holds
    the card's own layout: so it is made again, the same, on any SDK, and never by hand. Being made from the WAD, it
    stays on the card.
  - `-ooloadat` needs `-oosum`, so this scene's frames carry the test options' checksums: they are its "test" part,
    outside the others.

## The trial on SDK 0.3.0

Run on this machine's emulator, not a build host: the build host's image has no `lame`, which the card's music
needs (docs/BUILD.md, "On a build host"). The figures are the card's machine time, so the emulator's speed doesn't
change them. DEMO1's trial is its first 104 frames (`SCENEQUIT=106`), not the whole demo.

What the trial shows, and no more:

- **The counting works on the card:** every line's parts add up to its time, no frame ended inside a part (B 0),
  and the E3 scene's 220 tic lines match the host's.
- **Its cost is about 1,120 cycles an entry or exit,** `TM_MS`'s call: 1,000 to 1,600 a frame, 4-5% of the frame.
- **The spans are most of the frame,** as D6's sampling found (findings §24): `R_DrawSpanLow`, in C, at about 600 to
  1,000 cycles a pixel against the column drawer's 130 to 260.
- **E3M6 loads the sprites:** projection is 13% of its frame, against 1.5% in the other two; and its test part,
  `-oosum`'s checksums, is about a fifth of its time, which "without the test part" leaves out.

### E1M1's start

<!-- frameprof e1m1 -->
*35 frames, 35 tics, SDK 0.3.0, kit oo2/0.15; **a trial, not P1's figures**.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 2,144.2 | 21.929 | 70.9% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 118.5 | 1.212 | 3.9% |
| &nbsp;&nbsp;floors, ceilings and sky | the span drawer from `R_MapPlane`; the sky's columns | 2,011.4 | 20.571 | 66.5% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 14.2 | 0.146 | 0.5% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 343.5 | 3.513 | 11.4% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 198.8 | 2.033 | 6.6% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 141.7 | 1.449 | 4.7% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 46.6 | 0.476 | 1.5% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 30.0 | 0.307 | 1.0% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 9.7 | 0.100 | 0.3% |
| **Game logic** | `G_Ticker` | 13.9 | 0.142 | 0.5% |
| Other | the loop, input, sound, the wipe | 94.9 | 0.971 | 3.1% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.3 | 0.004 | 0.0% |
| **The frame** | the parts' sum: the frame's time | **3,023.7** | **30.924** | 100% |

- **Frames a second:** 0.33; **game logic:** 13.9 ms a tic (0.142 M cycles).
- **Without the test part:** 3,023.3 ms a frame, 0.33 frames a second.
- **The counting's cost:** 1,421 entries and exits a frame, each about 1,122 cycles (timed at the start: 2,000 pairs in 439 of the clock's ticks), so about 5.2% of the frame is the counting, spread over the parts it enters and leaves.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,199, 196 cycles each; floors 20,681, 995 cycles each; sprites 632, 230 cycles each. The cycles a pixel include the counting's own entry and exit for each column or span.
- **The views held, a frame:** 7.0 sprites (0.0 of them monsters, live or dead), 34.0 wall segments drawn, 21.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the level's frame 2 on.
<!-- /frameprof e1m1 -->

### DEMO1

<!-- frameprof demo1 -->
*104 frames, 104 tics, SDK 0.3.0, kit oo2/0.15; **a trial, not P1's figures**.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 1,908.5 | 19.519 | 74.6% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 104.2 | 1.065 | 4.1% |
| &nbsp;&nbsp;floors, ceilings and sky | the span drawer from `R_MapPlane`; the sky's columns | 1,794.4 | 18.352 | 70.1% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 10.0 | 0.102 | 0.4% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 214.6 | 2.195 | 8.4% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 152.8 | 1.563 | 6.0% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 54.5 | 0.557 | 2.1% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 37.2 | 0.380 | 1.5% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 40.6 | 0.415 | 1.6% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 9.7 | 0.099 | 0.4% |
| **Game logic** | `G_Ticker` | 67.9 | 0.694 | 2.7% |
| Other | the loop, input, sound, the wipe | 72.1 | 0.738 | 2.8% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.3 | 0.003 | 0.0% |
| **The frame** | the parts' sum: the frame's time | **2,558.3** | **26.164** | 100% |

- **Frames a second:** 0.39; **game logic:** 67.9 ms a tic (0.694 M cycles).
- **Without the test part:** 2,558.0 ms a frame, 0.39 frames a second.
- **The counting's cost:** 998 entries and exits a frame, each about 1,120 cycles (timed at the start: 2,000 pairs in 438 of the clock's ticks), so about 4.3% of the frame is the counting, spread over the parts it enters and leaves.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 8,318, 128 cycles each; floors 18,472, 993 cycles each; sprites 543, 188 cycles each. The cycles a pixel include the counting's own entry and exit for each column or span.
- **The views held, a frame:** 6.9 sprites (2.0 of them monsters, live or dead), 12.6 wall segments drawn, 6.6 planes.
- From 3 lines (one every 35 frames, and one at the end), from the level's frame 2 on.
<!-- /frameprof demo1 -->

### E3M6, from a save

<!-- frameprof e3 -->
*33 frames, 33 tics, SDK 0.3.0, kit oo2/0.15; **a trial, not P1's figures**.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 1,397.6 | 14.294 | 40.0% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 94.6 | 0.967 | 2.7% |
| &nbsp;&nbsp;floors, ceilings and sky | the span drawer from `R_MapPlane`; the sky's columns | 1,241.7 | 12.699 | 35.5% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 61.3 | 0.627 | 1.8% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 281.3 | 2.877 | 8.0% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 135.2 | 1.383 | 3.9% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 227.1 | 2.323 | 6.5% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 457.4 | 4.678 | 13.1% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 28.9 | 0.296 | 0.8% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 8.5 | 0.087 | 0.2% |
| **Game logic** | `G_Ticker` | 99.9 | 1.021 | 2.9% |
| Other | the loop, input, sound, the wipe | 103.8 | 1.061 | 3.0% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 755.9 | 7.731 | 21.6% |
| **The frame** | the parts' sum: the frame's time | **3,495.6** | **35.751** | 100% |

- **Frames a second:** 0.29; **game logic:** 99.9 ms a tic (1.021 M cycles).
- **Without the test part:** 2,739.7 ms a frame, 0.37 frames a second.
- **The counting's cost:** 1,610 entries and exits a frame, each about 1,122 cycles (timed at the start: 2,000 pairs in 439 of the clock's ticks), so about 5.1% of the frame is the counting, spread over the parts it enters and leaves.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,034, 160 cycles each; floors 20,693, 614 cycles each; sprites 2,385, 263 cycles each. The cycles a pixel include the counting's own entry and exit for each column or span.
- **The views held, a frame:** 85.0 sprites (20.0 of them monsters, live or dead), 39.0 wall segments drawn, 22.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the level's frame 2 on.
<!-- /frameprof e3 -->
