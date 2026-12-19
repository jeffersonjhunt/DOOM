/* How many sound objects can one program hold? Loads 1 KB samples until a load fails. */
#include <stdio.h>
#include <string.h>
#include <os.h>
static unsigned char pcm[1024];
static unsigned char args[18];
int main(void)
{
    struct snd_info si; unsigned e, obj, i, first;
    memset(pcm, 0x80, sizeof pcm);
    memset(args, 0, sizeof args);
    args[8] = 0x11; args[9] = 0x2B;            /* recorded rate 11025 Hz */
    si.len = sizeof si;
    if ((e = snd_info(&si)) != 0) { printf("sndlim: info error %u\n", e); return 1; }
    printf("sndlim: store %lu bytes, %lu free, firmware %u.%u\n", (unsigned long)si.store,
           (unsigned long)si.free, si.fw_major, si.fw_minor);
    if ((e = snd_open()) != 0) { printf("sndlim: open error %u\n", e); return 1; }
    for (i = 1; i <= 40; ++i) {
        e = snd_load(SOP_SAMPLE_LOAD, args, sizeof args, pcm, sizeof pcm, &obj, 0);
        if (e) { printf("sndlim: load %u refused, error %u (E_FULL is %u)\n", i, e, E_FULL); break; }
        if (i == 1) first = obj;
        printf("sndlim: load %u ok, handle $%04X\n", i, obj);
    }
    si.len = sizeof si; snd_info(&si);
    printf("sndlim: after the loads, store %lu bytes free\n", (unsigned long)si.free);
    e = snd_free(first);
    printf("sndlim: freed $%04X, error %u\n", first, e);
    e = snd_load(SOP_SAMPLE_LOAD, args, sizeof args, pcm, sizeof pcm, &obj, 0);
    printf("sndlim: load after a free: error %u, handle $%04X\n", e, e ? 0 : obj);
    snd_close();
    printf("sndlim: done\n");
    return 0;
}
