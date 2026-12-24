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
//
//-----------------------------------------------------------------------------

static const char
rcsid[] = "$Id: p_tick.c,v 1.4 1997/02/03 16:47:55 b1 Exp $";

#include "i_system.h"
#include "z_zone.h"
#include "p_local.h"

// State.
#include "doomstat.h"
#include "r_state.h"
#include "m_random.h"	/* OO-2: the random indexes, saved */
#include "m_misc.h"	/* OO-2: the save's file, written and read as it goes */
#include <stdlib.h>
#include <stdio.h>	/* OO-2: remove, for a save that failed */

extern int	prndindex;	/* OO-2: m_random.c's */

byte*		save_p;

/* OO-2: a save goes to its file through a buffer of OOSAVEBUF bytes (D10, #15), not built whole in memory as id
 * built it (in a screen, which since D2 is too small): no object is over 64 KB on the OO-2, and id's save may be
 * 180 KB. Before each record, P_SaveRoom writes out what the buffer holds if the biggest record might not fit, and
 * P_LoadRoom reads more. Whole 4-byte words go each time, so PADSAVEP's padding, counted from the buffer's start, is
 * the file's. The save test (make savetest) builds it with a 1 KB buffer too, so it is written out many times. */
#ifndef OOSAVEBUF
#define OOSAVEBUF	16384	/* each write under 32 KB: an int is 16 bits */
#endif
#define OOSAVEROOM	512	/* more than any one record (a player's is the biggest) */
static byte*	savebuf;
static byte*	saveend;	/* loading: the end of what was read */
static int	savefd = -1;
static int32_t	savedone;	/* the bytes before the buffer's start */
static boolean	savefailed;	/* a write failed: none more, and the file goes at the end */
static char*	savefile;	/* the save's name: the caller's, until P_SaveClose */
static struct thingnum_s*	thingnums;	/* P_ThingNum's table, a save's */


// Pads save_p to a 4-byte boundary
//  so that the load/save works on SGI&Gecko.
#define PADSAVEP()	save_p += (4 - ((int)(save_p - savebuf) & 3)) & 3	/* OO-2: from the buffer's start, so the file's */

/* OO-2: the buffer written out: whole words, or all of it at the end */
static void P_SaveOut (boolean all)
{
    int	n = (int)(save_p - savebuf);

    if (!all)
	n &= ~3;
    if (n <= 0)
	return;
    if (!savefailed && M_Write (savefd, savebuf, n) != n)
	savefailed = true;
    savedone += n;
    memmove (savebuf, savebuf + n, (size_t)(save_p - savebuf - n));
    save_p -= n;
}

/* OO-2: the biggest record and its padding fit OOSAVEROOM, and the buffer holds two: checked as the file compiles (an
   array of -1 bytes is an error) */
typedef char P_SaveRoomFits[sizeof(player_t) + 8 <= OOSAVEROOM && OOSAVEROOM * 2 <= OOSAVEBUF ? 1 : -1];

/* OO-2: a save begun: its file made, save_p at the buffer's start. False if it can't be. */
boolean P_SaveOpen (char* name)
{
    if (!savebuf && !(savebuf = malloc (OOSAVEBUF)))
	return false;
    savefd = M_OOOpen (name, true);
    if (savefd == -1)
	return false;
    savefile = name;
    save_p = savebuf;
    savedone = 0;
    savefailed = false;
    return true;
}

void P_SaveRoom (void)
{
    if (save_p - savebuf > OOSAVEBUF - OOSAVEROOM)
	P_SaveOut (false);
}

int32_t P_SaveLength (void)
{
    return savedone + (int32_t)(save_p - savebuf);
}

/* OO-2: the save ended: the rest written and the file closed. False if any of it couldn't be written, or KEEP is
   false: then the file is removed, so no part of a save is left for the Load menu to list. */
boolean P_SaveClose (boolean keep)
{
    if (!keep)
	savefailed = true;
    free (thingnums);	/* P_ThingNum's, for the next save */
    thingnums = NULL;
    P_SaveOut (true);
    if (M_OOClose (savefd) != 0)
	savefailed = true;
    savefd = -1;
    if (savefailed)
	remove (savefile);
    return !savefailed;
}

