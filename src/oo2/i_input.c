/* One Off Doom: the card's input (D7, #12). I_StartTic reads OODOS's input events and posts DOOM's.
 *
 * - Keys: each USB HID usage becomes DOOM's code (doomdef.h), down and up; the keyboard's own repeats are dropped,
 *   since DOOM wants only presses and releases. A key pressed and released within one tic has its release held to
 *   the next tic: DOOM reads the keys held as it builds a tic, so it would never see the press. On the card a tic
 *   can take a second, so this is any ordinary tap. Ctrl, Shift and Alt come from the event's modifiers: a change there
 *   posts DOOM's RCTRL, RSHIFT or RALT, whichever side is held.
 * - The mouse: its buttons and the movement of a tic, as one ev_mouse a tic, scaled as id's X driver did (4 times
 *   the movement, up the screen positive). A button pressed and released within one tic is posted held, and
 *   released at the next tic, as a key is. With the default sensitivity, 512 counts across turn the player 90
 *   degrees exactly.
 * - Gamepads, simply (the owner, 2026-12-20): the D-pad as the arrows; A fire, B use, X run, Y strafe.
 * - The sound card's events (INK_SOUND) go to i_sound.c, which learns from them when an effect has ended (D8).
 *
 * - Events lost to OODOS's full queue (64 events; a moving mouse can fill it in a slow tic) may include a release:
 *   then every key DOOM has down is released, and the modifiers are read again (Lost), and i_sound.c takes every
 *   voice for done (I_SoundLost).
 * - One device at a time: the keyboard and the gamepad share DOOM's codes (Ctrl, the arrows), so a release on one
 *   ends a hold on the other.
 * - The tap hold needs one I_StartTic for each tic built, which one tic a frame gives; with -oorealtime, DOOM's
 *   catch-up can read input without building a tic, and a tap may be lost.
 *
 * One tic a frame is paced to 35 tics a second at most (but -timedemo).
 *
 * The input is opened with INO_TAKE, so the console doesn't get the keys while DOOM runs, and closed at exit
 * (atexit).
 *
 * -oopos prints the player's position each 35 tics while a level is on:
 *     oopos tic T x X y Y angle A
 * X and Y in whole map units, A in degrees. make walktest checks it (tools/walkcheck.py).
 *
 * DOOMTEST checks the driver tic by tic with scripted events (src/test/inputtest.c). */

#include <stdio.h>
#include <stdlib.h>
#include <os.h>

#include "doomdef.h"
#include "doomstat.h"
#include "d_main.h"
#include "m_argv.h"
#include "i_system.h"
#include "i_input.h"

extern boolean	timingdemo;	/* g_game.c's, -timedemo */
void		I_SoundEvent (struct in_sound* e);	/* i_sound.c's */
void		I_SoundLost (void);			/* i_sound.c's */

static boolean	opened;
static int	posmark;	/* -oopos */
static uint8_t	mods;		/* the modifiers held, USB HID's order */
static uint16_t	mbuttons;	/* id's mouse buttons held */
static boolean	mrelease;	/* a click within a tic: its release posted at the next */
static uint16_t	pbuttons;	/* gamepad 0's buttons held */
static unsigned char	downmap[32];	/* the DOOM codes posted down and not yet up, a bit each */
static int32_t	lasttic = -1;	/* the pace: the last tic's I_GetTime */

#define MOUSEMAX	2047	/* a tic's mouse movement, in counts: 4 times it stays within 16 bits, and G_Responder's
				 * scale too (g_game.c) */

#define TAPS	16
static unsigned char	pressed[TAPS];	/* the keys pressed this tic */
static unsigned char	npressed;
static unsigned char	held[TAPS];	/* releases held to the next tic */
static unsigned char	nheld;

