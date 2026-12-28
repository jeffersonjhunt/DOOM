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
 * P_DivlineSide is checked against id's C (p_sight.c's, P_DivlineSideC): edge points against lines of each kind (dx 0,
 * dy 0, both, neither), random lines and points, points on a line by construction, and products at their extremes.
 *
 * FixedMul's reference is m_fixed.c's C, FixedMulC; FixedDiv's is FixedDivC. FixedDiv is also checked at its clamp's
 * boundary, |a| >> 14 against |b| and one either side, with and without bit 30 of |b|'s range. The pairs where the C
 * calls I_Error are left out (divides): INT_MIN by any b from -65536 to 65535, where the assembly gives the quotient's
 * low 32 bits; DOOM never divides INT_MIN in play (spikes/s1/README.md).
 *
 * And the card's input driver, src/oo2/i_input.c, fed scripted events (src/test/inputtest.c, D7), and the renderer's
 * column drawers, src/oo2/draw.s, against id's C (src/test/drawtest.c, D6), and its span drawers (P3a), and at their
 * range check's edges, each reaching id's I_Error or not as id's RANGECHECK decides (#74). */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <setjmp.h>
#include <stdint.h>
#include <os.h>
#include "m_fixed.h"
#include "p_local.h"
#include "r_state.h"
#include "fxtab.h"

fixed_t FixedMulC (fixed_t a, fixed_t b);
fixed_t FixedDivC (fixed_t a, fixed_t b);
int P_DivlineSide (fixed_t x, fixed_t y, divline_t* node);	/* src/oo2/sight.s */
int P_DivlineSideC (fixed_t x, fixed_t y, divline_t* node);	/* p_sight.c's, id's */
unsigned long InputTest (unsigned long* checks);	/* src/test/inputtest.c */
unsigned long DrawTest (unsigned long* checks);	/* src/test/drawtest.c */

/* p_sight.c, linked for P_DivlineSideC, names the level's data: never used here */
seg_t*		segs;
int		numsectors;
sector_t*	sectors;
int		numsubsectors;
subsector_t*	subsectors;
int		numnodes;
node_t*		nodes;
byte*		rejectmatrix;
int32_t		validcount;

#define NRANDOM	10000u
#define NTIME	2000u
#define INTMIN	(-0x7FFFFFFFL - 1)

/* m_fixed.c's FixedDiv2 calls I_Error where a quotient doesn't fit: a check that reaches it fails. Unless a case
   expects it may (drawtest.c's edges, the drawers' hand-off to id's range check, #74): with ierror_expect set,
   I_Error records that it was reached and longjmps back to the case, once. */
jmp_buf*	ierror_expect;
int		ierror_reached;

