/* mkmusic: stand-in for Chocolate Doom's m_misc.h: only what i_oplmusic.c and midifile.c use.
 * The "files" that i_oplmusic.c writes and midifile.c reads are kept in memory (compat.c); nothing touches the disk. */
#ifndef MKMUSIC_M_MISC_H
#define MKMUSIC_M_MISC_H
#include <stdio.h>
#include <stddef.h>
#include "doomtype.h"
char *M_TempFile(const char *s);
boolean M_WriteFile(const char *name, const void *source, int length);
FILE *M_fopen(const char *filename, const char *mode);
int M_remove(const char *path);
int M_snprintf(char *buf, size_t buf_len, const char *s, ...) PRINTF_ATTR(3, 4);
boolean M_StringConcat(char *dest, const char *src, size_t dest_size);
#endif
