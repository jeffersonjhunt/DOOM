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
//	Zone Memory Allocation. Neat.
//
//-----------------------------------------------------------------------------

static const char
rcsid[] = "$Id: z_zone.c,v 1.4 1997/02/03 16:47:58 b1 Exp $";

#include <string.h>	/* OO-2: memset, for ZONEPAD */
#include "z_zone.h"
#include "i_system.h"
#include "doomdef.h"

/* OO-2: zeroed bytes after every block. The column drawers read up to 127 bytes past a texture's data; past a
   block's end that read lands in the next block's header, whose pointers make the pixel depend on memory
   addresses. With the padding it reads zeros on every build (the owner, 2026-12-19, on #7). */
#define ZONEPAD		128


//
// ZONE MEMORY ALLOCATION
//
// There is never any space between memblocks,
//  and there will never be two contiguous free memblocks.
// The rover can be left pointing at a non-empty block.
//
// It is of no value to free a cachable block,
//  because it will get overwritten automatically if needed.
// 
 
#define ZONEID	0x1d4a11


typedef struct
{
    // total bytes malloced, including header
    int32_t		size;	/* OO-2: 32 bits where an int is 16 */

    // start / end cap for linked list
    memblock_t	blocklist;
    
    memblock_t*	rover;
    
} memzone_t;



memzone_t*	mainzone;	/* OO-2: the zone being worked on, one of zones[] */

/* OO-2: the zone is ZONES zones of a bank each (I_ZoneBase), since a C object never crosses a bank and an oocc
 * pointer steps within its bank: id's functions below work on mainzone, and Z_Malloc, Z_Free and the walkers pick
 * it. A block is at most a bank's room, less the headers and ZONEPAD. The owner, 2026-12-19: id's 6 MB. */
#define ZONES		96
static memzone_t*	zones[ZONES];
static int		lastzone;	/* where the last Z_Malloc found room: the next starts there */
static boolean		nopurge;	/* Z_MallocZone takes only free room, evicting nothing (Z_Malloc) */

static memzone_t* Z_ZoneOf (void* p)	/* OO-2: the zone holding p */
{
    int		k;

    for (k = 0; k < ZONES; k++)
	if ((uintptr_t)p - (uintptr_t)zones[k] < (uintptr_t)zones[k]->size)
	    return zones[k];
    I_Error ("Z_ZoneOf: %p is in no zone", p);
    return NULL;
}



//
// Z_ClearZone
//
void Z_ClearZone (memzone_t* zone)
{
    memblock_t*		block;
	
    // set the entire zone to one free block
    zone->blocklist.next =
	zone->blocklist.prev =
	block = (memblock_t *)( (byte *)zone + sizeof(memzone_t) );
    
    zone->blocklist.user = (void *)zone;
    zone->blocklist.tag = PU_STATIC;
    zone->rover = block;
	
    block->prev = block->next = &zone->blocklist;
    
    // NULL indicates a free block.
    block->user = NULL;	

    block->size = zone->size - sizeof(memzone_t);
}



//
// Z_Init
//
void Z_Init (void)
{
    memblock_t*	block;
    int32_t		size;	/* OO-2: 32 bits where an int is 16 */
    int		k;

    for (k = ZONES-1; k >= 0; k--)	/* OO-2: a zone a bank; mainzone ends as zones[0] */
    {
    zones[k] = mainzone = (memzone_t *)I_ZoneBase (k, &size);
    mainzone->size = size;

    // set the entire zone to one free block
    mainzone->blocklist.next =
	mainzone->blocklist.prev =
	block = (memblock_t *)( (byte *)mainzone + sizeof(memzone_t) );

    mainzone->blocklist.user = (void *)mainzone;
    mainzone->blocklist.tag = PU_STATIC;
    mainzone->rover = block;
	
    block->prev = block->next = &mainzone->blocklist;

    // NULL indicates a free block.
    block->user = NULL;
    
    block->size = mainzone->size - sizeof(memzone_t);
    }
}


