// Emacs style mode select   -*- C++ -*- 
//-----------------------------------------------------------------------------
//
// $Id:$
//
// Copyright (C) 1993-1996 by id Software, Inc.
//
// This source is available for distribution and/or modification
// only under the terms of the DOOM Source Code License as
// published by id Software. All rights reserved.
//
// The source is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// FITNESS FOR A PARTICULAR PURPOSE. See the DOOM Source Code License
// for more details.
//
// $Log:$
//
// DESCRIPTION:
//	Archiving: SaveGame I/O.
//	Thinker, Ticker.
//
//-----------------------------------------------------------------------------

static const char
rcsid[] = "$Id: p_tick.c,v 1.4 1997/02/03 16:47:55 b1 Exp $";

#include "z_zone.h"
#include "p_local.h"

#include "doomstat.h"


int32_t	leveltime;	/* OO-2: 32 bits where an int is 16 */

//
// THINKERS
// All thinkers should be allocated by Z_Malloc
// so they can be operated on uniformly.
// The actual structures will vary in size,
// but the first element must be thinker_t.
//



// Both the head and tail of the thinker list.
thinker_t	thinkercap;


//
// P_InitThinkers
//
void P_InitThinkers (void)
{
    thinkercap.prev = thinkercap.next  = &thinkercap;
}




//
// P_AddThinker
// Adds a new thinker at the end of the list.
//
void P_AddThinker (thinker_t* thinker)
{
    thinkercap.prev->next = thinker;
    thinker->next = &thinkercap;
    thinker->prev = thinkercap.prev;
    thinkercap.prev = thinker;
}



//
// P_RemoveThinker
// Deallocation is lazy -- it will not actually be freed
// until its thinking turn comes up.
//
void P_RemoveThinker (thinker_t* thinker)
{
  // FIXME: NOP.
  thinker->function.acv = (actionf_v)(-1);
}



//
// P_AllocateThinker
// Allocates memory and adds a new thinker at the end of the list.
//
void P_AllocateThinker (thinker_t*	thinker)
{
}



#ifdef __OOCC__
#include <stdio.h>	/* OO-2: -oothinkcheck */
#include <string.h>
#include "m_argv.h"
#include "i_system.h"

/* OO-2: the compare modes' state (-oo...check, P3b #73) is in one block of the zone, taken at its first use, and only
 * when a check is on: the profile build's data bank has no room for it. P_CheckAlloc gives each check its part,
 * zeroed; P_CheckSame counts each check's calls found the same, and prints every 10,000th. */
#define CHECKBLOCK	12288u
#define CHECKS		4
static byte*	checkblock;
static unsigned	checkused;

void* P_CheckAlloc (unsigned size)
{
    void*	p;

    if (!checkblock)
	checkblock = Z_Malloc (CHECKBLOCK, PU_STATIC, NULL);
    if (size > CHECKBLOCK - checkused)
	I_Error ("P_CheckAlloc: %u", size);
    p = checkblock + checkused;
    checkused += size;
    memset (p, 0, size);
    return p;
}

void P_CheckSame (int check)
{
    static const char*	name[CHECKS] = { "think", "point", "block", "checkpos" };
    static int32_t*	same;

    if (!same)
	same = P_CheckAlloc (CHECKS * sizeof *same);
    if (++same[check] % 10000 == 0)
	printf ("oo%s %ld the same\n", name[check], (long)same[check]);
}

/* OO-2: on the OO-2 the thinkers' walk is assembly (src/oo2/think.s, P3b #73), with P_MobjThinker's common case.
 * id's C walk below is its reference, as P_RunThinkersC. -oothinkcheck checks the assembly's walk against id's step
 * by step: P_ThinkStep is called at the head of each of its steps, with the thinker it is at, and stops DOOM where
 * id's walk would be at another (P_RunThinkers 1), or where a thinker removed was not taken out of the list as id
 * takes it (2). Each mobj is then run by P_MobjThinkerCheck (p_mobj.c), which P_ThinkStep expects to be called for
 * it (3). */
int		oothink = -1;	/* -oothinkcheck: 1 on, 0 off; -1 until read (P_ThinkInit) */
thinker_t*	thinkmobj;	/* a mobj P_MobjThinkerCheck is yet to run, or NULL */
static struct
{
    thinker_t*	last;		/* the thinker of the step before: NULL at a walk's start */
    boolean	gone;		/* it was to be removed */
} *think;

void P_ThinkInit (void)
{
    oothink = M_CheckParm ("-oothinkcheck") != 0;
    if (oothink)
	think = P_CheckAlloc (sizeof *think);
}

void P_ThinkStart (void)
{
    think->last = NULL;
}

static void P_ThinkError (int n, thinker_t* at, thinker_t* want)
{
    I_Error ("P_RunThinkers %d: at %lx, id's %lx", n, (unsigned long)at, (unsigned long)want);
}

void P_ThinkStep (thinker_t* th)
{
    thinker_t*	want;
    thinker_t*	last = think->last;

    if (thinkmobj)
	P_ThinkError (3, th, thinkmobj);
    if (last && think->gone && (last->prev->next != last->next || last->next->prev != last->prev))
	P_ThinkError (2, th, last);
    want = last ? last->next : thinkercap.next;	/* id's: currentthinker->next, after the call */
    if (th != want)
	P_ThinkError (1, th, want);
    if (th == &thinkercap)
    {
	think->last = NULL;
	return;
    }
    think->last = th;
    think->gone = th->function.acv == (actionf_v)(-1);
    if (!think->gone && th->function.acp1 == (actionf_p1)P_MobjThinker)
	thinkmobj = th;
    P_CheckSame (0);
}

#define P_RunThinkers	P_RunThinkersC
#endif

//
// P_RunThinkers
//
void P_RunThinkers (void)
{
    thinker_t*	currentthinker;

    currentthinker = thinkercap.next;
    while (currentthinker != &thinkercap)
    {
	if ( currentthinker->function.acv == (actionf_v)(-1) )
	{
	    // time to remove it
	    currentthinker->next->prev = currentthinker->prev;
	    currentthinker->prev->next = currentthinker->next;
	    Z_Free (currentthinker);
	}
	else
	{
	    if (currentthinker->function.acp1)
		currentthinker->function.acp1 (currentthinker);
	}
	currentthinker = currentthinker->next;
    }
}
#ifdef __OOCC__
#undef P_RunThinkers
void P_RunThinkers (void);	/* OO-2: the assembly's */
#endif



//
// P_Ticker
//

void P_Ticker (void)
{
    int		i;
    
    // run the tic
    if (paused)
	return;
		
    // pause if in menu and at least one tic has been run
    if ( !netgame
	 && menuactive
	 && !demoplayback
	 && players[consoleplayer].viewz != 1)
    {
	return;
    }
    
		
    for (i=0 ; i<MAXPLAYERS ; i++)
	if (playeringame[i])
	    P_PlayerThink (&players[i]);
			
    P_RunThinkers ();
    P_UpdateSpecials ();
    P_RespawnSpecials ();

    // for par times
    leveltime++;	
}
