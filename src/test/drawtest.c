/* DOOMTEST's check of the renderer's column drawers (D6, #11) and span drawers (P3a, #73): src/oo2/draw.s's
 * R_DrawColumn, R_DrawColumnLow, R_DrawSpan and R_DrawSpanLow against id's C, r_draw.c's R_DrawColumnC,
 * R_DrawColumnLowC, R_DrawSpanC and R_DrawSpanLowC, on the card.
 *
 * Two screens of 320 x 200, each at a bank's start as DOOM's frames are (VSF_BANK), with a row table each. Each case
 * sets r_draw.c's dc_ globals and centery at random: columns of every height, from 0 to 199 and none (dc_yl past
 * dc_yh), steps of every size and sign, any texture middle, a random texture and colour map. The assembly draws on
 * one screen and the C on the other, from the same dc_ values; then the column's screen columns and one either side
 * are compared, top to bottom, and dc_x after each, which neither changes. Each case puts the view at its own
 * place on the screen (columnofs, the row table, each made once for every place), and some low-detail cases have
 * columnofs's two columns apart, which the assembly hands to the C. After each low-detail case, low detail's fuzz or
 * translated column (C) is checked against full detail's drawn at 2x and 2x + 1.
 *
 * The spans the same way: each case sets the ds_ globals at random, spans of every length at every place in the
 * view's width (low detail's half of it), on any row, steps of every size and sign, any starting fraction, a random
 * 64 x 64 flat and colour map. The flat is in the data bank, or ends where a bank of its own ends, case by case: a
 * flat never crosses a bank, by oocc's rule that no object does (findings §4), and id's C wraps within one.
 * Then the span's row is compared, whole, with the row above and the two below it (linuxdoom's low detail drew past
 * its span, findings §33), and the ds_ globals after (low detail doubles ds_x1 and ds_x2 in place, as id's). The span's first
 * pixel is checked against the flat and the colour map, so a case that drew nothing fails. After them all, the two
 * screens are compared whole, for a stray write anywhere.
 *
 * Then the range check's edges (#74), each drawer's: dc_x 319 and 320 (and -1), dc_yl 0 and -1, dc_yh 199 and 200,
 * dc_yh one less than dc_yl, and dc_yl and dc_yh with high words set; ds_y 199, 200 and 201 (and -1), ds_x2 319 and
 * 320, ds_x1 0 and -1, ds_x2 one less than ds_x1, and ds_x2 - ds_x1 past 16 bits. Each, the assembly and the C,
 * reaches I_Error (doomtest.c's, in its expected mode, which longjmps back) where id's RANGECHECK does, and not where
 * it doesn't; then the screens are compared whole, and a case that draws has its first pixel checked. ds_y 200, one
 * row past the screen, which id's check lets through, draws on row 200 of the screen's bank: the row tables have a
 * 201st entry for it. A bound made too tight, sending a call id draws to the C, draws the same and isn't caught
 * here: it costs only speed.
 *
 * Then, as a record, not a test: the time for full-height columns and full-width spans, the assembly against the
 * C. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
#include <os.h>
#include "doomdef.h"
#include "r_local.h"
#include "doomstat.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

void R_DrawColumnC (void);	/* r_draw.c's, id's */
void R_DrawColumnLowC (void);
void R_DrawSpanC (void);
void R_DrawSpanLowC (void);

extern jmp_buf*	ierror_expect;	/* doomtest.c's I_Error: set, it longjmps back and sets ierror_reached */
extern int	ierror_reached;

extern byte**	ylookup;	/* r_draw.c's */
extern int*	columnofs;

/* r_draw.c, linked for its column drawers, names these: never used or called here, but centery and colormaps */
int		centery;
lighttable_t*	colormaps;
extern int	viewheight;	/* r_draw.c's, for the fuzz column */
extern int	fuzzpos;
extern byte*	dc_translation;
GameMode_t	gamemode;
byte*		screens[5];
void* R_AllocZeroed (int32_t size) { (void)size; return NULL; }
void* Z_Malloc (int32_t size, int tag, void* ptr) { (void)size; (void)tag; (void)ptr; return NULL; }
void* W_CacheLumpName (char* name, int tag) { (void)name; (void)tag; return NULL; }
void V_DrawPatch (int x, int y, int scrn, patch_t* patch) { (void)x; (void)y; (void)scrn; (void)patch; }
void V_MarkRect (int x, int y, int width, int height) { (void)x; (void)y; (void)width; (void)height; }

