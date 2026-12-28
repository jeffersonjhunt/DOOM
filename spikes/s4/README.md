# S4: the sight check on the OO-AP

A spike towards DOOM's sight check and movement's checks on the OO-AP's array side (requirement M5, #71). Kit oo2/0.15
runs the OO-AP's jobs but not its overlays, so S4 was planned as three parts: a job's round trip timed on the
emulator, the overlay's walk modelled on the host, and the vector memory every map needs.

| File | What it is |
| --- | --- |
| `sightmodel.c` | the model of the overlay's sight walk, on the card's packed tables, checked against id's C on every sight check; and the counts of the questions a tic |
| `Makefile` | builds `build/s4/doom`, a host build of DOOM with the model linked in, and runs the three demos on it |
| `vecmem.py` | the packed layout's bytes for every map of the WAD |

Nothing here is built into DOOM.APP or `build/host/doom`.

## 1. A job's round trip: not run

**A program can't send the OO-AP a job under OODOS 2.14,** as the SDK documents it. So the round trip wasn't timed,
and nothing for it is committed. What was found, on SDK 0.9.0 (kit oo2/0.15, OODOS 2.14.1):

- **The switch works.** With the emulator's `--ooap`, `AP_INFO` says the card is fitted (`APF_CARD`, ID `$51`, its
  firmware the host contract 0.2, OODOS driving 0.1), and its feature byte 2 is `$01`, `OOAP_F_JOBS`: JOB works, overlays don't.
  `AP_OPEN` gives the registers at `$F85000`, and `AP_CLOSE` gives them back. Without the switch, `AP_INFO` says no
  card and `AP_OPEN` fails. That was a probe, not kept.
