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
//	Here is a core component: drawing the floors and ceilings,
//	 while maintaining a per column clipping list only.
//	Moreover, the sky areas have to be determined.
//
//-----------------------------------------------------------------------------


static const char
rcsid[] = "$Id: r_plane.c,v 1.4 1997/02/03 16:47:55 b1 Exp $";

#include <stdlib.h>

#include "i_system.h"
#include "z_zone.h"
#include "w_wad.h"

#include "doomdef.h"
#include "doomstat.h"

#include "r_local.h"
#include "r_sky.h"



planefunction_t		floorfunc;
planefunction_t		ceilingfunc;

//
// opening
//

// Here comes the obnoxious "visplane".
#define MAXVISPLANES	128
/* OO-2: a block each, reached by a table, and lastvisplane is an index: the 128 of them are 84 KB, more than a
   64 KB bank, and the OO-2's pointer arithmetic stays in one bank. */
visplane_t*		visplanes[MAXVISPLANES];
int			lastvisplane;
visplane_t*		floorplane;
visplane_t*		ceilingplane;

// ?
#define MAXOPENINGS	SCREENWIDTH*64
short*			openings;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */
short*			lastopening;


//
// Clip values are the solid pixel bounding the range.
//  floorclip starts out SCREENHEIGHT
//  ceilingclip starts out -1
//
short*			floorclip;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */
short*			ceilingclip;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */

//
// spanstart holds the start of a plane span
// initialized to 0 at start
//
int*			spanstart;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */
int*			spanstop;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */

//
// texture mapping
//
lighttable_t**		planezlight;
fixed_t			planeheight;

fixed_t*		yslope;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */
fixed_t*		distscale;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */
fixed_t			basexscale;
fixed_t			baseyscale;

fixed_t*		cachedheight;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */
fixed_t*		cacheddistance;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */
fixed_t*		cachedxstep;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */
fixed_t*		cachedystep;	/* OO-2: on the heap, zeroed (R_Init): the data bank is 64 KB */



//
// R_InitPlanes
// Only at game startup.
//
void R_InitPlanes (void)
{
  // Doh!
    int		i;

    for (i=0 ; i<MAXVISPLANES ; i++)	/* OO-2: see visplanes */
    {
	visplanes[i] = Z_Malloc (sizeof(visplane_t), PU_STATIC, NULL);
	/* zeroed, as the static array was: R_MakeSpans reads the pads around bottom[], and id never writes them */
	memset (visplanes[i], 0, sizeof(visplane_t));
    }
    /* OO-2: the arrays that were static, each a zeroed block (R_AllocZeroed) */
    openings = R_AllocZeroed ((int32_t)MAXOPENINGS*sizeof(*openings));
    floorclip = R_AllocZeroed (SCREENWIDTH*sizeof(*floorclip));
    ceilingclip = R_AllocZeroed (SCREENWIDTH*sizeof(*ceilingclip));
    spanstart = R_AllocZeroed (SCREENHEIGHT*sizeof(*spanstart));
    spanstop = R_AllocZeroed (SCREENHEIGHT*sizeof(*spanstop));
    yslope = R_AllocZeroed (SCREENHEIGHT*sizeof(*yslope));
    distscale = R_AllocZeroed (SCREENWIDTH*sizeof(*distscale));
    cachedheight = R_AllocZeroed (SCREENHEIGHT*sizeof(*cachedheight));
    cacheddistance = R_AllocZeroed (SCREENHEIGHT*sizeof(*cacheddistance));
    cachedxstep = R_AllocZeroed (SCREENHEIGHT*sizeof(*cachedxstep));
    cachedystep = R_AllocZeroed (SCREENHEIGHT*sizeof(*cachedystep));
}