#define NCASE	3000u
#define NTIME	200u
#define NSPAN	1000u		/* spans of each detail */
#define ROWS	200

static byte*	screen[2];
static byte*	rowsat[4][2][ROWS + 1];	/* the row tables for each offy and screen, made once (tables), and row 200
					   for ds_y 200, which id's span check lets through (#74) */
static int	colsat[8][SCREENWIDTH];	/* and columnofs for each offx */
static byte**	rows[2];		/* a case's: its offy's two */
static int*	cols;			/* and its offx's */
static byte	texture[256];
static byte	colormap[256];
static byte	fuzzmaps[7 * 256];	/* colormaps for the fuzz column, which uses map 6 */
static byte	translation[256];
static int	offx, offy;		/* the view's place on the screen, a case's own (columnofs, ylookup) */
static byte	flatdata[4096];
static byte*	flats[2];		/* in the data bank, and at the end of a bank of its own */

static uint32_t	seed = 20261222u;
static uint32_t rnd (void)
{
    seed = seed * 1103515245u + 12345u;
    return (seed >> 8) ^ (seed << 13);
}

static int32_t rnd32 (void)
{
    return (int32_t)((rnd () << 16) ^ rnd ());
}

/* A step: any 32 bits, or one in the sizes DOOM draws with (texels a row: a few thousandths to a few hundred) */
static int32_t step (void)
{
    int32_t	s;

    switch (rnd () & 3u)
    {
      case 0:	return rnd32 ();
      case 1:	s = (int32_t)(rnd () & 0xFFFFFu); break;
      case 2:	s = (int32_t)(rnd () & 0x3FFFFFFu); break;
      default:	s = (int32_t)(rnd () & 0x1FFFFu); break;
    }
    return (rnd () & 4u) ? -s : s;
}

/* columnofs and the row tables for a view at every offx and offy a case can take, as R_InitBuffer makes them: once,
   not for every case, whose drawing cost less than making them (#74) */
static void tables (void)
{
    int	o, k, y, x;

    for (o = 0; o < 4; ++o)
        for (k = 0; k < 2; ++k)
            for (y = 0; y <= ROWS; ++y)
                rowsat[o][k][y] = screen[k] + (unsigned long)(y + o) * SCREENWIDTH;
    for (o = 0; o < 8; ++o)
        for (x = 0; x < SCREENWIDTH; ++x)
            colsat[o][x] = o + x;
}

/* A case's place for the view, offx and offy, and its tables */
static void at (int x, int y)
{
    offx = x;
    offy = y;
    rows[0] = rowsat[y][0];
    rows[1] = rowsat[y][1];
    cols = colsat[x];
    columnofs = cols;
}

static void place (void)
{
    int	x = (int)(rnd () & 7u);

    at (x, (int)(rnd () & 3u));
}

/* The two screens the same from screen column from to to, on every row the view can reach */
static int same (int from, int to)
{
    int	y, c;

    for (y = 0; y < ROWS + 4; ++y)
        for (c = from + offx; c <= to + offx; ++c)
            if (c >= 0 && screen[0][(unsigned long)y * SCREENWIDTH + c] != screen[1][(unsigned long)y * SCREENWIDTH + c])
                return 0;
    return 1;
}

static void draw (int which, void (*f) (void), int32_t yl, int32_t yh, int x, int32_t iscale, int32_t mid,
                  int cy, int* xafter)
{
    ylookup = rows[which];
    dc_yl = yl;
    dc_yh = yh;
    dc_x = x;
    dc_iscale = iscale;
    dc_texturemid = mid;
    centery = cy;
    dc_source = texture;
    dc_colormap = colormap;
    f ();
    *xafter = dc_x;
}

/* A span's ds_ globals, before a call and after */
typedef struct
{
    int		y, x1, x2;
    fixed_t	xfrac, yfrac, xstep, ystep;
    byte*	source;
    byte*	colormap;
} span_t;

static void spanset (const span_t* s)
{
    ds_y = s->y;
    ds_x1 = s->x1;
    ds_x2 = s->x2;
    ds_xfrac = s->xfrac;
    ds_yfrac = s->yfrac;
    ds_xstep = s->xstep;
    ds_ystep = s->ystep;
    ds_source = s->source;
    ds_colormap = s->colormap;
}

static void spanget (span_t* s)
{
    s->y = ds_y;
    s->x1 = ds_x1;
    s->x2 = ds_x2;
    s->xfrac = ds_xfrac;
    s->yfrac = ds_yfrac;
    s->xstep = ds_xstep;
    s->ystep = ds_ystep;
    s->source = ds_source;
    s->colormap = ds_colormap;
}

