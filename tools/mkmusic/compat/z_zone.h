/* mkmusic: stand-in for Chocolate Doom's z_zone.h: the zone allocator is plain malloc here. */
#ifndef MKMUSIC_Z_ZONE_H
#define MKMUSIC_Z_ZONE_H
#include <stdio.h>
#define PU_STATIC 1
void *Z_Malloc(int size, int tag, void *ptr);
void Z_Free(void *ptr);
#endif
