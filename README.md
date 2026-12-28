# One Off Doom

A port of id Software's DOOM to the OO-2, built from the 1997 linuxdoom-1.10 source release (GPL-2.0), with sound
and music. The OO-2 is a W65C816S at 10.23 MHz with 16 MB of RAM, running OODOS 2.x. The port is written in C,
with assembly for the hot loops, and built with the OO-2 SDK.

**Status:** the software baseline is built (PLAN.md, Phase A): the game plays on the OO-2 with sound, music and saves,
in slow motion, a picture every second or two. The owner accepted it on 2026-12-24, and it is tagged `baseline-1`. Then
the requirements (Phase B), done on 2026-12-28; now One Off Doom 1.0 (Phase C). The profile is measured on SDK 0.6.0
(P1, [docs/profile.md](docs/profile.md)): 0.35 to 0.48 frames a second on its three scenes, about 45-70% of it the
floors' and ceilings' spans. P2 ranked the requirements by those figures, and the owner picked the order
([docs/requirements.md](docs/requirements.md#p2-the-requirements-ranked), "The owner's picks"): the port's own assembly
work (P3) first, then two CPUs, the OO-AP's fast multiply, the video card's Tier 2, the OO-AP's array side
([docs/ooap-requests.md](docs/ooap-requests.md)), Tier 3 and the scene on the card. Beside P3, a spike, S4, modelled the
OO-AP's sight check on the host: it matched id's C on every sight check of the three demos, and all 27 maps fit the
card's vector memory (PLAN.md, S4). Its round trip of a job on the card waits on the platform (issue 80). P3's first
part, the span drawers in assembly (P3a), takes the three scenes to 0.95, 1.00 and 0.66 frames a second
([docs/profile.md](docs/profile.md), "P3a's figures"), and fixes linuxdoom's low detail, which drew the floors over the
walls. Its second, the logic's hot paths (P3b), takes a sixth off DEMO1's tic (1.197 M cycles to 0.992 M) and a twelfth
off E3M6's ("P3b's figures"): the game logic is still about 3.2 times what the CPU can run at DOOM's 35 tics a second
(the drawn scenes' game logic less the gain; requirements.md, "The port's own work").

It is also a **real-world test of the OO-2**. It runs in software first, on what the machine has today. As the
video card, the sound card and the machine gain new features, it moves onto each one and measures what it gained.
Release 1.0 is the whole game, its frame rate reported; 30 frames a second is a later release's target
([docs/requirements.md](docs/requirements.md)).

| Where | What |
| --- | --- |
| [spec.md](spec.md) | what the port is, what "done" means, the platform's rules |
| [PLAN.md](PLAN.md) | the work: Phase A the software port, Phase B the requirements, Phase C the move onto new capabilities |
| [docs/requirements.md](docs/requirements.md) | what the cards and the machine could add, and what each would gain |
| [docs/ooap-requests.md](docs/ooap-requests.md) | what the port would ask of the OO-AP, for the owner's review with its designer |
| [docs/findings.md](docs/findings.md) | what the source, the SDK, the cards and the first measurements showed |
| [docs/BUILD.md](docs/BUILD.md) | the SDK, `OO2SDK`, and getting the WAD |
| [reference/](reference/) | notes for the owner and the OOCS engineers |
| [spikes/](spikes/) | throwaway measurements, kept with their results |
| [CLAUDE.md](CLAUDE.md) | how to work here (for people and agents) |

The work is tracked as issues in this repository, on the DOOM board.

Builds with the **OO-2 SDK 0.9.0** (oocc 1.14, OODOS 2.14.1, kit `oo2/0.15`), as released
([docs/BUILD.md](docs/BUILD.md#the-oo-2-sdk)).

## The game data

The port needs the IWAD from the registered DOOM v1.9 (`DOOM.WAD`, 11,159,840 bytes, MD5
`1cd63c5ddff1bf8ce844237f580e9cf3`). It is a commercial game's data, under its own licence. **It is never committed,
never put on a card image that is shared, and never uploaded anywhere public.** Bring your own copy
([docs/BUILD.md](docs/BUILD.md#the-wad)).

The same applies to anything derived from the WAD: the converted sound bank, the rendered music and the re-cut
pictures. Those are built into `build/` or `private/` and are never committed.

## Licence

The DOOM source is GPL-2.0 ([LICENSE](LICENSE), as id released it). The port is a derived work, so the program as a
whole is GPL-2.0. See [THIRD-PARTY.md](THIRD-PARTY.md) and [TRADEMARKS.md](TRADEMARKS.md).
