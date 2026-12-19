# Third-party code and data

| What | From | Licence | Where here |
| --- | --- | --- | --- |
| DOOM source, linuxdoom-1.10 | id Software's release, `github.com/id-Software/DOOM` at `a77dfb96` | GPL-2.0 ([LICENSE](LICENSE)) | `doom/`, imported unchanged in D1's first commit (without id's `CVS/` folder and the stray `.o` files in `linux/`), then changed in later commits; id's licence is `doom/LICENSE.TXT` |
| DOOM IWAD, registered v1.9 | the owner's copy | id Software's / ZeniMax's licence; **not redistributable** | never in the repo: fetched into `private/` (README, "The game data") |

From D9 the music tool may use an OPL3 emulator on the host, for example Nuked-OPL3 (LGPL-2.1). It would be used only
to render music at build time; it would not be linked into the game. It will be listed here when it is taken in.
