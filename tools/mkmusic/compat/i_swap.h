/* mkmusic: stand-in for Chocolate Doom's i_swap.h, which uses SDL's byte swapping. WAD data is little-endian (SHORT,
 * LONG) and MIDI is big-endian (midifile.c's SDL_SwapBE16/32); these work on a host of either order. */
#ifndef MKMUSIC_I_SWAP_H
#define MKMUSIC_I_SWAP_H
#include <stdint.h>
#include <string.h>

static inline uint16_t mkmusic_le16(uint16_t x)
{
    unsigned char b[2];
    memcpy(b, &x, 2);
    return (uint16_t) (b[0] | (b[1] << 8));
}

static inline uint16_t mkmusic_be16(uint16_t x)
{
    unsigned char b[2];
    memcpy(b, &x, 2);
    return (uint16_t) ((b[0] << 8) | b[1]);
}

static inline uint32_t mkmusic_le32(uint32_t x)
{
    unsigned char b[4];
    memcpy(b, &x, 4);
    return (uint32_t) b[0] | ((uint32_t) b[1] << 8) | ((uint32_t) b[2] << 16) | ((uint32_t) b[3] << 24);
}

static inline uint32_t mkmusic_be32(uint32_t x)
{
    unsigned char b[4];
    memcpy(b, &x, 4);
    return ((uint32_t) b[0] << 24) | ((uint32_t) b[1] << 16) | ((uint32_t) b[2] << 8) | (uint32_t) b[3];
}

#define SHORT(x)        ((signed short) mkmusic_le16((uint16_t) (x)))
#define LONG(x)         ((signed int) mkmusic_le32((uint32_t) (x)))
#define SDL_SwapBE16(x) mkmusic_be16((uint16_t) (x))
#define SDL_SwapBE32(x) mkmusic_be32((uint32_t) (x))

#endif