void I_Error (char* error, ...)
{
    va_list	ap;
    jmp_buf*	back = ierror_expect;

    if (back)
    {
        ierror_expect = NULL;
        ierror_reached = 1;
        longjmp (*back, 1);
    }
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

/* P_DivlineSide against id's C for one point and line */
static void side (fixed_t x, fixed_t y, fixed_t nx, fixed_t ny, fixed_t ndx, fixed_t ndy)
{
    divline_t	d;
    int		got, want;

    d.x = nx;
    d.y = ny;
    d.dx = ndx;
    d.dy = ndy;
    got = P_DivlineSide (x, y, &d);
    want = P_DivlineSideC (x, y, &d);
    ++checks;
    if (got == want)
        return;
    if (failed++ < 5)
        printf ("doomtest: P_DivlineSide(%ld, %ld, {%ld, %ld, %ld, %ld}) is %d, not %d\n", (long)x, (long)y, (long)nx,
                (long)ny, (long)ndx, (long)ndy, got, want);
}

static void check_side (void)
{
    static const int32_t	shape[][4] = {	/* lines: x, y, dx, dy */
        { 0, 0, 0, 0 }, { 0, 0, 0, 65536L }, { 0, 0, 65536L, 0 }, { 0, 0, 65536L, 65536L },
        { 1, -1, 0, -65536L }, { -1, 1, -65536L, 0 }, { 0x10000L, 0x20000L, 0x7FFFFFFFL, INTMIN },
        { INTMIN, 0x7FFFFFFFL, INTMIN, 0x7FFFFFFFL }, { 12345678L, -87654321L, -3000000L, 5000000L } };
    unsigned	i, j, k;

    for (k = 0; k < sizeof shape / sizeof shape[0]; ++k)
        for (i = 0; i < NEDGE; ++i)
            for (j = 0; j < NEDGE; ++j)
                side (edge[i], edge[j], shape[k][0], shape[k][1], shape[k][2], shape[k][3]);
    for (i = 0; i < NRANDOM; ++i)
    {
        int32_t	nx = pick (), ny = pick (), ndx = pick (), ndy = pick (), x = pick (), y = pick ();

        switch ((unsigned)(rnd () & 7))
        {
        case 0: ndx = 0; break;
        case 1: ndy = 0; break;
        case 2: x = nx; break;
        case 3: x = ny; break;	/* id's: with dy 0 it compares x with node->y */
        case 4: y = ny; break;
        }
        side (x, y, nx, ny, ndx, ndy);
    }
    for (i = 0; i < NRANDOM / 10u; ++i)	/* on the line: left == right */
    {
        int32_t	nx = pick (), ny = pick (), m = (int32_t)(rnd () % 7u) - 3;
        int32_t	ndx = (int32_t)(rnd () & 0xFFFFFFL) - 0x800000L, ndy = (int32_t)(rnd () & 0xFFFFFFL) - 0x800000L;

        side (nx + (ndx >> 16) * m * 65536L + (int32_t)(rnd () & 0xFFFFu),
              ny + (ndy >> 16) * m * 65536L + (int32_t)(rnd () & 0xFFFFu), nx, ny, ndx, ndy);
    }
    side (INTMIN, INTMIN, 0, 0, 0x7FFFFFFFL, INTMIN);		/* left 2^30, right -(2^30 - 2^15): the least right - left */
    side (0, INTMIN, 0, 0, INTMIN, 1L << 16);			/* right 2^30 */
    side (INTMIN, INTMIN, 0, 0, INTMIN, INTMIN);			/* both 2^30: on */
    side (0x7FFFFFFFL, INTMIN, 0, 0, INTMIN, INTMIN);		/* left -2^30 + 2^15, right 2^30 */
}

/* 64 random lines with neither dx nor dy 0, and points: the same for P_DivlineSide and its C */
static divline_t	sd[64];
static int32_t		spx[64], spy[64];

static void testlines (void)
{
    unsigned	i;
    divline_t*	d = sd;
    int32_t*	px = spx;
    int32_t*	py = spy;

    for (i = 0; i < 64u; ++i)
    {
        d[i].x = pick ();
        d[i].y = pick ();
        do
            d[i].dx = pick ();
        while (!d[i].dx);
        do
            d[i].dy = pick ();
        while (!d[i].dy);
        px[i] = pick ();
        py[i] = pick ();
    }
}

/* ms for NTIME calls of P_DivlineSide or its C, on testlines () */
static unsigned long timeside (int (*f) (fixed_t, fixed_t, divline_t*))
{
    unsigned long	t0;
    unsigned		i;
    volatile int	sink;

    t0 = tm_ms ();
    for (i = 0; i < NTIME; ++i)
        sink = f (spx[i & 63u], spy[i & 63u], &sd[i & 63u]);
    (void)sink;
    return tm_ms () - t0;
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
    check_side ();
    pairs (0);
    printf ("doomtest: FixedMul, %lu ms; its C, %lu ms (%u calls each)\n", timeit (FixedMul), timeit (FixedMulC), NTIME);
    printf ("doomtest: FixedDiv, %lu ms; its C, %lu ms\n", timeit (FixedDiv), timeit (FixedDivC));
    pairs (1);
    printf ("doomtest: FixedDiv, none clamped, %lu ms; its C, %lu ms\n", timeit (FixedDiv), timeit (FixedDivC));
    testlines ();
    printf ("doomtest: P_DivlineSide, %lu ms; its C, %lu ms\n", timeside (P_DivlineSide), timeside (P_DivlineSideC));
    failed += InputTest (&checks);
    failed += DrawTest (&checks);
    if (failed)
    {
        printf ("doomtest: FAIL %lu of %lu\n", failed, checks);
        return 1;
    }
    printf ("doomtest: PASS %lu checks\n", checks);
    return 0;
}
