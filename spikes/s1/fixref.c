/* S1: the C references for FixedMul, FixedDiv and the column loops.
 *
 * They use no 64-bit type, so oocc compiles them as they are, and the host build checks them against 64-bit
 * arithmetic (hostcheck.c). The assembly in fixed.s and col.s is tested against these on the OO-2.
 *
 * FixedMul is id's: ((long long)a * b) >> 16, its low 32 bits. FixedDiv is id's clamp, then the exact integer
 * quotient ((long long)a << 16) / b, truncated toward zero, its low 32 bits: the DOS version's arithmetic. linuxdoom
 * divides in double instead: the same wherever the quotient fits in 32 bits (hostcheck.c compares them), and an
 * I_Error where it doesn't, which only a = INT_MIN reaches (README.md).
 */
#include "fixref.h"

/* The middle 32 bits of the unsigned 64-bit product of a and b: bits 16-47. */
static uint32_t umid(uint32_t a, uint32_t b)
{
    uint32_t al = a & 0xFFFFu, ah = a >> 16, bl = b & 0xFFFFu, bh = b >> 16;
    return ((al * bl) >> 16) + al * bh + ah * bl + ((ah * bh) << 16);
}

int32_t FixedMulRef(int32_t a, int32_t b)
{
    uint32_t m = umid((uint32_t)a, (uint32_t)b);
    /* Signed from unsigned: a negative operand's 2^32 comes off the product, b << 16 (or a << 16) off the middle. */
    if (a < 0)
        m -= (uint32_t)b << 16;
    if (b < 0)
        m -= (uint32_t)a << 16;
    return (int32_t)m;
}

static uint32_t uabs(int32_t x)
{
    return x < 0 ? 0u - (uint32_t)x : (uint32_t)x;
}

int32_t FixedDivRef(int32_t a, int32_t b)
{
    uint32_t ua = uabs(a), ub = uabs(b), r, q;
    int32_t t = (int32_t)ua >> 14, bb = (int32_t)ub; /* abs() and >> as id's C has them, INT_MIN included */
    unsigned i;

    if (t >= bb)
        return (a ^ b) < 0 ? INT32_MIN : INT32_MAX;
    /* Past the clamp, ub < 2^31 (b = INT_MIN always clamps), so r << 1 never passes 32 bits.
     * (ua << 16) / ub, a bit at a time, its low 32 bits. First ua's top 16 bits: their quotient bits are above bit 31
     * and are dropped, only the remainder is kept. When ua >> 16 < ub, which the clamp makes so for every a but
     * INT_MIN, that remainder is ua >> 16 itself, and the assembly skips these 16 steps. */
    r = 0;
    for (i = 0; i < 16; ++i) {
        r = (r << 1) | ((ua >> (31 - i)) & 1);
        if (r >= ub)
            r -= ub;
    }
    /* Then ua's low 16 bits and 16 zeros, 32 quotient bits shifted into q as the dividend shifts out. */
    q = ua << 16;
    for (i = 0; i < 32; ++i) {
        r = (r << 1) | (q >> 31);
        q <<= 1;
        if (r >= ub) {
            r -= ub;
            q |= 1;
        }
    }
    return (a ^ b) < 0 ? (int32_t)(0u - q) : (int32_t)q;
}

void ColFullRef(uint8_t *dest, const uint8_t *src, const uint8_t *cmap, unsigned count, int32_t frac, int32_t step)
{
    while (count--) {
        *dest = cmap[src[(frac >> 16) & 127]];
        dest += 16;
        frac += step;
    }
}

void ColLowRef(uint8_t *dest, const uint8_t *src, const uint8_t *cmap, unsigned count, int32_t frac, int32_t step)
{
    while (count--) {
        dest[0] = dest[1] = cmap[src[(frac >> 16) & 127]];
        dest += 16;
        frac += step;
    }
}
