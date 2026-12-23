# Third-party code and data

| What | From | Licence | Where here |
| --- | --- | --- | --- |
| DOOM source, linuxdoom-1.10 | id Software's release, `github.com/id-Software/DOOM` at `a77dfb96` | GPL-2.0 ([LICENSE](LICENSE)) | `doom/`, imported unchanged in D1's first commit (without id's `CVS/` folder and the stray `.o` files in `linux/`), then changed in later commits; id's licence is `doom/LICENSE.TXT` |
| DOOM IWAD, registered v1.9 | the owner's copy | id Software's / ZeniMax's licence; **not redistributable** | never in the repo: fetched into `private/` (README, "The game data") |
| Nuked-OPL3, an OPL3 emulator | `github.com/nukeykt/Nuked-OPL3` at `267ec689` | LGPL-2.1 (`tools/mkmusic/third_party/nuked-opl3/LICENSE`) | `tools/mkmusic/third_party/nuked-opl3/`, unchanged (its README) |
| Chocolate Doom's DMX music emulation: `i_oplmusic.c`, `mus2mid.c`, `midifile.c`, `memio.c`, `opl_queue.c` and their headers | `github.com/chocolate-doom/chocolate-doom` at `eebe7313` | GPL-2.0-or-later (`tools/mkmusic/third_party/chocolate-doom/COPYING.md`) | `tools/mkmusic/third_party/chocolate-doom/`, unchanged (its README) |

Both are used only by `tools/mkmusic/`, which renders the music on the build machine (D9, #14). Neither is linked into
the game. The build also runs the LAME encoder, `lame` (LGPL), installed on the build machine and not kept here
([docs/BUILD.md](docs/BUILD.md)).
