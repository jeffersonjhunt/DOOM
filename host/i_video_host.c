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
 * With -timedemo, DOOM runs one tic a frame, so each line is a tic.
 *
 * -oosum is DOOMSUM for a machine with no environment (the OO-2). Outside a level, each frame prints
 *     page fb F
 * F being the last frame drawn: a frame starts after the last one's wipe is done, so F is a whole page. -ooquit N
 * ends DOOM after N frames: with -warp, -ooquit 1 prints a level's state as P_SetupLevel left it. -oosingle runs one
 * tic a frame, as -timedemo does (id's singletics), so -warp's -oosingle -ooquit 2 prints that state and then, a tic
 * later, the state and the first frame drawn: the same on every machine, however slow.
 *
 * -oopage NAME... draws each named full-screen picture alone on the screen, prints
 *     oopage NAME fb F
 * F an FNV-1a hash of the screen's pixels (no palette), and ends DOOM: every picture checked, not just the title's.
 * The reference build (OO_REF, tools/ref/goldens.sh) draws it as id did, with V_DrawPatch; the port with V_DrawPage,
 * which reads a picture over 64 KB in pieces (v_video.c).
 *
 * -oopurge (the port only, never the reference) frees every purgeable block in the zone at each frame's start, so
 * every sprite, texture and flat is read again from the WAD while it is drawn: the cold cache, run with the demos to
 * measure the stack there. It changes no game state, so a demo must still match.
 *
 * The sums are 32 bits on every machine (uint32_t, not unsigned: an int is 16 bits under oocc). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "doomdef.h"
#include "doomstat.h"
#include "i_system.h"
#include "i_video.h"
#include "v_video.h"
#include "p_local.h"
#include "r_state.h"
#include "m_argv.h"
#include "w_wad.h"
#include "z_zone.h"

extern int prndindex;
extern boolean singletics;	/* d_main.c's: -timedemo's one tic a frame */

static unsigned long tic;
static uint32_t frame = 2166136261UL;	/* the last frame's hash */
static byte palette_shown[768];	/* a copy: id passes a purgeable lump's memory */

static int summing = -1;	/* -1 until the options are read */
static long quitafter;	/* -ooquit's N, or 0 */
static long frames;
static int purging;	/* -oopurge */

static void sum(uint32_t *h, uint32_t v)
{
    *h ^= v;
    *h *= 16777619UL;
}

static uint32_t stateof(state_t *s)
{
    return s ? (uint32_t)(s - states) : 0xFFFFFFFFUL;
}

void I_StartFrame(void)
{
    thinker_t *th;
    uint32_t h = 2166136261UL;
    int n = 0, p, i;

    if (summing < 0) {
        summing = getenv("DOOMSUM") || M_CheckParm("-oosum");
        i = M_CheckParm("-ooquit");
        quitafter = i && i < myargc - 1 ? atol(myargv[i + 1]) : 0;
        if (M_CheckParm("-oosingle"))
            singletics = true;
#ifndef OO_REF
        purging = M_CheckParm("-oopurge") != 0;
#endif
        i = M_CheckParm("-oopage");
        if (i) {
            for (i++; i < myargc && myargv[i][0] != '-'; i++) {
                uint32_t f = 2166136261UL;
                int32_t k;

                memset(screens[0], 0, (int32_t)SCREENWIDTH * SCREENHEIGHT);
#ifdef OO_REF
                V_DrawPatch(0, 0, 0, W_CacheLumpName(myargv[i], PU_CACHE));
#else
                V_DrawPage(0, myargv[i], PU_CACHE);
#endif
                for (k = 0; k < (int32_t)SCREENWIDTH * SCREENHEIGHT; k++)
                    f = (f ^ screens[0][k]) * 16777619UL;
                printf("oopage %s fb %08lx\n", myargv[i], (unsigned long)f);
            }
            exit(0);
        }
    }
#ifndef OO_REF
    if (purging)
        Z_FreeTags(PU_PURGELEVEL, PU_CACHE);
#endif
    if (quitafter && frames++ >= quitafter)
        exit(0);
    if (!summing)
        return;
    /* gamestate starts at GS_LEVEL (0) before any level is set up, so check the thinker list is made too. */
    if (gamestate != GS_LEVEL || !thinkercap.next) {
        printf("page fb %08lx\n", (unsigned long)frame);
        return;
    }
    for (th = thinkercap.next; th != &thinkercap; th = th->next)
        if (th->function.acp1 == (actionf_p1)P_MobjThinker) {
            mobj_t *m = (mobj_t *)th;
            sum(&h, (uint32_t)m->type);
            sum(&h, (uint32_t)m->x);
            sum(&h, (uint32_t)m->y);
            sum(&h, (uint32_t)m->z);
            sum(&h, (uint32_t)m->momx);
            sum(&h, (uint32_t)m->momy);
            sum(&h, (uint32_t)m->momz);
            sum(&h, (uint32_t)m->angle);
            sum(&h, (uint32_t)m->flags);
            sum(&h, (uint32_t)m->health);
            sum(&h, stateof(m->state));
            sum(&h, (uint32_t)m->tics);
            n++;
        }
    for (p = 0; p < MAXPLAYERS; p++)
        if (playeringame[p]) {
            player_t *pl = &players[p];
            sum(&h, (uint32_t)pl->health);
            sum(&h, (uint32_t)pl->armorpoints);
            sum(&h, (uint32_t)pl->armortype);
            for (i = 0; i < NUMAMMO; i++) {
                sum(&h, (uint32_t)pl->ammo[i]);
                sum(&h, (uint32_t)pl->maxammo[i]);
            }
            for (i = 0; i < NUMWEAPONS; i++)
                sum(&h, (uint32_t)pl->weaponowned[i]);
            sum(&h, (uint32_t)pl->readyweapon);
            sum(&h, (uint32_t)pl->pendingweapon);
            for (i = 0; i < NUMPOWERS; i++)
                sum(&h, (uint32_t)pl->powers[i]);
            for (i = 0; i < NUMCARDS; i++)
                sum(&h, (uint32_t)pl->cards[i]);
            sum(&h, (uint32_t)pl->killcount);
            sum(&h, (uint32_t)pl->itemcount);
            sum(&h, (uint32_t)pl->secretcount);
            sum(&h, (uint32_t)pl->viewz);
            for (i = 0; i < NUMPSPRITES; i++) {
                sum(&h, stateof(pl->psprites[i].state));
                sum(&h, (uint32_t)pl->psprites[i].tics);
            }
        }
    for (i = 0; i < numsectors; i++) {
        sum(&h, (uint32_t)sectors[i].floorheight);
        sum(&h, (uint32_t)sectors[i].ceilingheight);
        sum(&h, (uint32_t)sectors[i].lightlevel);
        sum(&h, (uint32_t)sectors[i].special);
    }
    printf("tic %lu gt %ld rnd %d prnd %d mobjs %d sum %08lx fb %08lx\n", tic++, (long)gametic, rndindex, prndindex, n,
           (unsigned long)h, (unsigned long)frame);
}

void I_InitGraphics(void) {}
void I_ShutdownGraphics(void) {}
void I_StartTic(void) {}
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void)
{
    int32_t i;

    if (summing <= 0)	/* only with -oosum or DOOMSUM: on the OO-2 a frame's hash is 64,000 32-bit multiplies */
        return;
    frame = 2166136261UL;
    for (i = 0; i < (int32_t)SCREENWIDTH * SCREENHEIGHT; i++)
        frame = (frame ^ screens[0][i]) * 16777619UL;
    for (i = 0; i < 768; i++)
        frame = (frame ^ palette_shown[i]) * 16777619UL;
}
void I_ReadScreen(byte *scr) { memcpy(scr, screens[0], (size_t)SCREENWIDTH * SCREENHEIGHT); }
void I_SetPalette(byte *palette) { memcpy(palette_shown, palette, sizeof(palette_shown)); }