//
// Z_Free
//
void Z_Free (void* ptr)
{
    memblock_t*		block;
    memblock_t*		other;
	
    block = (memblock_t *) ( (byte *)ptr - sizeof(memblock_t));

    if (block->id != ZONEID)
	I_Error ("Z_Free: freed a pointer without ZONEID");
    mainzone = Z_ZoneOf (block);	/* OO-2 */
		
    if (block->user > (void **)0x100)
    {
	// smaller values are not pointers
	// Note: OS-dependend?
	
	// clear the user's mark
	*block->user = 0;
    }

    // mark as free
    block->user = NULL;	
    block->tag = 0;
    block->id = 0;
	
    other = block->prev;

    if (!other->user)
    {
	// merge with previous free block
	other->size += block->size;
	other->next = block->next;
	other->next->prev = other;

	if (block == mainzone->rover)
	    mainzone->rover = other;

	block = other;
    }
	
    other = block->next;
    if (!other->user)
    {
	// merge the next free block onto the end
	block->size += other->size;
	block->next = other->next;
	block->next->prev = block;

	if (other == mainzone->rover)
	    mainzone->rover = block;
    }
}



//
// Z_Malloc
// You can pass a NULL user if the tag is < PU_PURGELEVEL.
//
#define MINFRAGMENT		64


static void*
Z_MallocZone	/* OO-2: id's Z_Malloc, in mainzone; NULL where it had no room */
( int32_t		size,	/* OO-2: 32 bits where an int is 16 */
  int		tag,
  void*		user )
{
    int32_t		asked;	/* OO-2: the size asked for, before ZONEPAD */
    int32_t		extra;	/* OO-2: 32 bits where an int is 16 */
    memblock_t*	start;
    memblock_t* rover;
    memblock_t* newblock;
    memblock_t*	base;

    if (size < 0)	/* OO-2: a size that wrapped in a 16-bit int */
	I_Error ("Z_Malloc: negative size %li", (long)size);
    asked = size;	/* OO-2: ZONEPAD zeroed bytes after it */
    size += ZONEPAD;
    size = (size + 3) & ~3;
    
    // scan through the block list,
    // looking for the first free block
    // of sufficient size,
    // throwing out any purgable blocks along the way.

    // account for size of block header
    size += sizeof(memblock_t);
    
    // if there is a free block behind the rover,
    //  back up over them
    base = mainzone->rover;
    
    if (!base->prev->user)
	base = base->prev;
	
    rover = base;
    start = base->prev;
	
    do
    {
	if (rover == start)
	{
	    // scanned all the way around the list
	    return NULL;	/* OO-2: Z_Malloc tries the next zone */
	}
	
	if (rover->user)
	{
	    if (rover->tag < PU_PURGELEVEL || nopurge)	/* OO-2: nopurge, Z_Malloc's */
	    {
		// hit a block that can't be purged,
		//  so move base past it
		base = rover = rover->next;
	    }
	    else
	    {
		// free the rover block (adding the size to base)

		// the rover can be the base block
		base = base->prev;
		Z_Free ((byte *)rover+sizeof(memblock_t));
		base = base->next;
		rover = base->next;
	    }
	}
	else
	    rover = rover->next;
    } while (base->user || base->size < size);

    
    // found a block big enough
    extra = base->size - size;
    
    if (extra >  MINFRAGMENT)
    {
	// there will be a free fragment after the allocated block
	newblock = (memblock_t *) ((byte *)base + size );
	newblock->size = extra;
	
	// NULL indicates free block.
	newblock->user = NULL;	
	newblock->tag = 0;
	newblock->prev = base;
	newblock->next = base->next;
	newblock->next->prev = newblock;

	base->next = newblock;
	base->size = size;
    }
	
    if (user)
    {
	// mark as an in use block
	base->user = user;			
	*(void **)user = (void *) ((byte *)base + sizeof(memblock_t));
    }
    else
    {
	if (tag >= PU_PURGELEVEL)
	    I_Error ("Z_Malloc: an owner is required for purgable blocks");

	// mark as in use, but unowned	
	base->user = (void *)2;		
    }
    base->tag = tag;

    // next allocation will start looking here
    mainzone->rover = base->next;	
	
    base->id = ZONEID;
    
    memset ((byte *)base + sizeof(memblock_t) + asked, 0, ZONEPAD);	/* OO-2: see ZONEPAD */
    return (void *) ((byte *)base + sizeof(memblock_t));
}

