# S1: the hot loops in assembly

DOOM's `FixedMul`, `FixedDiv` and `R_DrawColumn` loop in 65816 assembly, to oocc's LARGE convention, each checked
against a C reference on the OO-2 and timed there.

| File | What it is |
| --- | --- |
| `fixed.s` | `FixedMul` and `FixedDiv` |
| `col.s` | `ColFull` (a full-detail column) and `ColLow` (low detail: each texel two pixels wide), into S2's tile layout, where a screen column is a run of bytes 16 apart |
| `fixref.c`, `fixref.h` | the C references, with no 64-bit type, so oocc compiles them as they are |
| `hostcheck.c` | the host's check of the references against 64-bit arithmetic |
| `s1test.c`, `s1.test` | the OO-2 program and its `oo2-test` script: the assembly against the references, then the timings |
| `../../tools/mkfxtab.py` | writes `FixedMul`'s table, `FXTAB.BIN`, on the host |

## How each works

- **`FixedMul`** multiplies the magnitudes 16 bits by 16 by quarter squares, `xy = q(x+y) − q(|x−y|)` with
  `q(s) = ⌊s²/4⌋`. The squares come from a table of 131,072 entries, 512 KB in eight banks, read from a file at start. A product
  with a zero factor is skipped, so a factor under 65,536 costs two products instead of four. The sign goes back on at
  the end, rounding down as id's 64-bit shift does.
- **`FixedDiv`** has id's clamp, then divides bit by bit: 32 steps, with the remainder in the accumulator when |b| is
  under 65,536.
- **The column loops** step as much of the fraction as decides the texel, so they give what id's full 32-bit step gives. `ColFull` steps 24 bits, `ColLow` 32, and unroll 16 rows. The destination is reached
  through DBR, so a column must not take its offset past `$FFFF`. That always holds for the tile layer.

## Exactness

- `FixedMul` gives `((long long)a * b) >> 16`, as `m_fixed.c` does.
- `FixedDiv` gives the exact integer quotient, `((long long)a << 16) / b`, which is what DOS DOOM gives.
  - **linuxdoom divides in `double`** (`FixedDiv2`). Wherever its quotient fits in 32 bits, the two agree: |a| · 65536
    is under 2^53, so the double's rounding error is smaller than the quotient's distance to the next integer.
    `hostcheck` compares the two on every division it makes.
  - **The exception is a = `INT_MIN`.** id's clamp never fires for it, because `abs(INT_MIN)` stays negative, so
    every b from −65,536 to 65,535 overflows: 131,071 divisors. There id's `FixedDiv2` calls `I_Error` ("divide by
    zero"), and the DOS version's `idiv` would fault. S1's routines return the quotient's low 32 bits instead.
    DOOM never divides `INT_MIN` in play.

## Result (2026-12-18, SDK 0.2.0, `cl65 -t oodos -O -Oi`, in the emulator at 10.23 MHz)

- `hostcheck`: 39,995,360 checks of the references against 64-bit arithmetic, no mismatches.
- `s1.test`: no mismatches. It compared 20,963 `FixedMul`/`FixedDiv` results and 1,740,800 strip bytes after 396
  drawn columns.

| Routine | Assembly | C reference |
| --- | --- | --- |
| `FixedMul`, both operands 32-bit | ≈ **716** cycles | ≈ 4,240 |
| `FixedMul`, one a fraction (0–65,535) | ≈ **465** | |
| `FixedMul`, \|a\| < 2^24, \|b\| < 2^16 (a sine) | ≈ **480** | |
| `FixedDiv`, \|b\| < 65,536 | ≈ **982** | ≈ 22,275 |
| `FixedDiv`, \|b\| ≥ 65,536 | ≈ **1,774** | ≈ 21,871 |
| `ColFull`, 168 rows | ≈ **58 cycles a pixel** | ≈ 208 |
| `ColLow`, 168 rows | ≈ **63 cycles a pair** (31.5 a screen pixel) | |

The figures are averaged from `tm_ms` over 2,000 calls, or over 200 columns. Each per-call figure is less the time of the same loop calling a function that does almost nothing, so it is the routine's body only: the call and return, about 40 cycles more, are left out. They are a
record, not a test: the test checks only the results.

**What it means** is in [../../docs/findings.md](../../docs/findings.md) §9. In short, the column loop is the cost
that matters, and 58 cycles a pixel puts a full view's walls at about 0.3 s.

## Costs for D3

- **The table:** 512 KB. Made in C at start, it took 4.2 s. Instead, `tools/mkfxtab.py` writes it on the host, and
  `s1test.c` reads it from `DOOM:/FXTAB.BIN`, which takes **300 ms**.
  - `FS_READ` moves the bytes by DMA: SD card to OODOS's cache, then cache to the program's buffer (oodos
    `kernel/blk.s`, `k_copy`). A read can't cross a bank, so it is 16 reads of 32 KB.
  - The harness checks the file's length and 512 of its entries before the first `FixedMul`. A missing, short or
    stale file fails there.
  - `DOOM:` is a read-only OOFS volume of its own, `DOOM.OOF`, mounted at boot. `SYSTEM:` on the SDK's card has no
    room for 512 KB, and the 11 MB WAD will need a volume like this too (D2).
- **The prefixes:** in ca65, a stored offset under 256 is a direct-page address unless it is written `a:off,x`. The
  first run of `col.s` wrote every pixel into bank 0's direct page.

## Run it

```sh
cd spikes/s1
mkdir -p build
cc -O2 -o build/hostcheck hostcheck.c fixref.c && build/hostcheck
python3 -I ../../tools/mkfxtab.py build/FXTAB.BIN
rm -f build/DOOM.OOF
$OO2SDK/bin/mkfs.oofs -s 1M -L DOOM -q build/DOOM.OOF
$OO2SDK/bin/oofs build/DOOM.OOF cp build/FXTAB.BIN :FXTAB.BIN
$OO2SDK/bin/cl65 -t oodos -O -Oi --asm-include-dir $OO2SDK/include/ooclib -o build/S1TEST.816 \
    s1test.c fixref.c fixed.s col.s os.lib
$OO2SDK/bin/oo2-mkcard --command S1TEST=build/S1TEST.816 --file DOOM.OOF=build/DOOM.OOF \
    --run 'MOUNT DOOM: DOOM.OOF -RO' build/s1.img
$OO2SDK/bin/oo2-test --timeout 600 --transcript build/t.log build/s1.img s1.test
grep 's1:' build/t.log
```
