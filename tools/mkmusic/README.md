# mkmusic: DOOM's music, rendered as DOS DOOM played it

    mkmusic WAD LUMPNAME OUT.raw [--wav OUT.wav] [--opl3] [--gain N]

Renders one MUS song from the WAD (`D_E1M1`, `D_INTRO`, ...) to signed 16-bit little-endian PCM at **44,100 Hz**: one
pass, from the start of the score to its end, without looping and without silence after the end. It is **mono** from
an OPL2, as by default, or **stereo** (left, right) with `--opl3`. `--gain N` multiplies every sample by N, and fails
if one would clip. `OUT.raw` `-` is the standard output (the length then goes to the standard error). `--wav` also
writes the same samples as a WAV file, for listening. It prints the length.

**The build** (`tools/mkmusic.py`, from the Makefile) uses `--opl3 --gain 2` and encodes each song with `lame` as
`D_NAME.MP3` in `DOOM.APP` (the owner, 2026-12-23, #14).

It runs on the build machine. What it makes comes from the WAD, so it goes into `build/` and is never committed or
published.

## Build

From the repository root:

    cc -O2 -std=c99 -Wall -Itools/mkmusic -Itools/mkmusic/compat -Itools/mkmusic/third_party/chocolate-doom -Itools/mkmusic/third_party/nuked-opl3 -o mkmusic tools/mkmusic/*.c tools/mkmusic/third_party/*/*.c -lm

It needs only libc and libm: no SDL. It builds without warnings.

## How it plays

Nothing here is new playback code. The song is played the way Chocolate Doom plays it with its OPL music device,
which emulates DMX, the music driver of DOS DOOM:

1. `mkmusic.c` reads the WAD's directory and finds `GENMIDI` (the instrument bank) and the song. As in DOOM, when a name
   appears more than once, the last one counts.
2. Chocolate Doom's `i_oplmusic.c` loads `GENMIDI`, converts the MUS song to MIDI with `mus2mid.c`, reads it back with
   `midifile.c`, and plays it, writing OPL registers and setting timer callbacks through the `opl.h` interface.
3. `opl_nuked.c` is that interface, on the Nuked-OPL3 chip emulator. With no sound card to pace it, it runs the callbacks
   in time order and, between them, has the chip generate the samples up to each callback's time. The chip runs at its
   own rate (49,716 Hz) and Nuked-OPL3 resamples to 44,100 Hz. With the chip in OPL2 mode both outputs are the same;
   the mono sample is their average.

The settings, as DOS DOOM 1.9 on an AdLib or Sound Blaster (an OPL2). With `--opl3`, the chip is an OPL3
(`OPL_INIT_OPL3`) and `snd_dmxoption` is `-opl3`, as DMX was given an OPL3 card and `DMXOPTION=-opl3`: 18 voices,
and each MIDI channel hard left, right or centre by its pan (`i_oplmusic.c`'s `SetChannelPan`).

| Setting | Value | Why |
| --- | --- | --- |
| DMX version | `opl_doom_1_9` | what Chocolate Doom's `S_Init` picks for any DOOM but v1.666. It decides how voices are stolen when all are busy and how two-voice instruments are handled. |
| Chip | OPL2 (`OPL_Init` reports `OPL_INIT_OPL2`) | an AdLib or Sound Blaster has an OPL2. With it, `i_oplmusic.c` plays on 9 voices and never sets the OPL3 bit, whatever `DMXOPTION` says. |
| `snd_dmxoption` | `""` | no `-opl3` (that needs an OPL3 card and the `DMXOPTION` variable) and no `-reverse` (stereo only matters on an OPL3). |
| Music volume | 127 | the top of the driver's range. In the game the slider at 15 gives 120; the volume is applied later, on the target. |
| Looping | off | when the song's track ends, nothing more is scheduled and the render stops at that moment. The game would restart the song 5 ms later. |

One difference from Chocolate Doom, on purpose: its emulator driver's clock is the audio mixer's, so each event runs
up to one sample late and the next is timed from there, and a song drifts slower. DMX on DOS counts 140 Hz timer ticks
and does not drift. Here, while a callback runs, the clock reads the callback's own time; each callback still takes
effect at the first sample at or after it. A rendered song is the length of its score to within a few milliseconds
(MIDI ticks become whole microseconds).

## Files

- `mkmusic.c`: the command, the WAD and the output files
- `opl_nuked.c`, `mkmusic.h`: the OPL interface on Nuked-OPL3, and the renderer
- `compat.c`, `compat/`: stand-ins for the parts of Chocolate Doom that the vendored files call
- `third_party/chocolate-doom/`: Chocolate Doom's DMX emulation, MUS to MIDI and MIDI reader (GPL-2.0-or-later),
  unchanged; see its README
- `third_party/nuked-opl3/`: Nuked-OPL3 (LGPL-2.1-or-later), unchanged; see its README
