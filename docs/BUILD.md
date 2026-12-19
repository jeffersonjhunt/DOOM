# Building

## The OO-2 SDK

- **Version 0.2.0** (OODOS 2.9's card, oocc 1.5), pinned in [../README.md](../README.md). Nothing is built from the
  OOCS repos' sources.
- Install it outside the repo, as stax does:
  ```
  mkdir -p ~/oo2-sdk && cd ~/oo2-sdk
  V=0.2.0 P=linux-arm64          # or linux-x86_64, macos-universal
  U=https://assets.oneoffendeavors.com/oo-2/sdk/$V
  curl -fLO $U/oo2-sdk-$V-$P.tar.gz && curl -fLO $U/oo2-sdk-$V-$P.tar.gz.sha256
  sha256sum -c oo2-sdk-$V-$P.tar.gz.sha256 && tar -xzf oo2-sdk-$V-$P.tar.gz
  export OO2SDK=~/oo2-sdk/oo2-sdk-$V-$P
  ```
- The Makefile takes `OO2SDK` and calls its tools by full path. Read oocs `docs/oo2-development.md` for
  the tools themselves.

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

`private/`, `*.WAD`, `*.img` and `*.OOF` are gitignored. A card image made with the WAD on it is for the owner's own
testing, and is never published.

**Tests and the WAD:** a test that needs the WAD and doesn't find it **fails** with a message saying so. It never
skips (CLAUDE.md).

## Building and testing

```
make            # build/DOOM.816
make card       # build/doom.img: the SDK's OODOS card, with WAD.OOF mounted as WAD: at boot
make run        # boot that card in the emulator; type WAD:/DOOM
make test       # the card's tests, headless
make clean
```

- `make card` builds `build/WAD.OOF`, a 16 MB read-only OOFS volume holding the WAD (spike S3), the port PWAD
  `OODOOM.WAD` and `DOOM.816`, and checks the WAD's size and MD5 first (`tools/wadcheck.py`). Without
  `private/DOOM.WAD` it stops and says to run `make wad`.
- `make` compiles each file to assembly in `build/oo2/`, and `tools/oo2link.py` packs their code into code banks
  and links. `build/gen/` and `build/OODOOM.WAD` are made from id's source: never edit them.
- `make test` runs `build/boot.test`, made from the host build's start-up (`tools/mkboottest.py`).
- C is built with `--warnings-as-errors`.
- **Done for a unit** means `make clean test` passes.

## The host build and the demos

```
make host       # build/host/doom: doom/ built here, headless (host/), with -funsigned-char, as oocc
make goldens    # build/goldens/: the reference build's per-tic checksums of DEMO1-DEMO3, frames included
make hosttest   # the host build's demos against the goldens, tic for tic
make oocheck    # every game file compiled with oocc: no error, no warning of lost bits
make audit16    # clang with oocc's widths: no 16-bit int bug, no wrong printf format, unless reviewed (Docker)
```

- Each tic's line hashes the game state and the last frame drawn with its palette, so the renderer is compared too.
- `make audit16` runs clang in a pinned Debian image (`tools/audit16/Dockerfile`): its warnings, then its syntax
  tree through `tools/audit16/ast16.py`. Each report is fixed, or listed in `tools/audit16/reviewed.txt` with why
  the value fits; a stale entry fails too, and so does a pass that didn't run.

- **The reference build** is id's code as imported (`doom/` at D1's first commit) with only `tools/ref/ref.patch`,
  built and run as a 32-bit x86 program. `make goldens` needs **Docker**: it builds a small i386 Debian image with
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