//
// R_MapPlane
//
// Uses global vars:
//  planeheight
//  ds_source
//  basexscale
//  baseyscale
//  viewx
//  viewy
//
// BASIC PRIMITIVE
//
void
R_MapPlane
( int		y,
  int		x1,
  int		x2 )
{
    angle_t	angle;
    fixed_t	distance;
    fixed_t	length;
    unsigned	index;
	
#ifdef RANGECHECK
    if (x2 < x1
	|| x1<0
	|| x2>=viewwidth
	|| (unsigned)y>viewheight)
    {
	I_Error ("R_MapPlane: %i, %i at %i",x1,x2,y);
    }
#endif

    if (planeheight != cachedheight[y])
    {
	cachedheight[y] = planeheight;
	distance = cacheddistance[y] = FixedMul (planeheight, yslope[y]);
	ds_xstep = cachedxstep[y] = FixedMul (distance,basexscale);
	ds_ystep = cachedystep[y] = FixedMul (distance,baseyscale);
    }
    else
    {
	distance = cacheddistance[y];
	ds_xstep = cachedxstep[y];
	ds_ystep = cachedystep[y];
    }
	
    length = FixedMul (distance,distscale[x1]);
    angle = (viewangle + xtoviewangle[x1])>>ANGLETOFINESHIFT;
    ds_xfrac = viewx + FixedMul(finecosine[angle], length);
    ds_yfrac = -viewy - FixedMul(finesine[angle], length);

    if (fixedcolormap)
	ds_colormap = fixedcolormap;
    else
    {
	index = distance >> LIGHTZSHIFT;
	
	if (index >= MAXLIGHTZ )
	    index = MAXLIGHTZ-1;

	ds_colormap = planezlight[index];
    }
	
    ds_y = y;
    ds_x1 = x1;
    ds_x2 = x2;

    // high or low detail
    PROF_SPAN(); spanfunc (); PROF_POP();	/* OO-2: the fill (P1) */
}


//
// R_ClearPlanes
// At begining of frame.
//
void R_ClearPlanes (void)
{
    int		i;
    angle_t	angle;
    
    // opening / clipping determination
    for (i=0 ; i<viewwidth ; i++)
    {
	floorclip[i] = viewheight;
	ceilingclip[i] = -1;
    }

    lastvisplane = 0;	/* OO-2: an index */
    lastopening = openings;
    
    // texture calculation
    memset (cachedheight, 0, SCREENHEIGHT*sizeof(*cachedheight));	/* OO-2: a pointer now */

    // left to right mapping
    angle = (viewangle-ANG90)>>ANGLETOFINESHIFT;
	
    // scale will be unit scale at SCREENWIDTH/2 distance
    basexscale = FixedDiv (finecosine[angle],centerxfrac);
    baseyscale = -FixedDiv (finesine[angle],centerxfrac);
}




//
// R_FindPlane
//
visplane_t*
R_FindPlane
( fixed_t	height,
  int		picnum,
  int		lightlevel )
{
    visplane_t*	check;
    int		i;	/* OO-2: visplanes is a table */
	
    if (picnum == skyflatnum)
    {
	height = 0;			// all skys map together
	lightlevel = 0;
    }
	
    for (i=0; i<lastvisplane; i++)	/* OO-2: by index; see visplanes */
    {
	check = visplanes[i];
	if (height == check->height
	    && picnum == check->picnum
	    && lightlevel == check->lightlevel)
	{
	    break;
	}
    }
    
			
    if (i < lastvisplane)
	return check;
		
    if (lastvisplane == MAXVISPLANES)
	I_Error ("R_FindPlane: no more visplanes");
		
    check = visplanes[lastvisplane++];

    check->height = height;
    check->picnum = picnum;
    check->lightlevel = lightlevel;
    check->minx = SCREENWIDTH;
    check->maxx = -1;
    
    memset (check->top,0xff,sizeof(check->top));
		
    return check;
}


//
// R_CheckPlane
//
visplane_t*
R_CheckPlane
( visplane_t*	pl,
  int		start,
  int		stop )
{
    int		intrl;
    int		intrh;
    int		unionl;
    int		unionh;
    int		x;
	
    if (start < pl->minx)
    {
	intrl = pl->minx;
	unionl = start;
    }
    else
    {
	unionl = pl->minx;
	intrl = start;
    }
	
    if (stop > pl->maxx)
    {
	intrh = pl->maxx;
	unionh = stop;
    }
    else
    {
	unionh = pl->maxx;
	intrh = stop;
    }

    for (x=intrl ; x<= intrh ; x++)
	if (pl->top[x] != 0xff)
	    break;

    if (x > intrh)
    {
	pl->minx = unionl;
	pl->maxx = unionh;

	// use the same one
	return pl;		
    }
	
    // make a new visplane
    /* OO-2: by index. id wrote past the array here when it was full; a table can't be written past safely. */
    if (lastvisplane == MAXVISPLANES)
	I_Error ("R_CheckPlane: no more visplanes");
    visplanes[lastvisplane]->height = pl->height;
    visplanes[lastvisplane]->picnum = pl->picnum;
    visplanes[lastvisplane]->lightlevel = pl->lightlevel;
    
    pl = visplanes[lastvisplane++];
    pl->minx = start;
    pl->maxx = stop;

    memset (pl->top,0xff,sizeof(pl->top));
		
    return pl;
}


