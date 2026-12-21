/* DOOMTEST's input checks (D7, #12): src/oo2/i_input.c fed scripted OODOS events, and what it posts to DOOM checked
 * tic by tic. No timing and no emulator input: DOOMTEST's build renames in_open, in_read and in_close to the
 * stand-ins here (the Makefile's -D), and D_PostEvent records each event.
 *
 * What it checks:
 *   - a key pressed and released within one tic: the press at that tic, the release at the next (DOOM reads the
 *     keys held as it builds a tic, so a release in the same tic would hide the press);
 *   - the same for Ctrl from the modifiers, a gamepad button, and a mouse button;
 *   - a key held across tics: its release at its own tic, not later;
 *   - the keyboard's repeats dropped; the arrows' and Ctrl's codes; a tic's mouse movement summed, 4 times, up
 *     the screen positive. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <os.h>

#include "doomdef.h"
#include "doomstat.h"
#include "d_event.h"
#include "i_input.h"

void I_StartTic (void);

/* What i_input.c reads of the game: here, no level, so -oopos prints nothing */
player_t	players[MAXPLAYERS];
int		consoleplayer;
gamestate_t	gamestate = GS_DEMOSCREEN;
int32_t		leveltime;

int M_CheckParm (char* check)
{
    (void)check;
    return 0;
}

/* The events in_read gives at the next tic, all in one read */
static struct in_event	queue[8];
static unsigned		queued;

unsigned T_in_open (unsigned kinds, unsigned flags)
{
    (void)kinds;
    (void)flags;
    return 0;
}

unsigned T_in_close (void)
{
    return 0;
}

unsigned T_in_read (struct in_event* buf, unsigned max, unsigned flags, unsigned* done)
{
    unsigned	n = queued < max ? queued : max;

    (void)flags;
    memcpy (buf, queue, n * sizeof *buf);
    memmove (queue, queue + n, (queued - n) * sizeof *buf);
    queued -= n;
    *done = n;
    return 0;
}

/* What i_input.c posted in the tic */
static event_t		posted[8];
static unsigned		nposted;

void D_PostEvent (event_t* ev)
{
    if (nposted < 8)
	posted[nposted] = *ev;
    nposted++;
}

static void ev (uint8_t kind, uint8_t flags, uint16_t code, uint8_t mods, int16_t x, int16_t y)
{
    struct in_event*	e = &queue[queued++];

    memset (e, 0, sizeof *e);
    e->kind = kind;
    e->flags = flags;
    e->code = code;
    e->mods = mods;
    e->x = x;
    e->y = y;
}

static unsigned long	nchecks, nfailed;

/* One tic: the events queued are read, and what's posted must be the n events given, in order
 * (type, data1, data2, data3 each) */
static void tic (const char* what, unsigned n, const int32_t* want)
{
    unsigned	i;
    int		ok;

    nposted = 0;
    I_StartTic ();
    ++nchecks;
    ok = nposted == n;
    for (i = 0; ok && i < n; i++)
	ok = posted[i].type == (evtype_t)want[4 * i] && posted[i].data1 == want[4 * i + 1]
	    && posted[i].data2 == (int)want[4 * i + 2] && posted[i].data3 == (int)want[4 * i + 3];
    if (ok)
	return;
    if (nfailed++ < 5)
    {
	printf ("doomtest: input, %s: posted %u:", what, nposted);
	for (i = 0; i < nposted && i < 8; i++)
	    printf (" (%d %ld %d %d)", (int)posted[i].type, (long)posted[i].data1, posted[i].data2, posted[i].data3);
	printf ("; wanted %u\n", n);
    }
}

#define HID_A		4u
#define HID_SPACE	44u
#define HID_UP		82u
#define HID_LCTRL	224u

unsigned long InputTest (unsigned long* checks)
{
    static const int32_t none[1] = { 0 };
    static const int32_t spacedown[4] = { ev_keydown, ' ', 0, 0 };
    static const int32_t spaceup[4] = { ev_keyup, ' ', 0, 0 };
    static const int32_t updown[4] = { ev_keydown, KEY_UPARROW, 0, 0 };
    static const int32_t upup[4] = { ev_keyup, KEY_UPARROW, 0, 0 };
    static const int32_t adown[4] = { ev_keydown, 'a', 0, 0 };
    static const int32_t aup[4] = { ev_keyup, 'a', 0, 0 };
    static const int32_t ctrldown[4] = { ev_keydown, KEY_RCTRL, 0, 0 };
    static const int32_t ctrlup[4] = { ev_keyup, KEY_RCTRL, 0, 0 };
    static const int32_t click[4] = { ev_mouse, 1, 0, 0 };
    static const int32_t unclick[4] = { ev_mouse, 0, 0, 0 };
    static const int32_t moved[4] = { ev_mouse, 0, 512, 20 };

    I_InputInit ();

    /* a tap: pressed and released in one tic */
    ev (IEK_KEY, IEF_CHAR, HID_SPACE, 0, 0, 0);
    ev (IEK_KEY, IEF_UP, HID_SPACE, 0, 0, 0);
    tic ("Space tapped, its tic", 1, spacedown);
    tic ("Space tapped, the next tic", 1, spaceup);
    tic ("Space tapped, the tic after", 0, none);

    /* held across tics */
    ev (IEK_KEY, 0, HID_UP, 0, 0, 0);
    tic ("up pressed", 1, updown);
    tic ("up held", 0, none);
    ev (IEK_KEY, IEF_UP, HID_UP, 0, 0, 0);
    tic ("up released", 1, upup);

    /* the keyboard's repeats dropped */
    ev (IEK_KEY, IEF_CHAR, HID_A, 0, 0, 0);
    ev (IEK_KEY, IEF_CHAR | IEF_REPEAT, HID_A, 0, 0, 0);
    ev (IEK_KEY, IEF_CHAR | IEF_REPEAT, HID_A, 0, 0, 0);
    tic ("a and its repeats", 1, adown);
    ev (IEK_KEY, IEF_UP, HID_A, 0, 0, 0);
    tic ("a released", 1, aup);

    /* Ctrl tapped: from the modifiers */
    ev (IEK_KEY, 0, HID_LCTRL, 0x01, 0, 0);
    ev (IEK_KEY, IEF_UP, HID_LCTRL, 0x00, 0, 0);
    tic ("Ctrl tapped, its tic", 1, ctrldown);
    tic ("Ctrl tapped, the next tic", 1, ctrlup);

    /* a gamepad's A (fire) tapped */
    ev (IEK_PAD, 0, 0x10, 0, 0x10, 0);
    ev (IEK_PAD, 0, 0x00, 0, 0x10, 0);
    tic ("pad A tapped, its tic", 1, ctrldown);
    tic ("pad A tapped, the next tic", 1, ctrlup);

    /* a mouse click within a tic */
    ev (IEK_MOUSE, 0, 1, 0, 0, 0);
    ev (IEK_MOUSE, 0, 0, 0, 0, 0);
    tic ("click, its tic", 1, click);
    tic ("click, the next tic", 1, unclick);
    tic ("click, the tic after", 0, none);

    /* the mouse's movement in a tic: summed, 4 times, up positive */
    ev (IEK_MOUSE, 0, 0, 0, 100, 0);
    ev (IEK_MOUSE, 0, 0, 0, 28, -5);
    tic ("mouse moved", 1, moved);

    I_InputClose ();
    *checks += nchecks;
    return nfailed;
}
