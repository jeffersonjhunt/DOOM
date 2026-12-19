# S2: the tile-layer frame buffer

DOOM's screen as the video card's tile layer, drawn by S1's column loop, double-buffered, and checked pixel by pixel.

| File | What it is |
| --- | --- |
| `s2test.c` | the OO-2 program: two buffers, a pattern drawn into each with `ColFull`, and the flip between them |
| `mktest.py` | writes `s2.test`, the `oo2-test` script, with the colours each sample should show |

It links `../s1/col.s` and includes `../s1/fixref.h`: S1's routines, unchanged.

## The layout

The tile layer shows 320 × 240 doubled to the 640 × 480 screen, in 16 × 16 tiles at 8 bits a pixel. The map holds a
10-bit tile number for each place on the screen, and tile *n* is at *n* × 256 in the TILE surface (oo-2
`hw/design.md`, the layers).

- **Each column of 15 tiles gets a 4 KB slot** of the TILE surface, 16 tiles' room. Tile (tx, ty) is
  slot(tx) × 16 + ty.
  - So screen column x is one run of 240 bytes, 16 apart, from its slot's address + (x & 15).
  - S1's `ColFull` draws it as it is, and so will DOOM's `R_DrawColumn`. Going to the next tile down needs nothing
    extra: from row 15 of one tile to row 0 of the next is also 16 bytes.
- **A slot that would cross a bank is skipped.** The map can name any tile, so the slots used need not be next to
  each other.
  - `ColFull` reaches its column through DBR and X, so a column must not cross a bank. Skipping keeps that true
    wherever the card puts the surface.
  - The 22 slots leave room to skip one at each of two bank boundaries. In the run below, buffer 0, at `$F01900`,
    skips one.
- **A buffer** is a TILE surface, 256 × 352 I8 (88 KB), and a MAP surface, 64 × 32 I8 (2 KB).
- **A flip** is one `vid_layer` that names the other buffer's MAP and TILE. The card takes both at the next
  vertical blank, so a frame is never half one buffer and half the other.

## The test

1. The program sets a palette in which each index is a different colour: index *i* is `$0RGB`, with R = *i* >> 4,
   G = *i* & 15, B = 5.
2. It draws pattern A, index ((y & 127) + 3x) & 255, into buffer 0 and shows it.
3. `s2.test` checks 260 pixels.
4. The program draws pattern B (the same, + 101) into buffer 1 and flips to it, and 260 more are checked.

**The samples:**
- Both edges of every column of tiles, either side of the tile boundaries down the screen, and across the texture's
  wrap (y 127/128).
- Every column of tiles is sampled low on the screen, where a column that crossed a bank would go wrong.
- `mktest.py` refuses samples that are all one colour, and patterns A and B that look the same.

**Seen to fail** (planted, one at a time, then removed):
- one palette entry changed;
- the flip left out;
- the slot skip left out. Caught at x 224, in the column that crossed.

## Result (2026-12-18, SDK 0.2.0, `cl65 -t oodos -O -Oi`, in the emulator at 10.23 MHz)

- `s2.test`: all 520 pixel checks pass.
- **A full 320 × 240 fill, through the aperture:** 429 ms, about **57 cycles a pixel**. That is S1's figure: writing
  into the aperture costs no more than writing into RAM.
- **The flip:** `vid_layer` takes under a millisecond, and the vertical blank came 2 ms later. Nothing to tune
  here; what matters is the fill.

## Run it

```sh
cd spikes/s2
mkdir -p build
python3 -I mktest.py build/s2.test
$OO2SDK/bin/cl65 -t oodos -O -Oi --asm-include-dir $OO2SDK/include/ooclib -o build/S2TEST.816 \
    s2test.c ../s1/col.s os.lib
$OO2SDK/bin/oo2-mkcard --command S2TEST=build/S2TEST.816 build/s2.img
$OO2SDK/bin/oo2-test --timeout 300 --transcript build/t.log build/s2.img build/s2.test
```
