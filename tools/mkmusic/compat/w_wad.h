/* mkmusic: stand-in for Chocolate Doom's w_wad.h: lump access by name, implemented in mkmusic.c. */
#ifndef MKMUSIC_W_WAD_H
#define MKMUSIC_W_WAD_H
#include "doomtype.h"
void *W_CacheLumpName(const char *name, int tag);
void W_ReleaseLumpName(const char *name);
#endif