- **But JOB is a command of the card's device protocol,** sent in the protocol's command ring and answered by a
  REPLY (ooap's `contracts/host.md`: "Commands `$20` and `$30` in the protocol's command ring"). Its operands are in
  vector memory, by handles, which the protocol's commands make too.
- **OODOS gives a program the scalar unit only.** The Programmer's Guide, chapter 7, "The OO-AP": "The card's other
  half, its jobs, isn't a device in 2.14", and the holder "never writes `UBRK` or the protocol's registers, from
  `+$080`". Group `$15` has `AP_INFO`, `AP_OPEN` and `AP_CLOSE`, and no call for a job, a ring or a handle; oocc's
  `ooap.h` drives the scalar registers alone.
- `oo2-test` has no way to turn the switch on: it runs the emulator without `--ooap`. A card test of the OO-AP runs
  the emulator directly.

So M6's latency, and what M5's questions cost at it, stay estimates. The protocol's registers aren't driven from the
program (the owner, 2026-12-27, #71: "as recommended"): DOOM issue 80 (S4b) times it once oodos issue 272 (OO-AP jobs for the holder) and oocs issue 63 (an `oo2-test` option for the OO-AP) land.

## 2. The overlay's walk, modelled on the host

**The model** (`sightmodel.c`) is the walk an overlay would run: `P_CrossBSPNode`, `P_CrossSubsector`,
`P_DivlineSide` and `P_SightOpening`'s slopes, as `doom/p_sight.c` has them.

- **Its tables** are ooap-requests.md's M7 layout, packed into a 256 KB array of 8-byte slots, as the card's vector
  memory: a node 16 bytes, a subsector 4, a seg 4, a line 32, a sector 8, then the WAD's BLOCKMAP as it is. Every field
  is read by its offset, little-endian. They are cooked from the WAD's map lumps when a level loads, not from DOOM's
  structures, so the fields sight's walk reads are checked too: a node's partition and children, a subsector, a
  seg's line and side, a line's points, flags, sides' sectors and mark, a sector's heights; the map units made 16.16
  as id's loaders make them. A line's box and slope type and the BLOCKMAP copy are laid out and sized, but the model
  doesn't read them: the line pass is counted on id's structures (below), so nothing here checks those fields.
- **Its arithmetic** is 32-bit integers as the card's exact ops give it: add and subtract that wrap (M8.1), FixedMul as
  VFXMUL, FixedDiv as VFXDIV (id's first test, then `a * 65536 / b` truncated), and `P_DivlineSide`'s 32-bit products.
- **What stays on the CPU** is the CPU's: REJECT, the question's operands (`strace`, `t2x`, `t2y`, `sightzstart`, the
  slopes) and `validcount`, which the question carries. Before a question, each sector whose heights have changed
  since the card's copy is written to it.

**The check:** on every sight check of the three demos, id's `P_CheckSight` runs, then the model on the same check.
The answer, both slopes and `sightcounts` must be id's, or the run stops with both (`s4 DIFFERENT ...`) and the
Makefile fails. The game itself is unchanged: DEMO1's 1,710 tic checksums (`DOOMSUM=1`) from `build/s4/doom` are
`build/host/doom`'s, byte for byte.

**How it sees the calls:** seven of id's files are compiled with a name changed on the command line (the Makefile's
`RENAME_` lines), so that the model's wrappers stand between the game and `P_CheckSight`, `P_SetupLevel`, `P_Ticker`,
`P_TeleportMove`, `P_BlockLinesIterator` (from `p_map.c`) and `R_PointInSubsector` (from each of its four callers'
files). id's files aren't edited.

**A demo cut short fails too:** the Makefile wants the timedemo's own `timed N gametics` line, with N the model's tics
of play, so a run ended by an error or an exit before the demo's end fails.

**Seen to fail,** each planted, caught, then taken out (one at a time, nothing of it committed):
- **the answer:** the model's side test made `right <= left` where id's has `right < left`: DEMO1 stopped at its
  11,531st sight check, tic 463, the model's answer 1 and id's 0, the slopes and counts the same. Before it, the first
  version's Makefile passed that run: its report, printed at exit, printed the "same" line after a difference too. Now
  a difference prints no report, and the Makefile fails on `s4 DIFFERENT` as well;
- **a slope alone:** the top slope's update made `slope + 1`: DEMO1 stopped at its 89th check, tic 5, top `ffa48d85`
  against id's `ffa48d84`, the answer, the bottom slope and the counts the same;
- **`sightcounts` alone:** a REJECT answer counted as 2: DEMO1 stopped at its 3rd check, tic 0, counts +2 +0 against
  id's +1 +0, the answer and slopes the same. REJECT's bit order reversed was caught at the same check, on both the
  counts and the slopes, as the model then walked a check id's rejected;
- **a demo cut short:** an exit after 500 tics of play: the report said "the same" for 12,394 checks, and the Makefile
  failed on DEMO1 with no `timed` line (`cut short: timed '' gametics, the model's tics of play '500'`).

### Result (2026-12-27, the host build at 9907c00, the WAD's three demos)

Every sight check the same: **37,618 in DEMO1, 48,403 in DEMO2, 65,014 in DEMO3**, the answer, both slopes and
`sightcounts`.

**The questions a tic** (*measured*: the counts in tics of play, `P_Ticker`'s; "most", the most in one tic):

| | DEMO1 (E1M5, 1,710 tics) | DEMO2 (E2M2, 2,347) | DEMO3 (E3M5, 3,863) |
| --- | ---: | ---: | ---: |
| Sight checks (`P_CheckSight`) | 22.00 (most 36) | 20.62 (40) | 16.83 (33) |
| Sight questions, past REJECT | **17.17** (34) | 11.84 (38) | 13.46 (33) |
| A point's subsector (`R_PointInSubsector`, every caller) | **15.46** (61) | 14.32 (43) | 5.95 (44) |
| `P_CheckPosition` | 9.62 (49) | 8.69 (37) | 3.44 (32) |
| Its line passes (BLOCKLINES questions) | **8.13** (32) | 7.89 (32) | 2.96 (20) |
| **M5's questions** (sight, subsector, line passes), an upper bound | **40.8** | 34.1 | 22.4 |

**What each question visits** (*measured*, on average, and the most in one):

| | DEMO1 | DEMO2 | DEMO3 |
| --- | ---: | ---: | ---: |
| Sight: nodes | 12.97 (72) | 12.63 (77) | 11.53 (61) |
| Sight: subsectors | 3.67 (47) | 3.34 (56) | 2.51 (39) |
| Sight: segs | 10.34 (174) | 9.44 (163) | 7.30 (103) |
| Sight: lines tested (not yet marked) | 9.23 (145) | 8.12 (118) | 6.67 (88) |
| Sight: side tests | 40.15 (445) | 36.25 (380) | 30.56 (275) |
| Sight: lines crossed | 1.39 (8) | 1.19 (10) | 1.11 (5) |
| Sight: openings between different heights | 0.58 (7) | 0.25 (6) | 0.17 (4) |
| Sight: divides (VFXDIV) | 1.03 (15) | 0.41 (15) | 0.27 (10) |
| A point's subsector: nodes | 8.76 (12) | 9.44 (14) | 9.13 (12) |
| Line pass: cells | 1.81 (4) | 1.51 (4) | 1.77 (4) |
| Line pass: lines tested | 9.25 (40) | 5.72 (29) | 6.83 (44) |
| Line pass: hits (the card's answer) | 0.49 (7) | 0.37 (7) | 0.30 (6) |
| Line passes with over 8 hits | 0 | 0 | 0 |
| Sector heights written to the card, a tic | 0.19 | 0.05 | 0.20 |

- **REJECT answers a fifth to two fifths of the checks on the CPU** (22% in DEMO1, 43% in DEMO2, 20% in DEMO3), so the
  card is asked 17.2 sight questions a tic in DEMO1, not the 22.0 the stack assumed.
- **The line pass's answer is small:** at most 7 hits in any question of the three demos, so M6's 18-byte reply of 8
  line numbers never overflowed.
- **The subsector walks are more than the checks:** `P_CheckPosition` makes one, and `P_SetThingPosition` (from
  `P_TryMove`, `P_SpawnMobj` and the rest) the others. `p_mobj.c`'s own walks (`P_NightmareRespawn`,
  `P_RespawnSpecials`) and `G_CheckSpot`'s are counted too, and give none in these demos.
- **So M5's 40.8 is an upper bound: `P_TryMove`'s `P_SetThingPosition` walks the point its `P_CheckPosition` just walked, and the CPU has that answer already.** How many of the walks repeat that way isn't counted. P2 derived about 12 walks and about 13 box checks a tic; measured, 15.5
  and 9.6 (8.1 reaching the lines).
- **The sector writes are few:** a fifth of a sector a tic, written only before a question and only where the heights
  changed.
- The line pass's counts are the card's whole answer, every cell of the box, counted on id's structures with marks of
  the count's own; id's own pass stops at its first blocking line.

## 3. Vector memory for every map

`vecmem.py` lays every map of the WAD out as `sightmodel.c` does (*measured* from the WAD's lumps; a KB is 1,024
bytes). The model's own cooking gives the same bytes for the three demos' maps (E1M5 47,808, E2M2 89,424, E3M5 79,528).

| Map | Nodes | Subsectors | Segs | Lines | Sectors | Blockmap | Sight's tables | All | Left of 256 KB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| E1M1 | 236 | 237 | 732 | 475 | 85 | 6,922 B | 23.0 KB | 29.8 KB | 226.2 KB |
| E1M2 | 447 | 448 | 1,463 | 1,033 | 200 | 11,870 B | 48.3 KB | 59.9 KB | 196.1 KB |
| E1M3 | 460 | 461 | 1,445 | 1,026 | 177 | 8,894 B | 48.1 KB | 56.8 KB | 199.2 KB |
| E1M4 | 354 | 355 | 1,172 | 830 | 139 | 7,218 B | 38.5 KB | 45.6 KB | 210.4 KB |
| E1M5 | 383 | 384 | 1,141 | 825 | 143 | 8,032 B | 38.8 KB | 46.7 KB | 209.3 KB |
| E1M6 | 605 | 606 | 1,862 | 1,352 | 250 | 15,804 B | 63.3 KB | 78.7 KB | 177.3 KB |
| E1M7 | 466 | 467 | 1,371 | 958 | 170 | 8,846 B | 45.7 KB | 54.4 KB | 201.6 KB |
| E1M8 | 176 | 177 | 586 | 333 | 74 | 19,400 B | 16.7 KB | 35.7 KB | 220.3 KB |
| E1M9 | 287 | 288 | 978 | 653 | 147 | 6,780 B | 31.0 KB | 37.6 KB | 218.4 KB |
| E2M1 | 179 | 180 | 597 | 415 | 92 | 3,706 B | 19.5 KB | 23.1 KB | 232.9 KB |
| E2M2 | 724 | 725 | 2,268 | 1,610 | 245 | 12,382 B | 75.2 KB | 87.3 KB | 168.7 KB |
| E2M3 | 314 | 315 | 1,209 | 953 | 128 | 6,686 B | 41.6 KB | 48.2 KB | 207.8 KB |
| E2M4 | 496 | 497 | 1,589 | 1,117 | 205 | 10,118 B | 52.4 KB | 62.3 KB | 193.7 KB |
| E2M5 | 619 | 620 | 1,847 | 1,353 | 241 | 11,162 B | 63.5 KB | 74.4 KB | 181.6 KB |
| E2M6 | 459 | 460 | 1,409 | 1,094 | 181 | 10,460 B | 50.1 KB | 60.3 KB | 195.7 KB |
| **E2M7** | 817 | 818 | 2,438 | 1,764 | 323 | 10,248 B | 83.1 KB | **93.1 KB** | 162.9 KB |
| E2M8 | 129 | 130 | 310 | 218 | 27 | 7,164 B | 10.8 KB | 17.8 KB | 238.2 KB |
| E2M9 | 67 | 68 | 209 | 166 | 19 | 3,576 B | 7.5 KB | 11.0 KB | 245.0 KB |
| E3M1 | 93 | 94 | 298 | 208 | 39 | 5,056 B | 9.8 KB | 14.7 KB | 241.3 KB |
| E3M2 | 286 | 287 | 734 | 494 | 68 | 6,984 B | 24.4 KB | 31.2 KB | 224.8 KB |
| E3M3 | 440 | 441 | 1,478 | 1,102 | 192 | 7,754 B | 50.3 KB | 57.9 KB | 198.1 KB |
| E3M4 | 473 | 474 | 1,498 | 1,099 | 186 | 9,802 B | 50.9 KB | 60.5 KB | 195.5 KB |
| E3M5 | 559 | 560 | 1,937 | 1,416 | 268 | 13,132 B | 64.8 KB | 77.7 KB | 178.3 KB |
| E3M6 | 409 | 410 | 1,108 | 687 | 125 | 21,418 B | 34.8 KB | 55.7 KB | 200.3 KB |
| E3M7 | 473 | 474 | 1,329 | 982 | 166 | 9,664 B | 46.4 KB | 55.9 KB | 200.1 KB |
| E3M8 | 77 | 78 | 204 | 122 | 17 | 6,808 B | 6.2 KB | 12.9 KB | 243.1 KB |
| E3M9 | 212 | 213 | 649 | 474 | 71 | 14,778 B | 22.1 KB | 36.5 KB | 219.5 KB |

**Every map fits the 256 KB**, the largest, E2M7, in 93.1 KB, with 162.9 KB left. The median map is 54.4 KB, and 16 of
the 27 need under 56 KB (`vecmem.py` prints both).

## Run it

From the repository's top, with the WAD in `private/`:

```sh
make host build/OODOOM.WAD                 # build/gen/actions.h and the port's PWAD, which the build needs
make -f spikes/s4/Makefile                 # build/s4/doom, then DEMO1-3: build/s4/demoN.log, each "s4 ..." line
make -f spikes/s4/Makefile vecmem          # the table above
```

The three demos take a few seconds on the host. The figures are records, not guards: nothing checks a count.
