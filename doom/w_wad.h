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
//	WAD I/O functions.
//
//-----------------------------------------------------------------------------


#ifndef __W_WAD__
#define __W_WAD__

#include "doomtype.h"	/* OO-2: int32_t */


#ifdef __GNUG__
#pragma interface
#endif


//
// TYPES
//
typedef struct
{
    // Should be "IWAD" or "PWAD".
    char		identification[4];		
    int32_t			numlumps;	/* OO-2: 32 bits where an int is 16 */
    int32_t			infotableofs;	/* OO-2: 32 bits where an int is 16 */
    
} wadinfo_t;


typedef struct
{
    int32_t			filepos;	/* OO-2: 32 bits where an int is 16 */
    int32_t			size;	/* OO-2: 32 bits where an int is 16 */
    char		name[8];
    
} filelump_t;

//
// WADFILE I/O related stuff.
//
typedef struct
{
    char	name[8];
    int		handle;
    int32_t		position;	/* OO-2: 32 bits where an int is 16 */
    int32_t		size;	/* OO-2: 32 bits where an int is 16 */
} lumpinfo_t;


extern	void**		lumpcache;
extern	lumpinfo_t*	lumpinfo;
extern	int		numlumps;

void    W_InitMultipleFiles (char** filenames);
void    W_Reload (void);

int	W_CheckNumForName (char* name);
int	W_GetNumForName (char* name);

int32_t	W_LumpLength (int lump);	/* OO-2: 32 bits where an int is 16 */
void    W_ReadLump (int lump, void *dest);
void    W_ReadLumpPart (int lump, int32_t offset, int32_t length, void *dest);	/* OO-2: w_wad.c */

void*	W_CacheLumpNum (int lump, int tag);
void*	W_CacheLumpName (char* name, int tag);




#endif
//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
