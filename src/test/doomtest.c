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
 * FixedMul's reference is m_fixed.c's C, FixedMulC; FixedDiv's is FixedDivC. FixedDiv is also checked at its clamp's
 * boundary, |a| >> 14 against |b| and one either side, with and without bit 30 of |b|'s range. The pairs where the C
 * calls I_Error are left out (divides): INT_MIN by any b from -65536 to 65535, where the assembly gives the quotient's
 * low 32 bits; DOOM never divides INT_MIN in play (spikes/s1/README.md). */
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

/* FixedDivC calls I_Error here, as linuxdoom does: a quotient of INT_MIN that doesn't fit 32 bits */
static int divides (int32_t a, int32_t b)
{
    return a != INTMIN || b < -65536L || b >= 65536L;
}

static void both (int32_t a, int32_t b)
{
    check ("FixedMul", a, b, FixedMul (a, b), FixedMulC (a, b));
    if (divides (a, b))
        check ("FixedDiv", a, b, FixedDiv (a, b), FixedDivC (a, b));
}

/* FixedDiv's clamp, (|a| >> 14) >= |b|: b at the boundary and one either side, both signs */
static void boundary (int32_t a)
{
    int32_t	m = (a < 0 ? -a : a) >> 14;
    int		d;

    if (a == INTMIN)
        return;
    for (d = -1; d <= 1; ++d)
    {
        both (a, m + d);
        both (a, -(m + d));
    }
}

/* The same 64 pairs for every routine timed (no INT_MIN dividend: FixedDivC's I_Error). With noclamp, every pair
 * divides in full: |b| > |a| >> 14, so FixedDiv runs its 32-step loop, not the clamp's early return. */
static int32_t	as[64], bs[64];

static void pairs (int noclamp)
{
    unsigned	i;

    for (i = 0; i < 64u; ++i)
    {
        do
        {
            as[i] = pick ();
            bs[i] = pick ();
        } while (as[i] == INTMIN
                 || (noclamp && (bs[i] == INTMIN || ((as[i] < 0 ? -as[i] : as[i]) >> 14) >= (bs[i] < 0 ? -bs[i] : bs[i]))));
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
    for (i = 0; i < NEDGE; ++i)
        boundary (edge[i]);
    for (i = 0; i < NRANDOM / 10u; ++i)
    {
        int32_t	a = pick ();

        boundary (a);
        boundary (a | 0x40000000L);	/* |b| from 65536: the compare of |b|'s low word */
    }
    pairs (0);
    printf ("doomtest: FixedMul, %lu ms; its C, %lu ms (%u calls each)\n", timeit (FixedMul), timeit (FixedMulC), NTIME);
    printf ("doomtest: FixedDiv, %lu ms; its C, %lu ms\n", timeit (FixedDiv), timeit (FixedDivC));
    pairs (1);
    printf ("doomtest: FixedDiv, none clamped, %lu ms; its C, %lu ms\n", timeit (FixedDiv), timeit (FixedDivC));
    if (failed)
    {
        printf ("doomtest: FAIL %lu of %lu\n", failed, checks);
        return 1;
    }
    printf ("doomtest: PASS %lu checks\n", checks);
    return 0;
}
