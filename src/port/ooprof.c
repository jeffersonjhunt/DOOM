/* One Off Doom: the profile build's counting (P1, #17): the time of each frame by the parts of docs/requirements.md's
 * table. Built only by make PROFILE=1 (OO_PROFILE); src/port/ooprof.h says where the parts start and end.
 *
 * The clock is OODOS's TM_MS on the card: the north bridge's timebase, in milliseconds, read through the kernel's
 * mirror (its tick, TM_TICKS, is 10 ms). On the host it is the monotonic clock in microseconds. At every point that
 * enters or leaves a part, the time since the last point is added to the part that was running, so every tick of
 * the clock is counted once, in one part. A part's figure is then how many of the clock's ticks fell in it: exact
 * in sum, and for each part as good as sampling the program 1,000 times a second, which over a scene's thousands of
 * frames is close (docs/profile.md, "The method").
 *
 * Options:
 *   -ooprof N [S]	print a line every N frames (35 if not given), from the S-th frame of a level on (2 if not
 *			given: the first frame of a level is its load and its wipe). Without -ooprof DOOM counts and
 *			prints nothing.
 *
 * It prints, once:
 *     ooprof start hz H every N skip S cal C T
 * H the clock's ticks a second; T the ticks C entries and exits of a part took, a pair each, measured at the start:
 * what one costs, for the overhead. Then every N frames, and at the end for the frames left:
 *     ooprof frames F tics K time T other .. logic .. bsp .. wall .. planes .. sprites .. fillwall .. fillplane ..
 *         fillsprite .. 2d .. flip .. test .. probes P pixwall .. pixplane .. pixsprite .. nsprites .. nsegs ..
 *         nplanes .. bad B
 * F frames, K tics of game logic, T the frames' time in the clock's ticks, then each part's ticks; P the entries and
 * exits counted (each cost T/C/2: the overhead), the pixels each fill drew (a low-detail pixel is one, drawn twice
 * wide), the sprites, wall segments and planes the views had, and B the frames that ended inside a part, or a part
 * left that was never entered: 0, or the counting is wrong. Last:
 *     ooprof end frames F
 * tools/frameprof.py reads the lines into docs/profile.md's tables; it fails if the parts don't add up to T, or B
 * isn't 0. Printing a line takes time too: it is in no frame, as the next frames start counting after it. */
#ifdef OO_PROFILE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "d_think.h"
#include "p_local.h"
#include "r_local.h"
#include "m_argv.h"
#include "i_system.h"

extern int lastvisplane;	/* r_plane.c's: visplanes is a table, and this its count */

#ifdef __OOCC__
#include <os.h>
#define HZ	1000UL
static unsigned long Clock (void) { return tm_ms (); }
#else
#include <time.h>
#define HZ	1000000UL
static unsigned long Clock (void)
{
    struct timespec t;

    clock_gettime (CLOCK_MONOTONIC, &t);
    return (unsigned long)t.tv_sec * 1000000UL + (unsigned long)(t.tv_nsec / 1000);
}
#endif

#define DEPTH	8	/* parts open at once: other, 2d, bsp, sprites, wall, a fill is 6 */
#define CAL	2000	/* pairs timed at the start, for a probe's cost */

static const char *const names[PR_PARTS] = {
    "other", "logic", "bsp", "wall", "planes", "sprites", "fillwall", "fillplane", "fillsprite", "2d", "flip", "test"
};

/* The counts since the last line: each part's ticks, then the rest. A frame's end copies them to done, so the end
   prints whole frames only. */
typedef struct {
    unsigned long part[PR_PARTS];
    unsigned long frames, tics, time, probes, pix[3], nsprites, nmonsters, nsegs, nplanes, bad;
} counts_t;

static counts_t now, done;
static unsigned long last;	/* the clock at the last point */
static unsigned long start;	/* the clock at the first frame counted since the last line */
static unsigned char stack[DEPTH];
static int depth;
static int cur = PR_OTHER;
static int ready;	/* the options read */
static int on;	/* -ooprof given */
static int counting;	/* the frames are being counted */
static long every = 35, skip = 2, levelframes;

/* The time since the last point, to the part running */
static void Charge (void)
{
    unsigned long t = Clock ();

    now.part[cur] += t - last;
    last = t;
    now.probes++;
}

