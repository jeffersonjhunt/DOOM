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
  kernel's mirror holds it. The plan named `tm_ticks`, but OODOS's tick (`TM_TICKS`) is 10 ms, ten times coarser, for
  the same call; the owner accepted `TM_MS`'s 1 ms in its place (2026-12-24, #17). A millisecond is 10,227 cycles of
  the 65816 at 10.23 MHz (oo-2 `hw/design.md`, "The timebase"), and the tables give cycles by that rate.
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
  | pixel fill | each call of the column or span drawer | walls' columns, the floors' and ceilings' spans, the sky's columns, sprites' and the weapon's columns: four fills, each kept apart, by the part the call is made from (wall set-up, planes, sprites; a call from any other part is a "bad fill", and the tool fails on it) |
  | 2D | `D_Display` | the status bar, the HUD, the menus, the view's border: the frame but the view and the flip |
  | the flip | `I_FinishUpdate` (`src/oo2/i_video.c`) | the frame shown, the wait for the vertical blank, the card's copy |
  | test | `-oosum`'s checksums, `-ooloadat`'s load | the test options' work, and the profile's own count of each view, kept out of the parts |
  | other | the main loop | input, sound and music, the loop itself; the melt wipe, whose frames are left out (below) |

- **Three charges to know,** left where they fall (the owner, 2026-12-24, #17): input polled during a frame
  (`NetUpdate`, called three times inside `R_RenderPlayerView`) is charged to BSP; the wipe's start
  (`wipe_StartScreen`, a copy of the screen) to 2D; and the melt's own flips to the flip. The wipe's start and the
  melt are in one frame, a melt's, which is left out (below), so only the first reaches the tables.
- **Where the counting is in id's code:** one include, in `doomdef.h`, and a macro at each point above, marked
  `OO-2` (`d_main.c`, `g_game.c`, `r_main.c`, `r_segs.c`, `r_plane.c`, `r_things.c`), plus the port's flip
  (`src/oo2/i_video.c`), the end at `I_Error` (both `i_system.c`) and the test options (`host/i_video_host.c`).
  **No probe has a line of its own:** each shares the line of the code it wraps, so every file keeps its lines where
  they were. That matters: `Z_ChangeTag`'s check prints its line number (`__LINE__`, `z_zone.h`), so a probe on a new
  line of `g_game.c` or `r_plane.c` would change the plain build. `make oocheck` (the static category) fails on a
  probe with a line of its own (`tools/oocheck.py --probes`).
- **Its own cost, taken off:** each entry and exit is a call of `TM_MS`. Most are the fill's, two for each column or
  span drawn, 500 to 750 calls a frame in the trial, and each call's pair costs about 2,700 cycles, split between the
  fill and the part it is called from. At the start the profile build times that cost as the draw code makes it, with the same macros:
  2,000 columns' fill entered and left inside wall set-up, as `R_RenderSegLoop` does, and 2,000 spans' inside
  planes, as `R_MapPlane` does, the clock's ticks that fall in the fill and in the part kept apart. It counts the
  calls of each fill, and the tool takes calls times cost off each fill and off the part it is called from (walls'
  off wall set-up, floors' and the sky's off planes, sprites' off sprite projection). What it took off is the row
  "the counting", so the rows still add up to the frame, and the cycles a pixel are net. The other entries and
  exits, 50 to 130 a frame in the trial (the parts' own), are not taken off: the tables say about how much they are. The
  timing loop's own few cycles a call are in the part's share, so the part's cost is a little high, and the net
  part a little low.
- **Frames with a melt wipe are left out:** a level's load, its start, and a game loaded each melt the screen, and
  that frame is no frame of play. The melt marks its frame (`PROF_MELT`), the build leaves it out of the counts and
  counts it in "melts", and the tool says how many were left out. Counting starts at the first level's frame S
  (`-ooprof N S`, 2 by default); from then on every frame is counted but a melt's, a later level's included.
- **What it prints** (`-ooprof N S`, `src/port/ooprof.c` says each field): the cost measured, once,
  `ooprof start hz H every N skip S cal C colfill .. colpart .. spanfill .. spanpart ..`; a line every N frames, and
  one at the end for the frames left,
  `ooprof frames F melts M tics K time T other .. logic .. bsp .. wall .. planes .. sprites .. fillwall ..
  fillplane .. fillsky .. fillsprite .. 2d .. flip .. test .. probes P callwall .. callplane .. callsky ..
  callsprite .. pixwall .. pixplane .. pixsky .. pixsprite .. nsprites .. nmonsters .. nsegs .. nplanes .. bad B
  badfill BF`; and last, `ooprof end lines L frames F melts M time T`, the lines printed and their sums. B counts a
  frame that ended inside a part, or a part left that was never entered, and BF a fill called from a part with no
  fill of its own: both 0, or the nesting is wrong.
- **The tool,** `tools/frameprof.py`, sums a scene's lines into its table below (`--doc docs/profile.md --scene
  NAME`). It fails on a log without the start line, a frames line or the end line, on a line with a field missing or
  unknown, on parts that don't add up to a line's time, on lines that don't add up to the end line's totals (a line
  lost), on B or BF not 0, and on a part left below 0 when the counting's cost is taken off. Its self-test
  (`--self-test test/frameprof.log`, in `make proftest`, the static category) reads a small log that must pass, then
  14 faults put in it that must each fail.
- **Sprites' pixels are counted as drawn, a little high:** a spectre's (fuzz) column can count up to 2 pixels more
  than it draws, as `R_DrawFuzzColumn` trims its ends after the count (the owner accepted it, 2026-12-24).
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
    the player alive, of which the first two (the load, and the melt it forces) come before the level's frame 2, where
    counting starts (`-ooprof 35 2`), so 33 frames are counted and none of them is a melt's.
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

- **The counting works on the card:** every line's parts add up to its time, the lines add up to the end line, no
  frame ended inside a part (B 0) and no fill was called from a part without one (BF 0), and the E3 scene's 220 tic
  lines match the host's. No scene's window had a melt in it.
- **Its cost, measured as the draw code makes it, is about 2,690 cycles a column's fill call and 2,640 a span's**
  (entry and exit, `TM_MS`'s call twice and the counting around it): about 1,150 in the fill and 1,500 in the part
  around it. That is 475 to 740 calls a frame, about 5% of the frame, now taken off. The first trial took nothing off,
  and its fill and the parts around it read high: walls' cycles a pixel by 30-50%, sprites' by about 60%.
- **The spans are most of the frame,** as D6's sampling found (findings §24): `R_DrawSpanLow`, in C, at about 980
  cycles a pixel in all three scenes, against the column drawer's 95 to 160. The sky's columns, now apart, are about
  76 a pixel: in the first trial they were in the spans' figure, which is why E3M6's read 614 against E1M1's 995.
- **E3M6 loads the sprites:** projection is 12% of its frame, against 1.3% in the other two; and its test part,
  `-oosum`'s checksums, is about a fifth of its time, which "without the test part and the counting" leaves out.

The first trial's figures, before the review's fixes, for the change (cycles a pixel, gross of the counting, the sky in
the floors'): E1M1 walls 196, floors 995, sprites 230; DEMO1 walls 128, floors 993, sprites 188; E3M6 walls 160,
floors and sky 614, sprites 263.

### E1M1's start

<!-- frameprof e1m1 -->
*35 frames, 35 tics, SDK 0.3.0, kit oo2/0.15; **a trial, not P1's figures**.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 2,073.7 | 21.208 | 68.3% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 79.5 | 0.813 | 2.6% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 1,985.1 | 20.302 | 65.3% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 0.0 | 0.000 | 0.0% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 9.1 | 0.093 | 0.3% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 293.6 | 3.002 | 9.7% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 165.4 | 1.692 | 5.4% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 141.3 | 1.445 | 4.7% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 40.1 | 0.410 | 1.3% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 29.9 | 0.306 | 1.0% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 11.6 | 0.119 | 0.4% |
| **Game logic** | `G_Ticker` | 13.9 | 0.142 | 0.5% |
| Other | the loop, input, sound | 95.6 | 0.978 | 3.1% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.2 | 0.002 | 0.0% |
| The counting | the fill calls' entries and exits, taken off the parts above | 172.7 | 1.766 | 5.7% |
| **The frame** | the rows' sum: the frame's time | **3,038.0** | **31.070** | 100% |

- **Frames a second:** 0.33; **game logic:** 13.9 ms a tic (0.142 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 2,865.1 ms a frame, 0.35 frames a second.
- **The counting's cost, taken off:** 661 fill calls a frame, each column's entry and exit 2,690 cycles (1,140 in the fill, 1,549 in its part) and each span's 2,644 (1,171, 1,473), timed at the start over 2,000 calls of each: 5.7% of the frame. **Not taken off:** the other 99 entries and exits a frame, about 0.4% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,199, 131 cycles each; floors and ceilings 20,681, 982 cycles each; sky 0; sprites 632, 148 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 7.0 sprites (0.0 of them monsters, live or dead), 34.0 wall segments drawn, 21.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof e1m1 -->

### DEMO1

<!-- frameprof demo1 -->
*104 frames, 104 tics, SDK 0.3.0, kit oo2/0.15; **a trial, not P1's figures**.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 1,855.3 | 18.975 | 72.2% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 76.2 | 0.779 | 3.0% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 1,772.6 | 18.129 | 69.0% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 0.0 | 0.000 | 0.0% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 6.5 | 0.067 | 0.3% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 181.2 | 1.853 | 7.1% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 128.4 | 1.313 | 5.0% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 54.3 | 0.556 | 2.1% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 32.9 | 0.336 | 1.3% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 40.5 | 0.415 | 1.6% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 11.1 | 0.114 | 0.4% |
| **Game logic** | `G_Ticker` | 67.8 | 0.694 | 2.6% |
| Other | the loop, input, sound | 72.8 | 0.745 | 2.8% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.3 | 0.004 | 0.0% |
| The counting | the fill calls' entries and exits, taken off the parts above | 124.3 | 1.271 | 4.8% |
| **The frame** | the rows' sum: the frame's time | **2,569.0** | **26.274** | 100% |

- **Frames a second:** 0.39; **game logic:** 67.8 ms a tic (0.694 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 2,444.4 ms a frame, 0.41 frames a second.
- **The counting's cost, taken off:** 475 fill calls a frame, each column's entry and exit 2,695 cycles (1,156 in the fill, 1,539 in its part) and each span's 2,644 (1,145, 1,498), timed at the start over 2,000 calls of each: 4.8% of the frame. **Not taken off:** the other 48 entries and exits a frame, about 0.2% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 8,318, 94 cycles each; floors and ceilings 18,472, 981 cycles each; sky 0; sprites 543, 123 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 6.9 sprites (2.0 of them monsters, live or dead), 12.6 wall segments drawn, 6.6 planes.
- From 3 lines (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof demo1 -->

### E3M6, from a save

<!-- frameprof e3 -->
*33 frames, 33 tics, SDK 0.3.0, kit oo2/0.15; **a trial, not P1's figures**.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 1,311.4 | 13.412 | 37.3% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 65.4 | 0.669 | 1.9% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 1,143.9 | 11.699 | 32.6% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 64.7 | 0.662 | 1.8% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 37.3 | 0.381 | 1.1% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 247.0 | 2.526 | 7.0% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 105.1 | 1.075 | 3.0% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 226.3 | 2.314 | 6.4% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 429.2 | 4.389 | 12.2% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 28.9 | 0.295 | 0.8% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 10.3 | 0.106 | 0.3% |
| **Game logic** | `G_Ticker` | 99.8 | 1.021 | 2.8% |
| Other | the loop, input, sound | 104.5 | 1.068 | 3.0% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 755.6 | 7.728 | 21.5% |
| The counting | the fill calls' entries and exits, taken off the parts above | 193.8 | 1.982 | 5.5% |
| **The frame** | the rows' sum: the frame's time | **3,511.8** | **35.916** | 100% |

- **Frames a second:** 0.28; **game logic:** 99.8 ms a tic (1.021 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 2,562.4 ms a frame, 0.39 frames a second.
- **The counting's cost, taken off:** 739 fill calls a frame, each column's entry and exit 2,690 cycles (1,130 in the fill, 1,560 in its part) and each span's 2,644 (1,176, 1,468), timed at the start over 2,000 calls of each: 5.5% of the frame. **Not taken off:** the other 133 entries and exits a frame, about 0.5% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,034, 111 cycles each; floors and ceilings 11,932, 980 cycles each; sky 8,760, 76 cycles each; sprites 2,385, 160 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 85.0 sprites (20.0 of them monsters, live or dead), 39.0 wall segments drawn, 22.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof e3 -->