/* OO-2: a save opened to load, and its start read. False if it can't be. */
boolean P_LoadOpen (char* name)
{
    int	got;

    if (!savebuf && !(savebuf = malloc (OOSAVEBUF)))
	return false;
    savefd = M_OOOpen (name, false);
    if (savefd == -1)
	return false;
    got = (int)M_Read (savefd, savebuf, OOSAVEBUF);
    save_p = savebuf;
    saveend = savebuf + (got > 0 ? got : 0);
    memset (saveend, 0, (size_t)(OOSAVEBUF - (int)(saveend - savebuf)));
    savedone = 0;
    return true;
}

void P_LoadRoom (void)
{
    int	k, have, got;

    /* a save cut short: its last record read past the end (as zeros, below) */
    if (save_p > saveend)
	I_Error ("Bad savegame");
    if (saveend - save_p >= OOSAVEROOM)
	return;
    k = (int)(save_p - savebuf) & ~3;
    have = (int)(saveend - savebuf) - k;
    memmove (savebuf, savebuf + k, (size_t)have);
    save_p -= k;
    saveend = savebuf + have;
    savedone += k;
    got = (int)M_Read (savefd, saveend, (int32_t)OOSAVEBUF - have);
    if (got > 0)
	saveend += got;
    memset (saveend, 0, (size_t)(OOSAVEBUF - (int)(saveend - savebuf)));
}

void P_LoadClose (void)
{
    M_OOClose (savefd);
    savefd = -1;
}

/* OO-2: a thing's number, for the save: its place among the things, in the think order, from 1; 0 for none, or one no
   longer in the game */
/* OO-2: the things numbered once a save, sorted by address, so a number is a binary search (D10's review: a walk
   of the thinkers for each one took 2.8 s on the card). Made at a save's first number, freed by P_SaveClose. */
typedef struct thingnum_s
{
    mobj_t*	mo;
    int		n;
} thingnum_t;

static int		numthingnums;

static int P_ThingNumCmp (const void* a, const void* b)
{
    uintptr_t	x = (uintptr_t)((const thingnum_t *)a)->mo;
    uintptr_t	y = (uintptr_t)((const thingnum_t *)b)->mo;

    return x < y ? -1 : x > y;
}

static int P_ThingNum (mobj_t* mo)
{
    thinker_t*	th;
    int		n = 0;
    int		lo, hi, mid;

    if (!mo)
	return 0;
    if (!thingnums)
    {
	for (th = thinkercap.next ; th != &thinkercap ; th = th->next)
	    if (th->function.acp1 == (actionf_p1)P_MobjThinker)
		n++;
	/* one object, at most 64 KB on the card: past that, the walk */
	if (n > 0 && (int32_t)n * (int32_t)sizeof(thingnum_t) <= 65535
	    && (thingnums = malloc ((size_t)n * sizeof(thingnum_t))))
	{
	    numthingnums = 0;
	    for (th = thinkercap.next ; th != &thinkercap ; th = th->next)
		if (th->function.acp1 == (actionf_p1)P_MobjThinker)
		{
		    thingnums[numthingnums].mo = (mobj_t *)th;
		    thingnums[numthingnums].n = numthingnums + 1;
		    numthingnums++;
		}
	    qsort (thingnums, (size_t)numthingnums, sizeof(thingnum_t), P_ThingNumCmp);
	}
	n = 0;
    }
    if (thingnums)
    {
	lo = 0;
	hi = numthingnums - 1;
	while (lo <= hi)
	{
	    mid = lo + (hi - lo) / 2;
	    if ((uintptr_t)thingnums[mid].mo == (uintptr_t)mo)
		return thingnums[mid].n;
	    if ((uintptr_t)thingnums[mid].mo < (uintptr_t)mo)
		lo = mid + 1;
	    else
		hi = mid - 1;
	}
	return 0;
    }
    for (th = thinkercap.next ; th != &thinkercap ; th = th->next)
	if (th->function.acp1 == (actionf_p1)P_MobjThinker)
	{
	    n++;
	    if ((mobj_t *)th == mo)
		return n;
	}
    return 0;
}



