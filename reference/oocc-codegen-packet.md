# Work packet for oocc: DOOM's hot loops as a code-generation benchmark

**From:** One Off Doom (the `DOOM` repo), spike S1, issue #2. **For:** the oocc maintainers. **Date:** 2026-12-18.

## The ask

One Off Doom wrote DOOM's three hottest routines twice: in plain C, as oocc compiles them, and by hand in 65816
assembly. Both give identical results on every input tested. The assembly is 3.6× to 22× faster.

Use the C versions as a benchmark for oocc's code generation:

1. Measure them on oocc's current `main`. The figures below are oocc 1.5.0, from SDK 0.2.0.
2. Find what in the gap is the compiler's.
3. Close what can be closed.

The assembly is the floor. Not all of the gap is the compiler's: part of it is algorithm, and no compiler should be
expected to find that. The sections below separate the two.

## The material

Everything is in the `DOOM` repo, branch `feat/2-s1-asm` (commit `18ba499` or later), under `spikes/s1/`:

| File | What it is |
| --- | --- |
| `fixref.c`, `fixref.h` | **The benchmark:** `FixedMulRef`, `FixedDivRef`, `ColFullRef`, `ColLowRef`. Plain C, no 64-bit type. |
| `fixed.s`, `col.s` | The hand-written versions: the floor |
| `s1test.c`, `s1.test` | The OO-2 harness: checks the assembly against the C, then times both with `tm_ms` |
| `hostcheck.c` | Checks the C against 64-bit arithmetic on the host |
| `README.md` | How to build and run it. The table comes from `tools/mkfxtab.py`, on a `DOOM:` volume. |

Build: `cl65 -t oodos -O -Oi`. Run: `oo2-test` in the emulator at 10.23 MHz. Cycles = ms × 10,230 / calls, less
the harness loop's own time.

## The measurements (oocc 1.5.0, `-O -Oi`)

| Routine | C, as compiled | Assembly | Gap | How much of the gap is the compiler's |
| --- | --- | --- | --- | --- |
| `ColFullRef`, the column loop, 168 rows | **208** cycles a pixel | 58 | 3.6× | **Most of it.** Same algorithm; see A. |
| `FixedMulRef`, two 32-bit operands | **4,240** cycles a call | 465-716 | 6-9× | **Part.** The helpers and the calls (B); the table lookup is algorithm. |
| `FixedDivRef` | **~22,000** cycles a call | 982-1,774 | 12-22× | **Little, as written.** The C is slow by its own design (C). |

## A. The column loop: the fair test

`ColFullRef` is DOOM's `R_DrawColumn`, with one difference: the next pixel is 16 bytes on, not 320.

```c
void ColFullRef(uint8_t *dest, const uint8_t *src, const uint8_t *cmap, unsigned count, int32_t frac, int32_t step)
{
    while (count--) {
        *dest = cmap[src[(frac >> 16) & 127]];
        dest += 16;
        frac += step;
    }
}
```

What oocc 1.5.0 generates for the loop body (`cc65 -t oodos -O -Oi`):

```
L0002:  lda 28,s / tax / lda 26,s / phx / pha       ; cmap, re-read from the stack and pushed, every pixel
        lda 28,s / tax / lda 26,s / pha             ; src, the same
        lda r5+2
        cmp #$8000                                  ; dead: the sign of frac >> 16, then masked away
        and #$007F
        clc / adc 1,s / ply / sta r0 / stx r0+2     ; src + index built as a pointer in r0 ...
        lda [r0] / and #$00FF                       ; ... instead of ldy index / lda [src],y
        clc / adc 1,s / ply / plx / sta r0 / stx r0+2
        lda [r0] / and #$00FF
        tay / tya                                   ; a round trip that does nothing
        sep #$20 / sta [r6] / rep #$20
        and #$00FF                                  ; dead: A is reloaded next
        lda r6 / clc / adc #$0010 / sta r6          ; dest += 16
        lda r5+2 / tax / lda r5 / clc / adc r4 / tay / txa / adc r4+2 / tax / tya / sta r5 / txa / sta r5+2
L0004:  lda r7 / php / sec / sbc #$0001 / sta r7 / plp / bne L0002   ; count--, by subtract and flag save
```

These are the opportunities, roughly in order of cycles:

1. **Indexed long loads.** `p[i]`, with `p` a far pointer and `i` a small unsigned index, should be
   `ldy i / lda [p],y`. Today the code builds `p + i` in `r0` through the stack, about 25 cycles a load. It does this
   twice a pixel.
2. **Loop-invariant pointers stay in registers.** `src` and `cmap` don't change in the loop, but they are re-read
   from the argument slots and pushed every pixel. The function already saves `r4`-`r7`, so they could live there.
3. **32-bit add in place.** `frac += step`, with both in the direct page, is `lda; clc; adc; sta` twice: 26 cycles.
   The `tax`/`tay`/`txa`/`tya` shuffle roughly doubles it.
4. **`count--` as a loop test.** `while (count--)` could be `dec` and `bne`, or a `lda`/`beq` before the `dec`.
   Today it is `php`/`sec`/`sbc #1`/`plp`.
5. **Dead code:** the `cmp #$8000` before a mask, the `and #$00FF` after an 8-bit store, `tay`/`tya`.

