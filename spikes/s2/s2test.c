/* S2: the tile-layer frame buffer.
 *
 * The screen is the tile layer, 320 x 240 shown doubled, 16 x 16 tiles at 8 bits a pixel. A screen column x is drawn
 * as one run of bytes 16 apart: tile (tx, ty) is tile number slot(tx) * 16 + ty, each slot 4 KB of the TILE surface
 * (16 tiles of 256 bytes, 15 of them used), so column x's 240 bytes start at the slot's address + (x & 15). A slot
 * that would cross a bank is skipped, so every column is within one bank, as S1's ColFull needs. Two buffers, each a
 * TILE and a MAP surface; a flip is one vid_layer naming the other two, taken at the next vertical blank.
 *
 * The run: pattern A in buffer 0, shown; then pattern B in buffer 1, flipped to. After each it prints a line and waits
 * for a key while oo2-test checks the screen's pixels (s2.test, made by mktest.py). Pixel (x, y) of pattern k is
 * palette index (3x + k + t) & 255, t = ((37x & 127) + y * step) & 127: each column its own start in the texture, and
 * a step of 1.5 + (x >> 4) / 64 a row, so the texture repeats neither down the screen nor across it, and every tile
 * differs from every other. Index i is colour 0x0RGB with R = i >> 4, G = i & 15, B = 5. It also times the same fill into RAM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <os.h>
#include "../s1/fixref.h"

#define KHZ 10230UL
#define SLOTS 22u               /* 20 columns of tiles, and room to skip a slot on each of two bank boundaries */
#define SLOT 4096UL
#define COLBYTES 3840UL         /* 240 rows of 16 */
#define PAT_A 0u
#define PAT_B 101u

struct buffer {
    unsigned tile, map;         /* the surfaces */
    unsigned long col[20];      /* each column of tiles' first byte, in the aperture */
};

static struct buffer buf[2];
static uint8_t *ramp, *cmap;

static int make(struct buffer *b)
{
    struct vid_surface s;
    void *ap;
    unsigned long base, a;
    unsigned k, tx = 0, e;

    memset(&s, 0, sizeof s);
    s.len = sizeof s;
    s.width = 256;              /* 256 bytes a row: a tile a row */
    s.height = (unsigned)(SLOTS * SLOT / 256u);
    s.format = VFMT_I8;
    s.flags = VSF_CLEAR | VSF_MAPPABLE;
    if ((e = vid_alloc(&s, &b->tile)) != 0) { printf("s2: FAIL tile surface: error %u\n", e); return 0; }
    s.width = 64;               /* the map: 32 x 32 entries of 2 bytes */
    s.height = 32;
    if ((e = vid_alloc(&s, &b->map)) != 0) { printf("s2: FAIL map surface: error %u\n", e); return 0; }
    if ((e = vid_map(b->tile, &ap)) != 0) { printf("s2: FAIL map tiles: error %u\n", e); return 0; }
    base = (unsigned long)ap;
    for (k = 0; k < SLOTS && tx < 20u; ++k) {
        a = base + k * SLOT;
        if ((a & 0xFFFFUL) + COLBYTES > 0x10000UL)
            continue;                                   /* it would cross a bank */
        b->col[tx] = a;
        {   /* this column of tiles in the map: slot k's tiles k * 16 + ty */
            void *mp;
            unsigned ty, n;
            if ((e = vid_map(b->map, &mp)) != 0) { printf("s2: FAIL map map: error %u\n", e); return 0; }
            for (ty = 0; ty < 15u; ++ty) {
                n = k * 16u + ty;
                *(uint8_t *)((unsigned long)mp + (ty * 32u + tx) * 2u) = (uint8_t)n;
                *(uint8_t *)((unsigned long)mp + (ty * 32u + tx) * 2u + 1u) = (uint8_t)(n >> 8);   /* tile bits 8-9 */
            }
        }
        ++tx;
    }
    if (tx < 20u) { printf("s2: FAIL only %u columns of tiles fit\n", tx); return 0; }
    printf("s2: buffer: tiles $%04X at $%06lX, map $%04X\n", b->tile, base, b->map);
    return 1;
}

