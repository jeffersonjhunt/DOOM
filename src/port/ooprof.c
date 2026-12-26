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
 *   -ooprof N [S]	print a line every N frames (35 if not given), from the S-th frame of the first level on (2 if
 *			not given: the first frame of a level is its load and its wipe). Without -ooprof DOOM counts and
 *			prints nothing.
 *
 * It prints, once:
 *     ooprof start hz H every N skip S cal C colfill F colpart P spanfill F2 spanpart P2
 * H the clock's ticks a second. Then what the counting costs, measured as the draw code uses it: C columns' fill
 * entered and left inside wall set-up, as R_RenderSegLoop does, took F of the clock's ticks in the fill and P in the
 * part around it; C spans' inside planes, as R_MapPlane does, F2 and P2. tools/frameprof.py takes that cost off
 * each fill and the part it is called from, by the calls counted below. Then every N frames, and at the end for the
 * frames left:
 *     ooprof frames F melts M tics K time T other .. logic .. bsp .. wall .. planes .. sprites .. fillwall ..
 *         fillplane .. fillsky .. fillsprite .. 2d .. flip .. test .. input .. wait .. sfx .. music .. probes P
 *         callwall .. callplane .. callsky ..
 *         callsprite .. pixwall .. pixplane .. pixsky .. pixsprite .. nsprites .. nmonsters .. nsegs .. nplanes ..
 *         bad B badfill BF
 * F frames counted, M frames left out for a melt wipe in them (a level's load, its start, a game loaded: the melt
 * is no part of the table, and its frame no frame of play), K tics of game logic, T the counted frames' time in the
 * clock's ticks, then each part's ticks; P the entries and exits counted, the calls of each fill and the pixels it
 * drew (a low-detail pixel is one, drawn twice wide), the sprites, wall segments and planes the views had; B the
 * frames that ended inside a part, or a part left that was never entered, and BF the fill calls from a part with no
 * fill of its own: both 0, or the counting is wrong. Last:
 *     ooprof end lines L frames F melts M time T
 * the frames lines printed, and their frames, melts and time summed, so the tool can tell it read them all.
 * tools/frameprof.py reads the lines into docs/profile.md's tables; it fails if the parts don't add up to T, the
 * lines don't add up to the end line, or B or BF isn't 0. Printing a line takes time too: it is in no frame, as
 * the next frames start counting after it. */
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

#define DEPTH	8	/* parts open at once: other, 2d, bsp, sprites, wall, a fill is 6; other, input, music 3 */
#define CAL	2000	/* fill calls timed at the start, of each kind, for the counting's cost */

static const char *const names[PR_PARTS] = {
    "other", "logic", "bsp", "wall", "planes", "sprites", "fillwall", "fillplane", "fillsky", "fillsprite", "2d",
    "flip", "test", "input", "wait", "sfx", "music"
};

/* The fills, in the order of their parts (PR_FILLWALL on) */
enum { F_WALL, F_PLANE, F_SKY, F_SPRITE, FILLS };

/* The counts: all unsigned long, so a frame's are added to the line's as an array */
typedef struct {
    unsigned long part[PR_PARTS];
    unsigned long frames, melts, tics, time, probes, calls[FILLS], pix[FILLS], nsprites, nmonsters, nsegs, nplanes,
	bad, badfill;
} counts_t;
#define NCOUNTS	(sizeof (counts_t) / sizeof (unsigned long))

static counts_t fr, now;	/* this frame's counts; the whole frames' since the last line */
static unsigned long sumlines, sumframes, summelts, sumtime;	/* the lines printed, for the end line */
static unsigned long last;	/* the clock at the last point */
static unsigned long framestart;	/* the clock at this frame's start */
static unsigned char stack[DEPTH];
static int depth;
static int cur = PR_OTHER;
static int melt;	/* this frame has a melt wipe */
static int ready;	/* the options read */
static int on;	/* -ooprof given */
static int counting;	/* the frames are being counted */
static long every = 35, skip = 2, levelframes;

/* The time since the last point, to the part running */
static void Charge (void)
{
    unsigned long t = Clock ();

    fr.part[cur] += t - last;
    last = t;
    fr.probes++;
}

void PR_Push (int part)
{
    if (!on)
	return;
    Charge ();
    if (part == PR_LOGIC)
	fr.tics++;
    if (depth == DEPTH) {
	fr.bad++;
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
	fr.bad++;
	return;
    }
    cur = stack[--depth];
}

/* The fill a column or a span belongs to, by the part it is entered from; -1 for a part with no fill of its own */
static int Fill (int span)
{
    if (cur == PR_PLANES)
	return span ? F_PLANE : F_SKY;
    if (span)
	return -1;
    return cur == PR_WALL ? F_WALL : cur == PR_SPRITES ? F_SPRITE : -1;
}

