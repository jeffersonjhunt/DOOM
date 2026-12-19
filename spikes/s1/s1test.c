/* S1: the assembly against its C references, then timed. Prints "s1: PASS" only if every comparison matched and
 * each compared something; "s1: FAIL ..." at the first that didn't. The timings are machine time (tm_ms), at the
 * OO-2's 10.23 MHz: 10,230 cycles a millisecond. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <os.h>
#include "fixref.h"

#define KHZ 10230UL

static unsigned long rs = 2463534242UL;
static uint32_t rnd(void)
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return (uint32_t)rs;
}

static const int32_t edge[] = { 0, 1, -1, 2, -2, 65535L, 65536L, 65537L, -65535L, -65536L, -65537L, 0x7FFFL, 0x8000L,
                                0x7FFFFFFFL, (-0x7FFFFFFFL - 1), (-0x7FFFFFFFL), 0x40000000L, -0x40000000L,
                                6553600L, 0x3FFFL, 0x4000L, 0xFFFFFFL };
#define NEDGE (sizeof edge / sizeof edge[0])

static int32_t pick(void)
{
    switch ((unsigned)(rnd() & 3)) {
    case 0: return edge[(unsigned)(rnd() % NEDGE)];
    case 1: return (int32_t)rnd();
    case 2: return (int32_t)(rnd() % 0x40000UL) - 0x20000L;   /* within 17 bits: the skipped products */
    default: return (int32_t)rnd() >> (unsigned)(rnd() % 31);
    }
}

static unsigned failed;
static void fail(const char *what, int32_t a, int32_t b, int32_t got, int32_t want)
{
    if (failed++ < 5)
        printf("s1: FAIL %s(%ld, %ld) = %ld, not %ld\n", what, (long)a, (long)b, (long)got, (long)want);
}

/* The quarter-square table, q(s) = floor(s * s / 4) for s 0-131071, as fixed.s reads it: 512 KB, made on the host by
 * tools/mkfxtab.py, read into eight banks by FS_READ, which OODOS moves by DMA (32 KB a call: a read can't cross a
 * bank). Its length and 512 of its entries are checked, so a short or stale file fails here, not in FixedMul. */
#define FXTAB "DOOM:/FXTAB.BIN"
static int fx_init(void)
{
    void *addr;
    unsigned h, b, i, done, e;
    unsigned long t0 = tm_ms(), total = 0;

    if (mem_alloc(2048u, MAF_CROSS | MAF_BANK, 0, &addr) != 0) {
        printf("s1: FAIL no memory for the table\n");
        return 0;
    }
    fx_tbank = (uint16_t)((unsigned long)addr >> 16);
    if ((e = fs_open(FXTAB, FSO_READ, &h)) != 0) {
        printf("s1: FAIL %s: error %u\n", FXTAB, e);
        return 0;
    }
    for (b = 0; b < 16u; ++b) {         /* half a bank a read */
        uint8_t *to = (uint8_t *)(((unsigned long)(fx_tbank + (b >> 1)) << 16) + (b & 1u) * 32768UL);
        if ((e = fs_read(h, to, 32768u, &done)) != 0 || done != 32768u) {
            printf("s1: FAIL %s: read %u, error %u, %u bytes\n", FXTAB, b, e, done);
            fs_close(h);
            return 0;
        }
        total += done;
    }
    e = fs_read(h, &b, 1u, &done);      /* and nothing after */
    fs_close(h);
    if (e != 0 || done != 0) {
        printf("s1: FAIL %s: longer than 524288 bytes\n", FXTAB);
        return 0;
    }
    printf("s1: table in banks $%02X-$%02X, %lu bytes read in %lu ms\n", fx_tbank, fx_tbank + 7, total, tm_ms() - t0);
    for (i = 0; i < 512u; ++i) {        /* every 256th entry, and the last */
        unsigned long s = i == 511u ? 131071UL : (unsigned long)i * 256UL + (i & 255u);
        uint32_t want = (uint32_t)((s >> 1) * (s >> 1)) + ((s & 1u) ? (uint32_t)(s >> 1) : 0);  /* floor(s^2/4) */
        uint16_t *lo = (uint16_t *)((unsigned long)(fx_tbank + (unsigned)(s >> 15)) << 16);
        uint16_t *hi = (uint16_t *)((unsigned long)(fx_tbank + 4u + (unsigned)(s >> 15)) << 16);
        uint32_t got = lo[(unsigned)(s & 0x7FFFu)] | ((uint32_t)hi[(unsigned)(s & 0x7FFFu)] << 16);
        if (got != want) {
            printf("s1: FAIL %s: q(%lu) is %lu, not %lu\n", FXTAB, s, (unsigned long)got, (unsigned long)want);
            return 0;
        }
    }
    return 1;
}

