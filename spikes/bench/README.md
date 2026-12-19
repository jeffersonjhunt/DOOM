# S0: the cost of C

`bench.c` times DOOM's two hottest things, written in plain C as oocc compiles them:

- a 16.16 `FixedMul`, built from 16-bit partial products, because oocc has no `long long`;
- `R_DrawColumn`'s loop, 320 columns × 168 rows, colour-mapped.

The timings come from `tm_ms()`, in the emulator at the machine's 10.23 MHz.

## Result (2026-12-18, SDK 0.2.0, `cl65 -t oodos -O -Oi`)

```
bench: fixedmul x10000 2346 ms
bench: drawcolumn 320x168 1007 ms
```

- `FixedMul` takes about 2,400 cycles a call.
- The column loop takes about 190 cycles a pixel.

What this means is in [../../docs/findings.md](../../docs/findings.md), §8. Build and run it as
[../../docs/BUILD.md](../../docs/BUILD.md) says.

The static frame buffer had to become a `malloc` block: a static 64,000-byte array overflows the 64 KB data bank.
