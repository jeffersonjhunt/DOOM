/* mkmusic: stand-in for Chocolate Doom's i_system.h: only what midifile.c uses. */
#ifndef MKMUSIC_I_SYSTEM_H
#define MKMUSIC_I_SYSTEM_H
#include <stddef.h>
#include "doomtype.h"
void *I_Realloc(void *ptr, size_t size);
void I_Error(const char *error, ...) PRINTF_ATTR(1, 2) NORETURN;
#endif