/* OO-2: the most one block can hold: a zone's room, less its headers, ZONEPAD and rounding (z_zone.h) */
int32_t Z_MaxBlock (void)
{
    return zones[0]->size - (int32_t)sizeof(memzone_t) - (int32_t)sizeof(memblock_t) - ZONEPAD - 4;
}

/* OO-2: Z_MallocZone in each zone in turn. The zone the last request found room in is tried for free room only; then
 * each zone after it, evicting cached blocks as id's rover did, and the zone that gives room is where the next request
 * starts. So eviction goes round all the zones in turn, as id's rover went round its one zone, and doesn't stay in
 * one bank while the others keep stale cache. Evicting starts at a zone's first block: id's search stops after one
 * lap from the rover, so from part-way along it can't join the blocks before the rover to those after. */
void*
Z_Malloc
( int32_t		size,
  int		tag,
  void*		user )
{
    void*	p;
    int		k;

    if (size < 0 || size > Z_MaxBlock ())
	I_Error ("Z_Malloc: %li bytes is more than a bank holds", (long)size);
    for (k = 0; k <= ZONES; k++)
    {
	mainzone = zones[(lastzone + k) % ZONES];
	nopurge = k == 0;
	if (k)	/* evicting: from the zone's first block, so all of it can be joined into one (a bank's worth) */
	    mainzone->rover = mainzone->blocklist.next;
	p = Z_MallocZone (size, tag, user);
	nopurge = false;
	if (p)
	{
	    lastzone = (lastzone + k) % ZONES;
	    return p;
	}
    }
    I_Error ("Z_Malloc: failed on allocation of %li bytes", (long)size);	/* OO-2: %li, a long is pushed as 4 bytes */
    return NULL;
}



//
// Z_FreeTags
//
static void
Z_FreeTagsZone	/* OO-2: id's Z_FreeTags, in mainzone */
( int		lowtag,
  int		hightag )
{
    memblock_t*	block;
    memblock_t*	next;
	
    for (block = mainzone->blocklist.next ;
	 block != &mainzone->blocklist ;
	 block = next)
    {
	// get link before freeing
	next = block->next;

	// free block?
	if (!block->user)
	    continue;
	
	if (block->tag >= lowtag && block->tag <= hightag)
	    Z_Free ( (byte *)block+sizeof(memblock_t));
    }
}



//
// Z_DumpHeap
// Note: TFileDumpHeap( stdout ) ?
//
void
Z_DumpHeap
( int		lowtag,
  int		hightag )
{
    memblock_t*	block;
	
    printf ("zone size: %li  location: %p\n",	/* OO-2: %li, a long is pushed as 4 bytes */
	    (long)mainzone->size,mainzone);
    
    printf ("tag range: %i to %i\n",
	    lowtag, hightag);
	
    for (block = mainzone->blocklist.next ; ; block = block->next)
    {
	if (block->tag >= lowtag && block->tag <= hightag)
	    printf ("block:%p    size:%7li    user:%p    tag:%3i\n",	/* OO-2: %li, a long is pushed as 4 bytes */
		    block, (long)block->size, block->user, block->tag);
		
	if (block->next == &mainzone->blocklist)
	{
	    // all blocks have been hit
	    break;
	}
	
	if ( (byte *)block + block->size != (byte *)block->next)
	    printf ("ERROR: block size does not touch the next block\n");

	if ( block->next->prev != block)
	    printf ("ERROR: next block doesn't have proper back link\n");

	if (!block->user && !block->next->user)
	    printf ("ERROR: two consecutive free blocks\n");
    }
}