/* USB HID usages from 4 (a) to 82 (up), as DOOM's codes; 0 for none */
static const unsigned char hidkeys[] =
{
    'a','b','c','d','e','f','g','h','i','j','k','l','m','n','o','p','q','r','s','t','u','v','w','x','y','z',
    '1','2','3','4','5','6','7','8','9','0',
    KEY_ENTER, KEY_ESCAPE, KEY_BACKSPACE, KEY_TAB, ' ', KEY_MINUS, KEY_EQUALS, '[', ']', '\\', 0, ';', '\'', '`',
    ',', '.', '/', 0,
    KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11, KEY_F12,
    0, 0, KEY_PAUSE, 0, 0, 0, 0, 0, 0,
    KEY_RIGHTARROW, KEY_LEFTARROW, KEY_DOWNARROW, KEY_UPARROW
};

/* Gamepad bits (up, down, left, right, A, B, X, Y) as DOOM's keys */
static const unsigned char padkeys[8] =
{
    KEY_UPARROW, KEY_DOWNARROW, KEY_LEFTARROW, KEY_RIGHTARROW, KEY_RCTRL, ' ', KEY_RSHIFT, KEY_RALT
};

static void Post (evtype_t type, int32_t data1, int data2, int data3)
{
    event_t	ev;

    ev.type = type;
    ev.data1 = data1;
    ev.data2 = data2;
    ev.data3 = data3;
    if (type == ev_keydown)
	downmap[(unsigned)data1 >> 3] |= (unsigned char)(1u << ((unsigned)data1 & 7));
    else if (type == ev_keyup)
	downmap[(unsigned)data1 >> 3] &= (unsigned char)~(1u << ((unsigned)data1 & 7));
    D_PostEvent (&ev);
}

static void Key (int down, int code)
{
    unsigned	i;

    if (!code)
	return;
    if (down)
    {
	for (i = 0; i < nheld; i++)	/* pressed again after a release held from this tic: that release is gone */
	    if (held[i] == code)
	    {
		held[i] = held[--nheld];
		break;
	    }
	if (npressed < TAPS)
	    pressed[npressed++] = code;
    }
    else
	for (i = 0; i < npressed; i++)
	    if (pressed[i] == code && nheld < TAPS)
	    {
		held[nheld++] = code;	/* pressed this tic: released at the next */
		return;
	    }
    Post (down ? ev_keydown : ev_keyup, code, 0, 0);
}

static void Mods (uint8_t now);

/* Events were lost to OODOS's full queue (IEF_LOST), maybe a release: every key DOOM has down is released, and the
 * modifiers and the gamepad are read again from what's held now */
static void Lost (void)
{
    struct in_status	st;
    unsigned		c;

    nheld = 0;
    npressed = 0;
    for (c = 0; c < 256; c++)
	if (downmap[c >> 3] & (1u << (c & 7)))
	    Post (ev_keyup, c, 0, 0);
    mods = 0;
    pbuttons = 0;
    st.len = sizeof st;
    if (in_status (&st) == 0)
	Mods (st.mods);
}

/* Ctrl, Shift and Alt: either side held is DOOM's one key. OODOS gives the modifiers held after the event (the
 * reference's IE_MODS), so a modifier's own press carries its bit, and its release doesn't. */
static void Mods (uint8_t now)
{
    static const unsigned char bits[3] = { 0x11, 0x22, 0x44 };	/* Ctrl, Shift, Alt: left | right */
    static const unsigned char keys[3] = { KEY_RCTRL, KEY_RSHIFT, KEY_RALT };
    int		i;
    int		was, is;

    for (i = 0; i < 3; i++)
    {
	was = (mods & bits[i]) != 0;
	is = (now & bits[i]) != 0;
	if (was != is)
	    Key (is, keys[i]);
    }
    mods = now;
}

void I_InputInit (void)
{
    if (in_open (INK_KEY | INK_MOUSE | INK_PAD | INK_SOUND, INO_TAKE) == 0)	/* the card's: i_sound.c (D8) */
    {
	opened = true;
	atexit (I_InputClose);	/* every way out gives the console its keys back */
    }
    else
	printf ("I_InputInit: no input device\n");
    posmark = M_CheckParm ("-oopos") != 0;
}

