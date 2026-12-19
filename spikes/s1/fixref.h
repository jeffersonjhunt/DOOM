/* S1: the C references (fixref.c) and the assembly (fixed.s, col.s). */
#ifndef FIXREF_H
#define FIXREF_H
#include <stdint.h>

int32_t FixedMulRef(int32_t a, int32_t b);
int32_t FixedDivRef(int32_t a, int32_t b);

/* A column of `count` pixels down from dest, a pixel every 16 bytes (the tile layout's strip): texel
 * src[(frac >> 16) & 127] through the colour map, frac stepped by step. ColLow writes each pixel twice, side by
 * side (DOOM's low detail). */
void ColFullRef(uint8_t *dest, const uint8_t *src, const uint8_t *cmap, unsigned count, int32_t frac, int32_t step);
void ColLowRef(uint8_t *dest, const uint8_t *src, const uint8_t *cmap, unsigned count, int32_t frac, int32_t step);

#ifdef __OOCC__
int32_t FixedMul(int32_t a, int32_t b);
int32_t FixedDiv(int32_t a, int32_t b);
/* fixed.s: the quarter-square tables' first bank (8 banks from it), set before the first FixedMul. */
extern uint16_t fx_tbank;
void ColFull(uint8_t *dest, const uint8_t *src, const uint8_t *cmap, unsigned count, int32_t frac, int32_t step);
/* cmap2: 256 words, each a colour map entry twice (v * 257), for the low-detail column's word stores. */
void ColLow(uint8_t *dest, const uint8_t *src, const uint16_t *cmap2, unsigned count, int32_t frac, int32_t step);
#endif
#endif