static int spansame (const span_t* a, const span_t* b)
{
    return a->y == b->y && a->x1 == b->x1 && a->x2 == b->x2 && a->xfrac == b->xfrac && a->yfrac == b->yfrac
        && a->xstep == b->xstep && a->ystep == b->ystep && a->source == b->source && a->colormap == b->colormap;
}

static void span (int which, void (*f) (void), const span_t* s, span_t* after)
{
    ylookup = rows[which];
    spanset (s);
    f ();
    spanget (after);
}

/* The two screens the same on rows from to to of the bank, whole, as far as the bank goes */
static int samerows (long from, long to)
{
    unsigned long	i, end, n;

    if (from < 0)
        from = 0;
    end = (unsigned long)(to + 1) * SCREENWIDTH;
    if (end > 0x10000UL)
        end = 0x10000UL;
    for (i = (unsigned long)from * SCREENWIDTH; i < end; i += n)	/* memcmp's size_t is 16 bits */
    {
        n = end - i > 0x8000UL ? 0x8000UL : end - i;
        if (memcmp (screen[0] + i, screen[1] + i, (size_t)n) != 0)
            return 0;
    }
    return 1;
}

static unsigned long SpanTest (unsigned long* checks)
{
    unsigned long	failed = 0, i, at;
    void*		addr;
    unsigned		k;
    int			low, w, good;
    span_t		s, sa, sc, want;
    byte		first;

    if (mem_alloc (256u, MAF_BANK, 0, &addr) != 0)	/* one bank, 256 bytes a unit, freed below */
    {
        printf ("doomtest: FAIL no memory for the flat at a bank's end\n");
        return 1;
    }
    flats[0] = flatdata;
    flats[1] = (byte*)((unsigned long)addr + 0x10000UL - 4096UL);	/* a bank's last 4,096 bytes */
    for (i = 0; i < 2u * NSPAN; ++i)
    {
        low = (int)(i & 1u);
        w = low ? SCREENWIDTH / 2 : SCREENWIDTH;
        if ((i & 255u) == 0u)
            for (k = 0; k < 4096u; ++k)
            {
                flats[0][k] = (byte)rnd ();
                flats[1][k] = (byte)rnd ();
                if (k < 256u)
                    colormap[k] = (byte)rnd ();
            }
        s.x1 = (int)(rnd () % (unsigned)w);
        switch (rnd () & 7u)
        {
          case 0:	s.x2 = s.x1; break;			/* one step */
          case 1:	s.x2 = w - 1; break;			/* to the view's right edge */
          case 2:	s.x1 = 0; s.x2 = w - 1; break;		/* the view's width */
          default:	s.x2 = s.x1 + (int)(rnd () % (unsigned)(w - s.x1));
        }
        s.y = (int)(rnd () % ROWS);
        s.xfrac = rnd32 ();
        s.yfrac = rnd32 ();
        s.xstep = step ();
        s.ystep = step ();
        s.source = flats[(i >> 1) & 1u];
        s.colormap = colormap;
        place ();
        span (0, low ? R_DrawSpanLow : R_DrawSpan, &s, &sa);
        span (1, low ? R_DrawSpanLowC : R_DrawSpanC, &s, &sc);
        ++*checks;
        want = s;
        if (low)
        {
            want.x1 = 2 * s.x1;
            want.x2 = 2 * s.x2;
        }
        at = (unsigned long)(s.y + offy) * SCREENWIDTH + (unsigned long)(offx + want.x1);
        first = colormap[s.source[((s.yfrac >> 10) & (63 * 64)) + ((s.xfrac >> 16) & 63)]];
        good = spansame (&sa, &want) && spansame (&sc, &want)
            && samerows ((long)(s.y + offy) - 1, (long)(s.y + offy) + 3)
            && screen[1][at] == first && (!low || screen[1][at + 1] == first);
        if (!good && failed++ < 5)
            printf ("doomtest: R_DrawSpan%s(y %d, x %d to %d, x %ld step %ld, y %ld step %ld, flat %u) differs from "
                    "its C\n", low ? "Low" : "", s.y, s.x1, s.x2, (long)s.xfrac, (long)s.xstep, (long)s.yfrac,
                    (long)s.ystep, (unsigned)((i >> 1) & 1u));
    }
    ++*checks;
    if (!samerows (0, 204) && failed++ < 5)
        printf ("doomtest: the span drawers' screens differ, away from their spans\n");
    flats[1] = NULL;
    mem_free (addr);
    return failed;
}

