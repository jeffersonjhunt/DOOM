/* DOOMTEST's check of the renderer's column drawers (D6, #11): src/oo2/draw.s's R_DrawColumn and R_DrawColumnLow
 * against id's C, r_draw.c's R_DrawColumnC and R_DrawColumnLowC, on the card.
 *
 * Two screens of 320 x 200, each at a bank's start as DOOM's frames are (VSF_BANK), with a row table each. Each case
 * sets r_draw.c's dc_ globals and centery at random: columns of every height, from 0 to 199 and none (dc_yl past
 * dc_yh), steps of every size and sign, any texture middle, a random texture and colour map. The assembly draws on
 * one screen and the C on the other, from the same dc_ values; then the column's screen columns and one either side
 * are compared, top to bottom, and dc_x after each, which neither changes. Some low-detail cases have
 * columnofs's two columns apart, which the assembly hands to the C.
 *
 * Then, as a record, not a test: the time for full-height columns, the assembly against the C. */
#include <stdio.h>
#include <stdint.h>
#include <os.h>
#include "doomdef.h"
#include "r_local.h"
#include "doomstat.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

void R_DrawColumnC (void);	/* r_draw.c's, id's */
void R_DrawColumnLowC (void);

extern byte**	ylookup;	/* r_draw.c's */
extern int*	columnofs;

/* r_draw.c, linked for its column drawers, names these: never used or called here, but centery */
int		centery;
lighttable_t*	colormaps;
GameMode_t	gamemode;
byte*		screens[5];
void* R_AllocZeroed (int32_t size) { (void)size; return NULL; }
void* Z_Malloc (int32_t size, int tag, void* ptr) { (void)size; (void)tag; (void)ptr; return NULL; }
void* W_CacheLumpName (char* name, int tag) { (void)name; (void)tag; return NULL; }
void V_DrawPatch (int x, int y, int scrn, patch_t* patch) { (void)x; (void)y; (void)scrn; (void)patch; }
void V_MarkRect (int x, int y, int width, int height) { (void)x; (void)y; (void)width; (void)height; }

#define NCASE	3000u
#define NTIME	200u
#define ROWS	200

static byte*	screen[2];
static byte*	rows[2][ROWS];
static int	cols[SCREENWIDTH];
static byte	texture[256];
static byte	colormap[256];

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

unsigned long DrawTest (unsigned long* checks)
{
    unsigned long	failed = 0, t0, ta, tc;
    void*		addr;
    unsigned		i, k;
    int			y, x, c, low, xa, xc;
    int32_t		yl, yh, iscale, mid;

    if (mem_alloc (512u, MAF_CROSS | MAF_BANK, 0, &addr) != 0)	/* two banks, 256 bytes a unit */
    {
        printf ("doomtest: FAIL no memory for the screens\n");
        return 1;
    }
    screen[0] = (byte*)addr;
    screen[1] = (byte*)((unsigned long)addr + 0x10000UL);
    for (k = 0; k < 2u; ++k)
        for (y = 0; y < ROWS; ++y)
        {
            rows[k][y] = screen[k] + (unsigned long)y * SCREENWIDTH;
            for (x = 0; x < SCREENWIDTH; ++x)
                rows[k][y][x] = 0;
        }
    for (x = 0; x < SCREENWIDTH; ++x)
        cols[x] = x;
    columnofs = cols;
    for (i = 0; i < 256u; ++i)
    {
        texture[i] = (byte)rnd ();
        colormap[i] = (byte)rnd ();
    }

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
        if (low && !(rnd () & 15u) && x < SCREENWIDTH / 2 - 1)
            cols[2 * x + 1] = 2 * x + 2;	/* apart: the assembly hands it to the C */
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
        {
            int	from = (low ? 2 * x : x) - 1, to = (low ? 2 * x + 2 : x + 1) + (cols[2 * x + 1] != 2 * x + 1);

            for (y = 0; y < ROWS && !k; ++y)
                for (c = from; c <= to; ++c)
                    if (c >= 0 && c < SCREENWIDTH && rows[0][y][c] != rows[1][y][c])
                    {
                        k = 1;
                        break;
                    }
        }
        if (k && failed++ < 5)
            printf ("doomtest: R_DrawColumn%s(x %d, %ld to %ld, step %ld, mid %ld, centery %d) differs from its C\n",
                    low ? "Low" : "", x, (long)yl, (long)yh, (long)iscale, (long)mid, (int)centery);
        if (low)
            cols[2 * x + 1] = 2 * x + 1;
    }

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
    return failed;
}