//
// Z_FileDumpHeap
//
void Z_FileDumpHeap (FILE* f)
{
    memblock_t*	block;
	
    fprintf (f,"zone size: %li  location: %p\n",(long)mainzone->size,mainzone);	/* OO-2: %li, a long is pushed as 4 bytes */
	
    for (block = mainzone->blocklist.next ; ; block = block->next)
    {
	fprintf (f,"block:%p    size:%7li    user:%p    tag:%3i\n",	/* OO-2: %li, a long is pushed as 4 bytes */
		 block, (long)block->size, block->user, block->tag);
		
	if (block->next == &mainzone->blocklist)
	{
	    // all blocks have been hit
	    break;
	}
	
	if ( (byte *)block + block->size != (byte *)block->next)
	    fprintf (f,"ERROR: block size does not touch the next block\n");

	if ( block->next->prev != block)
	    fprintf (f,"ERROR: next block doesn't have proper back link\n");

	if (!block->user && !block->next->user)
	    fprintf (f,"ERROR: two consecutive free blocks\n");
    }
}



//
// Z_CheckHeap
//
static void Z_CheckHeapZone (void)	/* OO-2: id's Z_CheckHeap, in mainzone */
{
    memblock_t*	block;
	
    for (block = mainzone->blocklist.next ; ; block = block->next)
    {
	if (block->next == &mainzone->blocklist)
	{
	    // all blocks have been hit
	    break;
	}
	
	if ( (byte *)block + block->size != (byte *)block->next)
	    I_Error ("Z_CheckHeap: block size does not touch the next block\n");

	if ( block->next->prev != block)
	    I_Error ("Z_CheckHeap: next block doesn't have proper back link\n");

	if (!block->user && !block->next->user)
	    I_Error ("Z_CheckHeap: two consecutive free blocks\n");
    }
}




//
// Z_ChangeTag
//
void
Z_ChangeTag2
( void*		ptr,
  int		tag )
{
    memblock_t*	block;
	
    block = (memblock_t *) ( (byte *)ptr - sizeof(memblock_t));

    if (block->id != ZONEID)
	I_Error ("Z_ChangeTag: freed a pointer without ZONEID");

    if (tag >= PU_PURGELEVEL && (uintptr_t)block->user < 0x100	/* OO-2: a pointer fits no unsigned */)
	I_Error ("Z_ChangeTag: an owner is required for purgable blocks");

    block->tag = tag;
}



//
// Z_FreeMemory
//
static int32_t Z_FreeMemoryZone (void)	/* OO-2: id's Z_FreeMemory, in mainzone; a sum of block sizes */
{
    memblock_t*		block;
    int32_t		free;
	
    free = 0;
    
    for (block = mainzone->blocklist.next ;
	 block != &mainzone->blocklist;
	 block = block->next)
    {
	if (!block->user || block->tag >= PU_PURGELEVEL)
	    free += block->size;
    }
    return free;
}

/* OO-2: id's walkers, over every zone */
void Z_FreeTags (int lowtag, int hightag)
{
    int		k;

    for (k = 0; k < ZONES; k++)
    {
	mainzone = zones[k];
	Z_FreeTagsZone (lowtag, hightag);
    }
}

void Z_CheckHeap (void)
{
    int		k;

    for (k = 0; k < ZONES; k++)
    {
	mainzone = zones[k];
	Z_CheckHeapZone ();
    }
}

int32_t Z_FreeMemory (void)
{
    int		k;
    int32_t	free = 0;

    for (k = 0; k < ZONES; k++)
    {
	mainzone = zones[k];
	free += Z_FreeMemoryZone ();
    }
    return free;
}