void PR_Push (int part)
{
    if (!on)
	return;
    Charge ();
    if (part == PR_LOGIC)
	now.tics++;
    if (depth == DEPTH) {
	now.bad++;
	return;
    }
    stack[depth++] = (unsigned char)cur;
    cur = part;
}

void PR_Pop (void)
{
    if (!on)
	return;
    Charge ();
    if (!depth) {
	now.bad++;
	return;
    }
    cur = stack[--depth];
}

/* The fill is the walls', the planes' or the sprites', by the part it is entered from */
static int Fill (void)
{
    return cur == PR_PLANES ? 1 : cur == PR_SPRITES ? 2 : 0;
}

void PR_Column (void)
{
    int f = Fill ();

    if (!on)
	return;
    now.pix[f] += (unsigned long)(dc_yh - dc_yl + 1);
    PR_Push (PR_FILLWALL + f);
}

void PR_Span (void)
{
    int f = Fill ();

    if (!on)
	return;
    now.pix[f] += (unsigned long)(ds_x2 - ds_x1 + 1);
    PR_Push (PR_FILLWALL + f);
}

/* The view's sprites (the monsters among them), wall segments and planes. The count's own time is the test part's,
   as it is the profile's, not DOOM's. */
void PR_View (void)
{
    vissprite_t *v;
    unsigned long t;

    if (!on)
	return;
    Charge ();
    now.nsprites += (unsigned long)(vissprite_p - vissprites);
    for (v = vissprites; v < vissprite_p; v++)
	if (v->mobjflags & MF_COUNTKILL)
	    now.nmonsters++;
    now.nsegs += (unsigned long)(ds_p - drawsegs);
    now.nplanes += (unsigned long)lastvisplane;
    t = Clock ();
    now.part[PR_TEST] += t - last;
    last = t;
    now.probes++;
}

static void Line (counts_t *c)
{
    int i;

    printf ("ooprof frames %lu tics %lu time %lu", c->frames, c->tics, c->time);
    for (i = 0; i < PR_PARTS; i++)
	printf (" %s %lu", names[i], c->part[i]);
    printf (" probes %lu pixwall %lu pixplane %lu pixsprite %lu nsprites %lu nmonsters %lu nsegs %lu nplanes %lu bad %lu\n",
	    c->probes, c->pix[0], c->pix[1], c->pix[2], c->nsprites, c->nmonsters, c->nsegs, c->nplanes, c->bad);
}

/* Start a new count from the clock now */
static void Restart (void)
{
    memset (&now, 0, sizeof now);
    done = now;
    last = start = Clock ();
}

static void Options (void)
{
    int i;
    unsigned long t;

    ready = 1;
    i = M_CheckParm ("-ooprof");
    if (!i)
	return;
    on = 1;
    if (i < myargc - 1 && myargv[i + 1][0] != '-')
	every = atol (myargv[i + 1]);
    if (i < myargc - 2 && myargv[i + 2][0] != '-')
	skip = atol (myargv[i + 2]);
    if (every < 1 || skip < 1)
	I_Error ("-ooprof: N and S are 1 or more");
    /* what a probe costs: CAL pairs, entered and left at once */
    last = Clock ();
    t = last;
    for (i = 0; i < CAL; i++) {
	PR_Push (PR_TEST);
	PR_Pop ();
    }
    t = Clock () - t;
    printf ("ooprof start hz %lu every %ld skip %ld cal %d %lu\n", HZ, every, skip, CAL, t);
    Restart ();
}

void PR_Frame (void)
{
    unsigned long t;

    if (!ready)
	Options ();
    if (!on)
	return;
    Charge ();
    if (depth) {
	/* the top of the loop is in no part: one was entered and never left */
	now.bad++;
	depth = 0;
	cur = PR_OTHER;
    }
    if (!counting) {
	if (gamestate == GS_LEVEL && thinkercap.next && ++levelframes >= skip) {
	    counting = 1;
	    Restart ();
	}
	return;
    }
    t = last;
    now.frames++;
    now.time = t - start;
    done = now;
    if (now.frames == (unsigned long)every) {
	Line (&now);
	Restart ();
    }
}

void PR_End (void)
{
    if (!on)
	return;
    if (done.frames)
	Line (&done);
    printf ("ooprof end\n");
    on = 0;
}

#endif
