/* One Off Doom: the OO-2's system layer, in place of id's i_system.c (Linux). Memory from OODOS's mem_alloc, time
 * from tm_ms, and errors to the console. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <unistd.h>
#include <os.h>

#include "doomdef.h"
#include "m_misc.h"
#include "i_video.h"
#include "i_sound.h"
#include "d_net.h"
#include "g_game.h"
#include "i_system.h"
#include "fxtab.h"
#include "i_input.h"
#include "m_argv.h"
#include "doomstat.h"

int	mb_used = 6;	/* id's, kept for the defaults file (m_misc.c); the zone is z_zone.c's ZONES banks */

void I_Tactile (int on, int off, int total)
{
    on = off = total = 0;
}

ticcmd_t	emptycmd;
ticcmd_t*	I_BaseTiccmd (void)
{
    return &emptycmd;
}

int I_GetHeapSize (void)
{
    return mb_used;
}

/* A block of whole pages from OODOS; flags MAF_ */
static void* Pages (int32_t length, unsigned flags, char* what)
{
    void*	p;
    unsigned	e;

    e = mem_alloc ((unsigned)((length + MEM_PAGE - 1) / MEM_PAGE), flags, 0, &p);
    if (e)
	I_Error ("%s: no memory for %li bytes (error %u)", what, (long)length, e);
    return p;
}

/* The zone's nth bank (z_zone.c): a whole bank, less the 4 bytes at its end that no C object may use */
byte* I_ZoneBase (int n, int32_t* size)
{
    n = n;
    *size = 0xfffc;
    return Pages (0x10000L, MAF_BANK, "I_ZoneBase");
}

/* Zeroed whole banks from a bank's start, for lines and segs (r_state.h). Zeroed 32 KB at a time, each within its
 * bank. */
void* I_AllocBig (int32_t length)
{
    byte*	p;
    int32_t	at;
    int32_t	n;

    p = Pages (length, MAF_CROSS | MAF_BANK, "I_AllocBig");
    for (at = 0; at < length; at += n)
    {
	n = length - at < 0x8000 ? length - at : 0x8000;
	memset ((byte*)((uintptr_t)p + at), 0, (size_t)n);
    }
    return p;
}

void I_FreeBig (void* p)
{
    if (p)
	mem_free (p);
}

/* The screens (v_video.c): zeroed, within a bank */
byte* I_AllocLow (int32_t length)
{
    byte*	p;

    if (length > 0xfffc)
	I_Error ("I_AllocLow: %li bytes is more than a bank", (long)length);
    p = Pages (length, 0, "I_AllocLow");
    memset (p, 0, (size_t)length);
    return p;
}

/* Tics of 1/35 s since the first call */
int32_t I_GetTime (void)
{
    static unsigned long	base;
    static boolean	started;
    unsigned long	ms = tm_ms ();

    if (!started)
    {
	base = ms;
	started = true;
    }
    return (int32_t)((ms - base) * TICRATE / 1000);
}

/* The stack's deepest use. The stack is in bank 0, OO_STACKSIZE bytes (the Makefile's STACK, the link's
 * --stack-size), its top above main's frame. OO_StackPaint, main's first call, fills it with a mark from OO_MARGIN
 * bytes above its bottom (room for what main and crt0 hold above this frame) to just below this frame; at the end,
 * the lowest byte no longer marked is the deepest the stack went. The report counts from this frame down, so the
 * stack used is that plus what is above main's frame (crt0's and main's few bytes: under OO_MARGIN). */
#define OO_MARGIN	512
#define OO_MARK		0xA5

static uintptr_t	stacklow;	/* the lowest byte marked */
static uintptr_t	stackmark;	/* the byte above the highest marked */

static void OO_StackReport (void)
{
    uintptr_t	p;

    for (p = stacklow; p < stackmark && *(byte*)p == OO_MARK; p++)
        ;
    if (p == stacklow)	/* the lowest mark is gone: the stack went at least this deep, maybe past its end */
        printf ("stack: overflow, at least %lu bytes below main, of %lu\n",
                (unsigned long)(stackmark - p), (unsigned long)OO_STACKSIZE);
    else
        printf ("stack: %lu bytes below main, of %lu (and under %u above)\n",
                (unsigned long)(stackmark - p), (unsigned long)OO_STACKSIZE, OO_MARGIN);
}

