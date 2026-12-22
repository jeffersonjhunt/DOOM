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
//	System specific interface stuff.
//
//-----------------------------------------------------------------------------


#ifndef __I_SYSTEM__
#define __I_SYSTEM__

#include "d_ticcmd.h"
#include "d_event.h"

#ifdef __GNUG__
#pragma interface
#endif


// Called by DoomMain.
void I_Init (void);

// Called by startup code
// to get the ammount of memory to malloc
// for the zone management.
byte*	I_ZoneBase (int n, int32_t *size);	/* OO-2: the nth of the zone's banks (z_zone.c), and its size */
#ifdef __OOCC__
void	OO_StackPaint (void);	/* OO-2: the stack's deepest use, reported at exit (src/oo2/i_system.c) */
void	OO_FixedInit (void);	/* OO-2: FixedMul's table, from DOOM.APP (src/oo2/i_system.c) */
#endif


// Called by D_DoomLoop,
// returns current time in tics.
int32_t I_GetTime (void);	/* OO-2: 32 bits where an int is 16 */


//
// Called by D_DoomLoop,
// called before processing any tics in a frame
// (just after displaying a frame).
// Time consuming syncronous operations
// are performed here (joystick reading).
// Can call D_PostEvent.
//
void I_StartFrame (void);


//
// Called by D_DoomLoop,
// called before processing each tic in a frame.
// Quick syncronous operations are performed here.
// Can call D_PostEvent.
void I_StartTic (void);

// Asynchronous interrupt functions should maintain private queues
// that are read by the synchronous functions
// to be converted into events.

// Either returns a null ticcmd,
// or calls a loadable driver to build it.
// This ticcmd will then be modified by the gameloop
// for normal input.
ticcmd_t* I_BaseTiccmd (void);


// Called by M_Responder when quit is selected.
// Clean exit, displays sell blurb.
void I_Quit (void);


// Allocates from low memory under dos,
// just mallocs under unix
byte* I_AllocLow (int32_t length);	/* OO-2: 32 bits where an int is 16 */

/* OO-2: a zeroed block of length bytes that may pass 64 KB (on the OO-2, whole banks from the bank's start), for
 * lines and segs (r_state.h); freed by I_FreeBig, which takes NULL */
void* I_AllocBig (int32_t length);
void I_FreeBig (void* p);

void I_Tactile (int on, int off, int total);


void I_Error (char *error, ...)
#if defined(__clang__) || defined(__GNUC__) || defined(__OOCC__)
    __attribute__ ((format (printf, 1, 2)))	/* OO-2: so oocc checks its formats (make oocheck, #50) */
#endif
    ;


#endif
//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
