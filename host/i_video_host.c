/* One Off Doom: the host build's video, headless, and the per-tic checksum the demo tests compare.
 *
 * Built with id's code twice: in the port's host build (make host), and in the reference build of id's code with
 * the minimal patch (tools/ref, make goldens). Both print the same lines, so they can be compared tic for tic.
 *
 * With DOOMSUM set in the environment, I_StartFrame prints one line per frame while a level is on:
 *     tic N gt G rnd R prnd P mobjs M sum S fb F
 * G is gametic; R and P are M_Random's and P_Random's indexes; M the map objects; S an FNV-1a hash of:
 *   - every map object: type, position, momentum, angle, flags, health, state and its tics;
 *   - every player in the game: health, armour, ammo and its maximums, weapons owned, the weapon up and the one
 *     coming, powers, keys, the kill, item and secret counts, the view height, and both weapon sprites' states;
 *   - every sector: floor and ceiling heights, light level and special.
 * and F, an FNV-1a hash of the last frame drawn (I_FinishUpdate) and the palette it was shown with, so the
 * renderer is compared too.
 * With -timedemo, DOOM runs one tic a frame, so each line is a tic. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "i_system.h"
#include "i_video.h"
#include "v_video.h"
#include "p_local.h"
#include "r_state.h"

extern int prndindex;

static unsigned long tic;
static unsigned frame = 2166136261u;	/* the last frame's hash */
static byte palette_shown[768];	/* a copy: id passes a purgeable lump's memory */

static void sum(unsigned *h, unsigned v)
{
    *h ^= v;
    *h *= 16777619u;
}

static unsigned stateof(state_t *s)
{
    return s ? (unsigned)(s - states) : 0xFFFFFFFFu;
}

void I_StartFrame(void)
{
    thinker_t *th;
    unsigned h = 2166136261u;
    int n = 0, p, i;

    /* gamestate starts at GS_LEVEL (0) before any level is set up, so check the thinker list is made too. */
    if (!getenv("DOOMSUM") || gamestate != GS_LEVEL || !thinkercap.next)
        return;
    for (th = thinkercap.next; th != &thinkercap; th = th->next)
        if (th->function.acp1 == (actionf_p1)P_MobjThinker) {
            mobj_t *m = (mobj_t *)th;
            sum(&h, (unsigned)m->type);
            sum(&h, (unsigned)m->x);
            sum(&h, (unsigned)m->y);
            sum(&h, (unsigned)m->z);
            sum(&h, (unsigned)m->momx);
            sum(&h, (unsigned)m->momy);
            sum(&h, (unsigned)m->momz);
            sum(&h, (unsigned)m->angle);
            sum(&h, (unsigned)m->flags);
            sum(&h, (unsigned)m->health);
            sum(&h, stateof(m->state));
            sum(&h, (unsigned)m->tics);
            n++;
        }
    for (p = 0; p < MAXPLAYERS; p++)
        if (playeringame[p]) {
            player_t *pl = &players[p];
            sum(&h, (unsigned)pl->health);
            sum(&h, (unsigned)pl->armorpoints);
            sum(&h, (unsigned)pl->armortype);
            for (i = 0; i < NUMAMMO; i++) {
                sum(&h, (unsigned)pl->ammo[i]);
                sum(&h, (unsigned)pl->maxammo[i]);
            }
            for (i = 0; i < NUMWEAPONS; i++)
                sum(&h, (unsigned)pl->weaponowned[i]);
            sum(&h, (unsigned)pl->readyweapon);
            sum(&h, (unsigned)pl->pendingweapon);
            for (i = 0; i < NUMPOWERS; i++)
                sum(&h, (unsigned)pl->powers[i]);
            for (i = 0; i < NUMCARDS; i++)
                sum(&h, (unsigned)pl->cards[i]);
            sum(&h, (unsigned)pl->killcount);
            sum(&h, (unsigned)pl->itemcount);
            sum(&h, (unsigned)pl->secretcount);
            sum(&h, (unsigned)pl->viewz);
            for (i = 0; i < NUMPSPRITES; i++) {
                sum(&h, stateof(pl->psprites[i].state));
                sum(&h, (unsigned)pl->psprites[i].tics);
            }
        }
    for (i = 0; i < numsectors; i++) {
        sum(&h, (unsigned)sectors[i].floorheight);
        sum(&h, (unsigned)sectors[i].ceilingheight);
        sum(&h, (unsigned)sectors[i].lightlevel);
        sum(&h, (unsigned)sectors[i].special);
    }
    printf("tic %lu gt %d rnd %d prnd %d mobjs %d sum %08x fb %08x\n", tic++, (int)gametic, rndindex, prndindex, n, h,
           frame);
}

void I_InitGraphics(void) {}
void I_ShutdownGraphics(void) {}
void I_StartTic(void) {}
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void)
{
    int i;

    frame = 2166136261u;
    for (i = 0; i < SCREENWIDTH * SCREENHEIGHT; i++)
        frame = (frame ^ screens[0][i]) * 16777619u;
    for (i = 0; i < 768; i++)
        frame = (frame ^ palette_shown[i]) * 16777619u;
}
void I_ReadScreen(byte *scr) { memcpy(scr, screens[0], SCREENWIDTH * SCREENHEIGHT); }
void I_SetPalette(byte *palette) { memcpy(palette_shown, palette, sizeof(palette_shown)); }
