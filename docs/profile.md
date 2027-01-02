# The profile (P1)

Where a frame's time goes on the card, part by part: the parts of [requirements.md](requirements.md)'s model of a
frame, measured. P1 replaces that model with these figures, and P2 ranks the requirements by them.

**Status: P1's figures on SDK 0.6.0 (#17, part 2).** The three scenes ran in full on SDK 0.6.0 (oocc 1.13), and
their tables ("P1's figures on SDK 0.6.0", below) are P1's figures: requirements.md's model of a frame is replaced by
them. Part 1 built the counting, the scenes and the tool, and tried each scene briefly on SDK 0.3.0; that trial is
kept at the end, marked as the trial, and "Against the trial" says what oocc 1.13 changed. P2 (#18) adds "Where a
tic goes (P2)": DEMO1's game logic split by function, on SDK 0.6.0. P3a (#73) adds "P3a's figures": the three
scenes again with the span drawers in assembly, 0.95 / 1.00 / 0.66 frames a second against P1's 0.35 / 0.48 /
0.39. P3b (#73) adds "P3b's starting profile" (a tic split again in DEMO1 and E3M6's fight, P1's "other" split, and
the three scenes at P3b's start) and "P3b's figures": the logic's hot paths in assembly, DEMO1's tic from 1.197 M
cycles to 0.992 M. The move to SDK 0.9.0 (#78) adds "On SDK 0.9.0": the tic again, unchanged; and the moves to
0.10.0 (#89) and 0.13.0 (#97), "On SDK 0.10.0" and "On SDK 0.13.0", the same.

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
  | other | the main loop | the loop itself, and since P3b only that: `I_StartFrame`, `M_Ticker`, the demo's advance, `NetUpdate`'s clock; the melt wipe, whose frames are left out (below) |
  | input (P3b) | `I_StartTic` in the main loop, to `G_BuildTiccmd` | OODOS's input events read, DOOM's posted and the tic built; the card's sound events, but their music |
  | wait (P3b) | `I_StartTic`'s pacing | a quick frame waiting for the next tic's time, at 35 tics a second; never under `-timedemo` |
  | sfx (P3b) | `S_UpdateSounds` | the sound effects' positions and ends, once a frame; effects started by the game logic stay in it |
  | music (P3b) | `Pace` (`src/oo2/i_sound.c`), from `I_SubmitSound` and a NEED event | the music's paced loads: each a synchronous `SND_FLOAD` of 128 KB, at most one a second |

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
  fillplane .. fillsky .. fillsprite .. 2d .. flip .. test .. input .. wait .. sfx .. music .. probes P callwall .. callplane .. callsky ..
  callsprite .. pixwall .. pixplane .. pixsky .. pixsprite .. nsprites .. nmonsters .. nsegs .. nplanes .. bad B
  badfill BF`; and last, `ooprof end lines L frames F melts M time T`, the lines printed and their sums. B counts a
  frame that ended inside a part, or a part left that was never entered, and BF a fill called from a part with no
  fill of its own: both 0, or the nesting is wrong.
- **The tool,** `tools/frameprof.py`, sums a scene's lines into its table below (`--doc docs/profile.md --scene
  NAME`). It fails on a log without the start line, a frames line or the end line, on a line with a field missing or
  unknown, on parts that don't add up to a line's time, on lines that don't add up to the end line's totals (a line
  lost), on B or BF not 0, and on a part left below 0 when the counting's cost is taken off. Its self-test
  (`--self-test test/frameprof.log`, in `make proftest`, the static category) reads a small log that must pass, then
  15 faults put in it that must each fail.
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

## P3a's figures: the span drawers in assembly

P1's three scenes again after P3a (#73): `R_DrawSpan` and `R_DrawSpanLow` in assembly, and low detail's spans
counted before the doubling, as DOS DOOM's (linuxdoom's count drew each span twice as wide, findings §33). The same
scenes on the same SDK, the card built on this machine and the scenes run on a build host's emulator, each table
written by `tools/frameprof.py` from its scene's transcript. P1's tables above stay P1's.

| Scene | Frames a second, P1 | After P3a | The floors' and ceilings' fill, P1 | After P3a | Cycles a pixel, P1 | After P3a |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| E1M1's start | 0.35 | **0.95** | 20.32 M a frame (65.6%) | 2.17 M (17.3%) | 982 | 105 |
| DEMO1, whole | 0.48 | **1.00** | 12.22 M (53.7%) | 1.31 M (11.2%) | 984 | 105 |
| E3M6, from a save | 0.39 | **0.66** | 11.71 M (32.7%) | 1.24 M (4.9%) | 981 | 104 |

- **The frames a second** are each table's "without the test part and the counting", as P1's are. DEMO1's own count
  is `timed 1710 gametics in 68468 realtics`, 0.87 frames a second (P1's: 133,536 realtics, 0.45).
- **The span drawer is 104-105 cycles a pixel** in all three, net of the counting, against id's C's 981-984: 9.4
  times. The two factors multiply: about 2.0 from the fixed count (a low-detail span draws half the steps it did:
  996 to 507 cycles a pixel in DOOMTEST's C) and about 4.8 from the assembly (9.4 / 2.0). DOOMTEST's own timing
  gives 112 for spans of 160, 4.5 times its C (findings §32).
- **The floors' and ceilings' share** falls from 33-66% of the frame to 5-17%. What is left is spread: after the
  whole fill (3.08 M in E1M1, 2.87 M in DEMO1), wall set-up is the largest part in E1M1 (3.00 M, 24.0%) and DEMO1
  (2.18 M, 18.7%); in E3M6 sprite projection is the largest of all (4.38 M, 17.3%); and the game logic is a tenth of
  DEMO1's frame (1.15 M a tic, unchanged).
- **What else moved:** "other", the loop, input and sound, is 28 ms a frame less in E1M1 and 19 ms in DEMO1 (the
  same in E3M6), presumably as the music's feeding comes by the card's time, and a frame takes less of it. Every
  other part is within 3 ms a frame of P1's, and the pixel counts are P1's: a fill's pixels are counted by the
  drawer's call, so the walls shown again by findings §33's fix are not counted again.
- **The checks held in every scene:** the parts add up to every line's time and the lines to the end line, B 0 and
  BF 0 on every line, no melt counted (0 left out in each), and E3's 220 tic lines, the save's run and the drawn one,
  match the host's. The card was built on this machine and the scenes ran on a build host, about 20 minutes for
  the three.

### E1M1's start, after P3a

<!-- frameprof p3a-e1m1 -->
*35 frames, 35 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 301.1 | 3.079 | 24.6% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 79.6 | 0.814 | 6.5% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 212.3 | 2.171 | 17.3% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 0.0 | 0.000 | 0.0% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 9.2 | 0.094 | 0.7% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 293.2 | 2.998 | 24.0% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 166.6 | 1.703 | 13.6% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 141.8 | 1.450 | 11.6% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 39.8 | 0.407 | 3.3% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 29.6 | 0.303 | 2.4% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 8.1 | 0.083 | 0.7% |
| **Game logic** | `G_Ticker` | 13.7 | 0.140 | 1.1% |
| Other | the loop, input, sound | 57.1 | 0.584 | 4.7% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.3 | 0.003 | 0.0% |
| The counting | the fill calls' entries and exits, taken off the parts above | 172.7 | 1.766 | 14.1% |
| **The frame** | the rows' sum: the frame's time | **1,223.9** | **12.517** | 100% |

- **Frames a second:** 0.82; **game logic:** 13.7 ms a tic (0.140 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 1,050.9 ms a frame, 0.95 frames a second.
- **The counting's cost, taken off:** 661 fill calls a frame, each column's entry and exit 2,690 cycles (1,130 in the fill, 1,560 in its part) and each span's 2,644 (1,176, 1,468), timed at the start over 2,000 calls of each: 14.1% of the frame. **Not taken off:** the other 99 entries and exits a frame, about 1.1% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,199, 131 cycles each; floors and ceilings 20,681, 105 cycles each; sky 0; sprites 632, 148 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 7.0 sprites (0.0 of them monsters, live or dead), 34.0 wall segments drawn, 21.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof p3a-e1m1 -->

### DEMO1, whole, after P3a

<!-- frameprof p3a-demo1 -->
*1,708 frames, 1,708 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 280.2 | 2.865 | 24.6% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 110.6 | 1.131 | 9.7% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 127.6 | 1.305 | 11.2% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 0.6 | 0.007 | 0.1% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 41.3 | 0.422 | 3.6% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 213.1 | 2.180 | 18.7% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 110.3 | 1.128 | 9.7% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 95.9 | 0.981 | 8.4% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 112.5 | 1.150 | 9.9% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 41.4 | 0.423 | 3.6% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 9.6 | 0.099 | 0.8% |
| **Game logic** | `G_Ticker` | 112.1 | 1.147 | 9.9% |
| Other | the loop, input, sound | 22.9 | 0.234 | 2.0% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.5 | 0.005 | 0.0% |
| The counting | the fill calls' entries and exits, taken off the parts above | 139.0 | 1.422 | 12.2% |
| **The frame** | the rows' sum: the frame's time | **1,137.5** | **11.633** | 100% |

- **Frames a second:** 0.88; **game logic:** 112.1 ms a tic (1.147 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 998.0 ms a frame, 1.00 frames a second.
- **The counting's cost, taken off:** 531 fill calls a frame, each column's entry and exit 2,690 cycles (1,140 in the fill, 1,549 in its part) and each span's 2,644 (1,171, 1,473), timed at the start over 2,000 calls of each: 12.2% of the frame. **Not taken off:** the other 79 entries and exits a frame, about 0.9% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 14,390, 79 cycles each; floors and ceilings 12,414, 105 cycles each; sky 50, 132 cycles each; sprites 2,961, 143 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 17.6 sprites (8.8 of them monsters, live or dead), 22.5 wall segments drawn, 11.8 planes.
- From 49 lines (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof p3a-demo1 -->

### E3M6, from a save, after P3a

<!-- frameprof p3a-e3 -->
*33 frames, 33 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 291.2 | 2.978 | 11.8% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 64.1 | 0.655 | 2.6% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 120.8 | 1.236 | 4.9% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 68.3 | 0.699 | 2.8% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 37.9 | 0.388 | 1.5% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 249.3 | 2.550 | 10.1% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 100.1 | 1.023 | 4.0% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 224.8 | 2.299 | 9.1% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 428.3 | 4.380 | 17.3% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 28.7 | 0.293 | 1.2% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 9.7 | 0.099 | 0.4% |
| **Game logic** | `G_Ticker` | 99.5 | 1.017 | 4.0% |
| Other | the loop, input, sound | 93.1 | 0.952 | 3.8% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 754.1 | 7.712 | 30.5% |
| The counting | the fill calls' entries and exits, taken off the parts above | 193.8 | 1.982 | 7.8% |
| **The frame** | the rows' sum: the frame's time | **2,472.4** | **25.286** | 100% |

- **Frames a second:** 0.40; **game logic:** 99.5 ms a tic (1.017 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 1,524.5 ms a frame, 0.66 frames a second.
- **The counting's cost, taken off:** 739 fill calls a frame, each column's entry and exit 2,690 cycles (1,171 in the fill, 1,519 in its part) and each span's 2,644 (1,171, 1,473), timed at the start over 2,000 calls of each: 7.8% of the frame. **Not taken off:** the other 133 entries and exits a frame, about 0.7% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,034, 109 cycles each; floors and ceilings 11,932, 104 cycles each; sky 8,760, 80 cycles each; sprites 2,385, 163 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 85.0 sprites (20.0 of them monsters, live or dead), 39.0 wall segments drawn, 22.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof p3a-e3 -->

## Where a tic goes (P2)

P1's parts give the game logic as one figure, `G_Ticker`. P2 (#18) splits a tic by the program counter, on SDK 0.6.0, so
that the requirements that shorten a tic (M1, C4 and the new rows,
[requirements.md](requirements.md#p2-the-requirements-ranked)) are counted from a measurement, not guessed.

- **How:** `make profile`, D3's sampling (findings §16): `tools/ooprof.py` runs DEMO1 without drawing
  (`-timedemo demo1 -nodraw`, music on, as the plain card plays it), from the level's first tic (`-oolevel`) to the
  demo's end, stops the emulator every 100 ms of machine time, and names the function the program counter is in, a
  library routine by its caller. The plain card (`build/doom.img`, SDK 0.6.0) was built on this machine and run on a
  build host's emulator, as P1's scenes were ([BUILD.md](BUILD.md#on-a-build-host)): `make -o build/doom.img profile`,
  so make rebuilt nothing. The report is the card's machine time: the emulator's speed doesn't change it. The
  samples were read again here from the host's `profile.txt.raw`, against this machine's `DOOM.816`, and gave the
  same report, line for line.
- **The tic:** 2,002 samples, 200.2 s of machine time for 1,710 tics: **117.1 ms a tic, 1.197 M cycles**, 8.5 tics a
  second. That is the whole loop without drawing: `G_Ticker`, input, sound and the music's loads. P1's `G_Ticker`,
  drawn, is 1.147 M (DEMO1's table above); the music's waits are 3.5% of this run (findings §26), and without them the
  run's tic is about 1.155 M, within 1% of P1's.
- **A sample is 0.05% of the tic,** so a share under about 1% is a handful of samples: rough.

| Share | Samples | Where | What it is |
| ---: | ---: | --- | --- |
| 30.87% | 618 | `P_CrossBSPNode` | the sight walk, in assembly (`src/oo2/sight.s`): the BSP walk, `P_CrossSubsector` and the side test, all in this one label |
| 8.59% | 172 | `P_MobjThinker` | every thing, every tic |
| 5.79% | 116 | `P_RunThinkers` | the thinkers' list |
| 4.15% | 83 | `n816_mul16` | oocc's 16-bit multiply: an index times a structure's size (callers below) |
| 3.50% | 70 | OODOS, bank 01 | outside the program: OODOS's calls, the music's loads among them |
| 3.35% | 67 | `P_BlockLinesIterator` | movement's blockmap walk over lines |
| 3.30% | 66 | `FixedMul` | S1's assembly (`src/oo2/fixed.s`), about 780 cycles a call |
| 3.30% | 66 | `R_PointOnSide` | the BSP side test, nearly all from `R_PointInSubsector` (58 of 66) |
| 3.05% | 61 | `P_CheckPosition` | movement's check |
| 2.40% | 48 | `P_CheckSight` | sight's set-up, in C |
| 2.35% | 47 | `R_PointInSubsector` | which subsector a point is in |
| 2.30% | 46 | `FixedDiv` | S1's assembly, about 1,560-1,810 cycles a call |
| 1.85% | 37 | `n816_mul32` | oocc's 32-bit multiply |
| 1.75% | 35 | `PIT_CheckThing` | movement's thing checks |
| 1.60% | 32 | `P_BlockThingsIterator` | the blockmap's thing lists |

**By kind,** of the 2,002 samples, each sample in one kind:

| Kind | Share | Samples | Which |
| --- | ---: | ---: | --- |
| **Sight** | 38.0% | 761 | its own code 704: `P_CrossBSPNode` 618, `P_CheckSight` 48, `P_SightOpening` 16, `P_InterceptVector2` 6, and `P_CheckSight`'s `n816_mul32` 16; and its fixed point, 57: `FixedDiv` 39 (`P_InterceptVector2` 26, `P_SightOpening` 13), `FixedMul` 18 (`P_InterceptVector2`) |
| **Movement and the blockmap** | 18.4% | 369 | `P_BlockLinesIterator` 67, `R_PointOnSide` 66, `P_CheckPosition` 61, `R_PointInSubsector` 47, `PIT_CheckThing` 35, `P_BlockThingsIterator` 32, `PIT_CheckLine` 26, `P_SetThingPosition` 16, `P_TryMove` 12, `P_UnsetThingPosition` 7 |
| **The thinkers' own code** | 14.4% | 288 | `P_MobjThinker` 172, `P_RunThinkers` 116 |
| **oocc's runtime helpers, outside sight** | 7.8% | 157 | `n816_mul16` 83, `n816_mul32` 21, `n816_smod32` 30, `n816_sdiv32` 19, `n816_udiv32` 4 |
| **OODOS, outside the program** | 6.4% | 128 | banks 01 (70), 03 (26), 06 (10), 00 (8), 07 (6), 04 (6), 05 (2) |
| **`FixedMul` and `FixedDiv`, outside sight** | 2.7% | 55 | `FixedMul` 48, `FixedDiv` 7 |
| The rest | 12.2% | 244 | over 80 functions, none above 1.5% |

- **`P_InterceptVector2` is sight's:** it is in `p_sight.c`, and on the card only `P_SightOpening` calls it, which
  the sight walk in `sight.s` calls. So 57 of the 112 samples in `FixedMul` and `FixedDiv` are sight's, and are
  counted there. All of oocc's helpers together are 173 samples, 8.6%, 16 of them sight's.
- **oocc's helpers, by name and caller** (`tools/ooprof.py`'s caller lines):
  - `n816_mul16`, 83: `R_PointInSubsector` 46, `P_BlockThingsIterator` 10, `P_SetMobjState` 8,
    `P_BlockLinesIterator` 6, `P_LookForPlayers` 4, `P_UpdateSpecials` 4, others 5: indexing by a constant size.
  - `n816_mul32`, 37: `P_Move` 20, `P_CheckSight` 16 (its `pnum`, a sector's number times `numsectors`), one other.
  - `n816_smod32`, 30: `P_UpdateSpecials` 17 (`% anim->numpics`), `P_RunThinkers` 5, `P_BlockLinesIterator` 5,
    `P_BlockThingsIterator` 3.
  - `n816_sdiv32`, 19: `P_UpdateSpecials` 16 (`leveltime / anim->speed`), `P_CalcHeight` 3.
  - `n816_udiv32`, 4.
- **`FixedMul`'s and `FixedDiv`'s callers,** read from the same samples' stacks by the tool's own caller reading (a
  few stale stack bytes give odd names, so these are close, not exact): `FixedMul`'s 66 from `P_PointOnDivlineSide`
  24, `P_InterceptVector2` 18, `R_PointOnSide` 9, `P_InterceptVector` 6, `P_PointOnLineSide` 3, others 6;
  `FixedDiv`'s 46 from `P_InterceptVector2` 26, `P_SightOpening` 13, `P_InterceptVector` 4, others 3. So half of
  them are sight's openings, and most of the rest the line-of-fire and movement traces (`P_PathTraverse`'s
  intercepts, `P_PointOnDivlineSide`).
- **What M1 could take off a tic:** at M1's target, a FixedMul at about 30 cycles in place of 780 and a divide at about
  30 in place of 1,560-1,810, about **5.4% of the tic**, some 0.062 M cycles in DEMO1. By today's OO-AP protocol path,
  about 11 µs (about 110 cycles) a call (findings §7), it is about 5.0%. Half of it is sight's: once sight is off the
  CPU (M5, accepted 2026-12-26), M1's part of a tic is about 2.7%. Most of the tic is not in FixedMul, as D3 found
  (§16), and that holds on SDK 0.6.0.

**Against findings §16 and §22,** the same run on older SDKs:

- **The sight walk holds its share:** 30.9% now, 31% at #40 (§22, 600 of 1,927 samples). `P_MobjThinker` 8.6%
  (8.5% then), `P_RunThinkers` 5.8% (5.7%), `n816_mul16` 4.2% (4.4%).
- **The divides fell:** at D3 (§16, after `P_DivlineSide`) `n816_sdiv32` was 8.0% and `n816_smod32` 4.4%; now 1.0%
  and 1.5%. oocc 1.10's divide takes four steps a pass (C4's part delivered), and `P_CheckSight`'s pointer
  difference divide no longer shows: its helper calls now are the `pnum` multiply.
- **The run is 4% longer than #40's,** 200.2 s against 192 s (8.9 tics a second): #40 ran before the music (D9),
  whose loads are 3.5% of DEMO1 (§26). They are part of OODOS's 6.4% here.

The log of the run, its samples and their `.raw` stay on this machine and the build host, outside the repo.

## P3b's starting profile

Before P3b (#73) puts any of the logic into assembly, on main as P3a left it (SDK 0.6.0): P2's split of a tic again,
and E3M6's fight split the same way, so the routines are picked from what is measured; and P1's three scenes again,
with P1's "other" split (the owner, 2026-12-26, #73, question 4: "as recommended").

- **How:** the cards were built on this machine and run on a build host's emulator, in one run (`make -o`, as P3a's
  scenes were): `make profile` (DEMO1 without drawing, as P2), `make profile-e3` (new: E3M6's run without drawing,
  sampled every 2 ms from its save at tic line 150 to its end, on the profile's card without `-ooprof`, so nothing
  is counted), and `make scene-e1m1`, `scene-e3` and `scene-demo1`, whose tables are below.
- **Calls a tic** are the host's (gprof, `-nodraw`, built with `-pg -fno-inline` so no call is folded away): the
  game is the same tic for tic on the host and the card (findings §16). E3M6's are the run's tics 150 to 184, a run
  to the end less one stopped at tic line 150.
- **E3M6's sampler run never saw its end line,** `realtics`, and stopped at its 50,000 samples' limit, the card
  having sat at the shell since the demo's end: the last sample in DOOM's code is the 5,564th, and the samples after
  it are left out. Of those 5,564, 3,639 are `-oosum`'s own checksums and printing (`I_StartFrame`, the checksum's
  static functions, which read as `I_NotePalette`, their helpers, and `printf`'s), which the scene needs for its save
  and are left out too. The 1,925 left, 3.85 s of machine time over 35 tics, are E3M6's tic: **1.125 M cycles**,
  of which 277 samples (0.16 M) are OODOS's and the library's system calls, most of them the tic lines' printing.
  Without those it is 0.963 M, against the drawn scene's `G_Ticker`, 1.019 M.

### DEMO1's tic again

2,002 samples, 100 ms apart, for 1,710 tics: **117.1 ms a tic, 1.197 M cycles**, as P2's. Every function is within
a few samples of P2's: `P_CrossBSPNode` 619 (P2 618), `P_MobjThinker` 174 (172), `P_RunThinkers` 116 (116).

### The logic's candidates, ranked

Each routine's cycles a tic are its samples times the machine time between two, over the tics; an oocc helper's
samples are its caller's (`n816_mul16` and `n816_smod32`, by `tools/ooprof.py`'s caller reading): a routine's
samples are its own and those of every helper read as called from it, the one rule for this table and the next
section's. A sample is
0.05% of DEMO1's tic and 0.05% of E3M6's, so a figure under about 1% is rough. "At 2×" is half the routine's cycles
a tic, the plan's estimate (requirements.md, "The port's own work").

| Routine | DEMO1: samples | cycles a tic | share | calls a tic | cycles a call | at 2×, off a tic | E3M6: samples | cycles a tic | share | calls a tic | at 2×, off a tic |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `P_MobjThinker` | 174 | 104.1 k | 8.7% | 249.2 | 418 | 52.0 k | 222 | 129.7 k | 11.5% | 304.1 | 64.9 k |
| `P_RunThinkers` (with its `n816_smod32`) | 118 | 70.6 k | 5.9% | 1 | 70,574 | 35.3 k | 127 | 74.2 k | 6.6% | 1 | 37.1 k |
| `R_PointInSubsector` (with its `n816_mul16`) | 99 | 59.2 k | 4.9% | 15.6 | 3,796 | 29.6 k | 11 | 6.4 k | 0.6% | 1.3 | 3.2 k |
| `P_BlockLinesIterator` (with its helpers) | 77 | 46.1 k | 3.8% | 16.8 | 2,741 | 23.0 k | 6 | 3.5 k | 0.3% | 3.2 | 1.8 k |
| `P_CheckPosition` | 62 | 37.1 k | 3.1% | 9.6 | 3,863 | 18.5 k | 3 | 1.8 k | 0.2% | 0.6 | 0.9 k |
| `R_PointOnSide` | 60 | 35.9 k | 3.0% | 136.7 | 263 | 17.9 k | 18 | 10.5 k | 0.9% | 14.1 | 5.3 k |
| `PIT_CheckThing` | 43 | 25.7 k | 2.1% | 36.0 | 714 | 12.9 k | 2 | 1.2 k | 0.1% | 0.7 | 0.6 k |
| `P_BlockThingsIterator` (with its helpers) | 34 | 20.3 k | 1.7% | 34.1 | 596 | 10.2 k | 2 | 1.2 k | 0.1% | 3.8 | 0.6 k |
| `PIT_CheckLine` | 26 | 15.6 k | 1.3% | 66.6 | 233 | 7.8 k | 0 | 0 | 0% | 0.6 | 0 |
| **The nine** | **693** | **414.5 k** | **34.6%** | | | **207.2 k** | **391** | **228.5 k** | **20.3%** | | **114.3 k** |

- **At twice the C's speed the nine take 0.207 M cycles off DEMO1's tic** (17.3% of it), against P2's 0.19 M (660
  samples then, 693 now: the helpers are counted with their callers here); **0.114 M off E3M6's** (10.2%).
- **E3M6's fight is sight's:** its monsters mostly look (`A_Look` 12.2 calls a tic, `A_Chase` 0.1), so movement and
  the blockmap hardly run, and the thinkers and sight are most of the tic.
- **The sight check, in assembly already** (`src/oo2/sight.s`), is still the largest part of both: `P_CrossBSPNode`
  619 samples in DEMO1 (30.9%) and 738 in E3M6 (38.3%); with `P_CheckSight`, its `pnum` multiply, `P_SightOpening`
  and `P_InterceptVector2`, 709 (35.4%, 0.42 M) and 895 (46.5%, 0.52 M), before their `FixedMul` and `FixedDiv`.
- **Others worth a look:** `P_UpdateSpecials` with its divide and modulo helpers, 57 samples in DEMO1 (2.8%) and 57 in
  E3M6 (3.0%): `leveltime / anim->speed` and `% anim->numpics` each tic for each animation, a C change rather than
  assembly; `P_SetMobjState` with its multiply, 30 (1.5%) and 32 (1.7%); `P_LookForPlayers` 30 and 29;
  `P_PointOnDivlineSide` 25 in DEMO1; `P_SetThingPosition` 23 in DEMO1.

### P1's "other", split

The profile build's counting splits "other" into the main loop's own work, input, the pacing's wait, the sound
effects and the music's feeding ("The method"). The scenes' tables (below) give it:

| Scene | Other, P3a | Other now | the loop's own | input | the wait | sound effects | music |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| E1M1's start | 57.1 ms a frame | 58.3 | 1.9 | 0.8 | 0.2 | 0.3 | **55.1** |
| DEMO1, whole | 22.9 | 23.6 | 1.5 | 0.8 | 0.0 | 0.5 | **20.8** |
| E3M6, from a save | 93.1 | 93.9 | 1.8 | 0.8 | 0.0 | 0.4 | **90.8** |

- **"Other" is the music's feeding:** 88-97% of it. Its loads are synchronous `SND_FLOAD`s of 128 KB, each as the
  card's stream asks, and at most one a second of the card's time (findings §26): they go by the song's playing
  time, not by the frames, so their cost is a share of the machine's time, here 1.8-4.5% of each scene's (20.8 of
  1,138 ms a frame in DEMO1, 55.1 of 1,225 in E1M1, 90.8 of 2,474 in E3M6). At 30 frames a second that would be
  about 0.18-0.46 M cycles a second, 6,000-15,000 a frame, of the CPU waiting on a load.
- **The rest of the loop is small:** its own work 1.5-1.9 ms a frame, input 0.8, the sound effects 0.3-0.5, and the
  pacing's wait 0 at these frame rates (none under `-timedemo`). Each is about 0.02 M cycles a frame or less.
- **"Other now" is about 1 ms a frame more** than P3a's: the six new entries and exits a frame, not taken off.
  Every other part is within a few ms of P3a's.
- **The checks held:** every line's parts add up to its time and the lines to the end line, B 0 and BF 0 on every
  line, no melt counted, and E3's 220 tic lines, the save's run and the drawn one, match the host's. DEMO1's own
  count is `timed 1710 gametics in 68547 realtics` (P3a's: 68,468).

### E1M1's start, P3b's start

<!-- frameprof p3b-e1m1 -->
*35 frames, 35 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 300.8 | 3.076 | 24.5% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 81.4 | 0.832 | 6.6% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 210.5 | 2.153 | 17.2% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 0.0 | 0.000 | 0.0% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 8.9 | 0.091 | 0.7% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 291.6 | 2.983 | 23.8% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 168.4 | 1.722 | 13.7% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 141.4 | 1.446 | 11.5% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 39.9 | 0.408 | 3.3% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 29.7 | 0.304 | 2.4% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 8.3 | 0.085 | 0.7% |
| **Game logic** | `G_Ticker` | 13.7 | 0.140 | 1.1% |
| **Other: the loop, input, sound** | the main loop but the parts above: P1's "other", split (P3b) | 58.3 | 0.596 | 4.8% |
| &nbsp;&nbsp;the loop's own | `I_StartFrame`, `M_Ticker`, the demo's advance, `NetUpdate`'s clock | 1.9 | 0.019 | 0.2% |
| &nbsp;&nbsp;input | `I_StartTic`, `D_ProcessEvents`, `G_BuildTiccmd`, but the two below | 0.8 | 0.008 | 0.1% |
| &nbsp;&nbsp;the pacing's wait | `I_StartTic`'s wait for the next tic's time (none in `-timedemo`) | 0.2 | 0.002 | 0.0% |
| &nbsp;&nbsp;sound effects | `S_UpdateSounds`: the effects' positions and ends | 0.3 | 0.004 | 0.0% |
| &nbsp;&nbsp;music | the music's feeding: `Pace` and its loads (`SND_FLOAD`), from `I_SubmitSound` and the card's NEED | 55.1 | 0.563 | 4.5% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.4 | 0.004 | 0.0% |
| The counting | the fill calls' entries and exits, taken off the parts above | 172.8 | 1.768 | 14.1% |
| **The frame** | the rows' sum: the frame's time | **1,225.3** | **12.531** | 100% |

- **Frames a second:** 0.82; **game logic:** 13.7 ms a tic (0.140 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 1,052.1 ms a frame, 0.95 frames a second.
- **The counting's cost, taken off:** 661 fill calls a frame, each column's entry and exit 2,690 cycles (1,130 in the fill, 1,560 in its part) and each span's 2,649 (1,161, 1,488), timed at the start over 2,000 calls of each: 14.1% of the frame. **Not taken off:** the other 108 entries and exits a frame, about 1.2% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,199, 134 cycles each; floors and ceilings 20,681, 104 cycles each; sky 0; sprites 632, 144 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 7.0 sprites (0.0 of them monsters, live or dead), 34.0 wall segments drawn, 21.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof p3b-e1m1 -->

### DEMO1, whole, P3b's start

<!-- frameprof p3b-demo1 -->
*1,708 frames, 1,708 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 277.7 | 2.840 | 24.4% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 109.3 | 1.118 | 9.6% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 127.4 | 1.303 | 11.2% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 0.6 | 0.006 | 0.1% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 40.4 | 0.413 | 3.5% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 214.5 | 2.193 | 18.8% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 110.5 | 1.130 | 9.7% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 95.9 | 0.981 | 8.4% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 113.4 | 1.160 | 10.0% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 41.3 | 0.423 | 3.6% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 9.7 | 0.099 | 0.9% |
| **Game logic** | `G_Ticker` | 112.1 | 1.147 | 9.8% |
| **Other: the loop, input, sound** | the main loop but the parts above: P1's "other", split (P3b) | 23.6 | 0.242 | 2.1% |
| &nbsp;&nbsp;the loop's own | `I_StartFrame`, `M_Ticker`, the demo's advance, `NetUpdate`'s clock | 1.5 | 0.016 | 0.1% |
| &nbsp;&nbsp;input | `I_StartTic`, `D_ProcessEvents`, `G_BuildTiccmd`, but the two below | 0.8 | 0.008 | 0.1% |
| &nbsp;&nbsp;the pacing's wait | `I_StartTic`'s wait for the next tic's time (none in `-timedemo`) | 0.0 | 0.000 | 0.0% |
| &nbsp;&nbsp;sound effects | `S_UpdateSounds`: the effects' positions and ends | 0.5 | 0.005 | 0.0% |
| &nbsp;&nbsp;music | the music's feeding: `Pace` and its loads (`SND_FLOAD`), from `I_SubmitSound` and the card's NEED | 20.8 | 0.213 | 1.8% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 0.5 | 0.005 | 0.0% |
| The counting | the fill calls' entries and exits, taken off the parts above | 139.0 | 1.422 | 12.2% |
| **The frame** | the rows' sum: the frame's time | **1,138.3** | **11.642** | 100% |

- **Frames a second:** 0.88; **game logic:** 112.1 ms a tic (1.147 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 998.8 ms a frame, 1.00 frames a second.
- **The counting's cost, taken off:** 531 fill calls a frame, each column's entry and exit 2,690 cycles (1,197 in the fill, 1,493 in its part) and each span's 2,644 (1,171, 1,473), timed at the start over 2,000 calls of each: 12.2% of the frame. **Not taken off:** the other 85 entries and exits a frame, about 1.0% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 14,390, 78 cycles each; floors and ceilings 12,414, 105 cycles each; sky 50, 128 cycles each; sprites 2,961, 139 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 17.6 sprites (8.8 of them monsters, live or dead), 22.5 wall segments drawn, 11.8 planes.
- From 49 lines (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof p3b-demo1 -->

### E3M6, from a save, P3b's start

<!-- frameprof p3b-e3 -->
*33 frames, 33 tics, SDK 0.6.0, kit oo2/0.15.*

| Part of the frame | What | ms a frame | M cycles a frame | Share |
| --- | --- | ---: | ---: | ---: |
| **Pixel fill: walls, floors, sky, sprites** | the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`) | 287.4 | 2.940 | 11.6% |
| &nbsp;&nbsp;walls | the column drawer, from `R_RenderSegLoop` and masked walls | 64.3 | 0.657 | 2.6% |
| &nbsp;&nbsp;floors and ceilings | the span drawer, from `R_MapPlane` | 119.2 | 1.219 | 4.8% |
| &nbsp;&nbsp;sky | the column drawer, from `R_DrawPlanes`' sky | 67.5 | 0.691 | 2.7% |
| &nbsp;&nbsp;sprites | the column drawer from `R_DrawMaskedColumn`: things and the weapon | 36.5 | 0.373 | 1.5% |
| **Wall columns: set-up** | `R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls | 248.6 | 2.542 | 10.0% |
| **Planes: spans** | `R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill | 102.3 | 1.047 | 4.1% |
| **BSP and clipping** | `R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up | 225.9 | 2.310 | 9.1% |
| **Sprites: projection** | `R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping | 429.1 | 4.388 | 17.3% |
| **Status bar, HUD** | `D_Display` but the view and the flip: status bar, HUD, menus, border | 28.8 | 0.295 | 1.2% |
| **The flip** | `I_FinishUpdate`: the wait for the vertical blank, the card's copy | 10.2 | 0.104 | 0.4% |
| **Game logic** | `G_Ticker` | 99.6 | 1.019 | 4.0% |
| **Other: the loop, input, sound** | the main loop but the parts above: P1's "other", split (P3b) | 93.9 | 0.960 | 3.8% |
| &nbsp;&nbsp;the loop's own | `I_StartFrame`, `M_Ticker`, the demo's advance, `NetUpdate`'s clock | 1.8 | 0.019 | 0.1% |
| &nbsp;&nbsp;input | `I_StartTic`, `D_ProcessEvents`, `G_BuildTiccmd`, but the two below | 0.8 | 0.009 | 0.0% |
| &nbsp;&nbsp;the pacing's wait | `I_StartTic`'s wait for the next tic's time (none in `-timedemo`) | 0.0 | 0.000 | 0.0% |
| &nbsp;&nbsp;sound effects | `S_UpdateSounds`: the effects' positions and ends | 0.4 | 0.004 | 0.0% |
| &nbsp;&nbsp;music | the music's feeding: `Pace` and its loads (`SND_FLOAD`), from `I_SubmitSound` and the card's NEED | 90.8 | 0.929 | 3.7% |
| Test options | `-oosum`'s checksums, a save's load; the profile's own counts of the view | 753.9 | 7.710 | 30.5% |
| The counting | the fill calls' entries and exits, taken off the parts above | 194.1 | 1.985 | 7.8% |
| **The frame** | the rows' sum: the frame's time | **2,473.9** | **25.302** | 100% |

- **Frames a second:** 0.40; **game logic:** 99.6 ms a tic (1.019 M cycles). The frame's time is the profile build's, the counting in it.
- **Without the test part and the counting:** 1,525.9 ms a frame, 0.66 frames a second.
- **The counting's cost, taken off:** 739 fill calls a frame, each column's entry and exit 2,695 cycles (1,181 in the fill, 1,514 in its part) and each span's 2,644 (1,166, 1,478), timed at the start over 2,000 calls of each: 7.8% of the frame. **Not taken off:** the other 141 entries and exits a frame, about 0.7% of it, in the parts they enter and leave.
- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): walls 6,034, 109 cycles each; floors and ceilings 11,932, 102 cycles each; sky 8,760, 79 cycles each; sprites 2,385, 156 cycles each. The cycles a pixel are net of the counting.
- **The views held, a frame:** 85.0 sprites (20.0 of them monsters, live or dead), 39.0 wall segments drawn, 22.0 planes.
- From 1 line (one every 35 frames, and one at the end), from the first level's frame 2 on.
<!-- /frameprof p3b-e3 -->

The logs of the runs, their samples and their `.raw` stay on this machine and the build host, outside the repo.

## P3b's figures: the logic's hot paths in assembly

After P3b (#73): `P_RunThinkers` and `P_MobjThinker` (`src/oo2/think.s`), `R_PointOnSide` and `R_PointInSubsector`
(`src/oo2/point.s`), `P_BlockLinesIterator` and `P_CheckPosition` (`src/oo2/blocks.s`), and `P_UpdateSpecials`'
animations stepped rather than divided, in C (findings §34). `PIT_CheckThing`, `P_BlockThingsIterator` and
`PIT_CheckLine` stay id's C (the owner, 2026-12-27, #73: "as recommended"; requirements.md, "The port's own work").

- **How:** `make profile` and `make profile-e3` as at P3b's start ("P3b's starting profile"), on the branch's last
  code, run on this machine's emulator. The figures are the card's machine time, which doesn't depend on the host.
  P1's three scenes were not run again: the logic is a small part of a drawn frame (requirements.md).
- **E3M6's run was trimmed as at the start:** it again stopped at its 50,000 samples' limit. The last sample in
  DOOM's code is the 5,398th; of those, 3,638 are `-oosum`'s checksums and printing (the same functions as at the
  start), left out. The 1,760 left, over 35 tics, are E3M6's tic. The same rule applied to the start's samples gives
  the start's 5,564 and 1,925 again.
- **A group's samples** are its routines', in C or assembly (a fast path's own labels and the C it falls back to,
  `P_MobjThinkerC` and the rest), with the oocc helpers read as called from them: the starting profile's rule.

### The tic

| | DEMO1: samples | cycles a tic | ms a tic | E3M6: samples | cycles a tic |
| --- | ---: | ---: | ---: | ---: | ---: |
| P3b's start | 2,002 | 1.197 M | 117.1 | 1,925 | 1.125 M |
| P3b's end | 1,658 | 0.992 M | 97.0 | 1,760 | 1.029 M |
| **Off a tic** | | **0.205 M (17.1%)** | | | **0.096 M (8.5%)** |

DEMO1 after each step, on this machine's runs: 1.197 M at the start; 1.111 M with the thinkers (step a); 1.032 M with
the point routines (b); 0.992 M with the blockmap's routines and the animations (c and d, measured together).

### Each routine

Cycles a tic (samples in brackets), and how many times faster than at the start:

| Routine | DEMO1, start | DEMO1, end | faster | E3M6, start | E3M6, end | faster |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `P_RunThinkers`, `P_MobjThinker` | 174.6 k (292) | 86.1 k (144) | 2.0× | 204.0 k (349) | 101.7 k (174) | 2.0× |
| `R_PointOnSide`, `R_PointInSubsector` | 95.1 k (159) | 27.5 k (46) | 3.5× | 16.9 k (29) | 4.1 k (7) | (4×) |
| `P_BlockLinesIterator`, `P_CheckPosition` | 83.1 k (139) | 38.9 k (65) | 2.1× | 5.3 k (9) | 1.2 k (2) | (4×) |
| `P_UpdateSpecials` | 34.1 k (57) | 16.7 k (28) | 2.0× | 33.3 k (57) | 16.9 k (29) | 2.0× |
| **The four** | **387.0 k (647)** | **169.2 k (283)** | **2.3×** | **259.5 k (444)** | **123.9 k (212)** | **2.1×** |

- **Good to about ±15%** for a group, from the sampling alone: a sample is one in 1,658-2,002, and code that
  didn't change moves by as much between runs. Step b's run, with the blockmap's routines and the animations still id's C, gave them 156 and
  68 samples (93.3 k and 40.7 k), against the start's 139 and 57; and the sight walk, unchanged, is 558 samples at the
  end against 619 at the start in DEMO1 (771 against 738 in E3M6). E3M6's point and blockmap figures, under 30
  samples, are rough: their "faster" is in brackets.
- **The four took 0.218 M off DEMO1's tic, and the tic fell 0.205 M;** in E3M6, 0.136 M and 0.096 M. The rest is the
  noise above, most of it the sight walk's.
- **What was left in C:** `P_MobjThinkerC`, the fallback for a mobj that moves, falls or changes state this tic, is 14
  samples of the end's DEMO1 and 23 of E3M6's; the other fallbacks have none. `PIT_CheckThing`,
  `P_BlockThingsIterator` and `PIT_CheckLine` are 34, 35 and 24 samples of the end's DEMO1 (55.6 k cycles a tic,
  start 61.6 k), and 0, 3 and 0 in E3M6's (1.8 k; start 2, 2 and 0, 2.3 k).

### On SDK 0.9.0

The move to SDK 0.9.0 (#78; oocc 1.14, OODOS 2.14.1), with P3b's code unchanged: `make profile` and `make profile-e3`
again, on this machine's emulator, the samples counted by P3b's rule.

| | DEMO1: samples | cycles a tic | ms a tic | E3M6: samples | cycles a tic |
| --- | ---: | ---: | ---: | ---: | ---: |
| P3b's end, SDK 0.6.0 | 1,658 | 0.992 M | 97.0 | 1,760 | 1.029 M |
| SDK 0.9.0 | 1,659 | 0.992 M | 97.0 | 1,736 | 1.015 M |

- **The tic didn't move:** DEMO1 by one sample, E3M6 by 1.4%, inside the sampling's noise. E3M6's run again stopped
  at its 50,000 samples' limit; the last sample in DOOM's code is the 5,379th, and of those, 3,643 are `-oosum`'s
  checksums and printing, left out (printf's own `strtol`, for a field's width, counted with printf).
- **The data bank** has 1,436 bytes free in the plain build and 491 in the profile build (P3b: 1,448 and 503): 12
  fewer in each, the library's.

### On SDK 0.10.0

The move to SDK 0.10.0 (#89; oocc 1.15, OODOS 2.16, kit `oo2/0.16`), with P3b's code unchanged and oocc's code for
it the same: `make profile` and `make profile-e3` again, as jobs on the fleet's Actions runner (runs 132 and 142), the
samples counted by P3b's rule. The figures are the card's machine time, so a run on the runner compares with one at
the desk.

| | DEMO1: samples | cycles a tic | ms a tic | E3M6: samples | cycles a tic |
| --- | ---: | ---: | ---: | ---: | ---: |
| SDK 0.9.0 | 1,659 | 0.992 M | 97.0 | 1,736 | 1.015 M |
| SDK 0.10.0 | 1,665 | 0.996 M | 97.4 | 1,744 | 1.020 M |

- **The tic didn't move:** DEMO1 by six samples (0.4%), E3M6 by eight (0.5%), inside the sampling's noise. E3M6's
  run again stopped at its 50,000 samples' limit; the last sample in DOOM's code is the 5,389th, and of those, 3,645
  are `-oosum`'s checksums and printing, left out.
- **The data bank** has 1,371 bytes free in the plain build and 426 in the profile build (0.9.0: 1,436 and 491): 65
  fewer in each, the library's (oocc 1.15's lock points, `thhook` and `mtxinit`, and a lock in each `FILE`).

### On SDK 0.13.0

The move to SDK 0.13.0 (#97; oocc 1.17, OODOS 2.18, kit `oo2/0.17`), with P3b's code unchanged and built without
`-muldiv`: `make profile` and `make profile-e3` again, as jobs on the fleet's Actions runner (runs 422 and 425), the
samples counted by P3b's rule.

| | DEMO1: samples | cycles a tic | ms a tic | E3M6: samples | cycles a tic |
| --- | ---: | ---: | ---: | ---: | ---: |
| SDK 0.10.0 | 1,665 | 0.996 M | 97.4 | 1,744 | 1.020 M |
| SDK 0.13.0 | 1,665 | 0.996 M | 97.4 | 1,741 | 1.018 M |

- **The tic didn't move:** DEMO1 by no sample, E3M6 by three (0.2%), inside the sampling's noise. E3M6's run again
  stopped at its 50,000 samples' limit; the last sample in DOOM's code is the 5,387th, and of those, 3,646 are
  `-oosum`'s checksums and printing, left out. Two runs of it (424 and 425) gave the same samples.
- **The data bank** has 1,256 bytes free in the plain build and 311 in the profile build at the branch's head (0.10.0:
  1,371 and 426): #90's `I_BundleDir` took 131 bytes and #92 gave 16 back. The SDK takes none: 0.10.0 leaves the same
  free bytes as 0.13.0 for the same code.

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