//
// P_ArchivePlayers
//
void P_ArchivePlayers (void)
{
    int		i;
    int		j;
    player_t*	dest;
		
    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (!playeringame[i])
	    continue;
	
	P_SaveRoom ();	/* OO-2: here and before each record below */
	PADSAVEP();

	dest = (player_t *)save_p;
	memcpy (dest,&players[i],sizeof(player_t));
	save_p += sizeof(player_t);
	for (j=0 ; j<NUMPSPRITES ; j++)
	{
	    if (dest->psprites[j].state)
	    {
		dest->psprites[j].state 
		    = (state_t *)(dest->psprites[j].state-states);
	    }
	}
    }
}



//
// P_UnArchivePlayers
//
void P_UnArchivePlayers (void)
{
    int		i;
    int		j;
	
    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (!playeringame[i])
	    continue;
	
	P_LoadRoom ();	/* OO-2: here and before each record below */
	PADSAVEP();

	memcpy (&players[i],save_p, sizeof(player_t));
	save_p += sizeof(player_t);
	
	// will be set when unarc thinker
	players[i].mo = NULL;	
	players[i].message = NULL;
	players[i].attacker = NULL;

	for (j=0 ; j<NUMPSPRITES ; j++)
	{
	    if (players[i]. psprites[j].state)
	    {
		players[i]. psprites[j].state 
		    = &states[ (int)(intptr_t)players[i].psprites[j].state ];	/* OO-2: by intptr_t, here and below: the pointer holds an index */
	    }
	}
    }
}


//
// P_ArchiveWorld
//
void P_ArchiveWorld (void)
{
    int			i;
    int			j;
    sector_t*		sec;
    line_t*		li;
    side_t*		si;
    short*		put;
	
    put = (short *)save_p;
    
    // do sectors
    for (i=0, sec = sectors ; i<numsectors ; i++,sec++)
    {
	save_p = (byte *)put;	/* OO-2: here and for each line */
	P_SaveRoom ();
	put = (short *)save_p;
	*put++ = sec->floorheight >> FRACBITS;
	*put++ = sec->ceilingheight >> FRACBITS;
	*put++ = sec->floorpic;
	*put++ = sec->ceilingpic;
	*put++ = sec->lightlevel;
	*put++ = sec->special;		// needed?
	*put++ = sec->tag;		// needed?
    }

    
    // do lines
    for (i=0 ; i<numlines ; i++)
    {
	save_p = (byte *)put;
	P_SaveRoom ();
	put = (short *)save_p;
	li = LINE(i);	/* OO-2: see r_state.h */
	*put++ = li->flags;
	*put++ = li->special;
	*put++ = li->tag;
	for (j=0 ; j<2 ; j++)
	{
	    if (li->sidenum[j] == -1)
		continue;
	    
	    si = &sides[li->sidenum[j]];

	    *put++ = si->textureoffset >> FRACBITS;
	    *put++ = si->rowoffset >> FRACBITS;
	    *put++ = si->toptexture;
	    *put++ = si->bottomtexture;
	    *put++ = si->midtexture;	
	}
    }
	
    save_p = (byte *)put;
}



//
// P_UnArchiveWorld
//
void P_UnArchiveWorld (void)
{
    int			i;
    int			j;
    sector_t*		sec;
    line_t*		li;
    side_t*		si;
    short*		get;
	
    get = (short *)save_p;
    
    // do sectors
    for (i=0, sec = sectors ; i<numsectors ; i++,sec++)
    {
	save_p = (byte *)get;	/* OO-2: here and for each line */
	P_LoadRoom ();
	get = (short *)save_p;
	sec->floorheight = (fixed_t)*get++ << FRACBITS;	/* OO-2: 32 bits where an int is 16 */
	sec->ceilingheight = (fixed_t)*get++ << FRACBITS;
	sec->floorpic = *get++;
	sec->ceilingpic = *get++;
	sec->lightlevel = *get++;
	sec->special = *get++;		// needed?
	sec->tag = *get++;		// needed?
	sec->specialdata = 0;
	sec->soundtarget = 0;
    }
    
    // do lines
    for (i=0 ; i<numlines ; i++)
    {
	save_p = (byte *)get;
	P_LoadRoom ();
	get = (short *)save_p;
	li = LINE(i);	/* OO-2: see r_state.h */
	li->flags = *get++;
	li->special = *get++;
	li->tag = *get++;
	for (j=0 ; j<2 ; j++)
	{
	    if (li->sidenum[j] == -1)
		continue;
	    si = &sides[li->sidenum[j]];
	    si->textureoffset = (fixed_t)*get++ << FRACBITS;
	    si->rowoffset = (fixed_t)*get++ << FRACBITS;
	    si->toptexture = *get++;
	    si->bottomtexture = *get++;
	    si->midtexture = *get++;
	}
    }
    save_p = (byte *)get;	
}