static void check_fixed(void)
{
    unsigned long n = 0, i, j;
    int32_t a, b;

    for (i = 0; i < NEDGE; ++i)
        for (j = 0; j < NEDGE; ++j) {
            a = edge[i];
            b = edge[j];
            if (FixedMul(a, b) != FixedMulRef(a, b)) fail("FixedMul", a, b, FixedMul(a, b), FixedMulRef(a, b));
            ++n;
            if (a == (-0x7FFFFFFFL - 1) && b == 0) continue;   /* id's I_Error */
            if (FixedDiv(a, b) != FixedDivRef(a, b)) fail("FixedDiv", a, b, FixedDiv(a, b), FixedDivRef(a, b));
            ++n;
        }
    for (i = 0; i < 10000UL; ++i) {
        a = pick();
        b = pick();
        if (FixedMul(a, b) != FixedMulRef(a, b)) fail("FixedMul", a, b, FixedMul(a, b), FixedMulRef(a, b));
        ++n;
        if (a == (-0x7FFFFFFFL - 1) && b == 0) continue;
        if (FixedDiv(a, b) != FixedDivRef(a, b)) fail("FixedDiv", a, b, FixedDiv(a, b), FixedDivRef(a, b));
        ++n;
    }
    printf("s1: fixed: %lu compared, %u mismatched\n", n, failed);
    if (n == 0) fail("fixed: nothing compared", 0, 0, 0, 0);
}

/* The column loops: two copies of a strip, the same random columns drawn into each by the assembly and by C. */
#define STRIP 4352u     /* 272 rows of 16 */
static uint8_t *da, *dc, *src, *cmap;
static uint16_t *cmap2;

static void check_cols(void)
{
    unsigned t, i, written = 0, differ = 0, changed = 0;
    unsigned long n = 0;
    uint8_t first = 0;

    for (i = 0; i < 130u; ++i) src[i] = (uint8_t)rnd();
    for (i = 0; i < 256u; ++i) { cmap[i] = (uint8_t)rnd(); cmap2[i] = (uint16_t)(cmap[i] * 257u); }
    for (i = 0; i < STRIP; ++i) da[i] = dc[i] = (uint8_t)(i * 7u + 0x5A);
    for (t = 0; t < 400u; ++t) {
        unsigned x = (unsigned)(rnd() % 15u), count = (unsigned)(rnd() % 256u), low = t & 1u;
        int32_t frac = (int32_t)rnd(), step = (int32_t)rnd() >> (unsigned)(rnd() % 24u);
        if (low) {
            ColLow(da + x, src, cmap2, count, frac, step);
            ColLowRef(dc + x, src, cmap, count, frac, step);
        } else {
            ColFull(da + x, src, cmap, count, frac, step);
            ColFullRef(dc + x, src, cmap, count, frac, step);
        }
        for (i = 0; i < STRIP; ++i) {
            ++n;
            if (da[i] != dc[i]) {
                if (failed++ < 5)
                    printf("s1: FAIL %s x %u count %u frac %ld step %ld: byte %u is %u, not %u\n",
                           low ? "ColLow" : "ColFull", x, count, (long)frac, (long)step, i, da[i], dc[i]);
                memcpy(da, dc, STRIP);
                break;
            }
        }
        if (count) {    /* a test that compares nothing fails: both must have drawn, and drawn different pixels */
            unsigned last = x + 16u * (count - 1u);
            if (da[last] != (uint8_t)(last * 7u + 0x5A) || dc[last] != (uint8_t)(last * 7u + 0x5A)) ++changed;
            if (!written++) first = dc[x];
            else if (dc[last] != first) ++differ;
        }
    }
    printf("s1: columns: %lu bytes compared, %u columns drawn, %u mismatched\n", n, written, failed);
    if (n == 0 || written == 0 || differ == 0 || changed == 0) fail("columns: nothing compared", 0, 0, 0, 0);
}

