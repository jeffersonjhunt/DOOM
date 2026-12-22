# Work packet for oocc: warnings for code ported from 32-bit machines

**From:** One Off Doom (the `DOOM` repo), unit D2, issue #7. **For:** the oocc maintainers. **Date:** 2026-12-19.
**Requirement:** C2 in [docs/requirements.md](../docs/requirements.md).

**Status:** delivered in oocc 1.9 as `-W +port32` (SDK 0.3.0). The port retired `make audit16` for it in #50; the
`tools/audit16` files named below are in the repo's history before #50. What port32 leaves out is requirement C5.

## The ask

id's DOOM assumes a 32-bit `int`. Under oocc an `int` is 16 bits, so code that is correct C silently means
something else. oocc compiled all 57 of DOOM's game files without a warning about any of the bugs below. The port
found them with a second compiler: clang's MSP430 target, which has oocc's widths, plus a script over clang's syntax
tree (`make audit16`). A review found the rest. They were serious:

- the player was pushed backwards on every move;
- every wall column stepped through its texture wrongly;
- every screen wipe corrupted the heap.

Add six warnings so oocc catches these itself. Then any C program ported to the OO-2 gets them, and DOOM can drop
its second compiler.

## What oocc 1.5.0 does today

Checked with `cc65 -t oodos -O` (SDK 0.2.0, `cc65 (oocc) 1.5.0 - Git d986d9d`):

| Case | oocc 1.5.0 |
| --- | --- |
| `i = 1 << 16;` | **Warns:** "Shift count 16 >= width of int treated as 0" |
| `i = 20 * 60 * 35;` | **Warns:** "Signed integer constant overflow" (`const-overflow`) |
| `if (i > 180224L)`, `i` an `int` | Silent, even with `-W +const-comparison` |
| `__attribute__((format(printf, 1, 2)))` | **Error:** "Illegal attribute: 'format'". The port hides it from oocc. |
| Items 1, 2, 3, 4 and 6 below | Silent |

## The six warnings

| # | Warning | Fires on | From DOOM | Found in D2 |
| --- | --- | --- | --- | --- |
| 1 | **Implicit narrowing.** A 32-bit value stored in, passed as or returned as a 16-bit `int`, `unsigned`, enum or `char`-sized type, where bits can be lost. Not on sign changes alone. Like clang's `-Wconversion`. | `int i = some_long;` | `MF_DROPPED` (bit 17) passed as a `boolean` was always false, so a dropped weapon gave full ammo. The sentinel `-0x7fffffff` became `1`. The tic counters wrapped after 15.6 minutes. | 40 places fit and are reviewed; the bugs were fixed in the integer pass |
| 2 | **Arithmetic done in 16 bits, then widened.** `*`, `<<`, `+` or `-` on `int` or `unsigned` operands whose result is converted to a 32-bit type. Fire only when an operand isn't a constant; `const-overflow` already covers constants. Like clang-tidy's `bugprone-implicit-widening-of-multiplication-result`, but for all four operators. | `take_long(a * 2048);` | `cmd->forwardmove*2048` is 51,200, so the player was pushed backwards. `width*height*2` is 64,000, so `Z_Malloc` got a negative size. `numlines*sizeof(line_t)` wraps in a 16-bit `size_t`, so E2M7's lines got 40,304 bytes for 105,840. `(P_Random()-P_Random())<<10`. | 40 places fixed, 30 fit (23 reviewed entries) |
| 3 | **A narrowing cast whose result is widened again.** `(int)` or `(unsigned)` of a 32-bit value, used where a 32-bit value is wanted. A narrowing cast on its own is usually meant, so stay silent then. | `0xffffffffUL / (unsigned)x` | `dc_iscale = 0xffffffffu / (unsigned)rw_scale` (and a divide by zero). `delta > (unsigned)-ANG5`: a dead player snapped round. `(unsigned)(ANG45/2)*9` is 0, so sprites showed the wrong rotation. | 4 places, all bugs |
| 4 | **printf format checking:** the printf and scanf families, and any function with `__attribute__((format(printf, N, M)))`. That means accepting the attribute rather than refusing it. | `printf("%i", some_long);` | `%i` given a `long` prints the wrong number, and every argument after it, because a `long` is pushed as 4 bytes. That hit the `-timedemo` result, `Z_Malloc`'s failure message and `W_ReadLump`'s error. | 33 arguments, all bugs |
| 5 | **A comparison that the type's range decides.** An extension of `const-comparison`. Like clang's `-Wtautological-constant-out-of-range-compare`. | `if (i > 180224L)` | `if (length > SAVEGAMESIZE)`: the savegame overflow check can never fire. | 1, kept for D10 |
| 6 | **`int op= long`.** A compound assignment into a 16-bit `int` of a 32-bit value. clang's `-Wconversion` misses this too. | `i += some_long;` | `free += block->size` in `Z_FreeMemory`. The lump-size totals in `r_data.c`. | 4 fixed, 8 fit |