//
// Thinkers
//
typedef enum
{
    tc_end,
    tc_mobj

} thinkerclass_t;



//
// P_ArchiveThinkers
//
void P_ArchiveThinkers (void)
{
    thinker_t*		th;
    mobj_t*		mobj;
	
    // save off the current thinkers
    for (th = thinkercap.next ; th != &thinkercap ; th=th->next)
    {
	if (th->function.acp1 == (actionf_p1)P_MobjThinker)
	{
	    P_SaveRoom ();
	    *save_p++ = tc_mobj;
	    PADSAVEP();
	    mobj = (mobj_t *)save_p;
	    memcpy (mobj, th, sizeof(*mobj));
	    save_p += sizeof(*mobj);
	    mobj->state = (state_t *)(mobj->state - states);
	    mobj->target = (mobj_t *)(intptr_t)P_ThingNum (mobj->target);	/* OO-2: as numbers (id: lost) */
	    mobj->tracer = (mobj_t *)(intptr_t)P_ThingNum (mobj->tracer);
	    
	    if (mobj->player)
		mobj->player = (player_t *)((mobj->player-players) + 1);
	    continue;
	}
		
	// I_Error ("P_ArchiveThinkers: Unknown thinker function");
    }

    // add a terminating marker
    P_SaveRoom ();
    *save_p++ = tc_end;	
}



//
// P_UnArchiveThinkers
//
void P_UnArchiveThinkers (void)
{
    byte		tclass;
    thinker_t*		currentthinker;
    thinker_t*		next;
    mobj_t*		mobj;
    
    // remove all the current thinkers
    currentthinker = thinkercap.next;
    while (currentthinker != &thinkercap)
    {
	next = currentthinker->next;
	
	if (currentthinker->function.acp1 == (actionf_p1)P_MobjThinker)
	    P_RemoveMobj ((mobj_t *)currentthinker);
	else
	    Z_Free (currentthinker);

	currentthinker = next;
    }
    P_InitThinkers ();
	
    // read in saved thinkers
    while (1)
    {
	P_LoadRoom ();
	tclass = *save_p++;
	switch (tclass)
	{
	  case tc_end:
	    return; 	// end of list
			
	  case tc_mobj:
	    PADSAVEP();
	    mobj = Z_Malloc (sizeof(*mobj), PU_LEVEL, NULL);
	    memcpy (mobj, save_p, sizeof(*mobj));
	    save_p += sizeof(*mobj);
	    mobj->state = &states[(int)(intptr_t)mobj->state];
	    /* OO-2: the target and tracer stay numbers until P_UnArchiveOO (id: the target lost, the tracer stale) */
	    if (mobj->player)
	    {
		mobj->player = &players[(int)(intptr_t)mobj->player-1];
		mobj->player->mo = mobj;
	    }
	    P_SetThingPosition (mobj);
	    mobj->info = &mobjinfo[mobj->type];
	    /* OO-2: floorz and ceilingz as saved: P_CheckPosition's, which may be another sector's (id: its own's) */
	    mobj->thinker.function.acp1 = (actionf_p1)P_MobjThinker;
	    P_AddThinker (&mobj->thinker);
	    break;
			
	  default:
	    I_Error ("Unknown tclass %i in savegame",tclass);
	}
	
    }

}


//
// P_ArchiveSpecials
//
enum
{
    tc_ceiling,
    tc_door,
    tc_floor,
    tc_plat,
    tc_flash,
    tc_strobe,
    tc_glow,
    tc_endspecials

} specials_e;	



