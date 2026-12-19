/* S3: reading the WAD.
 *
 * DOOM.WAD is on WAD:, a read-only OOFS volume of its own, mounted at boot. This opens it, reads its directory, reads
 * lumps into mem_alloc blocks (a lump over 64 KB into one block across banks, in reads that never cross one), times
 * each step, and prints the lump count, E1M1's lumps and the CRC-32 of three lumps for s3.test (made by mktest.py
 * from the same WAD on the host) to compare. "s3: FAIL ..." on any error. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <os.h>

#define WAD "WAD:/DOOM.WAD"

struct lump { int32_t pos, size; char name[8]; };

static unsigned fh;
static struct lump *dir;
static unsigned nlumps;
static unsigned long wadsize;
static uint32_t crctab[256];

static int fail(const char *what, unsigned e)
{
    printf("s3: FAIL %s: error %u\n", what, e);
    return 0;
}

static int find(const char *name, unsigned from)
{
    char n[8];
    unsigned i;
    memset(n, 0, 8);
    strncpy(n, name, 8);
    for (i = from; i < nlumps; ++i)
        if (memcmp(dir[i].name, n, 8) == 0)
            return (int)i;
    return -1;
}

/* size bytes from the file's position to addr, a 24-bit address: reads of at most 32 KB that never cross a bank. */
static int readto(unsigned long addr, unsigned long size)
{
    unsigned e, done, n;
    while (size) {
        unsigned long room = 0x10000UL - (addr & 0xFFFFUL);
        n = (unsigned)(size < 32768UL ? size : 32768UL);
        if (n > room) n = (unsigned)room;
        if ((e = fs_read(fh, (void *)addr, n, &done)) != 0 || done != n)
            return fail("read", e ? e : 1u);
        addr += n;
        size -= n;
    }
    return 1;
}

/* Lump i into a new block, whole pages, across banks if it is over 64 KB; its address, or 0. */
static unsigned long load(unsigned i)
{
    void *p;
    unsigned long size = (unsigned long)dir[i].size, pages = (size + 255UL) / 256UL;
    unsigned e;
    if (dir[i].pos < 0 || dir[i].size < 0 || (unsigned long)dir[i].pos + size > wadsize) {
        printf("s3: FAIL lump %u: %ld bytes at %ld, past the file's end\n", i, (long)dir[i].size, (long)dir[i].pos);
        return 0;
    }
    if (pages == 0) pages = 1;
    if ((e = mem_alloc((unsigned)pages, size > 0x10000UL ? MAF_CROSS : 0u, 0, &p)) != 0) { fail("mem_alloc", e); return 0; }
    if ((e = fs_seek(fh, dir[i].pos, FSS_SET, 0)) != 0) { fail("seek", e); mem_free(p); return 0; }
    if (!readto((unsigned long)p, size)) { mem_free(p); return 0; }
    return (unsigned long)p;
}

static uint32_t crc32(unsigned long addr, unsigned long size)
{
    uint32_t c = 0xFFFFFFFFUL;
    while (size--) {
        c = crctab[(unsigned)((c ^ *(uint8_t *)addr) & 0xFFu)] ^ (c >> 8);
        ++addr;     /* an unsigned long carries into the bank, as a pointer's arithmetic wouldn't */
    }
    return c ^ 0xFFFFFFFFUL;
}

static int crc_of(const char *name, unsigned from)
{
    int i = find(name, from);
    unsigned long a;
    if (i < 0) { printf("s3: FAIL no lump %s\n", name); return 0; }
    if ((a = load((unsigned)i)) == 0) return 0;
    printf("s3: crc %s %ld bytes %08lX\n", name, (long)dir[i].size, (unsigned long)crc32(a, (unsigned long)dir[i].size));
    mem_free((void *)a);
    return 1;
}

int main(void)
{
    char head[12];
    unsigned e, done, i, j;
    unsigned long t0, ms, total, ofs;
    int m;
    void *buf;

    for (i = 0; i < 256u; ++i) {
        uint32_t c = i;
        for (j = 0; j < 8u; ++j) c = (c & 1u) ? 0xEDB88320UL ^ (c >> 1) : c >> 1;
        crctab[i] = c;
    }

    t0 = tm_ms();
    if ((e = fs_open(WAD, FSO_READ, &fh)) != 0) return fail(WAD, e), 1;
    ms = tm_ms() - t0;
    if ((e = fs_read(fh, head, 12, &done)) != 0 || done != 12 || memcmp(head, "IWAD", 4) != 0)
        return fail("header", e ? e : 1u), 1;
    if ((e = fs_seek(fh, 0, FSS_END, &wadsize)) != 0) return fail("seek", e), 1;
    /* A directory the program can hold: one malloc block, under 64 KB (size_t is 16 bits), and inside the file. */
    if (*(int32_t *)(head + 4) <= 0 || *(int32_t *)(head + 4) > 4000L || *(int32_t *)(head + 8) < 12L
        || (unsigned long)*(int32_t *)(head + 8) + (unsigned long)*(int32_t *)(head + 4) * 16UL > wadsize)
        return fail("the header's directory", 0), 1;
    nlumps = (unsigned)*(int32_t *)(head + 4);
    ofs = (unsigned long)*(int32_t *)(head + 8);
    printf("s3: open %lu ms\n", ms);

    t0 = tm_ms();
    dir = malloc((size_t)((unsigned long)nlumps * sizeof *dir));     /* under 64,000 bytes: checked above */
    if (!dir) return fail("no memory for the directory", 0), 1;
    if ((e = fs_seek(fh, (long)ofs, FSS_SET, 0)) != 0) return fail("seek", e), 1;
    if (!readto((unsigned long)dir, (unsigned long)nlumps * sizeof *dir)) return 1;
    printf("s3: directory %u bytes in %lu ms\n", nlumps * (unsigned)sizeof *dir, tm_ms() - t0);
    printf("s3: %u lumps\n", nlumps);

    /* The sequential speed: the first 1 MB of the file, into one 64 KB block, 32 KB a read. */
    if ((e = mem_alloc(256u, 0, 0, &buf)) != 0) return fail("mem_alloc", e), 1;
    if ((e = fs_seek(fh, 0, FSS_SET, 0)) != 0) return fail("seek", e), 1;
    t0 = tm_ms();
    for (i = 0; i < 32u; ++i)
        if (!readto((unsigned long)buf, 32768UL)) return 1;
    ms = tm_ms() - t0;
    printf("s3: read 1024 KB in %lu ms, %lu KB/s\n", ms, ms ? 1024000UL / ms : 0UL);
    mem_free(buf);

    /* E1M1: its marker, then the ten lumps after it. */
    if ((m = find("E1M1", 0)) < 0 || (unsigned)m + 10u >= nlumps) return fail("no E1M1 and ten lumps after it", 0), 1;
    t0 = tm_ms();
    total = 0;
    for (i = 1; i <= 10u; ++i) {
        unsigned long a = load((unsigned)m + i);
        if (!a) return 1;
        total += (unsigned long)dir[m + i].size;
        mem_free((void *)a);
    }
    printf("s3: E1M1 10 lumps %lu bytes in %lu ms\n", total, tm_ms() - t0);

    if (!crc_of("PLAYPAL", 0) || !crc_of("SIDEDEFS", (unsigned)m) || !crc_of("TITLEPIC", 0)) return 1;
    fs_close(fh);
    printf("s3: done\n");
    return 0;
}
