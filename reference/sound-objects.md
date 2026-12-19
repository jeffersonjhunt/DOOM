# The 32 sound objects: where the limit is

Written 2026-12-18 for the owner and the sound card's engineer. In short: **the sound card has no limit of 32.
OODOS does.** A program holds at most 32 sound objects at once, because OODOS's kernel keeps a 32-entry table of
them, while the card itself takes loads until its 8 MB store is full. The engineer and the port's earlier notes were
both partly right: the card is unlimited, but a program can't reach past 32 through OODOS.

Everything below is at each repository's `origin/main` on 2026-12-18: oodos `1630291`, oo-2 `fddb89e`, ooe-6502
`bea8c7e`. The test ran on the OO-2 SDK 0.2.0 (OODOS 2.9's card, sound firmware 1.0).

## 1. The card: as many objects as the store holds

oo-2 `hw/design.md`, "Card memory: typed handles" (line 3343):

> Revision 3's slots (4 tunes, 256 samples, 32 music blocks, 2 streams) go: the host loads as many as the 8 MB holds.

A load names any handle from 1 to 65,535. The card refuses it only if that handle is already in use (`E_HANDLE`) or
the store has no room (`E_MEMORY`). The emulator's model of the card (ooe-6502
`components/devices/sound_fw.cpp`) refuses on those two cases and has no count limit. **So the engineer is right
about the card.**

Two of the card's limits are separate from the object count, and stay:

- **Effects** are numbered 0-255 in the sound bank. They are definitions, not objects. DOOM's 108 effects fit.
- **Two streams** open at once, and **32 music blocks** queued.

## 2. OODOS: a table of 32

OODOS gives out the handles, not the program. oodos `oodos2/include/os.h`:

```c
#define SND_OBJECTS     32u     /* objects at once (the holder's loads and streams) */
#define SND_OBJ_FIRST   0x0100u /* the first object's handle; they run to $011F */
```

oodos `oodos2/kernel/sound.s`:

- line 100: `sh_used: .res SND_OBJECTS`, one byte per slot;
- `sn_slotfree` (line 1350) searches those 32 bytes for a free slot. If there is none, it returns `E_FULL` (line
  1358 on), **before the card is asked**. Every load goes through it: `SND_LOAD` and `SND_FLOAD`, for samples, tunes,
  note blocks, MODs, effect tables and streams alike.

The Programmer's Guide says the same (oodos `docs/oodos2-programmers-guide/09-sound.md`, "Objects"):

> It is named by its **handle**, `$0100`-`$011F` (`SND_OBJ_FIRST` up), which OODOS chooses and the card uses:
> 32 at once (`E_FULL` past them).

**Frozen as a minimum, so it can be raised.** oodos `docs/oodos2-freeze.md`, point 10, lists `SND_OBJECTS 32`
among "the limits os.inc names", and recommends:

> frozen as minimums: a later OODOS may raise one, never lower it, and a program doesn't rely on the exact number.

So raising it is allowed growth under the 2.x rules, not a break. The cost is one byte of kernel memory per object
(the `sh_used` table), plus whatever per-object bookkeeping a larger count adds.

## 3. The test: the 33rd load fails with the store almost empty

`spikes/sndlim/sndlim.c` opens the card and loads 1 KB samples (`SOP_SAMPLE_LOAD`, 11,025 Hz) until one is
refused. Then it frees one object and loads again. It ran under `oo2-test` (`spikes/sndlim/sndlim.test`); the full
output is in `spikes/sndlim/result.txt`:

```
sndlim: store 8323072 bytes, 8323072 free, firmware 1.0
sndlim: load 1 ok, handle $0100
  ... loads 2-31 ok, handles $0101-$011E ...
sndlim: load 32 ok, handle $011F
sndlim: load 33 refused, error 5 (E_FULL is 5)
sndlim: after the loads, store 8290304 bytes free
sndlim: freed $0100, error 0
sndlim: load after a free: error 0, handle $0100
sndlim: done
```

- **The 33rd load is refused with `E_FULL`**, which os.h describes as "a table OODOS keeps is full". It is not
  `E_MEMORY`, which is the card's error for a full store.
- **At that moment the store had 8,290,304 of its 8,323,072 bytes free** (99.6%). Only 32 KB was used.
- After one free, a load succeeds again, and reuses `$0100`. **The limit is a count of objects, not memory.**

## 4. What it means for DOOM, and what would fix it

DOOM has 108 sound effects. Each one is a sample, so with the effect table each needs an object of its own: 109
objects, plus one for a music stream. Under the limit of 32, the port has to load effects per level and swap them.
With the limit raised to at least 128, everything loads once at the start with one `snd_fload` each, which is what
the card was designed for.

**The proposed change, OODOS only:** raise `SND_OBJECTS` from 32 to 256 (or more), with the handles still from
`SND_OBJ_FIRST` up. The card needs no change. A program that follows the guide never depended on the exact number.

## 5. A different limit, for the record: 32 KB per sample, in the emulator

ooe-6502 `components/devices/sound_fw.cpp`, line 868:

> A sample longer than the ES5503's largest table, 32 KB, plays its first 32 KB: the model's limit.

This one is the emulator model's, as its comment says, and it is separate from the object count. It cuts DOOM's
`DSSPIDTH` (33,880 bytes) short. Whether the real card's firmware plays longer samples, for example by chaining
tables, is the engineer's to say.