/* The range check's edges (#74): each case's id is what id's RANGECHECK (r_draw.c) decides, read from it, not from
   draw.s: 1 where it calls I_Error. A column checks its count first, so one under a pixel returns before it. */
typedef struct
{
    int		a;	/* a column's dc_x; a span's ds_y */
    int32_t	b, c;	/* a column's dc_yl and dc_yh, 32 bits as the port's; a span's ds_x1 and ds_x2 */
    int		id;
} edge_t;

static const edge_t cedge[] =
{
    { 319, 0, 199, 0 }, { 320, 10, 20, 1 }, { -1, 10, 20, 1 },
    { 100, 0, 50, 0 }, { 100, -1, 50, 1 }, { 100, 150, 199, 0 }, { 100, 150, 200, 1 },
    { 100, 50, 49, 0 },				/* dc_yh one less than dc_yl: draws nothing */
    { 100, -1, -2, 0 }, { 320, 5, 4, 0 },	/* and returns before the check */
    { 100, 0, 65586L, 1 }, { 100, 0, 40000L, 1 }, { 100, 65546L, 65556L, 1 },	/* high words: dc_yh >= 200 */
    { 100, 100000L, 150, 0 },			/* a count under 0 in its high word: returns */
};
/* ds_y 200 is id's own edge, one row past the screen, which its (unsigned)ds_y > SCREENHEIGHT lets through */
static const edge_t sedge[] =
{
    { 199, 10, 100, 0 }, { 200, 10, 100, 0 }, { 201, 10, 100, 1 }, { -1, 10, 100, 1 },
    { 100, 0, 319, 0 }, { 100, 0, 320, 1 }, { 100, 0, 50, 0 }, { 100, -1, 50, 1 }, { 100, 50, 49, 1 },
    { 100, 0, 32767, 1 },
    /* ds_x2 - ds_x1 past 16 bits, both ways: each is refused by another of id's tests (ds_x1 < 0, ds_x2 >= 320)
       whatever the subtraction gives, so neither shows draw.s's overflow correction */
    { 100, -32767 - 1, 32767, 1 }, { 100, 32767, -32767 - 1, 1 },
};

static jmp_buf	back;

/* f called in I_Error's expected mode: 1 if it reached I_Error */
static int reaches (void (*f) (void))
{
    ierror_reached = 0;
    ierror_expect = &back;
    if (setjmp (back) == 0)
        f ();
    ierror_expect = NULL;
    return ierror_reached;
}

/* One edge on screen which, in I_Error's expected mode: 1 if it reached I_Error */
static int edge (int which, void (*f) (void), const edge_t* e, int span)
{
    span_t	s;

    ylookup = rows[which];
    if (span)
    {
        s.y = e->a;
        s.x1 = (int)e->b;
        s.x2 = (int)e->c;
        s.xfrac = s.yfrac = 0;
        s.xstep = 0x10000L;
        s.ystep = 0x4000L;
        s.source = flats[0];
        s.colormap = colormap;
        spanset (&s);
    }
    else
    {
        dc_x = e->a;
        dc_yl = e->b;
        dc_yh = e->c;
        dc_iscale = 0x10000L;
        dc_texturemid = 5L << 16;
        centery = e->b;
        dc_source = texture;
        dc_colormap = colormap;
    }
    return reaches (f);
}

/* Each edge both ways, from the view at 0, 0: each reaches I_Error as id's check says, the screens are the same
   whole, and one that draws has its first pixel, set to another colour first, as the texel and colour map give.
   The low-detail column at dc_x 319, which id's check lets through (it tests the full width), reads columnofs[638]
   and [639], past its 320, as id's C does: colsat is one array, row after row, in one bank, so with the view at
   offx 0 these are colsat[1][318] and [319], 319 and 320, and it draws at the screen's columns 319 and 320, inside
   the screen. The low-detail span at ds_x2 319 reads columnofs[0] only, and runs on by its count, 640 bytes, into
   row 101. */
