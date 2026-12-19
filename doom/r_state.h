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
// DESCRIPTION:
//	Refresh/render internal state variables (global).
//
//-----------------------------------------------------------------------------


#ifndef __R_STATE__
#define __R_STATE__

// Need data structure definitions.
#include "d_player.h"
#include "r_data.h"



#ifdef __GNUG__
#pragma interface
#endif



//
// Refresh internal data structures,
//  for rendering.
//

// needed for texture pegging
extern fixed_t*		textureheight;

// needed for pre rendering (fracs)
extern fixed_t*		spritewidth;

extern fixed_t*		spriteoffset;
extern fixed_t*		spritetopoffset;

extern lighttable_t*	colormaps;

extern int		viewwidth;
extern int		scaledviewwidth;
extern int		viewheight;

extern int		firstflat;

// for global animation
extern int*		flattranslation;	
extern int*		texturetranslation;	


// Sprite....
extern int		firstspritelump;
extern int		lastspritelump;
extern int		numspritelumps;



//
// Lookup tables for map data.
//
extern int		numsprites;
extern spritedef_t*	sprites;

extern int		numvertexes;
extern vertex_t*	vertexes;

extern int		numsegs;
extern seg_t*		segs;

/* OO-2: lines and segs pass 64 KB on some maps (E2M7's lines are 104 KB), and an oocc pointer steps within its bank.
 * So each is one block of whole banks (I_AllocBig), each element padded to a power of two, so none crosses a bank,
 * and an element is reached from its number by these, never by segs[i], segs+i or a pointer stepped over them. */
#ifdef __OOCC__
/* Numbers here, as oocc warns that the host's choice below is always true or false, and make oocheck fails on that.
 * Each typedef fails to compile if its element outgrows its power of two. seg_t is exactly 32 bytes, so a bank's last
 * seg includes the bank's last byte, which oocc keeps C objects from (its ABI 9.3) so that a pointer one past an
 * object stays in its bank: nothing forms such a pointer to a seg or a line, only LINE, SEG, LINENUM and SEGNUM. */
#define SEGLOG		5
#define LINELOG		6
typedef char oo_seglog[sizeof (seg_t) <= (1 << SEGLOG) ? 1 : -1];
typedef char oo_linelog[sizeof (line_t) <= (1 << LINELOG) ? 1 : -1];
#else
#define OO_LOG2(n)	((n) <= 16 ? 4 : (n) <= 32 ? 5 : (n) <= 64 ? 6 : (n) <= 128 ? 7 : 8)
#define SEGLOG		OO_LOG2 (sizeof(seg_t))
#define LINELOG		OO_LOG2 (sizeof(line_t))
#endif
#define SEG(i)		((seg_t*)((uintptr_t)segs + ((uintptr_t)(i) << SEGLOG)))
#define LINE(i)		((line_t*)((uintptr_t)lines + ((uintptr_t)(i) << LINELOG)))
#define SEGNUM(p)	((int)(((uintptr_t)(p) - (uintptr_t)segs) >> SEGLOG))
#define LINENUM(p)	((int)(((uintptr_t)(p) - (uintptr_t)lines) >> LINELOG))

extern int		numsectors;
extern sector_t*	sectors;

extern int		numsubsectors;
extern subsector_t*	subsectors;

extern int		numnodes;
extern node_t*		nodes;

extern int		numlines;
extern line_t*		lines;

extern int		numsides;
extern side_t*		sides;


//
// POV data.
//
extern fixed_t		viewx;
extern fixed_t		viewy;
extern fixed_t		viewz;

extern angle_t		viewangle;
extern player_t*	viewplayer;


// ?
extern angle_t		clipangle;

extern int*		viewangletox;
extern angle_t*		xtoviewangle;
//extern fixed_t		finetangent[FINEANGLES/2];

extern fixed_t		rw_distance;
extern angle_t		rw_normalangle;



// angle to line origin
extern int32_t		rw_angle1;	/* OO-2: 32 bits where an int is 16 */

// Segs count?
extern int		sscount;

extern visplane_t*	floorplane;
extern visplane_t*	ceilingplane;


#endif
//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
