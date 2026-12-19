/* One Off Doom: FixedMul's quarter-square table (src/oo2/fixed.s), read from FXTAB.BIN.
 *
 * q(s) = floor(s * s / 4) for s 0-131071: 512 KB, made on the host by tools/mkfxtab.py and carried in DOOM.APP. Its
 * low words go in four banks from fx_tbank, its high words in the four after. FS_READ moves it by DMA, 32 KB a call
 * (a read can't cross a bank): about 300 ms (spike S1). Its length and 512 of its entries are checked, so a missing,
 * short or stale file is refused here, not met in FixedMul. DOOM (i_main.c) and DOOMTEST (src/test) both load it. */
#include <stdio.h>
#include <stdint.h>
#include <os.h>
#include "fxtab.h"

extern uint16_t fx_tbank;	/* fixed.s: the table's first bank */

const char* OO_FixedLoad (const char* path, char* why)
{
    void*		addr;
    unsigned		h, b, i, done, e;

    if (mem_alloc (2048u, MAF_CROSS | MAF_BANK, 0, &addr) != 0)
        return "no memory for FixedMul's table (512 KB)";
    fx_tbank = (uint16_t)((unsigned long)addr >> 16);
    if ((e = fs_open (path, FSO_READ, &h)) != 0)
    {
        sprintf (why, "can't open %.56s: error %u", path, e);
        return why;
    }
    for (b = 0; b < 16u; ++b)	/* half a bank a read */
    {
        uint8_t* to = (uint8_t*)(((unsigned long)(fx_tbank + (b >> 1)) << 16) + (b & 1u) * 32768UL);
        if ((e = fs_read (h, to, 32768u, &done)) != 0 || done != 32768u)
        {
            fs_close (h);
            sprintf (why, "%.56s is short: %lu bytes, error %u", path, b * 32768UL + done, e);
            return why;
        }
    }
    e = fs_read (h, &b, 1u, &done);	/* and nothing after */
    fs_close (h);
    if (e != 0 || done != 0)
    {
        sprintf (why, "%.56s is longer than 524288 bytes", path);
        return why;
    }
    for (i = 0; i < 512u; ++i)	/* every 256th entry, and the last */
    {
        unsigned long	s = i == 511u ? 131071UL : (unsigned long)i * 256UL + (i & 255u);
        uint32_t	want = (uint32_t)((s >> 1) * (s >> 1)) + ((s & 1u) ? (uint32_t)(s >> 1) : 0);
        uint16_t*	lo = (uint16_t*)((unsigned long)(fx_tbank + (unsigned)(s >> 15)) << 16);
        uint16_t*	hi = (uint16_t*)((unsigned long)(fx_tbank + 4u + (unsigned)(s >> 15)) << 16);
        uint32_t	got = lo[(unsigned)(s & 0x7FFFu)] | ((uint32_t)hi[(unsigned)(s & 0x7FFFu)] << 16);

        if (got != want)
        {
            sprintf (why, "%.50s is stale: q(%lu) is %lu", path, s, (unsigned long)got);
            return why;
        }
    }
    return NULL;
}