static unsigned long EdgeTest (unsigned long* checks)
{
    static void		(*const f[4][2]) (void) =
    {
        { R_DrawColumn, R_DrawColumnC }, { R_DrawColumnLow, R_DrawColumnLowC },
        { R_DrawSpan, R_DrawSpanC }, { R_DrawSpanLow, R_DrawSpanLowC },
    };
    static const char*	name[4] = { "R_DrawColumn", "R_DrawColumnLow", "R_DrawSpan", "R_DrawSpanLow" };
    unsigned long	failed = 0;
    unsigned		i, n, k;
    int			span, got[2], draws, okscreens, okpixel;
    long		row;
    const edge_t*	e;
    byte		want;
    unsigned long	px;

    at (0, 0);
    for (k = 0; k < 4u; ++k)
    {
        span = (int)(k >> 1);
        n = span ? sizeof sedge / sizeof sedge[0] : sizeof cedge / sizeof cedge[0];
        for (i = 0; i < n; ++i)
        {
            e = span ? &sedge[i] : &cedge[i];
            row = span ? (long)e->a : (long)e->b;
            draws = !e->id && (span || e->b <= e->c);
            want = span ? colormap[flats[0][0]] : colormap[texture[5]];	/* the fractions at 0; the middle 5.0 */
            px = draws ? (unsigned long)row * SCREENWIDTH
                         + (unsigned long)cols[((k & 1u) + 1) * (span ? (int)e->b : e->a)] : 0;
            if (draws)
                screen[0][px] = screen[1][px] = (byte)~want;
            got[0] = edge (0, f[k][0], e, span);
            got[1] = edge (1, f[k][1], e, span);
            ++*checks;
            okscreens = samerows (0, 204);
            okpixel = !draws || screen[0][px] == want;
            if (got[0] == e->id && got[1] == e->id && okscreens && okpixel)
                continue;
            if (failed++ >= 5)
                continue;
            if (got[0] != e->id || got[1] != e->id)
                printf ("doomtest: %s at the edge (%d, %ld, %ld): I_Error %s, its C %s; id's check: %s\n", name[k],
                        e->a, (long)e->b, (long)e->c, got[0] ? "reached" : "not", got[1] ? "reached" : "not",
                        e->id ? "reached" : "not");
            else
                printf ("doomtest: %s at the edge (%d, %ld, %ld): %s\n", name[k], e->a, (long)e->b, (long)e->c,
                        okscreens ? "its first pixel isn't the texel's" : "the two screens differ");
        }
    }
    return failed;
}