static unsigned long draw(struct buffer *b, unsigned k)
{
    unsigned x;
    unsigned long t0 = tm_ms();
    for (x = 0; x < 320u; ++x)  /* ramp + j: texel t is (t + j) & 255 */
        ColFull((uint8_t *)(b->col[x >> 4] + (x & 15u)), ramp + ((3u * x + k) & 255u), cmap, 240,
                (int32_t)((37u * x) & 127u) << 16,
                0x18000L + ((int32_t)(x >> 4) << 10));
    return tm_ms() - t0;
}

/* The same 320 columns into RAM: one 4 KB block, a column of tiles' room, drawn over for each. */
static unsigned long draw_ram(uint8_t *ram)
{
    unsigned x;
    unsigned long t0 = tm_ms();
    for (x = 0; x < 320u; ++x)
        ColFull(ram + (x & 15u), ramp + ((3u * x) & 255u), cmap, 240, (int32_t)((37u * x) & 127u) << 16,
                0x18000L + ((int32_t)(x >> 4) << 10));
    return tm_ms() - t0;
}

static int show(struct buffer *b)
{
    struct vid_layer l;
    memset(&l, 0, sizeof l);
    l.len = sizeof l;
    l.layer = 0;
    l.which = VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL | VLW_PALOFS;
    l.flags = VLF_ON;
    l.config = VLT_TILE | VCF_TILE16 | VCF_TILE8BPP;
    l.map = b->map;
    l.tile = b->tile;
    return vid_layer(&l);
}

int main(void)
{
    static uint16_t pal[256];
    uint8_t *ram;
    struct vid_layer off;
    unsigned i, e;
    unsigned long ms, t0;

    ramp = malloc(384u);
    cmap = malloc(256u);
    ram = malloc(4096u);
    if (!ramp || !cmap || !ram) { printf("s2: FAIL no memory\n"); return 1; }
    for (i = 0; i < 384u; ++i) ramp[i] = (uint8_t)i;
    for (i = 0; i < 256u; ++i) {
        cmap[i] = (uint8_t)i;
        pal[i] = (uint16_t)(((i >> 4) << 8) | ((i & 15u) << 4) | 5u);
    }
    if ((e = vid_open()) != 0) { printf("s2: FAIL vid_open: error %u\n", e); return 1; }
    if (!make(&buf[0]) || !make(&buf[1])) { vid_close(); return 1; }
    vid_palset(0, 256, pal);
    memset(&off, 0, sizeof off);
    off.len = sizeof off;
    off.layer = 1;
    off.which = VLW_ON;
    vid_layer(&off);            /* layer 1 off: the tile layer alone */

    ms = draw(&buf[0], PAT_A);
    if ((e = show(&buf[0])) != 0) { printf("s2: FAIL vid_layer: error %u\n", e); vid_close(); return 1; }
    vid_vsync();
    printf("s2: fill 320 x 240 through the aperture: %lu ms, about %lu cycles a pixel\n", ms, ms * KHZ / 76800UL);
    ms = draw_ram(ram);
    printf("s2: the same fill into RAM: %lu ms, about %lu cycles a pixel\n", ms, ms * KHZ / 76800UL);
    printf("s2: A shown\n");
    con_getc();

    ms = draw(&buf[1], PAT_B);
    t0 = tm_ms();
    if ((e = show(&buf[1])) != 0) { printf("s2: FAIL vid_layer: error %u\n", e); vid_close(); return 1; }
    i = (unsigned)(tm_ms() - t0);
    vid_vsync();
    printf("s2: fill again: %lu ms; the flip: vid_layer %u ms, to the vertical blank %lu ms\n", ms, i, tm_ms() - t0);
    printf("s2: B shown\n");
    con_getc();

    vid_close();
    printf("s2: done\n");
    return 0;
}
