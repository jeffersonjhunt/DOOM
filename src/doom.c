/* DOOM: the scaffold's program (D0). D1 replaces it with id's d_main.c and an OO-2 i_ layer.
 *
 * It checks what the game will need from the card: WAD:/DOOM.WAD is there, is an IWAD, and has a directory inside
 * the file. Then it prints "doom: ready". On any error it prints "doom: FAIL ..." and returns 1. */
#include <stdio.h>
#include <os.h>

#define WAD "WAD:/DOOM.WAD"

static int fail(const char *what, unsigned e)
{
    printf("doom: FAIL %s: error %u\n", what, e);
    return 1;
}

int main(void)
{
    unsigned char head[12];
    unsigned fh, e, done;
    unsigned long size;
    long nlumps, ofs;

    printf("doom: One Off Doom, the scaffold\n");
    if ((e = fs_open(WAD, FSO_READ, &fh)) != 0) return fail(WAD, e);
    if ((e = fs_read(fh, head, 12, &done)) != 0) return fail("the header", e);
    if (done != 12) return fail("the header: a short read", 0);
    if (head[0] != 'I' || head[1] != 'W' || head[2] != 'A' || head[3] != 'D') return fail("not an IWAD", 0);
    if ((e = fs_seek(fh, 0, FSS_END, &size)) != 0) return fail("seek", e);
    fs_close(fh);
    nlumps = *(long *)(head + 4);
    ofs = *(long *)(head + 8);
    /* Inside the file, without overflow: ofs first, then the count against the room after it. */
    if (nlumps <= 0 || ofs < 12 || (unsigned long)ofs > size || (unsigned long)nlumps > (size - (unsigned long)ofs) / 16UL)
        return fail("the directory", 0);
    printf("doom: WAD %ld lumps, %lu bytes\n", nlumps, size);
    printf("doom: ready\n");
    return 0;
}