### A seventh, found later on the card (D4)

| # | Warning | Fires on | From DOOM | Found |
| --- | --- | --- | --- | --- |
| 7 | **A product of two `int` variables that can overflow, used as an index or stored in an `int`.** No widening is involved, so item 2 misses it, and so does clang with the host's 32-bit `int`. Only where neither operand is a constant and nothing bounds them: in `-W +port32` at most, as most products of two counts fit. | `int i = a * b;` with neither constant | `P_CheckSight`'s `pnum = s1*numsectors + s2` finds a pair of sectors' bit in the REJECT table. It passes 32,767 on any map with more than 181 sectors, so on E2M2 (245) the card read the wrong bit, a monster didn't see the player, and DEMO2 went out of sync at tic 32. | 1, by the demos on the card (D4, #9); every host check missed it |

### After oocc 1.9: what port32 does not report (#41)

With SDK 0.3.0, `-W +port32` on DOOM's game code warns at 70 lines, every one already found by the clang audit
(`make audit16`), and nothing new. The audit reports 11 lines port32 doesn't, all checked and fine in DOOM, so these
are cases port32 could add, not bugs:

- **A 16-bit `int` stored in a byte-sized enum or boolean** (seven lines). oocc makes an enum a byte where its values
  fit one, so `int` to that enum narrows: `d[2] = tdir`, `olddir = actor->movedir` (p_enemy.c),
  `G_DeferedInitNew (choice, ...)` (m_menu.c), `P_GiveAmmo (player, i, 1)` (p_inter.c), `P_SpawnMobj (..., i)` twice
  (p_mobj.c), `oldweaponsowned[i] = ...` (st_stuff.c). A store of a value not in the enum's range could warn.
- **An explicit narrowing cast whose result isn't widened again** (four lines): `(uintptr_t)` in a compare
  (z_zone.c), `return (unsigned)n` (m_misc.c), `off = (unsigned)(o - wbase)` (v_video.c), `12 - (int)(...)`
  (st_stuff.c). These are what a cast is for, so a warning here would mostly be noise: the audit lists them only to
  have them reviewed.

## How to ship them

- **One opt-in group, `-W +port32`,** for items 1, 2, 3 and 6. Code written for the 65816 means its 16-bit `int`s,
  and would be noisy under them.
- **Items 4 and 5 on by default.** They are bugs at any width.
- **Item 2 is the noisy one.** In DOOM it fired at 139 places, but about half were constant expressions (the automap's
  scale constants) or values that always fit, like a screen row ± 1. With "an operand isn't a constant", it fired at
  70, of which 40 were bugs.
- `--warnings-as-errors` should apply to all six, so a project can make them fail its build.

## The test set

DOOM's code is a labelled set: real bugs, and look-alikes that are safe.

Everything is in the `DOOM` repo, branch `feat/7-d2-layout` (pull request #33), or `main` once it's merged:

| What | Where |
| --- | --- |
| **The bugs, before and after** | `git diff 14be696 9da1ef0 -- doom/`: items 2-6 and the review's fixes. Item 1's fixes are in `7ff277d..14be696`, mixed with other changes, each marked `/* OO-2: 32 bits where an int is 16 */`. |
| **The safe look-alikes** | `tools/audit16/reviewed.txt`: 72 entries (file, source line, warning, and why the value fits). |
| **The reference checker** | `tools/audit16.py`, `tools/audit16/audit16.sh` and `tools/audit16/ast16.py`: how clang finds items 1-6 today. |
| **How to compile DOOM with oocc** | `make oocheck` (`tools/oocheck.py`): every game file, with the port's flags: `-t oodos -O -DNORMALUNIX -Idoom -Isrc/compat`. |

**Done when:**
- oocc, with `-W +port32`, warns at every bug site in `14be696`, the code before the fixes;
- at `9da1ef0` it warns at no more places than `reviewed.txt` lists;
- the DOOM port can then replace `make audit16` with oocc's own warnings.

A smaller test, `t.c`, is below. Each numbered line should warn under the new warnings:

```c
#include <stdio.h>
#include <stdint.h>
void take(int32_t v);
void e(char *f, ...) __attribute__((format(printf, 1, 2)));
int main(void)
{
    int a = 25, i;
    int32_t L = 100000L;
    unsigned u;
    i = L;                          /* 1 implicit narrowing */
    take(a * 2048);                 /* 2 arithmetic in 16 bits, then widened */
    u = 0xffffffffUL / (unsigned)L; /* 3 a narrowing cast, widened again */
    printf("%i\n", L);              /* 4 format */
    e("%i\n", L);                   /* 4 format, through the attribute */
    if (i > 180224L) return 1;      /* 5 decided by the type's range */
    i += L;                         /* 6 int op= long */
    i = 1 << 16;                    /* warns today */
    i = 20 * 60 * 35;               /* warns today */
    return u;
}
```
