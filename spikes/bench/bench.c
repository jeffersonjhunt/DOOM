#include <stdio.h>
#include <os.h>
typedef long fixed_t;
static fixed_t FixedMul(fixed_t a, fixed_t b) {
    /* 32x32 -> 64 >> 16 via 16-bit partial products */
    unsigned long al = a & 0xffff, bl = b & 0xffff; long ah = a >> 16, bh = b >> 16;
    return (ah*bh << 16) + ah*(long)bl + (long)al*bh + ((al*bl) >> 16);
}
static unsigned char colsrc[128];
static unsigned char cmap[256];
#include <stdlib.h>
static unsigned char *fb;
volatile fixed_t sink;
int main(void) {
    unsigned long t0, t1; unsigned i, n; fixed_t acc = 1;
    for (i = 0; i < 256; ++i) cmap[i] = (unsigned char)(255 - i);
    fb = malloc(64000u); if (!fb) { printf("bench: nomem\n"); return 1; }
    printf("bench: ready\n");
    t0 = tm_ms();
    for (i = 0; i < 10000; ++i) acc = FixedMul(acc + 0x12345L, 0x0001A000L);
    t1 = tm_ms(); sink = acc;
    printf("bench: fixedmul x10000 %lu ms\n", t1 - t0);
    /* R_DrawColumn: 320 columns x 168 rows, frac step */
    t0 = tm_ms();
    for (n = 0; n < 320; ++n) {
        unsigned char *dest = fb + n; fixed_t frac = 0, step = 0x8000; unsigned count = 168;
        do { *dest = cmap[colsrc[(frac >> 16) & 127]]; dest += 320; frac += step; } while (--count);
    }
    t1 = tm_ms();
    printf("bench: drawcolumn 320x168 %lu ms\n", t1 - t0);
    printf("bench: done\n");
    return 0;
}
