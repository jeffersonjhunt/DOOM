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
//	Fixed point implementation.
//
//-----------------------------------------------------------------------------


static const char
rcsid[] = "$Id: m_bbox.c,v 1.1 1997/02/03 22:45:10 b1 Exp $";

#include "stdlib.h"

#include "doomtype.h"
#include "i_system.h"

#ifdef __GNUG__
#pragma implementation "m_fixed.h"
#endif
#include "m_fixed.h"

/* OO-2: on the OO-2, FixedMul and FixedDiv are assembly (src/oo2/fixed.s), and these are their C references,
 * FixedMulC and FixedDivC, which DOOMTEST compares them with (src/test/doomtest.c). The host runs these. */
#ifdef __OOCC__
#define FixedMul	FixedMulC
#define FixedDiv	FixedDivC
fixed_t FixedMulC (fixed_t a, fixed_t b);
fixed_t FixedDivC (fixed_t a, fixed_t b);
#endif




// Fixme. __USE_C_FIXED__ or something.

/* OO-2: FixedMul and FixedDiv in 32-bit arithmetic only. oocc had no long long before 1.14, and has no double; from
   1.14 it has long long, but its 64-bit multiply is a library call, and the port's code doesn't use it. The same code
   on the host and the OO-2, so the host build tests what the card runs. Spike S1 checked both against 64-bit
   arithmetic and linuxdoom's double on tens of millions of inputs (spikes/s1). */

/* The middle 32 bits of the unsigned 64-bit product: bits 16-47. */
static uint32_t FixedUMid (uint32_t a, uint32_t b)
{
    uint32_t al = a & 0xFFFFu, ah = a >> 16, bl = b & 0xFFFFu, bh = b >> 16;
    return ((al * bl) >> 16) + al * bh + ah * bl + ((ah * bh) << 16);
}

static uint32_t FixedUAbs (fixed_t x)
{
    return x < 0 ? 0u - (uint32_t)x : (uint32_t)x;
}

fixed_t
FixedMul
( fixed_t	a,
  fixed_t	b )
{
    /* id's ((long long)a * b) >> FRACBITS, its low 32 bits: a negative factor's 2^32 comes off the product. */
    uint32_t	m = FixedUMid ((uint32_t)a, (uint32_t)b);

    if (a < 0)
	m -= (uint32_t)b << 16;
    if (b < 0)
	m -= (uint32_t)a << 16;
    return (fixed_t)m;
}



//
// FixedDiv, C version.
//

fixed_t
FixedDiv
( fixed_t	a,
  fixed_t	b )
{
    if ( (abs(a)>>14) >= abs(b))
	return (a^b)<0 ? MININT : MAXINT;
    return FixedDiv2 (a,b);
}



fixed_t
FixedDiv2
( fixed_t	a,
  fixed_t	b )
{
    /* OO-2: (a << 16) / b, truncated toward zero, by shift and subtract: linuxdoom's double gives the same wherever
       the quotient fits in 32 bits, and I_Error where it doesn't. */
    uint32_t	ua = FixedUAbs (a), ub = FixedUAbs (b), r, q;
    int		i;

    if (ub == 0 || (ua >> 16) >= ub)
	I_Error("FixedDiv: divide by zero");
    r = ua >> 16;		/* below ub: the quotient's bits above 31 are 0 */
    q = ua << 16;
    for (i = 0; i < 32; i++)
    {
	r = (r << 1) | (q >> 31);
	q <<= 1;
	if (r >= ub)
	{
	    r -= ub;
	    q |= 1;
	}
    }
    /* double's range: up to 2^31 - 1 up, 2^31 down. */
    if (q > 0x80000000u || (q == 0x80000000u && (a ^ b) >= 0))
	I_Error("FixedDiv: divide by zero");
    return (a ^ b) < 0 ? (fixed_t)(0u - q) : (fixed_t)q;
}