void I_InputClose (void)
{
    if (opened)
	in_close ();
    opened = false;
}

static void Position (void)
{
    mobj_t*	mo;

    if (!posmark || gamestate != GS_LEVEL || leveltime % TICRATE)
	return;
    mo = players[consoleplayer].mo;
    if (mo)
	printf ("oopos tic %ld x %ld y %ld angle %lu\n", (long)leveltime, (long)(mo->x >> FRACBITS),
		(long)(mo->y >> FRACBITS), (unsigned long)((mo->angle >> 16) * 360UL >> 16));
}

void I_StartTic (void)
{
    static struct in_event	evs[16];
    unsigned	done, i, b;
    long	dx = 0, dy = 0;
    int		moved = 0;
    uint16_t	nowm = mbuttons;
    uint16_t	downm = 0;	/* the buttons down at any event this tic */
    struct in_event*	e;

    /* One tic a frame (I_Init) is paced to 35 a second at most: a quick frame waits for the next tic's time.
     * -timedemo runs unpaced, as id's does. */
    if (singletics && !timingdemo)
    {
	int32_t	now;

	PROF_PUSH(PR_WAIT); while ((now = I_GetTime ()) <= lasttic)	/* the pacing's wait, a part of its own (P3b) */
	    ;
	lasttic = now; PROF_POP();
    }
    Position ();
    for (i = 0; i < nheld; i++)
	Post (ev_keyup, held[i], 0, 0);
    nheld = 0;
    npressed = 0;
    if (mrelease)
    {
	Post (ev_mouse, mbuttons, 0, 0);
	mrelease = false;
    }
    if (!opened)
	return;
    for (;;)
    {
	if (in_read (evs, 16, 0, &done) != 0 || done == 0)
	    break;
	for (i = 0; i < done; i++)
	{
	    e = &evs[i];
	    if (e->flags & IEF_LOST)
	    {
		Lost ();
		I_SoundLost ();	/* the lost events may have been the card's, whatever kind this one is */
	    }
	    switch (e->kind)
	    {
	      case IEK_KEY:
		if (e->mods != mods)
		    Mods (e->mods);
		if (e->flags & IEF_REPEAT)
		    break;
		if (e->code >= 4 && e->code < 4 + sizeof hidkeys)
		    Key (!(e->flags & IEF_UP), hidkeys[e->code - 4]);
		break;
	      case IEK_MOUSE:
		dx += e->x;
		dy += e->y;
		/* HID: bit 0 left, 1 right, 2 middle; id: 1 left (fire), 2 middle, 4 right (as X's buttons 1-3) */
		nowm = (e->code & 1) | ((e->code & 4) >> 1) | ((e->code & 2) << 1);
		downm |= nowm;
		moved = 1;
		break;
	      case IEK_SOUND:
		I_SoundEvent ((struct in_sound*)e);	/* a voice done or stolen (i_sound.c, D8) */
		break;
	      case IEK_PAD:
		if (e->unit != 0)
		    break;
		for (b = 0; b < 8; b++)
		    if ((e->code ^ pbuttons) & (1u << b))
			Key ((e->code & (1u << b)) != 0, padkeys[b]);
		pbuttons = e->code;
		break;
	    }
	}
	if (done < 16)
	    break;
    }
    if (moved)
    {
	mbuttons = nowm;
	if (dx > MOUSEMAX) dx = MOUSEMAX;
	if (dx < -MOUSEMAX) dx = -MOUSEMAX;
	if (dy > MOUSEMAX) dy = MOUSEMAX;
	if (dy < -MOUSEMAX) dy = -MOUSEMAX;
	Post (ev_mouse, nowm | downm, (int)dx << 2, -(int)dy << 2);
	if (downm & ~nowm)
	    mrelease = true;	/* clicked within the tic: held until the next */
    }
}