//
// Things to handle:
//
// T_MoveCeiling, (ceiling_t: sector_t * swizzle), - active list
// T_VerticalDoor, (vldoor_t: sector_t * swizzle),
// T_MoveFloor, (floormove_t: sector_t * swizzle),
// T_LightFlash, (lightflash_t: sector_t * swizzle),
// T_StrobeFlash, (strobe_t: sector_t *),
// T_Glow, (glow_t: sector_t *),
// T_PlatRaise, (plat_t: sector_t *), - active list
//
void P_ArchiveSpecials (void)
{
    thinker_t*		th;
    ceiling_t*		ceiling;
    vldoor_t*		door;
    floormove_t*	floor;
    plat_t*		plat;
    lightflash_t*	flash;
    strobe_t*		strobe;
    glow_t*		glow;
    int			i;
	
    // save off the current thinkers
    for (th = thinkercap.next ; th != &thinkercap ; th=th->next)
    {
	if (th->function.acv == (actionf_v)NULL)
	{
	    for (i = 0; i < MAXCEILINGS;i++)
		if (activeceilings[i] == (ceiling_t *)th)
		    break;
	    
	    if (i<MAXCEILINGS)
	    {
		P_SaveRoom ();
		*save_p++ = tc_ceiling;
		PADSAVEP();
		ceiling = (ceiling_t *)save_p;
		memcpy (ceiling, th, sizeof(*ceiling));
		save_p += sizeof(*ceiling);
		ceiling->sector = (sector_t *)(ceiling->sector - sectors);
	    }
	    else
	    {
		/* OO-2: a platform in stasis too (id: left out, though its load takes one) */
		for (i = 0; i < MAXPLATS; i++)
		    if (activeplats[i] == (plat_t *)th)
			break;
		if (i < MAXPLATS)
		{
		    P_SaveRoom ();
		    *save_p++ = tc_plat;
		    PADSAVEP();
		    plat = (plat_t *)save_p;
		    memcpy (plat, th, sizeof(*plat));
		    save_p += sizeof(*plat);
		    plat->sector = (sector_t *)(plat->sector - sectors);
		}
	    }
	    continue;
	}
			
	if (th->function.acp1 == (actionf_p1)T_MoveCeiling)
	{
	    P_SaveRoom ();
	    *save_p++ = tc_ceiling;
	    PADSAVEP();
	    ceiling = (ceiling_t *)save_p;
	    memcpy (ceiling, th, sizeof(*ceiling));
	    save_p += sizeof(*ceiling);
	    ceiling->sector = (sector_t *)(ceiling->sector - sectors);
	    continue;
	}
			
	if (th->function.acp1 == (actionf_p1)T_VerticalDoor)
	{
	    P_SaveRoom ();
	    *save_p++ = tc_door;
	    PADSAVEP();
	    door = (vldoor_t *)save_p;
	    memcpy (door, th, sizeof(*door));
	    save_p += sizeof(*door);
	    door->sector = (sector_t *)(door->sector - sectors);
	    continue;
	}
			
	if (th->function.acp1 == (actionf_p1)T_MoveFloor)
	{
	    P_SaveRoom ();
	    *save_p++ = tc_floor;
	    PADSAVEP();
	    floor = (floormove_t *)save_p;
	    memcpy (floor, th, sizeof(*floor));
	    save_p += sizeof(*floor);
	    floor->sector = (sector_t *)(floor->sector - sectors);
	    continue;
	}
			
	if (th->function.acp1 == (actionf_p1)T_PlatRaise)
	{
	    P_SaveRoom ();
	    *save_p++ = tc_plat;
	    PADSAVEP();
	    plat = (plat_t *)save_p;
	    memcpy (plat, th, sizeof(*plat));
	    save_p += sizeof(*plat);
	    plat->sector = (sector_t *)(plat->sector - sectors);
	    continue;
	}
			
	if (th->function.acp1 == (actionf_p1)T_LightFlash)
	{
	    P_SaveRoom ();
	    *save_p++ = tc_flash;
	    PADSAVEP();
	    flash = (lightflash_t *)save_p;
	    memcpy (flash, th, sizeof(*flash));
	    save_p += sizeof(*flash);
	    flash->sector = (sector_t *)(flash->sector - sectors);
	    continue;
	}
			
	if (th->function.acp1 == (actionf_p1)T_StrobeFlash)
	{
	    P_SaveRoom ();
	    *save_p++ = tc_strobe;
	    PADSAVEP();
	    strobe = (strobe_t *)save_p;
	    memcpy (strobe, th, sizeof(*strobe));
	    save_p += sizeof(*strobe);
	    strobe->sector = (sector_t *)(strobe->sector - sectors);
	    continue;
	}
			
	if (th->function.acp1 == (actionf_p1)T_Glow)
	{
	    P_SaveRoom ();
	    *save_p++ = tc_glow;
	    PADSAVEP();
	    glow = (glow_t *)save_p;
	    memcpy (glow, th, sizeof(*glow));
	    save_p += sizeof(*glow);
	    glow->sector = (sector_t *)(glow->sector - sectors);
	    continue;
	}
    }
	
    // add a terminating marker
    P_SaveRoom ();
    *save_p++ = tc_endspecials;	

}


