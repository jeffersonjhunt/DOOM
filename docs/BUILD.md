# Building

## The OO-2 SDK

- **Version 0.13.0** (OODOS 2.18's card, oocc 1.17, kit `oo2/0.17`), pinned in [../README.md](../README.md).
  Nothing is built from the OOCS repos' sources.
- Install it outside the repo, as stax does:
  ```
  mkdir -p ~/oo2-sdk && cd ~/oo2-sdk
  V=0.13.0 P=linux-arm64         # or linux-x86_64, macos-universal
  U=https://assets.oneoffendeavors.com/oo-2/sdk/$V
  curl -fLO $U/oo2-sdk-$V-$P.tar.gz && curl -fLO $U/oo2-sdk-$V-$P.tar.gz.sha256
  sha256sum -c oo2-sdk-$V-$P.tar.gz.sha256 && tar -xzf oo2-sdk-$V-$P.tar.gz
  export OO2SDK=~/oo2-sdk/oo2-sdk-$V-$P
  ```
- **The LAME encoder,** `lame` (3.100 or later), on the `PATH`, for the music (D9): `apt install lame`, or
  `brew install lame`. `tools/mkmusic.py` stops and says so without it.
- The Makefile takes `OO2SDK` and calls its tools by full path. Read oocs `docs/oo2-development.md` for
  the tools themselves.
- **0.13.0 carries all the port needs**, as 0.6.0, 0.9.0 and 0.10.0 did (#61, #78, #89): OODOS 2.14 has the screen's
  `VSF_BANK`, the pitch promised and `VCF_WIDE` (from D5, #10), kit `oo2/0.15` the video card's firmware 1.1, and oocc 1.13's
  library POSIX's file calls, so the port has no file layer of its own (requirement C6). 0.9.0 (#78) added oocc 1.14
  (C99's `long long`, which the port doesn't use, and stdio's error checks), OODOS 2.14.1's card (one fix, to pictures
  after a full-screen program) and OOGS's code in its own bank (the port links no `oogs.lib`). 0.10.0 (#89) adds oocc
  1.15 (C11's `<threads.h>`, over OODOS 2.17's calls, which 2.16's card lacks and the port doesn't use; the port's
  code compiles the same, and the C library's lock points take 65 bytes more of the data bank), OODOS 2.16's card
  (two programs at once on two CPUs; a card of at least 128 MB) and kit `oo2/0.16` (the dual-816 CPU card, its CPU 1
  fitted only by the emulator's `--cpu1`); OODOS's `os.h` is still 0.6.0's. 0.13.0 (#97) adds oocc 1.16 and 1.17
  (lock points with no call until a program's first thread; `__OOCC__` a `long`, which the port only tests with
  `#ifdef`; and `-muldiv`, with `muldiv.lib`, `oogs-muldiv.lib` and `gs/gsf.h`, for the north bridge's multiply and
  divide unit, which the port doesn't use yet), OODOS 2.18's card (2.17's threads, `TH_START` to `TH_WAKE`; 2.18's
  `snd_stream_open`, and `SND_FLOAD`'s `SLF_NOWAIT` by `snd_fstart`; the OO-AP's jobs and direct mode) and kit
  `oo2/0.17` (the north bridge's revision 7, with that unit); `oo2-test` gains `--ooap`. `os.h` only gains calls, so
  the port's code compiles the same, with the same warnings and the same data bank. Before #61 the port built with a
  copy of SDK 0.3.0 with that OODOS work (oodos 704752a, then called 2.15) and kit 0.15 put in by hand; it is no
  longer needed. On kit 0.15 the headless emulator starts with Caps Lock off (the USB card's firmware 1.2), so the
  tests don't press it.

## The WAD

The port needs the registered DOOM v1.9 IWAD: `DOOM.WAD`, 11,159,840 bytes, MD5
`1cd63c5ddff1bf8ce844237f580e9cf3`. It is never in git. Put your own copy at `private/DOOM.WAD`, or let
`make wad` fetch it from where `DOOM_WAD_URI` says, and check its MD5:

```
set -a; . <your private settings file>; set +a      # DOOM_WAD_URI=s3://.../DOOM.WAD, never committed
make wad                                            # aws s3 cp "$DOOM_WAD_URI" private/DOOM.WAD, then the MD5 check
```

`make wad` refuses a file whose MD5 differs. The OOCS team keeps the WAD in its private assets bucket, beside an
`index.md` that says what it is and who uses it; the bucket's name is in the team's private settings, not here.

**What to supply, and where it goes:** that one file, at `private/DOOM.WAD`. There are three ways, and each ends
with the same check of its size and MD5 (`tools/wadcheck.py`):

| Where | How | The address is held in |
|---|---|---|
| a clone | put your own copy at `private/DOOM.WAD` | nothing: no address |
| a clone | `make wad`, as above | `DOOM_WAD_URI`, in your private settings file |
| the gate's builder image ("On the runner", below) | the image's build fetches it (`tools/builder/gate-data.sh`), and a job's checkout gets `private/DOOM.WAD` as a link to the image's copy | the repository's variable `GATE_DATA` on the forge, with a read-only key in two secrets (`CI_DATA_KEY_ID`, `CI_DATA_KEY`) |

`GATE_DATA` is text: a first line starting with `#` that carries a version word, then one entry, the WAD's address,
one tab, and `DOOM.WAD`. The build is given the three as secrets, prints no address, and fails if what it fetched
is not the WAD. An image built without them (`--build-arg PRIVATE_DATA=skip`) has no WAD. The image with the WAD
in it stays in the private registry: it is never published.

`private/`, `*.WAD`, `*.img` and `*.OOF` are gitignored. A card image made with the WAD on it is for the owner's own
testing, and is never published.

**Tests and the WAD:** a test that needs the WAD and doesn't find it **fails** with a message saying so. It never
skips (CLAUDE.md).

## Building and testing

```
make            # build/DOOM.816
make card       # build/doom.img: the SDK's OODOS card, with GAMES.OOF mounted as GAMES: at boot, holding DOOM.APP
make run        # boot that card in the emulator; type DOOM at the GAMES:/> prompt
make check      # the tests the branch's diff selects, by category (below)
make gate       # every category but slow, from clean: once a branch, at its end, as a run on the runner (below)
make test       # the card's tests, headless
make clean
```

- `make card` builds `build/GAMES.OOF`, a 128 MB read-only OOFS volume (spike S3), and checks the WAD's size and MD5
  first (`tools/wadcheck.py`). On it is **`DOOM.APP`**, an OODOS bundle (a folder flagged as one) holding
  everything DOOM needs: `COMMAND.816` (the program), `DOOM.WAD` and the port PWAD `OODOOM.WAD`. At boot the card
  mounts it as `GAMES:` and makes it the current folder, where the shell finds `DOOM.APP` when you type `DOOM`.
  DOOM finds its bundle by its own path, which OODOS gives it (`PROC_PATH`, in `I_BundleDir`), wherever it is
  started from. Without `private/DOOM.WAD` it stops and says to run
  `make wad`.
- `make` compiles each file to assembly in `build/oo2/`, and `tools/oo2link.py` packs their code into code banks
  and links. `build/gen/` and `build/OODOOM.WAD` are made from id's source: never edit them.
- `DOOM.APP` also holds `FXTAB.BIN`, FixedMul's 512 KB quarter-square table (`tools/mkfxtab.py`, from code, not
  the WAD), and the card has `DOOMTEST.816` beside the bundle: the port's assembly against its C references
  (`src/test/doomtest.c`). Type `DOOMTEST` at the `GAMES:/>` prompt.
- `DOOM.APP` holds `SFX.BNK` (D8): every sample the sound effects play, raw, made from the WAD by `tools/mksfx.py`.
  DOOM loads each onto the sound card at its start, straight from the file, and defines each effect on its sample
  (`src/oo2/i_sound.c`). Being made from the WAD, it is as private as the WAD.
- `DOOM.APP` holds each song as `D_NAME.MP3` (D9): 32 songs, about 70 MB. `tools/mkmusic/` (C, built for the host
  as `build/host/mkmusic`) renders each MUS song as DOS DOOM 1.9's DMX played it on an OPL3 card, using Chocolate
  Doom's DMX emulation on the Nuked-OPL3 emulator (THIRD-PARTY.md). `tools/mkmusic.py` encodes each with `lame`
  into `build/music/`: 44,100 Hz joint stereo at 128 kbit/s, with LAME's gapless header so a loop has no gap. The
  card plays them as MP3 streams, fed from the file by DMA (`src/oo2/i_sound.c`). Made from the WAD, so as private
  as the WAD.
- `DOOM.APP` holds the WAD's full-screen pictures too, each as the screen's 64,000 bytes (`NAME.PG`, made by
  `tools/mkpages.py` from the WAD, into `build/pages/`): the card loads each straight into the screen with
  `vid_fload` (D5). The registered WAD has five: `TITLEPIC`, `CREDIT`, `HELP1`, `HELP2` and `VICTORY2`.
- `make profile` runs DEMO1 without drawing on the card and samples where the time goes (`tools/ooprof.py`), from
  the level's first frame, so the load is left out (`-oolevel`, `ooprof --start`): the share of samples in each
  function, and for oocc's helpers the functions that call them. It writes
  `build/profile.txt`, and `build/profile.txt.raw`, which `tools/ooprof.py` takes in place of the card to report
  the same run again.
- `make profile-draw BLOCKS=N` (D6) does the same with DEMO1 drawn in full, in low detail at view size N
  (`screenblocks`, 3-11; 10 if not given), into `build/profile-drawN.txt`. Each run takes a while: run it alone.
- **`make PROFILE=1`** (P1) builds `build/prof/DOOM.816`, DOOM counting the time of each part of the frame by the
  card's clock (`src/port/ooprof.h`), and `make build/prof/doom.img` its card: the plain card with that DOOM in
  `DOOM.APP`, and the E3 scene's run beside it. Without `PROFILE=1` the build is unchanged, byte for byte. The
  three scenes, `make scene-e1m1`, `make scene-demo1` and `make scene-e3`, run on it and write their tables into
  [profile.md](profile.md), which says what each is and how the counting works (`tools/frameprof.py`). The scenes
  are records, not tests: no category runs them. The static category links the profile build and runs the tool's
  self-test (`make proftest`), and `make oocheck` fails on a probe with a line of its own, which would change the plain
  build. `-ooprof N [S]` (the profile build only) prints the parts every N frames from the first level's frame S on.
- **The tests are in categories** (#45, the owner, 2026-12-20 and 2026-12-21), each run when a change can reach it:

  | Category | `make` | What | Time (#45's gate) |
  |---|---|---|---|
  | static | `gatetest`, `oocheck`, `proftest` | the runner's workflow is the scaffold's text and names nothing private (`test/test_gate.py`, #86); id's game code compiled with oocc: lost bits and formats (below), and the port's own C in `DOOM.816` with the fatal rules only (#68); no profile probe on a line of its own; the profile build links, and `tools/frameprof.py`'s self-test (P1) | 5 s, 4 s |
  | unit | `unittest` | DOOMTEST: the port's assembly against its C references, and the input driver | 43 s; 5.9 min at P3a's gate (#73, 356 s), 4.9 min before its spans; 4.8 min at #78's gate (288 s, against P3b's 366 s), with its row and column tables made once, not for every case (#74); 5.0 min at A6's gate (301 s), with the range check's edges (#74) |
  | input | `walktest` | the player walks through E1M1's first door, by keys and the mouse | 42 s |
  | cards | `cardtest`, `settingstest` | DOOM starts; the title and two levels' first frames, as the goldens have them; the sight walk against id's C; settings and a save through the menus, read back from `DOOM.CFG` | 3.3 min, 1 min |
  | screen | `videotest`, `pagetest` | four frames' pixels against the host's; the ten full-screen pictures | 1.9 min |
  | host | `hosttest`, `savetest` | the host build against the reference: demos, title, 27 levels, pages; the animated textures and flats, as many as id's table and the WAD give (`tools/animcount.py`, #61), and their frames against id's (`-ooanimtest`, P3b); games saved and loaded play on exactly | 36 s, 1 min |
  | logic | `demotest`, `cardsavetest` | the smoke test: the three demos on the card, tic for tic, drawn in windows; an E1M2 save on the card loads and plays on exactly | 26 min, 4.3 min |
  | slow | `demotest-full` | the whole demos drawn on the card: only before D11 and X7 are accepted | not in the gate; 73 min at D11, as three emulators side by side (about 3 hours one after another: [PLAN.md](../PLAN.md), D11) |

  - **`make check`** runs the categories the branch's diff (from `origin/main`, committed or not) selects, fastest
    first, and stops at the first failure. `tools/testmap.py` maps each path to its categories; `python3 -I
    tools/testmap.py --show` prints what selects what. The Makefile is mapped by statement: a changed rule selects
    its category, a changed variable the categories of the rules using it, a comment nothing. Shared files (id's
    headers, `src/port/`, `host/`, the OO-2's system layer, the linker) select every category; docs nothing. Every file linked into DOOM.816 selects at least cards.
  - Its **self-test** runs first, every time: it fails if a tracked file or a Makefile rule is in no category, or a
    category names a target the Makefile lacks. A new file goes in `PATHS` in `tools/testmap.py`, a new rule in
    `RULES`.
  - **`make gate`** runs every category but slow, from clean: once a branch, at its end, as a run on the runner
    ("On the runner", below). `make gate CATS="static unit"` runs the named categories only. Each category's time is
    printed, a record (the table's figures are from #45's gate, 34 min in all, run in the order shown; each
    includes what it built first: unit the card, cards the host build and the goldens).
  - After a review's fix, `make check` with the fix alone in the diff, or the one category it touches.
  - `make check` and `make gate` wait on one lock (`DOOM_GATE_LOCK`, by default in the repo's shared git folder,
    which every worktree sees), so two never run at once; the lock file names its holder. It is an `flock`, so it
    holds across containers only where their shared mount supports `flock`. They run one `make` per target, whatever
    `-j` says. Running a test target directly (`make videotest`) takes no lock.
  - `make test` runs the card's categories (unit, cards, input, screen, logic), without the map.
- **unit:** `test/doomtest.test`, DOOMTEST (it also checks the input driver with scripted events,
  `src/test/inputtest.c`, and the renderer's column drawers, `src/oo2/draw.s`, against id's C on 1,500 random
  columns each, low detail's fuzz and translated columns against full detail's, and the span drawers against id's
  C on 1,000 random spans of each detail, `src/test/drawtest.c`; then each of the four drawers at its range
  check's edges, each reaching id's I_Error, or not, as id's `RANGECHECK` decides, through an expected mode of
  DOOMTEST's I_Error that longjmps back, #74; findings §32).
  - **Where its time goes** (P3a, the card's machine time, from a scratch run with each part timed): the column
    cases 578 s, the span cases 100 s, of which the span drawers are 8 s (2 s the assembly, 6 s the C) and the
    comparing 8 s; the other 84 s is the test's own set-up of each case: its random values, the flats and colour
    maps made again every 256 cases, and the row and column tables rebuilt for each case's place on the screen
    (`place`), which the column cases do too (not split further). The emulator runs faster than the card's clock,
    so the whole is about 6 minutes of wall time here (356 s in P3a's gate, 345-355 s alone).
- **cards:** the card's tests made from the reference build's goldens (`tools/mkcardtests.py`):
  - `title.test`: DOOM starts, reads the port PWAD to the host's sum, and draws the title page to the reference's
    exact frame; then again from `SYSTEM:/`, by its bundle's path (`GAMES:/DOOM.APP`), so its bundle is found by its
    own path, not the current folder (#90);
  - `e1m1.test`, `e2m7.test`: `-warp` loads the level to the reference's state (every thing, player and sector),
    and a tic later draws the reference's first frame. E2M7 has the one `SIDEDEFS` over 64 KB.
  - `test/sight.test` (#40): DEMO2 (E2M2, whose segs pass their first bank) with `-oosightcheck`, which runs id's C sight walk and then the assembly's
    (`src/oo2/sight.s`) on every sight check, and stops with `Error: P_CheckSight` on any difference in the result
    or either slope. It passes at 5000 checks the same, about a minute.

  Each ends with DOOM's stack report: its deepest use at exit.
- **logic:** `make demotest` (D4), the smoke test:
  - each demo runs headless on the card to its end, drawn only in 4 windows of 35 tics (`-oodraw`): from tic line 0,
    and at 3 random tic lines from a seed it prints. `make demotest SEED=N` runs the same windows again;
  - DEMO1's last window is drawn with a cold cache (`-oopurge`);
  - every tic is compared with the reference's goldens but `rnd` and `fb` (`demosum --logic`), and every field and
    the windows' frames with the host build's run with the same windows (`demosum --draw`);
  - the sound effects (D8, `-oosfxsum`): each effect's starts, counted in `s_sound.c` before a channel is found, as
    the host's, and the card played them and refused none (`tools/sfxsum.py`). What happened after, played,
    dropped for want of a channel, finished or stolen, is printed as a record: the card's sounds play out, and the
    host's end at once;
  - the music (D9): the songs started and a sum of their numbers, as the host's, and the card played as many and
    loaded at least one chunk. Its chunks, bytes, refusals, underruns and loops are a record.

  It prints each run's stack use.
- **input:** `make walktest` (D7): from E1M1's start, the player walks to the first door by the arrow keys and `.`
  (strafe), turns a quarter right by the mouse, opens the door with Space and walks through (`test/walk.test`,
  `-nomonsters -nodraw`). `tools/walkcheck.py` checks the positions DOOM printed (`-oopos`).
- **screen:** `make videotest` (D5): the host build draws four frames and keeps each (`-oohold N FILE`): the title,
  the main menu (Escape posted by `-ookey`), and E1M1's first frame with its status bar, all one tic a frame, at
  full detail (`-oodetail 0`) and again in low detail (D6).
  `tools/mkpixels.py` makes a test of each (`build/video/`) that starts DOOM on the card with the same options and
  checks its screen at 48 points. Each point differs in colour from its four neighbours, and the points differ from
  each other as far as the frame allows. In low detail, where each pixel of the view is drawn twice side by side, a
  point is such a pair (`--pairs`), checked at its left pixel and its right in turn. The two black bars are checked too. And `make pagetest`:
  `test/pages.test`, the ten full-screen pictures, each alone (`-oopage`), against `pages.sum`. The five in
  `DOOM.APP` as `.PG` files are the card's loads (`vid_fload`), the other five decoded from the WAD.
- `make demotest-full` draws the whole demos on the card, every tic and frame compared with the reference: before
  D11 and X7 are accepted. `make -j3 demotest-full` runs the three side by side, as the gate's `slow` does.
- `make comparetest` (P3b, #73; by hand, not in the gate) runs the three demos on the card without drawing, with
  `-oothinkcheck` and `-oopointcheck`: id's C beside the assembly of the thinkers (`src/oo2/think.s`, every step of
  the walk and every mobj both ways) and of `R_PointOnSide` and `R_PointInSubsector` (`src/oo2/point.s`), stopping
  DOOM on the first difference (`Error: P_` or `Error: R_`). About 32 minutes here. It is a tool for debugging those
  routines; their proof in the gate is the demos syncing (findings §34).
- **The test options** (`host/i_video_host.c`, in the host, reference and OO-2 builds alike): `-oosum` prints the
  checksums (`DOOMSUM` as an option, as the card's tests give it); `-ooquit N` ends DOOM after N frames; `-oosingle` runs
  one tic a frame, as `-timedemo` does; `-oopage NAME...` draws each full-screen picture alone, prints its hash and
  ends; `-oodraw S... [-oowin W]` (the port only) draws only in windows of W tics from each tic line S; `-oopurge`
  (the port only) frees the zone's purgeable blocks every frame, or with `-oodraw` in the last window;
  `-ooanims` prints how many animations `P_InitPicAnims` set up (`ooanims N`, #61); `-ooanimtest` (the host build
  only, in `make hosttest`) checks `P_UpdateSpecials`' frames against id's divide, 430,274 of them over five runs of
  leveltimes, and prints `ooanimtest: N frames of M animations, as id's` (P3b, findings §34);
  `-oolevel` prints `oolevel: loaded` once, at the level's first frame, for `make profile`; `-oohold N [FILE]`
  stops at frame N + 1's start: the host writes frame N and its palette as shown to FILE, and the card keeps it on
  the screen; `-ookey F K` posts key K down at frame F and up at F + 1. `-oodetail D` and `-ooblocks N` (the port only,
  `doom/d_main.c`) set the detail (0 full, 1 low) and the view size over the defaults (D6). The OO-2 draws in low detail by default, so the
  tests that compare with the reference draw at full detail (`-oodetail 0`).
- **On the card only** (`src/oo2/`): DOOM runs one tic a frame (id's `singletics`), and `-oorealtime` gives id's
  catch-up to real time instead (the owner, 2026-12-20, #12); `-nodraw` works without `-timedemo`; `-oopos`
  prints the player's position every 35 tics (`src/oo2/i_input.c`); `-nosfx` runs without the sound effects and
  `-nomusic` without the music, and both without the sound card (`src/oo2/i_sound.c`). `-oosfxsum`, in both builds,
  prints the effects' and the songs' counts at `-timedemo`'s end (`s_sound.c`).
- C is built with `--warnings-as-errors`.
- **What DOOM prints reaches COM1** through `src/oo2/oosay.c`, which defines `printf` and `vprintf` in place of the
  library's: each prints its text, and sends each whole line as an `ESC _` string, which OODOS 2.13 sends to COM1. A card test waits for COM1's prompt, `SYSTEM:/>`, types DOOM on the USB keyboard, and ends on the stack report's last word.
- **Done for a unit** means the gate passes, from clean, at the branch's end: a run on the runner, with the mark
  `gate` on the commit ("On the runner", below).

## On the runner

Heavy runs (the gate, the demos drawn, the profile's scenes) are jobs on the fleet's Actions runner (the owner,
2026-12-28, #86). A job is a fresh clone of one commit, in this repository's own builder image, under the build
host's gate lock. The workflow is `.gitea/workflows/gate.yaml`, written by the sdlc skill's `forge.py gate init`;
its runbook is [../tools/builder/README.md](../tools/builder/README.md). The hosts, the registry and the logins are
settings on the forge, never here.

- **The gate** is `python3 -I tools/testmap.py --gate make`, which is `make gate`: every category but slow, from
  clean. From the worktree at the commit to gate:

  ```
  forge.py gate start DOOM --ref <branch> --sha "$(git rev-parse HEAD)"                       # every category
  forge.py gate start DOOM --ref <branch> --sha "$(git rev-parse HEAD)" --args "static unit"  # these two
  forge.py gate start DOOM --ref <branch> --sha "$(git rev-parse HEAD)" --args slow           # the release check
  forge.py gate wait DOOM <run> --limit 1500      # 0 passed, 1 ended and did not pass, 4 still going
  forge.py gate show DOOM <run> --tail 80
  ```

  - **The names** are the categories (`static unit input cards screen host logic`), `all` (those seven, as no
    name), `slow` (the three demos drawn, side by side, an emulator each; named alone) and `none` (the self-tests
    only). A name that is none of these is an error before anything runs.
  - **Which names:** `python3 -I tools/testmap.py --show` at the desk prints what the branch's diff selects, and
    its last line, `names: ...`, is what to pass. A job's clone has no history, so it can't work that out: a run
    with names says `NOT run:` for it.
  - A run of the gate marks the commit (`gate`), and the mark says the names.
- **A timed or profile run** is a command of its own, `--cmd "make scene-e1m1"`: a try, with no mark. A job keeps no
  file: what the run prints is in its log (`gate show`), and a scene's table in `docs/profile.md` is written at a
  desk.
  - **A gate shares its build host with one other job** (gate scaffold 4, #94), each job capped at 12 cores and
    14 GB. The profile's figures need no quiet host: the profile build counts OODOS's millisecond timebase on the
    card, and `tools/ooprof.py` (`make profile`, `profile-e3`, `profile-draw`) samples by the emulator's machine
    time, so another job beside it does not change them. What counts the host's time does: the per-category times
    `make gate` prints, and the host build with the profile's counting (`build/prof/host/doom`, microseconds of the
    host). Those are compared only between runs started with `--quiet-host`
    ([the runbook](../tools/builder/README.md#a-quiet-host-for-a-timed-step)).
- **A job's time limit is 90 minutes,** the wait for the host's lock (30 at most) included. The gate took 34 to 45
  minutes at a desk. `slow` took 73 minutes at D11, and its longest demo can't be split, so it fits only when the
  wait is short: start it when the hosts are free.

**The builder image** ([../tools/builder/Dockerfile](../tools/builder/Dockerfile)) holds everything a job needs,
each outside download pinned and made when the image is built:

- the host toolchain, `make`, Python, git and **`lame`**;
- **the SDK** at the version pinned above, for x86_64, fetched as above and checked against its SHA-256; `OO2SDK`
  names it;
- **the reference build's machine and id's source.** A job has no Docker and no history. So the image holds the
  32-bit x86 Debian with gcc that `tools/ref/Dockerfile` describes, as a folder (`DOOM_REF_ROOT`), where
  `tools/ref/goldens.sh` compiles and runs the reference with `chroot`; and id's source at the commit
  THIRD-PARTY.md names (`DOOM_REF_SRC`), the same files as `tools/ref/REF`'s. At a desk neither is set, and
  `make goldens` uses git and Docker as before;
- **the WAD** ("The WAD", above), in `DOOM_WAD_DIR`: a checkout with no `private/DOOM.WAD` gets a link to it.

A change to the Dockerfile, to `tools/builder/gate-data.sh` or to `tools/wadcheck.py` makes a new image, built by
the next run. To try the image at a desk, without the WAD (on an ARM machine add
`--build-arg SDK_PLATFORM=linux-arm64`):

```
mkdir -p /tmp/ctx/tools/builder && cp tools/builder/gate-data.sh /tmp/ctx/tools/builder/ && cp tools/wadcheck.py /tmp/ctx/tools/
docker build --build-arg PRIVATE_DATA=skip -t doom-builder:try -f tools/builder/Dockerfile /tmp/ctx
```

## The host build and the demos

```
make host       # build/host/doom: doom/ built here, headless (host/), with -funsigned-char, as oocc
make goldens    # build/goldens/: the reference build's per-tic checksums of DEMO1-DEMO3, frames included
make hosttest   # the host build's demos against the goldens, tic for tic; the title, 27 levels, the ten pages
make savetest   # games saved and loaded on the host build play on exactly (D10)
make oocheck    # every game file compiled with oocc (-W +port32): no error, no wrong printf format, no pointer of the wrong type, no warning of lost bits unless reviewed;
                # then the port's own C in DOOM.816 with the fatal rules only (#68)
```

- Each tic's line hashes the game state and the last frame drawn with its palette, so the renderer is compared too.
- `make oocheck` (`tools/oocheck.py`) fails on an error, a shift past an `int`'s width, a constant overflow, a pointer
  to or from an `int`, a pointer given where one of another type is wanted ("Incompatible pointer conversion": an
  `int*` for a `fixed_t*` reads and writes twice the `int`'s bytes, findings §31), a comparison oocc finds always
  true or false, and a printf or `I_Error` format that doesn't fit its argument or lacks one. A port32 warning fails unless its line is in `tools/oocheck/reviewed.txt` with why the value
  fits; an entry no warning matches fails too. A reviewed line covers the lines after it in the same statement, up
  to three, but not past a whole `if`, `while`, `for` or `else` head. From oocc 1.13 port32 warns too of a value
  stored into a one-byte enum (requirement C5), an `int` or a constant out of range, and each fails like the rest.
  Under `_Bool` (C3, #61) a `boolean` store loses no flag, but the risk runs the other way: a field meant to hold a
  third value (-1 or 2) is made 1, and no check finds it; the three such fields were found by review (findings
  §30). The port32 rules, the reviewed list and the check of `lines` and `segs` read only id's game code (`doom/*.c`
  except the platform's `i_*.c`). The game code was checked by clang too, `make audit16`, until #50.
- **The port's own C** (#68): every other C file of `DOOM.816` (the Makefile's `OO2SRC` without `GAMESRC`, so a new
  file is checked without being added: `doom/i_main.c`, `src/oo2/*.c`, `src/port/oodata.c` and the two of `host/`
  it links) is compiled too, with `DOOM.816`'s own flags, by `tools/oocheck.py --fatal-only`: it fails on an error
  and on the rules above, the pointer of the wrong type and the format among them, but not on port32, for that C is
  written for oocc's 16-bit `int`. When #68 added it, none of the 11 files tripped a rule. `tools/testmap.py`'s
  self-test reads that list from `OO2SRC` and fails when one of its files doesn't select the static category.
  - **The profile build's C is not checked:** the port's C compiled with `-DOO_PROFILE`, where the `PROF_` probes
    become calls, and `src/port/ooprof.c`. The profile build is a measuring tool, never shipped, and #68's scope is
    `DOOM.816`; the static category only links it (`make proftest`).

- **The reference build** is id's code as imported (`doom/` at D1's first commit) with only `tools/ref/ref.patch`,
  built and run as a 32-bit x86 program. At a desk `make goldens` needs **Docker**: it builds a small i386 Debian image with
  gcc (`tools/ref/Dockerfile`) and runs it under emulation on an ARM machine. It takes a few minutes the first time.
- The goldens come from the WAD's demos, so they stay in `build/` and are never committed.
- A run that prints no tics, or stops short, fails. So does a missing WAD.

## The spikes

`spikes/bench/` is S0. To run it again:

```
cd spikes/bench
$OO2SDK/bin/cl65 -t oodos -O -Oi -o build/BENCH.816 bench.c os.lib
$OO2SDK/bin/oo2-mkcard --command BENCH=build/BENCH.816 build/bench.img
$OO2SDK/bin/oo2-test --timeout 300 --transcript build/t.log build/bench.img bench.test
```

## Saves and settings

- DOOM keeps its saves (`doomsav0.dsg` to `doomsav5.dsg`) and its settings (`DOOM.CFG`) in `SYSTEM:/Data/DOOM/`,
  made the first time DOOM writes. `GAMES:`, with DOOM.APP on it, is mounted read-only.
- A saved game loads exactly as it was, and plays on as it would have (docs/findings.md §27).
- **A card's saves are its own:** they hold the card's data layout, so they don't load in PC DOOM, nor PC DOOM's
  here (id's saves were never portable either). DOOM refuses one it can't read, by its version string.


## Playing it

- **Booting the card:** open `build/doom.img` (or the copy you were given) in the OO-2's Mac app, or run `make run`
  for the emulator here. The card boots OODOS and stops at the `GAMES:/>` prompt, with `DOOM.APP` in the current
  folder. Type `DOOM` and press Return. DOOM prints its banner and the card's build (`One Off Doom baseline beta
  build 1`): give that line when reporting what you saw.
- **The keys** are id's: the arrows walk and turn, Ctrl fires, Space opens doors and presses switches, Shift runs,
  Alt with the arrows strafes (or `,` and `.`), 1-7 choose a weapon, Tab shows the map, Escape the menu, F2 saves,
  F3 loads and F10 quits. The mouse turns and moves, and its buttons fire, strafe and move forward. A gamepad: the
  D-pad as the arrows, A fires, B uses, X runs, Y strafes.
- **It plays in slow motion,** on purpose: one tic of game a picture (id's `singletics`), at most 35 a second. The
  card draws a picture in 1 to 2 seconds, and DOOM's own catch-up would run seconds of game between two of them, so
  a key would carry the player far. Each tic is seen and the game plays exactly as it would at full speed, slowly.
  A smaller view (`-` in the game) draws faster. Speed comes with the OO-2's new hardware (Phase C), not here
  (docs/findings.md §28).
- **Saves and settings** go to `SYSTEM:/Data/DOOM/` (`doomsav0.dsg`–`doomsav5.dsg`, and `DOOM.CFG`, written when
  DOOM quits): see "Saves and settings" above. A save takes about two seconds, one pause when a slot is chosen.
