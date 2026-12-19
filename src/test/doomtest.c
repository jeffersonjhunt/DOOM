/* DOOMTEST: the port's assembly against its C references, on the OO-2 (D3).
 *
 *     DOOMTEST          from GAMES:, beside DOOM.APP, whose FXTAB.BIN it reads
 *
 * Each routine in src/oo2/*.s keeps a C reference (CLAUDE.md). This compares them on every pair of edge values, then
 * on 10,000 pseudo-random pairs each, drawn as spike S1 drew them: edges, any 32 bits, values within 17 bits (where
 * FixedMul skips products) and values shifted down to any size. It prints the first few mismatches, then
 *     doomtest: PASS N checks          or          doomtest: FAIL M of N
 * and, as a record, not a test, each routine's time against its reference's.
 *
 * FixedMul's reference is m_fixed.c's C, FixedMulC; FixedDiv's is FixedDivC. FixedDiv of INT_MIN is left out: there
 * the C calls I_Error, as linuxdoom does, and the assembly gives the quotient's low 32 bits; DOOM never divides INT_MIN
 * in play (spikes/s1/README.md). */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdint.h>
#include <os.h>
#include "m_fixed.h"
#include "fxtab.h"

fixed_t FixedMulC (fixed_t a, fixed_t b);
fixed_t FixedDivC (fixed_t a, fixed_t b);

#define NRANDOM	10000u
#define NTIME	2000u
#define INTMIN	(-0x7FFFFFFFL - 1)

/* m_fixed.c's FixedDiv2 calls I_Error where a quotient doesn't fit: a check that reaches it fails */
void I_Error (char* error, ...)
{
    va_list	ap;

    printf ("doomtest: FAIL I_Error: ");
    va_start (ap, error);
    vprintf (error, ap);
    va_end (ap);
    printf ("\n");
    exit (1);
}

static const int32_t edge[] = { 0, 1, -1, 2, -2, 65535L, 65536L, 65537L, -65535L, -65536L, -65537L, 0x7FFFL, 0x8000L,
                                0x7FFFFFFFL, INTMIN, -0x7FFFFFFFL, 0x40000000L, -0x40000000L, 6553600L, 0x3FFFL,
                                0x4000L, 0xFFFFFFL, -0xFFFFFFL, 0x10000000L };
#define NEDGE	(sizeof edge / sizeof edge[0])

static uint32_t seed = 12345u;
static uint32_t rnd (void)
{
    seed = seed * 1103515245UL + 12345UL;
    return (seed >> 16) | (seed << 16);
}

static int32_t pick (void)
{
    switch ((unsigned)(rnd () & 3))
    {
    case 0: return edge[(unsigned)(rnd () % NEDGE)];
    case 1: return (int32_t)rnd ();
    case 2: return (int32_t)(rnd () % 0x40000UL) - 0x20000L;	/* within 17 bits: the skipped products */
    default: return (int32_t)rnd () >> (unsigned)(rnd () % 31);
    }
}

static unsigned long checks, failed;

static void check (const char* what, int32_t a, int32_t b, int32_t got, int32_t want)
{
    ++checks;
    if (got == want)
        return;
    if (failed++ < 5)
        printf ("doomtest: %s(%ld, %ld) is %ld, not %ld\n", what, (long)a, (long)b, (long)got, (long)want);
}

static void both (int32_t a, int32_t b)
{
    check ("FixedMul", a, b, FixedMul (a, b), FixedMulC (a, b));
    if (a != INTMIN)
        check ("FixedDiv", a, b, FixedDiv (a, b), FixedDivC (a, b));
}

/* The same 64 pairs for every routine timed (no INT_MIN dividend: FixedDivC's I_Error) */
static int32_t	as[64], bs[64];

static void pairs (void)
{
    unsigned	i;

    for (i = 0; i < 64u; ++i)
    {
        as[i] = pick ();
        if (as[i] == INTMIN)
            as[i] = 1;
        bs[i] = pick ();
    }
}

/* ms for NTIME calls of f: a record of speed, not a test */
static unsigned long timeit (fixed_t (*f) (fixed_t, fixed_t))
{
    unsigned long	t0;
    unsigned		i;
    volatile int32_t	sink;

    t0 = tm_ms ();
    for (i = 0; i < NTIME; ++i)
        sink = f (as[i & 63u], bs[i & 63u]);
    (void)sink;
    return tm_ms () - t0;
}

int main (void)
{
    char	why[OO_WHY];
    unsigned	i, j;

    if (OO_FixedLoad ("DOOM.APP/FXTAB.BIN", why) != NULL)
    {
        printf ("doomtest: FAIL %s\n", why);
        return 1;
    }
    for (i = 0; i < NEDGE; ++i)
        for (j = 0; j < NEDGE; ++j)
            both (edge[i], edge[j]);
    for (i = 0; i < NRANDOM; ++i)
        both (pick (), pick ());
    pairs ();
    printf ("doomtest: FixedMul, %lu ms; its C, %lu ms (%u calls each)\n", timeit (FixedMul), timeit (FixedMulC), NTIME);
    printf ("doomtest: FixedDiv, %lu ms; its C, %lu ms\n", timeit (FixedDiv), timeit (FixedDivC));
    if (failed)
    {
        printf ("doomtest: FAIL %lu of %lu\n", failed, checks);
        return 1;
    }
    printf ("doomtest: PASS %lu checks\n", checks);
    return 0;
}