/* --- timing --- */
#define NT 2000u
static int32_t ta[NT], tb[NT];
static volatile int32_t sink;

static int32_t Nop(int32_t a, int32_t b) { return a ^ b; }

typedef int32_t (*fn2)(int32_t, int32_t);
static unsigned long run(fn2 f)
{
    unsigned i;
    int32_t acc = 0;
    unsigned long t0 = tm_ms();
    for (i = 0; i < NT; ++i) acc += f(ta[i], tb[i]);
    sink = acc;
    return tm_ms() - t0;
}

static void report(const char *what, fn2 f, unsigned long base)
{
    unsigned long ms = run(f);
    unsigned long cyc = ms > base ? (ms - base) * KHZ / NT : 0;
    printf("s1: %-34s %4lu ms per %u, about %lu cycles a call\n", what, ms, NT, cyc);
}

static void time_fixed(void)
{
    unsigned i;
    unsigned long base;

    base = run(Nop);
    printf("s1: the timing loop alone: %lu ms per %u calls\n", base, NT);

    for (i = 0; i < NT; ++i) { ta[i] = (int32_t)rnd(); tb[i] = (int32_t)rnd(); }
    report("FixedMul, both 32-bit", FixedMul, base);
    report("FixedMulRef (C), both 32-bit", FixedMulRef, base);
    for (i = 0; i < NT; ++i) { ta[i] = (int32_t)rnd() >> 8; tb[i] = (int32_t)(rnd() % 65536UL); }
    report("FixedMul, b a fraction (0-65535)", FixedMul, base);
    for (i = 0; i < NT; ++i) { ta[i] = (int32_t)(rnd() % 0x2000000UL) - 0x1000000L; tb[i] = (int32_t)(rnd() % 0x20000UL) - 0x10000L; }
    report("FixedMul, |a|<2^24, |b|<2^16 (sine)", FixedMul, base);

    for (i = 0; i < NT; ++i) { tb[i] = (int32_t)(rnd() % 65535UL) + 1; ta[i] = (int32_t)(rnd() % ((uint32_t)tb[i] << 13)); }
    report("FixedDiv, |b| < 65536", FixedDiv, base);
    report("FixedDivRef (C), |b| < 65536", FixedDivRef, base);
    for (i = 0; i < NT; ++i) { tb[i] = (int32_t)(rnd() % 0x3FFF0000UL) + 65536L; ta[i] = (int32_t)(rnd() & 0x7FFFFFFFUL); }
    report("FixedDiv, |b| >= 65536", FixedDiv, base);
    report("FixedDivRef (C), |b| >= 65536", FixedDivRef, base);
}

static void time_cols(void)
{
    unsigned c;
    unsigned long t0, ms, px = 200UL * 168UL;

    t0 = tm_ms();
    for (c = 0; c < 200u; ++c) ColFull(da + (c & 15u), src, cmap, 168, (int32_t)c << 12, 0x9000L);
    ms = tm_ms() - t0;
    printf("s1: ColFull 200 x 168: %lu ms, about %lu cycles a pixel\n", ms, ms * KHZ / px);
    t0 = tm_ms();
    for (c = 0; c < 200u; ++c) ColLow(da + (c & 15u), src, cmap2, 168, (int32_t)c << 12, 0x9000L);
    ms = tm_ms() - t0;
    printf("s1: ColLow 200 x 168 (x2 wide): %lu ms, about %lu cycles a pair\n", ms, ms * KHZ / px);
    t0 = tm_ms();
    for (c = 0; c < 200u; ++c) ColFullRef(dc + (c & 15u), src, cmap, 168, (int32_t)c << 12, 0x9000L);
    ms = tm_ms() - t0;
    printf("s1: ColFullRef (C) 200 x 168: %lu ms, about %lu cycles a pixel\n", ms, ms * KHZ / px);
}

int main(void)
{
    da = malloc(STRIP);
    dc = malloc(STRIP);
    src = malloc(130u);
    cmap = malloc(256u);
    cmap2 = malloc(512u);
    if (!da || !dc || !src || !cmap || !cmap2) {
        printf("s1: FAIL no memory\n");
        return 1;
    }
    if (!fx_init())
        return 1;
    check_fixed();
    check_cols();
    if (failed) {
        printf("s1: FAIL %u mismatches\n", failed);
        return 1;
    }
    time_fixed();
    time_cols();
    printf("s1: PASS\n");
    return 0;
}
