/* One Off Doom: the OO-2's system layer, in place of id's i_system.c (Linux). Memory from OODOS's mem_alloc, time
 * from tm_ms, and errors to the console. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <os.h>

#include "doomdef.h"
#include "m_misc.h"
#include "i_video.h"
#include "i_sound.h"
#include "d_net.h"
#include "g_game.h"
#include "i_system.h"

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

void I_Init (void)
{
    I_InitSound ();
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

    va_start (argptr, error);
    printf ("Error: ");
    vprintf (error, argptr);
    printf ("\n");
    va_end (argptr);

    if (demorecording)
	G_CheckDemoStatus ();
    D_QuitNetGame ();
    I_ShutdownGraphics ();
    exit (-1);
}