/* Enter fill f, for pix pixels; a bad fill is counted, and its time is other's */
static void Enter (int f, unsigned long pix)
{
    if (f < 0) {
	fr.badfill++;
	PR_Push (PR_OTHER);
	return;
    }
    fr.calls[f]++;
    fr.pix[f] += pix;
    PR_Push (PR_FILLWALL + f);
}

void PR_Column (void)
{
    if (on)
	Enter (Fill (0), (unsigned long)(dc_yh - dc_yl + 1));
}

void PR_Span (void)
{
    if (on)
	Enter (Fill (1), (unsigned long)(ds_x2 - ds_x1 + 1));
}

/* The melt: its time is other's, and its frame is left out */
void PR_Melt (void)
{
    if (!on)
	return;
    melt = 1;
    PR_Push (PR_OTHER);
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
    fr.nsprites += (unsigned long)(vissprite_p - vissprites);
    for (v = vissprites; v < vissprite_p; v++)
	if (v->mobjflags & MF_COUNTKILL)
	    fr.nmonsters++;
    fr.nsegs += (unsigned long)(ds_p - drawsegs);
    fr.nplanes += (unsigned long)lastvisplane;
    t = Clock ();
    fr.part[PR_TEST] += t - last;
    last = t;
    fr.probes++;
}

static void Line (void)
{
    int i;

    printf ("ooprof frames %lu melts %lu tics %lu time %lu", now.frames, now.melts, now.tics, now.time);
    for (i = 0; i < PR_PARTS; i++)
	printf (" %s %lu", names[i], now.part[i]);
    printf (" probes %lu callwall %lu callplane %lu callsky %lu callsprite %lu", now.probes, now.calls[F_WALL],
	    now.calls[F_PLANE], now.calls[F_SKY], now.calls[F_SPRITE]);
    printf (" pixwall %lu pixplane %lu pixsky %lu pixsprite %lu", now.pix[F_WALL], now.pix[F_PLANE], now.pix[F_SKY],
	    now.pix[F_SPRITE]);
    printf (" nsprites %lu nmonsters %lu nsegs %lu nplanes %lu bad %lu badfill %lu\n", now.nsprites, now.nmonsters,
	    now.nsegs, now.nplanes, now.bad, now.badfill);
    sumlines++;
    sumframes += now.frames;
    summelts += now.melts;
    sumtime += now.time;
}

/* Start a new count from the clock now */
static void Restart (void)
{
    memset (&now, 0, sizeof now);
    memset (&fr, 0, sizeof fr);
    last = framestart = Clock ();
}

static void Options (void)
{
    int i;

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
    /* What the counting costs, used as the draw code uses it, with the same macros: a column's fill entered and left
       inside wall set-up (R_RenderSegLoop), and a span's inside planes (R_MapPlane), CAL times each. The ticks that
       fall in each fill and each part around it are the cost, as nothing else runs there but the loop. */
    memset (&fr, 0, sizeof fr);
    last = Clock ();
    PROF_PUSH(PR_WALL);
    for (i = 0; i < CAL; i++) {
	PROF_COLUMN(); PROF_POP();
    }
    PROF_POP();
    PROF_PUSH(PR_PLANES);
    for (i = 0; i < CAL; i++) {
	PROF_SPAN(); PROF_POP();
    }
    PROF_POP();
    printf ("ooprof start hz %lu every %ld skip %ld cal %d colfill %lu colpart %lu spanfill %lu spanpart %lu\n", HZ,
	    every, skip, CAL, fr.part[PR_FILLWALL], fr.part[PR_WALL], fr.part[PR_FILLPLANE], fr.part[PR_PLANES]);
    Restart ();
}

void PR_Frame (void)
{
    unsigned long *a, *b;
    unsigned i;

    if (!ready)
	Options ();
    if (!on)
	return;
    Charge ();
    if (depth) {
	/* the top of the loop is in no part: one was entered and never left */
	fr.bad++;
	depth = 0;
	cur = PR_OTHER;
    }
    if (!counting) {
	if (gamestate == GS_LEVEL && thinkercap.next && ++levelframes >= skip) {
	    counting = 1;
	    Restart ();
	}
	melt = 0;
	return;
    }
    fr.time = last - framestart;
    framestart = last;
    if (melt) {
	/* a melt's frame is left out, but for the counting's faults */
	now.melts++;
	now.bad += fr.bad;
	now.badfill += fr.badfill;
	melt = 0;
    } else {
	fr.frames = 1;
	a = (unsigned long *)&now;
	b = (unsigned long *)&fr;
	for (i = 0; i < NCOUNTS; i++)
	    a[i] += b[i];
    }
    memset (&fr, 0, sizeof fr);
    if (now.frames + now.melts == (unsigned long)every) {
	Line ();
	Restart ();
    }
}

void PR_End (void)
{
    if (!on)
	return;
    if (now.frames || now.melts)
	Line ();
    printf ("ooprof end lines %lu frames %lu melts %lu time %lu\n", sumlines, sumframes, summelts, sumtime);
    on = 0;
}

#endif
