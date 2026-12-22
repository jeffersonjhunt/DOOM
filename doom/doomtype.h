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
//	Simple basic typedefs, isolated here to make it easier
//	 separating modules.
//    
//-----------------------------------------------------------------------------


#ifndef __DOOMTYPE__
#define __DOOMTYPE__


#ifndef __BYTEBOOL__
#define __BYTEBOOL__
// Fixed to use builtin bool type with C++.
#ifdef __cplusplus
typedef bool boolean;
#else
/* OO-2: a byte, holding 0 or 1, on both builds. oocc makes id's enum {false, true} a byte anyway, and its bool (like
 * any typedef) can't turn a non-zero value into 1 as C99's _Bool does: so each store of a value that may be neither
 * is written (x) != 0. No check finds one that isn't (requirement C5, #50). When oocc has a C99 _Bool: typedef _Bool
 * boolean. */
typedef unsigned char boolean;
enum {false, true};
#endif
typedef unsigned char byte;
#endif


#include <stdint.h>	/* OO-2: intptr_t and uintptr_t, for the places id kept a pointer in an int */

#ifdef __OOCC__
/* OO-2: id takes abs() of fixed_t values; oocc's abs() takes a 16-bit int, labs() a 32-bit long. */
#include <stdlib.h>
#undef abs
#define abs(x)	labs(x)
#endif

// Predefined with some OS.
#ifdef LINUX
#include <values.h>
#else
#define MAXCHAR		((char)0x7f)
#define MAXSHORT	((short)0x7fff)

// Max pos 32-bit int.
#define MAXINT		((int32_t)0x7fffffff)	/* OO-2: 32 bits, as id meant, where an int is 16 */
#define MAXLONG		((long)0x7fffffff)
#define MINCHAR		((char)0x80)
#define MINSHORT	((short)0x8000)

// Max negative 32-bit integer.
#define MININT		((int32_t)0x80000000)	/* OO-2: as MAXINT */
#define MINLONG		((long)0x80000000)
#endif




#endif
//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
