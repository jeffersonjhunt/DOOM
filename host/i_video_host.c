/* One Off Doom: the host build's video, headless, and the per-tic checksum the demo tests compare.
 *
 * Built with id's code twice: in the port's host build (make host), and in the reference build of id's code with
 * the minimal patch (tools/ref, make goldens). Both print the same lines, so they can be compared tic for tic.
 *
 * With DOOMSUM set in the environment, I_StartFrame prints one line per frame while a level is on:
 *     tic N rnd R mobjs M sum S
 * R is P_Random's index; M the map objects; S an FNV-1a hash of every map object's position, angle, health and
 * state. With -timedemo, DOOM runs one tic a frame, so each line is a tic. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "i_system.h"
#include "i_video.h"
#include "v_video.h"
#include "p_local.h"

extern int prndindex;

static unsigned long tic;

static void sum(unsigned *h, unsigned v)
{
    *h ^= v;
    *h *= 16777619u;
}

void I_StartFrame(void)
{
    thinker_t *th;
    unsigned h = 2166136261u;
    int n = 0;

    /* gamestate starts at GS_LEVEL (0) before any level is set up, so check the thinker list is made too. */
    if (!getenv("DOOMSUM") || gamestate != GS_LEVEL || !thinkercap.next)
        return;
    for (th = thinkercap.next; th != &thinkercap; th = th->next)
        if (th->function.acp1 == (actionf_p1)P_MobjThinker) {
            mobj_t *m = (mobj_t *)th;
            sum(&h, (unsigned)m->x);
            sum(&h, (unsigned)m->y);
            sum(&h, (unsigned)m->z);
            sum(&h, (unsigned)m->angle);
            sum(&h, (unsigned)m->health);
            sum(&h, (unsigned)(m->state - states));
            n++;
        }
    printf("tic %lu rnd %d mobjs %d sum %08x\n", tic++, prndindex, n, h);
}

void I_InitGraphics(void) {}
void I_ShutdownGraphics(void) {}
void I_StartTic(void) {}
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void) {}
void I_ReadScreen(byte *scr) { memcpy(scr, screens[0], SCREENWIDTH * SCREENHEIGHT); }
void I_SetPalette(byte *palette) { (void)palette; }