//
// P_UnArchiveSpecials
//
void P_UnArchiveSpecials (void)
{
    byte		tclass;
    ceiling_t*		ceiling;
    vldoor_t*		door;
    floormove_t*	floor;
    plat_t*		plat;
    lightflash_t*	flash;
    strobe_t*		strobe;
    glow_t*		glow;
	
	
    // read in saved thinkers
    while (1)
    {
	P_LoadRoom ();
	tclass = *save_p++;
	switch (tclass)
	{
	  case tc_endspecials:
	    return;	// end of list
			
	  case tc_ceiling:
	    PADSAVEP();
	    ceiling = Z_Malloc (sizeof(*ceiling), PU_LEVEL, NULL);
	    memcpy (ceiling, save_p, sizeof(*ceiling));
	    save_p += sizeof(*ceiling);
	    ceiling->sector = &sectors[(int)(intptr_t)ceiling->sector];
	    ceiling->sector->specialdata = ceiling;

	    if (ceiling->thinker.function.acp1)
		ceiling->thinker.function.acp1 = (actionf_p1)T_MoveCeiling;

	    P_AddThinker (&ceiling->thinker);
	    P_AddActiveCeiling(ceiling);
	    break;
				
	  case tc_door:
	    PADSAVEP();
	    door = Z_Malloc (sizeof(*door), PU_LEVEL, NULL);
	    memcpy (door, save_p, sizeof(*door));
	    save_p += sizeof(*door);
	    door->sector = &sectors[(int)(intptr_t)door->sector];
	    door->sector->specialdata = door;
	    door->thinker.function.acp1 = (actionf_p1)T_VerticalDoor;
	    P_AddThinker (&door->thinker);
	    break;
				
	  case tc_floor:
	    PADSAVEP();
	    floor = Z_Malloc (sizeof(*floor), PU_LEVEL, NULL);
	    memcpy (floor, save_p, sizeof(*floor));
	    save_p += sizeof(*floor);
	    floor->sector = &sectors[(int)(intptr_t)floor->sector];
	    floor->sector->specialdata = floor;
	    floor->thinker.function.acp1 = (actionf_p1)T_MoveFloor;
	    P_AddThinker (&floor->thinker);
	    break;
				
	  case tc_plat:
	    PADSAVEP();
	    plat = Z_Malloc (sizeof(*plat), PU_LEVEL, NULL);
	    memcpy (plat, save_p, sizeof(*plat));
	    save_p += sizeof(*plat);
	    plat->sector = &sectors[(int)(intptr_t)plat->sector];
	    plat->sector->specialdata = plat;

	    if (plat->thinker.function.acp1)
		plat->thinker.function.acp1 = (actionf_p1)T_PlatRaise;

	    P_AddThinker (&plat->thinker);
	    P_AddActivePlat(plat);
	    break;
				
	  case tc_flash:
	    PADSAVEP();
	    flash = Z_Malloc (sizeof(*flash), PU_LEVEL, NULL);
	    memcpy (flash, save_p, sizeof(*flash));
	    save_p += sizeof(*flash);
	    flash->sector = &sectors[(int)(intptr_t)flash->sector];
	    flash->thinker.function.acp1 = (actionf_p1)T_LightFlash;
	    P_AddThinker (&flash->thinker);
	    break;
				
	  case tc_strobe:
	    PADSAVEP();
	    strobe = Z_Malloc (sizeof(*strobe), PU_LEVEL, NULL);
	    memcpy (strobe, save_p, sizeof(*strobe));
	    save_p += sizeof(*strobe);
	    strobe->sector = &sectors[(int)(intptr_t)strobe->sector];
	    strobe->thinker.function.acp1 = (actionf_p1)T_StrobeFlash;
	    P_AddThinker (&strobe->thinker);
	    break;
				
	  case tc_glow:
	    PADSAVEP();
	    glow = Z_Malloc (sizeof(*glow), PU_LEVEL, NULL);
	    memcpy (glow, save_p, sizeof(*glow));
	    save_p += sizeof(*glow);
	    glow->sector = &sectors[(int)(intptr_t)glow->sector];
	    glow->thinker.function.acp1 = (actionf_p1)T_Glow;
	    P_AddThinker (&glow->thinker);
	    break;
				
	  default:
	    I_Error ("P_UnarchiveSpecials:Unknown tclass %i "
		     "in savegame",tclass);
	}
	
    }

}


