# Chocolate Doom: OPL music playback

Chocolate Doom's emulation of DMX, the music driver of DOS DOOM, on an OPL chip. mkmusic uses it, on the build machine
only, to play DOOM's MUS songs as DOS DOOM did on an AdLib or Sound Blaster. It is not part of the game.

- **Upstream:** `github.com/chocolate-doom/chocolate-doom`, commit `eebe7313d110b354b580288a6dbfa6a2f0f220a3`
- **Licence:** GPL-2.0-or-later, in [COPYING.md](COPYING.md) (upstream's copy of the GPL, version 2)

## Files taken

| Here | Upstream | What it is |
| --- | --- | --- |
| `i_oplmusic.c` | `src/i_oplmusic.c` | the DMX emulation: GENMIDI instruments, voice allocation, MIDI events to OPL registers |
| `mus2mid.c`, `mus2mid.h` | `src/mus2mid.c`, `src/mus2mid.h` | MUS to MIDI conversion |
| `midifile.c`, `midifile.h` | `src/midifile.c`, `src/midifile.h` | MIDI file reader |
| `memio.c`, `memio.h` | `src/memio.c`, `src/memio.h` | in-memory streams for mus2mid |
| `doomtype.h` | `src/doomtype.h` | `boolean`, `byte`, `PACKED_STRUCT` |
| `opl.h` | `opl/opl.h` | the OPL interface that i_oplmusic.c calls |
| `opl_queue.c`, `opl_queue.h` | `opl/opl_queue.c`, `opl/opl_queue.h` | the time-ordered callback queue |
| `COPYING.md` | `COPYING.md` | the licence |

## Changes

None. The files are byte-for-byte upstream's. The rest of Chocolate Doom that they call is replaced by mkmusic's own
files, outside this folder: the headers in `../../compat/` (no SDL, no game headers), `../../compat.c` (allocation,
errors, and the temporary MIDI "file", kept in memory), `../../opl_nuked.c` (the OPL interface on Nuked-OPL3, in place
of upstream's `opl/opl.c` and `opl/opl_sdl.c`; its `OPL_InitRegisters` is `opl.c`'s) and `../../mkmusic.c` (the WAD).