//
// R_MakeSpans
//
void
R_MakeSpans
( int		x,
  int		t1,
  int		b1,
  int		t2,
  int		b2 )
{
    while (t1 < t2 && t1<=b1)
    {
	R_MapPlane (t1,spanstart[t1],x-1);
	t1++;
    }
    while (b1 > b2 && b1>=t1)
    {
	R_MapPlane (b1,spanstart[b1],x-1);
	b1--;
    }
	
    while (t2 < t1 && t2<=b2)
    {
	spanstart[t2] = x;
	t2++;
    }
    while (b2 > b1 && b2>=t2)
    {
	spanstart[b2] = x;
	b2--;
    }
}



//
// R_DrawPlanes
// At the end of each frame.
//
void R_DrawPlanes (void)
{
    visplane_t*		pl;
    int			plnum;	/* OO-2: visplanes is a table */
    int			light;
    int			x;
    int			stop;
    int			angle;
				
#ifdef RANGECHECK
    if (ds_p - drawsegs > MAXDRAWSEGS)
	I_Error ("R_DrawPlanes: drawsegs overflow (%i)",
		 ds_p - drawsegs);
    
    if (lastvisplane > MAXVISPLANES)	/* OO-2: an index */
	I_Error ("R_DrawPlanes: visplane overflow (%i)",
		 lastvisplane);
    
    if (lastopening - openings > MAXOPENINGS)
	I_Error ("R_DrawPlanes: opening overflow (%i)",
		 lastopening - openings);
#endif

    for (plnum = 0 ; plnum < lastvisplane ; plnum++)	/* OO-2: by index */
    {
	pl = visplanes[plnum];
	if (pl->minx > pl->maxx)
	    continue;

	
	// sky flat
	if (pl->picnum == skyflatnum)
	{
	    dc_iscale = pspriteiscale>>detailshift;
	    
	    // Sky is allways drawn full bright,
	    //  i.e. colormaps[0] is used.
	    // Because of this hack, sky is not affected
	    //  by INVUL inverse mapping.
	    dc_colormap = colormaps;
	    dc_texturemid = skytexturemid;
	    for (x=pl->minx ; x <= pl->maxx ; x++)
	    {
		dc_yl = pl->top[x];
		dc_yh = pl->bottom[x];

		if (dc_yl <= dc_yh)
		{
		    angle = (viewangle + xtoviewangle[x])>>ANGLETOSKYSHIFT;
		    dc_x = x;
		    dc_source = R_GetColumn(skytexture, angle);
		    PROF_COLUMN(); colfunc (); PROF_POP();	/* OO-2: the sky's fill, a part of its own (P1) */
		}
	    }
	    continue;
	}
	
	// regular flat
	ds_source = W_CacheLumpNum(firstflat +
				   flattranslation[pl->picnum],
				   PU_STATIC);
	
	planeheight = abs(pl->height-viewz);
	light = (pl->lightlevel >> LIGHTSEGSHIFT)+extralight;

	if (light >= LIGHTLEVELS)
	    light = LIGHTLEVELS-1;

	if (light < 0)
	    light = 0;

	planezlight = zlight[light];

	pl->top[pl->maxx+1] = 0xff;
	pl->top[pl->minx-1] = 0xff;
		
	stop = pl->maxx + 1;

	for (x=pl->minx ; x<= stop ; x++)
	{
	    R_MakeSpans(x,pl->top[x-1],
			pl->bottom[x-1],
			pl->top[x],
			pl->bottom[x]);
	}
	
	Z_ChangeTag (ds_source, PU_CACHE);
    }
}
