/* S1: the host's check of the C references against 64-bit arithmetic. cc -O2 -o hostcheck hostcheck.c fixref.c */
#include <stdio.h>
#include <stdlib.h>
#include "fixref.h"

static uint32_t rs = 2463534242u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }

static int32_t mul64(int32_t a, int32_t b) { return (int32_t)(uint32_t)(((int64_t)a * b) >> 16); }

static int32_t div64(int32_t a, int32_t b)
{
    int64_t aa = a < 0 ? -(int64_t)a : a, bb = b < 0 ? -(int64_t)b : b;
    int32_t t = (int32_t)(uint32_t)aa >> 14, ib = (int32_t)(uint32_t)bb; /* id's int abs() and >> */
    if (t >= ib)
        return (a ^ b) < 0 ? INT32_MIN : INT32_MAX;
    return (int32_t)(uint32_t)(((int64_t)a * 65536) / b);
}

/* linuxdoom's FixedDiv2, in double: -1 for its I_Error, where the quotient doesn't fit in 32 bits. */
static int id_double(int32_t a, int32_t b, int32_t *out)
{
    double c = ((double)a) / ((double)b) * 65536.0;
    if (c >= 2147483648.0 || c < -2147483648.0)
        return -1;
    *out = (int32_t)c;
    return 0;
}

static int32_t pick(void)
{
    static const int32_t edge[] = { 0, 1, -1, 2, -2, 65535, 65536, 65537, -65535, -65536, -65537, 0x7FFF, 0x8000,
                                    INT32_MAX, INT32_MIN, INT32_MIN + 1, 0x40000000, -0x40000000, 0x00010000 * 100 };
    switch (rnd() % 4) {
    case 0: return edge[rnd() % (sizeof edge / sizeof edge[0])];
    case 1: return (int32_t)rnd();
    case 2: return (int32_t)(rnd() % 0x40000u) - 0x20000;   /* within 17 bits: the fast paths */
    default: return (int32_t)rnd() >> (rnd() % 31);
    }
}

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 20000000L, i, bad = 0, examined = 0, errored = 0, doubled = 0, overflow = 0;
    for (i = 0; i < n; ++i) {
        int32_t a = pick(), b = pick();
        if (FixedMulRef(a, b) != mul64(a, b)) {
            if (bad++ < 5) printf("mul %d %d: %d, not %d\n", a, b, FixedMulRef(a, b), mul64(a, b));
        }
        examined++;
        if (a == INT32_MIN && b == 0) {
            errored++;   /* id's FixedDiv2: I_Error("FixedDiv: divide by zero"), no value to compare */
            continue;
        }
        if (FixedDivRef(a, b) != div64(a, b)) {
            if (bad++ < 5) printf("div %d %d: %d, not %d\n", a, b, FixedDivRef(a, b), div64(a, b));
        }
        examined++;
        {   /* past the clamp, linuxdoom's double gives the same, or calls I_Error */
            int32_t aa = a < 0 ? (int32_t)(0u - (uint32_t)a) : a, ab = b < 0 ? (int32_t)(0u - (uint32_t)b) : b, d;
            if ((aa >> 14) < ab) {
                if (id_double(a, b, &d) != 0) {
                    ++overflow;
                    if (a != INT32_MIN && bad++ < 5) printf("double %d %d: I_Error, not INT_MIN\n", a, b);
                } else if (d != FixedDivRef(a, b)) {
                    if (bad++ < 5) printf("double %d %d: %d, not %d\n", a, b, d, FixedDivRef(a, b));
                }
                ++doubled;
            }
        }
    }
    printf("hostcheck: %ld divisions past the clamp against linuxdoom's double, %ld its I_Error (a = INT_MIN)\n",
           doubled, overflow);
    if (doubled == 0) ++bad;
    printf("hostcheck: %ld checks, %ld mismatches (%ld FixedDiv(INT_MIN, 0), id's I_Error, left out)\n", examined, bad, errored);
    return bad != 0 || examined == 0;
}
