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
//
//    
//-----------------------------------------------------------------------------


#ifndef __M_MISC__
#define __M_MISC__


#include "doomtype.h"
//
// MISC
//



boolean
M_WriteFile
( char const*	name,
  void*		source,
  int32_t	length );	/* OO-2: 32 bits where an int is 16 */

/* OO-2: read and write moved a whole file's length at once, and gave back the count as an int; under oocc an int
 * holds 32,767 at most. These move a 32-bit length in pieces of 16 KB and give back the bytes moved. */
int32_t M_Read (int handle, void* buf, int32_t length);
int32_t M_Write (int handle, void* buf, int32_t length);
/* OO-2: a file opened for reading or (made, emptied) for writing, and closed: for p_saveg.c, where id's door enum
 * has open and close */
int M_OOOpen (char const* name, boolean write);
int M_OOClose (int handle);

int32_t	/* OO-2: 32 bits where an int is 16 */
M_ReadFile
( char const*	name,
  byte**	buffer );

void M_ScreenShot (void);

void M_LoadDefaults (void);

void M_SaveDefaults (void);


int
M_DrawText
( int		x,
  int		y,
  boolean	direct,
  char*		string );


#endif
//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
