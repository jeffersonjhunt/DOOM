/* One Off Doom: mkmusic's renderer, the side of opl_nuked.c that mkmusic.c drives. */
#ifndef MKMUSIC_H
#define MKMUSIC_H
#include <stddef.h>
#include <stdint.h>

#define MKMUSIC_RATE 44100

/* Run the OPL callbacks in time order, generating the chip's output between them, until no callback is left.
 * Returns mono samples (malloc'd) and their count in *count, and the time of the last callback in *end_us.
 * Stops with an error past max_us. */
/* --opl3: an OPL3 card with DMXOPTION=-opl3, rendered in stereo (OPL_RenderToEnd's count is then of samples, two a
   frame); otherwise an OPL2, in mono */
extern int mkmusic_opl3;

int16_t *OPL_RenderToEnd(size_t *count, uint64_t *end_us, uint64_t max_us);

#endif
