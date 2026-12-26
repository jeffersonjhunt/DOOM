# The profile (P1)

Where a frame's time goes on the card, part by part: the parts of [requirements.md](requirements.md)'s model of a
frame, measured. P1 replaces that model with these figures, and P2 ranks the requirements by them.

**Status: P1's figures on SDK 0.6.0 (#17, part 2).** The three scenes ran in full on SDK 0.6.0 (oocc 1.13), and
their tables ("P1's figures on SDK 0.6.0", below) are P1's figures: requirements.md's model of a frame is replaced by
them. Part 1 built the counting, the scenes and the tool, and tried each scene briefly on SDK 0.3.0; that trial is
kept at the end, marked as the trial, and "Against the trial" says what oocc 1.13 changed.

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
  span drawn, 500 to 750 calls a frame in the scenes, and each call's pair costs about 2,700 cycles, split between the
  fill and the part it is called from. At the start the profile build times that cost as the draw code makes it, with the same macros:
  2,000 columns' fill entered and left inside wall set-up, as `R_RenderSegLoop` does, and 2,000 spans' inside
  planes, as `R_MapPlane` does, the clock's ticks that fall in the fill and in the part kept apart. It counts the
  calls of each fill, and the tool takes calls times cost off each fill and off the part it is called from (walls'
  off wall set-up, floors' and the sky's off planes, sprites' off sprite projection). What it took off is the row
  "the counting", so the rows still add up to the frame, and the cycles a pixel are net. The other entries and
  exits, 50 to 130 a frame in the scenes (the parts' own), are not taken off: the tables say about how much they are. The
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

## P1's figures on SDK 0.6.0

The three scenes in full on SDK 0.6.0 (oocc 1.13, OODOS 2.14, kit `oo2/0.15`), each table written by
`tools/frameprof.py` from its scene's transcript. The card was built on this machine, which has `lame`, and the
scenes run on a build host's emulator; the figures are the card's machine time, so the emulator's speed doesn't
change them.

- **The checks held in every scene:** every line's parts add up to its time and the lines to the end line, B 0 and
  BF 0 on every line, and no counted frame was a melt's (0 left out in each). E3's 220 tic lines, the save's run and
  the drawn one, match the host's.
- **DEMO1 whole** is 1,710 tics: 1,708 frames counted, from the level's frame 2, about 63 minutes of the card's
  time. Its own count, `timed 1710 gametics in 133536 realtics`, is 0.45 frames a second, as the table's.

### Against the trial on SDK 0.3.0

The trial (below) ran the same counting on SDK 0.3.0, with oocc 1.10. Between the two, besides the compiler, the
library's file calls took the place of the port's `posix.c` and `boolean` became a `_Bool` (#61), and `dirtybox` was
fixed (#64).

- **oocc 1.13 hardly moved the frame.** E1M1's and E3M6's scenes are the same frames on both SDKs, and each frame is
  0.4% faster: 3,038.0 to 3,026.6 ms, and 3,511.8 to 3,496.2. The big parts (the fill, wall set-up, BSP, sprite
  projection, the game logic) are each within about 1% of the trial's.
- **The span drawer is the same cost:** `R_DrawSpanLow`, in C, 981 to 984 cycles a pixel in all three scenes, on both
  SDKs. The column drawers, in assembly, are within a few cycles a pixel (E1M1's walls 131 to 127, sprites 148 to 141;
  E3M6's walls 111 to 109, sprites 160 to 159), which is inside the counting's own grain: the cost timed at the start
  moves by up to 60 cycles a call between the fill and its part from run to run (a column's fill share 1,135 to 1,197).
- **What moved most is "other",** the loop, input and sound: 10 to 12 ms a frame less in both scenes (95.6 to 85.4
  ms, 104.5 to 92.8), about 0.1 M cycles, 11% of that part. The flip is 1 ms less. In E3M6 about 5 ms moved from
  the planes to the sky's fill (82 cycles a pixel, against 76), which nets to nothing.
- **DEMO1 whole is not the trial's 104 frames,** so it compares by share and by cycles a pixel. The floors' share falls
  from 69.0% to 53.7% at the same cost a pixel, as the whole demo draws fewer floor pixels a frame (12,414 against
  18,472) and more of walls (14,390 against 8,318) and sprites (2,961 against 543). Walls' cost a pixel falls from 94
  to 79 and sprites' rises from 123 to 142. Sprite projection's share goes from 1.3% to 5.1%, and the game logic's
  from 2.6% to 5.0% (0.69 to 1.15 M cycles a tic): the demo's start has 2.0 monsters in view, the whole demo 8.8.
  That is the play changing, not the code.

### E1M1's start

<!-- frameprof e1m1 -->
*35 frames, 35 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 2,072.3 | 21.194 | 68.5% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 76.8 | 0.785 | 2.5% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 1,986.8 | 20.319 | 65.6% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 0.0 | 0.000 | 0.0% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 8.7 | 0.089 | 0.3% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 295.6 | 3.023 | 9.8% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 163.8 | 1.675 | 5.4% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 141.8 | 1.450 | 4.7% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 40.4 | 0.413 | 1.3% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 29.8 | 0.305 | 1.0% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 10.9 | 0.112 | 0.4% |
| **Game logic** | `G_Ticker` | 13.7 | 0.140 | 0.5% |
| Other | the loop, input, sound | 85.4 | 0.873 | 2.8% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.3 | 0.003 | 0.0% |
| The counting | the fill calls' entries and exits, taken off the parts above | 172.7 | 1.766 | 5.7% |
| **The frame** | the rows' sum: the frame's time | **3,026.6** | **30.954** | 100% |

- **Frames a second:** 0.33; **game logic:** 13.7 ms a tic (0.140 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 2,853.6 ms a frame, 0.35 frames a second.
- **The counting's cost, taken off:** 661 fill calls a frame, each column's entry and exit 2,690 cycles (1,197 in the fill, 1,493 in its part) and each span's 2,644 (1,140, 1,503), timed at the start over 2,000 calls of each: 5.7% of the frame. **Not taken off:** the other 99 entries and exits a frame, about 0.4% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,199, 127 cycles each; floors and ceilings 20,681, 982 cycles each; sky 0; sprites 632, 141 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 7.0 sprites (0.0 of them monsters, live or dead), 34.0 wall segments drawn, 21.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof e1m1 -->

### DEMO1, whole

<!-- frameprof demo1 -->
*1,708 frames, 1,708 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 1,347.5 | 13.781 | 60.6% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 111.3 | 1.138 | 5.0% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 1,194.4 | 12.216 | 53.7% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 0.6 | 0.007 | 0.0% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 41.2 | 0.421 | 1.9% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 212.5 | 2.174 | 9.6% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 110.4 | 1.129 | 5.0% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 96.1 | 0.983 | 4.3% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 112.5 | 1.151 | 5.1% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 41.4 | 0.423 | 1.9% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 9.8 | 0.100 | 0.4% |
| **Game logic** | `G_Ticker` | 112.1 | 1.147 | 5.0% |
| Other | the loop, input, sound | 41.9 | 0.428 | 1.9% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.5 | 0.005 | 0.0% |
| The counting | the fill calls' entries and exits, taken off the parts above | 139.0 | 1.422 | 6.3% |
| **The frame** | the rows' sum: the frame's time | **2,223.7** | **22.743** | 100% |

- **Frames a second:** 0.45; **game logic:** 112.1 ms a tic (1.147 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 2,084.2 ms a frame, 0.48 frames a second.
- **The counting's cost, taken off:** 531 fill calls a frame, each column's entry and exit 2,690 cycles (1,135 in the fill, 1,555 in its part) and each span's 2,644 (1,161, 1,483), timed at the start over 2,000 calls of each: 6.3% of the frame. **Not taken off:** the other 79 entries and exits a frame, about 0.5% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 14,390, 79 cycles each; floors and ceilings 12,414, 984 cycles each; sky 50, 132 cycles each; sprites 2,961, 142 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 17.6 sprites (8.8 of them monsters, live or dead), 22.5 wall segments drawn, 11.8 planes.
- From 49 lines (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof demo1 -->

### E3M6, from a save

<!-- frameprof e3 -->
*33 frames, 33 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 1,316.3 | 13.462 | 37.6% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 64.4 | 0.659 | 1.8% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 1,144.9 | 11.709 | 32.7% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 70.0 | 0.716 | 2.0% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 37.0 | 0.378 | 1.1% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 248.4 | 2.541 | 7.1% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 98.8 | 1.010 | 2.8% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 225.4 | 2.305 | 6.4% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 429.0 | 4.388 | 12.3% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 28.8 | 0.294 | 0.8% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 9.3 | 0.095 | 0.3% |
| **Game logic** | `G_Ticker` | 99.6 | 1.018 | 2.8% |
| Other | the loop, input, sound | 92.8 | 0.950 | 2.7% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 753.9 | 7.710 | 21.6% |
| The counting | the fill calls' entries and exits, taken off the parts above | 193.8 | 1.982 | 5.5% |
| **The frame** | the rows' sum: the frame's time | **3,496.2** | **35.756** | 100% |

- **Frames a second:** 0.29; **game logic:** 99.6 ms a tic (1.018 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 2,548.4 ms a frame, 0.39 frames a second.
- **The counting's cost, taken off:** 739 fill calls a frame, each column's entry and exit 2,690 cycles (1,191 in the fill, 1,498 in its part) and each span's 2,649 (1,161, 1,488), timed at the start over 2,000 calls of each: 5.5% of the frame. **Not taken off:** the other 133 entries and exits a frame, about 0.5% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,034, 109 cycles each; floors and ceilings 11,932, 981 cycles each; sky 8,760, 82 cycles each; sprites 2,385, 159 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 85.0 sprites (20.0 of them monsters, live or dead), 39.0 wall segments drawn, 22.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof e3 -->

## The trial on SDK 0.3.0

**The trial, not P1's figures:** part 1's short runs, to show that the counting works and the parts add up. Run on
this machine's emulator, not a build host: the build host's image has no `lame`, which the card's music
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

### E1M1's start, the trial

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

### DEMO1, the trial (its first 104 frames)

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

### E3M6, from a save, the trial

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
