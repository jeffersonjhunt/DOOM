/* One Off Doom: mkmusic's stand-ins for the parts of Chocolate Doom that i_oplmusic.c, midifile.c, mus2mid.c and
 * memio.c call but that are not vendored: the zone allocator, I_Realloc/I_Error, and the M_ file helpers.
 *
 * i_oplmusic.c converts MUS to MIDI, writes it to a temporary file and has midifile.c read it back. Here that file is
 * kept in memory: M_WriteFile stores it, M_fopen opens it with fmemopen, M_remove frees it. Nothing touches the disk.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "i_system.h"
#include "m_misc.h"
#include "z_zone.h"

void *Z_Malloc(int size, int tag, void *ptr)
{
    void *p;

    (void) tag;
    (void) ptr;
    p = malloc(size > 0 ? (size_t) size : 1);
    if (p == NULL)
    {
        I_Error("Z_Malloc: out of memory (%d bytes)", size);
    }
    return p;
}

void Z_Free(void *ptr)
{
    free(ptr);
}

void *I_Realloc(void *ptr, size_t size)
{
    void *p = realloc(ptr, size);

    if (p == NULL && size != 0)
    {
        I_Error("I_Realloc: out of memory (%lu bytes)", (unsigned long) size);
    }
    return p;
}

void I_Error(const char *error, ...)
{
    va_list ap;

    fprintf(stderr, "mkmusic: ");
    va_start(ap, error);
    vfprintf(stderr, error, ap);
    va_end(ap);
    fprintf(stderr, "\n");
    exit(1);
}

/* The in-memory "files": one is enough, as i_oplmusic.c writes one and reads it straight back. */

typedef struct
{
    char *name;
    void *data;
    size_t len;
} memfile_t;

static memfile_t memfile;

char *M_TempFile(const char *s)
{
    size_t n = strlen(s) + 6;
    char *name = malloc(n);

    if (name == NULL)
    {
        I_Error("M_TempFile: out of memory");
    }
    snprintf(name, n, "mem:/%s", s);
    return name;
}

boolean M_WriteFile(const char *name, const void *source, int length)
{
    M_remove(memfile.name);
    memfile.name = malloc(strlen(name) + 1);
    memfile.data = malloc(length > 0 ? (size_t) length : 1);
    if (memfile.name == NULL || memfile.data == NULL)
    {
        I_Error("M_WriteFile: out of memory");
    }
    strcpy(memfile.name, name);
    memcpy(memfile.data, source, (size_t) length);
    memfile.len = (size_t) length;
    return true;
}

FILE *M_fopen(const char *filename, const char *mode)
{
    if (memfile.name == NULL || strcmp(filename, memfile.name) != 0 || strcmp(mode, "rb") != 0 || memfile.len == 0)
    {
        return NULL;
    }
    return fmemopen(memfile.data, memfile.len, "rb");
}

int M_remove(const char *path)
{
    if (path == NULL || memfile.name == NULL || strcmp(path, memfile.name) != 0)
    {
        return -1;
    }
    free(memfile.name);
    free(memfile.data);
    memfile.name = NULL;
    memfile.data = NULL;
    memfile.len = 0;
    return 0;
}

int M_snprintf(char *buf, size_t buf_len, const char *s, ...)
{
    va_list ap;
    int result;

    if (buf_len < 1)
    {
        return 0;
    }
    va_start(ap, s);
    result = vsnprintf(buf, buf_len, s, ap);
    va_end(ap);
    if (result < 0 || (size_t) result >= buf_len)
    {
        buf[buf_len - 1] = '\0';
        result = (int) buf_len - 1;
    }
    return result;
}

boolean M_StringConcat(char *dest, const char *src, size_t dest_size)
{
    size_t offset = strlen(dest);

    if (offset > dest_size)
    {
        offset = dest_size;
    }
    snprintf(dest + offset, dest_size - offset, "%s", src);
    return strlen(src) + offset < dest_size;
}