/* OO-2: what id's save leaves out, so a game loaded plays on exactly as it would have (D10, #15; the owner,
 * 2026-12-23), after id's records and their 0x1d:
 *   - the random indexes (P_Random's and M_Random's) and validcount;
 *   - the think order: a byte a thinker, 0 a thing, 1 a special saved, 2 one not (removed), then 3. id's load puts
 *     the things first and the specials after, and both draw random numbers, so the order is the game's;
 *   - each sector's things and each map block's, in their order (id's load relinks them in its own): which is met
 *     first decides collisions and splash damage, which draw random numbers too;
 *   - each sector's sound target, and each player's attacker, as thing numbers (the things' targets and tracers
 *     are numbers in their own records);
 *   - each sector's floor and ceiling heights whole (id's are only their integer parts);
 *   then 0x1e. Numbers are 2 bytes and the rest 4, low byte first. */
static void P_Put (int32_t v, int n)
{
    while (n--)
    {
	*save_p++ = (byte)v;
	v >>= 8;
    }
}

static int32_t P_Get (int n)
{
    uint32_t	v = 0;
    int		i;

    for (i = n; i--; )
	v = v << 8 | save_p[i];
    save_p += n;
    return (int32_t)v;
}

/* 0 a thing, 1 a special id's save takes (P_ArchiveSpecials), 2 neither */
static int P_ThinkKind (thinker_t* th)
{
    int	i;

    if (th->function.acp1 == (actionf_p1)P_MobjThinker)
	return 0;
    if (th->function.acv == (actionf_v)NULL)
    {
	for (i = 0; i < MAXCEILINGS; i++)
	    if (activeceilings[i] == (ceiling_t *)th)
		return 1;
	for (i = 0; i < MAXPLATS; i++)
	    if (activeplats[i] == (plat_t *)th)
		return 1;
	return 2;
    }
    if (th->function.acp1 == (actionf_p1)T_MoveCeiling || th->function.acp1 == (actionf_p1)T_VerticalDoor
	|| th->function.acp1 == (actionf_p1)T_MoveFloor || th->function.acp1 == (actionf_p1)T_PlatRaise
	|| th->function.acp1 == (actionf_p1)T_LightFlash || th->function.acp1 == (actionf_p1)T_StrobeFlash
	|| th->function.acp1 == (actionf_p1)T_Glow)
	return 1;
    return 2;
}

void P_ArchiveOO (void)
{
    thinker_t*	th;
    mobj_t*	mo;
    int		i, n;

    P_SaveRoom ();
    P_Put (rndindex, 4);
    P_Put (prndindex, 4);
    P_Put (validcount, 4);
    for (th = thinkercap.next ; th != &thinkercap ; th = th->next)
    {
	P_SaveRoom ();
	*save_p++ = (byte)P_ThinkKind (th);
    }
    *save_p++ = 3;
    for (i = 0; i < numsectors; i++)
    {
	for (mo = sectors[i].thinglist; mo; mo = mo->snext)
	{
	    P_SaveRoom ();
	    P_Put (P_ThingNum (mo), 2);
	}
	P_SaveRoom ();
	P_Put (0, 2);
    }
    n = bmapwidth * bmapheight;
    for (i = 0; i < n; i++)
	if (blocklinks[i])
	{
	    P_SaveRoom ();
	    P_Put (i, 4);
	    for (mo = blocklinks[i]; mo; mo = mo->bnext)
	    {
		P_SaveRoom ();
		P_Put (P_ThingNum (mo), 2);
	    }
	    P_Put (0, 2);
	}
    P_SaveRoom ();
    P_Put (-1, 4);
    for (i = 0; i < numsectors; i++)
    {
	P_SaveRoom ();
	P_Put (P_ThingNum (sectors[i].soundtarget), 2);
	P_Put (sectors[i].floorheight, 4);
	P_Put (sectors[i].ceilingheight, 4);
    }
    for (i = 0; i < MAXPLAYERS; i++)
	if (playeringame[i])
	    P_Put (P_ThingNum (players[i].attacker), 2);
    *save_p++ = 0x1e;
}