void OO_StackPaint (void)
{
    byte	here;
    uintptr_t	p;

    stackmark = (uintptr_t)&here - 64;	/* below this frame: the loop's own locals are above it */
    stacklow = (uintptr_t)&here - (OO_STACKSIZE - OO_MARGIN);
    for (p = stacklow; p < stackmark; p++)
        *(byte*)p = OO_MARK;
    atexit (OO_StackReport);
}

/* FixedMul's table, FXTAB.BIN in DOOM.APP (fxtab.c), before the first FixedMul: main's second call */
void OO_FixedInit (void)
{
    char		path[300];	/* on the stack, at main's start: the data bank has no room */
    char		why[OO_WHY];

    sprintf (path, "%s/FXTAB.BIN", I_BundleDir ());
    if (OO_FixedLoad (path, why) != NULL)
        I_Error ("OO_FixedInit: %s", why);
}

/* OO-2: DOOM's bundle, DOOM.APP, which holds COMMAND.816 and the WADs: the folder of DOOM's own program file. DOOM
 * asks OODOS for its own path (PROC_PATH, OODOS 2.14; requirement F3 in docs/requirements.md), so it is found
 * wherever it is started from. The path is read into 512 bytes, which always hold it (oodos.h, PROC_PATH's block),
 * so OODOS's E_BADARG never comes from its length (#92). The folder must then be short enough for the buffers its
 * paths are made in: d_main's oowad[256] (/oodoom.wad), and the path[300] of FXTAB.BIN, SFX.BNK, a song's .MP3 and
 * a page's .PG. */
char* I_BundleDir (void)
{
    static char*        dir;
    char*               d;
    char*               slash;
    unsigned            len;
    unsigned            e;

    if (dir)
        return dir;
    d = malloc (512);
    if (!d)
        I_Error ("I_BundleDir: no memory");
    if ((e = proc_path (0, d, 512, &len)) != 0)
        I_Error ("I_BundleDir: OODOS gives no path for DOOM (PROC_PATH, error %u)", e);
    slash = strrchr (d, '/');
    if (!slash || slash == d)
        I_Error ("I_BundleDir: DOOM's path %s has no folder", d);
    *slash = 0;			/* the folder: /COMMAND.816 cut off */
    if (strlen (d) > 200)
        I_Error ("I_BundleDir: DOOM's folder %s is longer than 200 characters", d);
    dir = d;
    return dir;
}

/* Where saves and the defaults (DOOM.CFG) go (D10, #15; the owner, 2026-12-23): SYSTEM:/Data/DOOM, made the first
 * time it is asked for (a folder already there is fine). DOOM's own volume, GAMES:, is mounted read-only. */
char* I_SaveDir (void)
{
    static boolean	made;

    if (!made)
    {
	fs_mkdir ("SYSTEM:/Data");
	fs_mkdir ("SYSTEM:/Data/DOOM");
	made = true;
    }
    return "SYSTEM:/Data/DOOM";
}

void I_Init (void)
{
    I_InitSound ();
    I_InputInit ();
    /* One tic a frame, unless -oorealtime: while the machine is slower than 35 tics a second, DOOM's catch-up would
     * run seconds of game between pictures, and a key press would carry the player far (the owner, 2026-12-20, #12) */
    if (!M_CheckParm ("-oorealtime"))
	singletics = true;
    if (M_CheckParm ("-nodraw"))	/* id reads it only with -timedemo; make walktest runs a level without drawing */
	nodrawers = true;
}

void I_Quit (void)
{
    D_QuitNetGame ();
    I_ShutdownSound ();
    I_ShutdownMusic ();
    M_SaveDefaults ();
    I_ShutdownGraphics ();
    exit (0);
}

void I_WaitVBL (int count)
{
    tm_sleep ((unsigned)(count * 1000L / 70));
}

void I_BeginRead (void)
{
}

void I_EndRead (void)
{
}

extern boolean demorecording;

void I_Error (char *error, ...)
{
    va_list	argptr;

    PROF_END(); I_ShutdownGraphics ();	/* the profile's frames not yet printed (P1: -timedemo ends here); the screen back to the console first, so the message shows there too (D5) */
    va_start (argptr, error);
    printf ("Error: ");
    vprintf (error, argptr);
    printf ("\n");
    va_end (argptr);

    if (demorecording)
	G_CheckDemoStatus ();
    D_QuitNetGame ();
    exit (-1);
}