**An estimate, not a measurement:** with 1-5, straightforward 16-bit code for this loop comes to about **90 cycles
a pixel**, 2.3× faster than today. The assembly reaches 58 with what a compiler won't do:
- an 8-bit accumulator for the whole loop;
- a 24-bit fraction step, because only its integer part's low 7 bits are used;
- an unroll of 16 rows, with the destination as an absolute address indexed by X and DBR set to its bank.

`ColLowRef` is the same loop with a 16-bit store, for the same tests.

## B. `FixedMulRef`: helpers and calls

The C builds the 64-bit product's middle 32 bits from 16-bit halves:

```c
static uint32_t umid(uint32_t a, uint32_t b)
{
    uint32_t al = a & 0xFFFFu, ah = a >> 16, bl = b & 0xFFFFu, bh = b >> 16;
    return ((al * bl) >> 16) + al * bh + ah * bl + ((ah * bh) << 16);
}
```

1. **A widening 16 × 16 → 32 multiply.** Each of the four products is between two values known to fit in 16 bits,
   yet each calls `n816_mul32`, the general 32 × 32 multiply. That covers products like `(uint32_t)(x & 0xFFFF) * y`
   where `y` is under 65,536, and `(uint32_t)u16 * u16`. A helper for these, and a front end that sees when both
   operands fit, would cut most of this routine's cost.
2. **Inlining small static functions called once.** `umid` and `uabs` are `static`, small, and called once or twice,
   yet they are called with their arguments pushed and re-read.

The assembly's 465-716 cycles come from a table of quarter squares, 512 KB of it. That is algorithm: don't count it
against the compiler. What's fair to compare is the C's 4,240 against what the same C could cost with B.1 and B.2.

## C. `FixedDivRef`: mostly not the compiler's, as written

`FixedDivRef` was written to be exact and checkable, not fast. Its first loop shifts by a variable count,
`ua >> (31 - i)`, 16 times, and oocc runs each as a loop of single-bit shifts. Most of its 22,000 cycles are that.

As written, it measures how the source was written, not the compiler. If you want a divide benchmark, use the
usual form instead: a 48-step shift-and-subtract that shifts one bit a step (`fixed.s`'s `FixedDiv`, in C). The
patterns worth looking at there:
- 32-bit shifts by one: `asl`/`rol` in the direct page;
- 32-bit compare and subtract;
- the carry from one 16-bit half to the other.

## What would help most, and how to check it

1. **A1-A4 for the column loop.** It is the most frame time in DOOM, and the loop is plain C any compiler should do
   well. Every C program that walks arrays through far pointers would gain from A1 and A2.
2. **B1, the widening multiply.** It helps every C program that multiplies `long`s. The OO-2 has no hardware
   multiply.
3. **The check:**
   - Rebuild `spikes/s1` with the new oocc. `s1.test` must still print `s1: PASS`: that proves the results are
     unchanged.
   - Compare the `s1:` timing lines with the table above.
   - The harness is in the `DOOM` repo. Copy `fixref.c` into oocc's own benchmarks if you want it there. It is
     GPL-2.0 like the rest of One Off Doom, so check the licence before copying it into zlib-licensed oocc. Or
     write the loop again from this description.

One Off Doom will use what oocc gives: S1's C references stay in the port as the checks on its assembly, and they
show directly what each oocc release gains.

## D. The runtime helpers, measured in DOOM's game logic (D3, 2026-12-19)

DOOM's own profile on the card ([findings §16](../docs/findings.md)) puts much of game logic in four of oocc
1.5.0's helpers (`libsrc/rt816.s`): 44% of it in `P_DivlineSide` and the two multiplies it called, before that function
became assembly, and 18% after it in the divides and the 16-bit multiply. These are general routines doing specific jobs, and each case is plain C that every ported program
has. The shares are of all the samples in DEMO1's run without drawing, its level load included. The multiply's is
from the profile before D3's second pull request; the others are from the one after it.

| Helper | Share of the samples | Called for | Cost now | Cheaper, still exact |
| --- | --- | --- | --- | --- |
| `n816_mul32` | 32.0% (before D3 PR 2: the calls from `P_DivlineSide`) | `(a >> 16) * (b >> 16)`, two 16-bit values in `long`s | a shift and add a step until the multiplier is 0: a negative multiplier takes all 32, about 1,400 cycles | multiply the magnitudes and fix the sign once; loop over the smaller one; with both factors sign-extended 16-bit values, a 16-by-16 multiply |
| `n816_sdiv32` (`udiv32`) | 8.0% | `p - base` for a `T*` in LARGE: a 32-bit divide by `sizeof(T)`; `long / int` | 32 steps of 32-bit shift and subtract, always | a divisor known at compile time: a multiply by its reciprocal, or a shift for a power of two; a divisor that fits 16 bits: a 32-by-16 divide |
| `n816_smod32` | 4.4% | `long % int` | as above | as above |
| `n816_mul16` | 5.7% | `&a[i]`: an index times a structure's size | a loop over the multiplier's bits | a constant multiplier as shifts and adds, inline |

Two notes:
- **The labels:** `udiv32` and `sprep32` aren't exported, so a symbol file names their time `n816_mul32`. If each
  routine had a label (`.export`, or a debug symbol), profiles would name them right.
- **The check:** DOOM's DEMO1 measures it. `make profile` in the `DOOM` repo gives the shares, and
  `-timedemo demo1 -nodraw` on the card gives the tics a second. The demos syncing (D4) proves the results are
  unchanged.