static mobj_t**	things;		/* loading: the things by number, from 1 */
static int	nthings;

static mobj_t* P_Thing (int32_t n)
{
    if (n < 0 || n > nthings)
	I_Error ("Bad savegame: thing %ld", (long)n);
    return n ? things[n] : NULL;
}

void P_UnArchiveOO (void)
{
    thinker_t*	th;
    thinker_t*	prev;
    thinker_t**	others;
    mobj_t*	mo;
    mobj_t*	last;
    int		i, n, nothers, a, b, kind;

    P_LoadRoom ();
    rndindex = (int)P_Get (4);
    prndindex = (int)P_Get (4);
    validcount = P_Get (4);

    /* the things by number, and the rest (specials) in the order they were loaded */
    nthings = nothers = 0;
    for (th = thinkercap.next ; th != &thinkercap ; th = th->next)
	if (th->function.acp1 == (actionf_p1)P_MobjThinker)
	    nthings++;
	else
	    nothers++;
    things = malloc ((nthings + 1) * sizeof(*things));
    others = malloc ((nothers + 1) * sizeof(*others));
    if (!things || !others)
	I_Error ("P_UnArchiveOO: no memory");
    a = b = 0;
    for (th = thinkercap.next ; th != &thinkercap ; th = th->next)
	if (th->function.acp1 == (actionf_p1)P_MobjThinker)
	    things[++a] = (mobj_t *)th;
	else
	    others[b++] = th;
    for (i = 1; i <= nthings; i++)
    {
	things[i]->target = P_Thing ((int32_t)(intptr_t)things[i]->target);
	things[i]->tracer = P_Thing ((int32_t)(intptr_t)things[i]->tracer);
    }

    /* the think order */
    prev = &thinkercap;
    a = 1;
    b = 0;
    for (;;)
    {
	P_LoadRoom ();
	kind = *save_p++;
	if (kind == 3)
	    break;
	if (kind == 2)
	    continue;
	if (kind == 0 ? a > nthings : b >= nothers)
	    I_Error ("Bad savegame: the think order");
	th = kind == 0 ? &things[a++]->thinker : others[b++];
	prev->next = th;
	th->prev = prev;
	prev = th;
    }
    if (a != nthings + 1 || b != nothers)
	I_Error ("Bad savegame: the think order");
    prev->next = &thinkercap;
    thinkercap.prev = prev;

    /* the sectors' things and the blocks', in their order */
    for (i = 0; i < numsectors; i++)
    {
	sectors[i].thinglist = last = NULL;
	for (;;)
	{
	    P_LoadRoom ();
	    if (!(mo = P_Thing (P_Get (2))))
		break;
	    mo->sprev = last;
	    mo->snext = NULL;
	    if (last)
		last->snext = mo;
	    else
		sectors[i].thinglist = mo;
	    last = mo;
	}
    }
    n = bmapwidth * bmapheight;
    for (i = 0; i < n; i++)
	blocklinks[i] = NULL;
    for (;;)
    {
	int32_t	k;

	P_LoadRoom ();
	if ((k = P_Get (4)) == -1)
	    break;
	if (k < 0 || k >= n)
	    I_Error ("Bad savegame: block %ld", (long)k);
	last = NULL;
	for (;;)
	{
	    P_LoadRoom ();
	    if (!(mo = P_Thing (P_Get (2))))
		break;
	    mo->bprev = last;
	    mo->bnext = NULL;
	    if (last)
		last->bnext = mo;
	    else
		blocklinks[k] = mo;
	    last = mo;
	}
    }
    for (i = 0; i < numsectors; i++)
    {
	P_LoadRoom ();
	sectors[i].soundtarget = P_Thing (P_Get (2));
	sectors[i].floorheight = P_Get (4);
	sectors[i].ceilingheight = P_Get (4);
    }
    for (i = 0; i < MAXPLAYERS; i++)
	if (playeringame[i])
	    players[i].attacker = P_Thing (P_Get (2));
    if (*save_p++ != 0x1e || save_p > saveend)
	I_Error ("Bad savegame");
    free (things);
    free (others);
    things = NULL;
}