unsigned long DrawTest (unsigned long* checks)
{
    unsigned long	failed = 0, t0, ta, tc;
    void*		addr;
    unsigned		i, k;
    int			x, c, low, xa, xc;
    int32_t		yl, yh, iscale, mid;

    if (mem_alloc (512u, MAF_CROSS | MAF_BANK, 0, &addr) != 0)	/* two banks, 256 bytes a unit */
    {
        printf ("doomtest: FAIL no memory for the screens\n");
        return 1;
    }
    screen[0] = (byte*)addr;
    screen[1] = (byte*)((unsigned long)addr + 0x10000UL);
    for (k = 0; k < 2u; ++k)
        for (i = 0; i < 0x8000u; ++i)
        {
            screen[k][i] = 0;
            screen[k][i + 0x8000u] = 0;
        }
    tables ();
    for (i = 0; i < 256u; ++i)
    {
        texture[i] = (byte)rnd ();
        colormap[i] = (byte)rnd ();
        translation[i] = (byte)rnd ();
    }
    for (i = 0; i < 7u * 256u; ++i)
        fuzzmaps[i] = (byte)rnd ();
    colormaps = fuzzmaps;
    dc_translation = translation;
    viewheight = ROWS;

    for (i = 0; i < NCASE; ++i)
    {
        low = (int)(i & 1u);
        x = (int)(rnd () % (low ? SCREENWIDTH / 2 : SCREENWIDTH));
        yl = (int32_t)(rnd () % ROWS);
        yh = (rnd () & 7u) ? yl + (int32_t)(rnd () % (unsigned)(ROWS - yl)) : yl - 1 - (int32_t)(rnd () & 3u);
        if (!(rnd () & 15u))
            yh = ROWS - 1;
        iscale = step ();
        mid = rnd32 ();
        c = (int)(rnd () % 101u);
        place ();
        if (low && !(rnd () & 15u) && x < SCREENWIDTH / 2 - 1)
            cols[2 * x + 1] = offx + 2 * x + 2;	/* apart: the assembly hands it to the C */
        if ((i & 255u) == 0u)
            for (k = 0; k < 256u; ++k)
            {
                texture[k] = (byte)rnd ();
                colormap[k] = (byte)rnd ();
            }
        draw (0, low ? R_DrawColumnLow : R_DrawColumn, yl, yh, x, iscale, mid, c, &xa);
        draw (1, low ? R_DrawColumnLowC : R_DrawColumnC, yl, yh, x, iscale, mid, c, &xc);
        ++*checks;
        k = 0;
        if (xa != x || xc != x)     /* dc_x as it was: sprites loop on it, a call per post (r_draw.c) */
            k = 1;
        if (!same ((low ? 2 * x : x) - 1, (low ? 2 * x + 2 : x + 1) + (low && cols[2 * x + 1] != offx + 2 * x + 1)))
            k = 1;
        if (k && failed++ < 5)
            printf ("doomtest: R_DrawColumn%s(x %d, %ld to %ld, step %ld, mid %ld, centery %d) differs from its C\n",
                    low ? "Low" : "", x, (long)yl, (long)yh, (long)iscale, (long)mid, (int)centery);
        if (low)
        {
            /* Low detail's fuzz and translated columns (C, r_draw.c): each as full detail's drawn at 2x and 2x + 1,
               the fuzz from the same place in its table */
            int	p = (int)(rnd () % 50u), fuzz = (int)(i >> 1 & 1u);

            cols[2 * x + 1] = offx + 2 * x + 1;
            if (!fuzz)		/* the translated column doesn't mask its texel: steps under half a texel from 64 */
            {			/* stay within the texture's 256 */
                iscale = (int32_t)(rnd () & 0x7FFFu);
                mid = (64L << 16) | (int32_t)(rnd () & 0xFFFFu);
            }
            fuzzpos = p;
            draw (0, fuzz ? R_DrawFuzzColumnLow : R_DrawTranslatedColumnLow, yl, yh, x, iscale, mid, c, &xa);
            fuzzpos = p;
            draw (1, fuzz ? R_DrawFuzzColumn : R_DrawTranslatedColumn, yl, yh, 2 * x, iscale, mid, c, &xc);
            fuzzpos = p;
            draw (1, fuzz ? R_DrawFuzzColumn : R_DrawTranslatedColumn, yl, yh, 2 * x + 1, iscale, mid, c, &xc);
            ++*checks;
            if ((xa != x || !same (2 * x - 1, 2 * x + 2)) && failed++ < 5)
                printf ("doomtest: R_Draw%sColumnLow(x %d, %ld to %ld) differs from full detail's at 2x and 2x + 1\n",
                        fuzz ? "Fuzz" : "Translated", x, (long)yl, (long)yh);
        }
    }

    failed += SpanTest (checks);
    failed += EdgeTest (checks);

    at (0, 0);
    for (k = 0; k < 2u; ++k)
    {
        void	(*f[2]) (void);

        f[0] = k ? R_DrawColumnLow : R_DrawColumn;
        f[1] = k ? R_DrawColumnLowC : R_DrawColumnC;
        for (c = 0; c < 2; ++c)
        {
            t0 = tm_ms ();
            for (i = 0; i < NTIME; ++i)
                draw (c, f[c], 0, ROWS - 1, (int)(i % (k ? SCREENWIDTH / 2 : SCREENWIDTH)), 0x9000L, 0x640000L, 100, &xa);
            if (c)
                tc = tm_ms () - t0;
            else
                ta = tm_ms () - t0;
        }
        printf ("doomtest: R_DrawColumn%s, %lu ms; its C, %lu ms (%u columns of 200 each)\n", k ? "Low" : "", ta, tc,
                NTIME);
    }
    for (k = 0; k < 2u; ++k)
    {
        void	(*f[2]) (void);
        span_t	s, after;

        f[0] = k ? R_DrawSpanLow : R_DrawSpan;
        f[1] = k ? R_DrawSpanLowC : R_DrawSpanC;
        s.x1 = 0;
        s.x2 = k ? SCREENWIDTH / 2 - 1 : SCREENWIDTH - 1;
        s.xfrac = 0x123456L;
        s.yfrac = -0x345678L;
        s.xstep = 0x9000L;
        s.ystep = -0x4800L;
        s.source = flats[0];
        s.colormap = colormap;
        for (c = 0; c < 2; ++c)
        {
            t0 = tm_ms ();
            for (i = 0; i < NTIME; ++i)
            {
                s.y = (int)(i % (ROWS - 2));
                span (c, f[c], &s, &after);
            }
            if (c)
                tc = tm_ms () - t0;
            else
                ta = tm_ms () - t0;
        }
        printf ("doomtest: R_DrawSpan%s, %lu ms; its C, %lu ms (%u spans of %d each)\n", k ? "Low" : "", ta, tc,
                NTIME, s.x2 + 1);
    }
    return failed;
}
