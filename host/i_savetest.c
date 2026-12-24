/* One Off Doom: the save test's options (D10, #15), for the host build and the card; not the reference build's.
 *
 * Each needs -oosum: they go by its tic lines (host/i_video_host.c, which calls I_SaveTest before each line).
 *
 * -oosaveat T... saves the game at tic line T into the next slot (0 up, six at most), as the menu's save does, and
 * prints
 *     oosave T slot S demo D size N specials K targets M ms W ok
 * D the demo's place (bytes into it), N the save's bytes, K the specials saved, M the things with a target, W the
 * milliseconds the save took (a record), and ok, or fail if the game wasn't saved ("game not saved"): a save
 * with neither tests little, so tools/savecheck.py wants both.
 *
 * -ooloadat T S D, at the first tic line of the level, loads slot S, carries the demo on from byte D, and counts the
 * tic lines on from T, printing
 *     ooload T slot S
 * so its lines from T on can be compared with a run played straight through (tools/savecheck.py --from T).
 *
 * -oosettings, at the first frame of a level, prints the settings the menus' test changes, as DOOM.CFG left them,
 * and the name of the save in slot 0, as the Load menu reads it (M_ReadSaveStrings):
 *     oosettings screen B music M save0 NAME
 * (test/settings.test, with tools/savetest.py --settings).
 *
 * -oodumpat T (the host's) prints the whole game state at tic line T, a line a thing, special, sector, block and
 * player, each starting "ood ": two runs that part are dumped at the tic and compared, and the first line that differs
 * says what the save left out. */
#ifndef OO_REF
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "i_system.h"
#include "p_local.h"
#include "p_spec.h"
#include "p_saveg.h"
#include "r_state.h"
#include "m_argv.h"
#include "m_misc.h"
#include "g_game.h"
#include "dstrings.h"	/* GGSAVED */
#include "i_video_host.h"

extern byte*	demobuffer;	/* g_game.c's */
extern byte*	demo_p;
extern char	savename[256];
extern int	savegameslot;
extern char	savedescription[32];
extern int	prndindex;
extern int	screenblocks;	/* m_menu.c's */
extern char	savegamestrings[10][24];	/* SAVESTRINGSIZE, g_game.c's and m_menu.c's */
void M_ReadSaveStrings (void);
void G_DoSaveGame (void);
void G_DoLoadGame (void);

#define MAXSAVES 6
static int parsed;
static long saveat[MAXSAVES];
static int nsaves;
static long loadat = -1, loaddemo, dumpat = -1;
static int loadslot;

static long Arg (int i)
{
    if (i >= myargc || myargv[i][0] == '-')
        I_Error ("I_SaveTest: an option is short of numbers");
    return atol (myargv[i]);
}

static void Parse (void)
{
    int i;

    parsed = 1;
    if ((i = M_CheckParm ("-oosaveat")) != 0)
        for (i++; i < myargc && myargv[i][0] != '-'; i++) {
            if (nsaves == MAXSAVES)
                I_Error ("-oosaveat: %d saves at most", MAXSAVES);
            saveat[nsaves++] = atol (myargv[i]);
        }
    if ((i = M_CheckParm ("-ooloadat")) != 0) {
        loadat = Arg (i + 1);
        loadslot = (int)Arg (i + 2);
        loaddemo = Arg (i + 3);
    }
    if ((i = M_CheckParm ("-oodumpat")) != 0)
        dumpat = Arg (i + 1);
}

/* What a save holds: the specials it takes, and the things with a target */
static void Count (int *specials, int *targets)
{
    thinker_t *th;

    *specials = *targets = 0;
    for (th = thinkercap.next; th != &thinkercap; th = th->next)
        if (th->function.acp1 == (actionf_p1)P_MobjThinker) {
            if (((mobj_t *)th)->target)
                (*targets)++;
        } else if (th->function.acv != (actionf_v)(-1))
            (*specials)++;
}

#ifndef __OOCC__
static mobj_t **nums;
static int nnums;

static int Num (mobj_t *mo)
{
    int i;

    for (i = 0; mo && i < nnums; i++)
        if (nums[i] == mo)
            return i + 1;
    return mo ? -1 : 0;	/* -1: a thing no longer in the game */
}

static long Sec (sector_t *s) { return s ? (long)(s - sectors) : -1; }

static void Dump (void)
{
    thinker_t *th;
    mobj_t *m;
    int i, n;

    nnums = 0;
    for (th = thinkercap.next; th != &thinkercap; th = th->next)
        nnums++;
    nums = realloc (nums, (nnums + 1) * sizeof (*nums));
    nnums = 0;
    for (th = thinkercap.next; th != &thinkercap; th = th->next)
        if (th->function.acp1 == (actionf_p1)P_MobjThinker)
            nums[nnums++] = (mobj_t *)th;
    printf ("ood rnd %d prnd %d validcount %ld leveltime %ld\n", rndindex, prndindex, (long)validcount, (long)leveltime);
    for (th = thinkercap.next, i = 0; th != &thinkercap; th = th->next, i++) {
        actionf_p1 f = th->function.acp1;

        if (f == (actionf_p1)P_MobjThinker) {
            m = (mobj_t *)th;
            printf ("ood %d thing %d type %d xyz %ld %ld %ld angle %lu mom %ld %ld %ld tics %ld state %ld flags %lx "
                    "health %d dir %d count %d react %d thresh %d look %d fz %ld cz %ld target %d tracer %d "
                    "valid %ld snext %d bnext %d player %d sector %ld\n", i, Num (m), m->type, (long)m->x, (long)m->y,
                    (long)m->z, (unsigned long)m->angle, (long)m->momx, (long)m->momy, (long)m->momz, (long)m->tics,
                    (long)(m->state - states), (long)m->flags, m->health, m->movedir, m->movecount, m->reactiontime,
                    m->threshold, m->lastlook, (long)m->floorz, (long)m->ceilingz, Num (m->target), Num (m->tracer),
                    (long)m->validcount, Num (m->snext), Num (m->bnext), m->player ? (int)(m->player - players) : -1,
                    Sec (m->subsector->sector));
        } else if (f == (actionf_p1)T_MoveCeiling || (th->function.acv == NULL)) {
            ceiling_t *c = (ceiling_t *)th;
            printf ("ood %d ceiling%s %ld type %d bottom %ld top %ld speed %ld crush %d dir %d tag %d old %d\n", i,
                    f ? "" : "(stopped)", Sec (c->sector), c->type, (long)c->bottomheight, (long)c->topheight,
                    (long)c->speed, c->crush, c->direction, c->tag, c->olddirection);
        } else if (f == (actionf_p1)T_VerticalDoor) {
            vldoor_t *d = (vldoor_t *)th;
            printf ("ood %d door %ld type %d top %ld speed %ld dir %d wait %d countdown %d\n", i, Sec (d->sector),
                    d->type, (long)d->topheight, (long)d->speed, d->direction, d->topwait, d->topcountdown);
        } else if (f == (actionf_p1)T_MoveFloor) {
            floormove_t *fl = (floormove_t *)th;
            printf ("ood %d floor %ld type %d crush %d dir %d special %d texture %d dest %ld speed %ld\n", i,
                    Sec (fl->sector), fl->type, fl->crush, fl->direction, fl->newspecial, fl->texture,
                    (long)fl->floordestheight, (long)fl->speed);
        } else if (f == (actionf_p1)T_PlatRaise) {
            plat_t *p = (plat_t *)th;
            printf ("ood %d plat %ld speed %ld low %ld high %ld wait %d count %d status %d old %d crush %d tag %d "
                    "type %d\n", i, Sec (p->sector), (long)p->speed, (long)p->low, (long)p->high, p->wait, p->count,
                    p->status, p->oldstatus, p->crush, p->tag, p->type);
        } else if (f == (actionf_p1)T_LightFlash) {
            lightflash_t *l = (lightflash_t *)th;
            printf ("ood %d flash %ld count %d max %d min %d maxtime %d mintime %d\n", i, Sec (l->sector), l->count,
                    l->maxlight, l->minlight, l->maxtime, l->mintime);
        } else if (f == (actionf_p1)T_StrobeFlash) {
            strobe_t *l = (strobe_t *)th;
            printf ("ood %d strobe %ld count %d min %d max %d dark %d bright %d\n", i, Sec (l->sector), l->count,
                    l->minlight, l->maxlight, l->darktime, l->brighttime);
        } else if (f == (actionf_p1)T_Glow) {
            glow_t *l = (glow_t *)th;
            printf ("ood %d glow %ld min %d max %d dir %d\n", i, Sec (l->sector), l->minlight, l->maxlight,
                    l->direction);
        } else if (th->function.acv == (actionf_v)(-1))
            printf ("ood %d removed\n", i);
        else
            printf ("ood %d other thinker\n", i);
    }
    for (i = 0; i < numsectors; i++) {
        sector_t *s = &sectors[i];

        printf ("ood sector %d floor %ld ceiling %ld light %d special %d tag %d sound %d soundtraversed %d things", i,
                (long)s->floorheight, (long)s->ceilingheight, s->lightlevel, s->special, s->tag,
                Num (s->soundtarget), s->soundtraversed);
        for (m = s->thinglist; m; m = m->snext)
            printf (" %d", Num (m));
        printf ("\n");
    }
    n = bmapwidth * bmapheight;
    for (i = 0; i < n; i++)
        if (blocklinks[i]) {
            printf ("ood block %d", i);
            for (m = blocklinks[i]; m; m = m->bnext)
                printf (" %d", Num (m));
            printf ("\n");
        }
    for (i = 0; i < MAXPLAYERS; i++)
        if (playeringame[i])
            printf ("ood player %d mo %d attacker %d health %d armor %d damage %d bonus %d extralight %d "
                    "refire %d\n", i, Num (players[i].mo), Num (players[i].attacker), players[i].health,
                    players[i].armorpoints, players[i].damagecount, players[i].bonuscount, players[i].extralight,
                    players[i].refire);
}
#endif

void I_SettingsTest (void)
{
    static int done;

    if (done)
        return;
    done = 1;
    if (!M_CheckParm ("-oosettings"))
        return;
    M_ReadSaveStrings ();
    /* then a line to wait for: a test's wait halts the machine where its text ends, mid-line */
    printf ("oosettings screen %d music %d save0 %s\noosettings: done\n", screenblocks, snd_MusicVolume,
            savegamestrings[0]);
}

void I_SaveTest (unsigned long *tic)
{
    int i, specials, targets;

    if (!parsed)
        Parse ();
    if (loadat >= 0) {
        G_OOSaveName (savename, loadslot);
        i = M_OOOpen (savename, false);
        if (i == -1)
            I_Error ("-ooloadat: no save in slot %d", loadslot);
        M_OOClose (i);
        G_DoLoadGame ();
        demoplayback = true;	/* G_InitNew, which loading calls, ends the demo */
        usergame = false;
        demo_p = demobuffer + loaddemo;
        *tic = (unsigned long)loadat;
        printf ("ooload %ld slot %d\n", loadat, loadslot);
        loadat = -1;
    }
    for (i = 0; i < nsaves; i++)
        if ((long)*tic == saveat[i]) {
            int32_t t;

            /* a tic with an action due (a level's end, a death's reload): G_DoSaveGame would cancel it, so no save,
               and the test fails on the missing line */
            if (gameaction != ga_nothing) {
                printf ("oosave %lu skipped: an action is due\n", *tic);
                continue;
            }
            Count (&specials, &targets);
            savegameslot = i;
            strcpy (savedescription, "OOSAVE");
            t = I_GetTime ();
            G_DoSaveGame ();
            t = I_GetTime () - t;
            printf ("oosave %lu slot %d demo %ld size %ld specials %d targets %d ms %ld %s\n", *tic, i,
                    (long)(demo_p - demobuffer), (long)P_SaveLength (), specials, targets, (long)(t * 1000 / TICRATE),
                    players[consoleplayer].message && !strcmp (players[consoleplayer].message, GGSAVED) ? "ok" : "fail");
        }
#ifndef __OOCC__
    if ((long)*tic == dumpat)
        Dump ();
#endif
}
#endif
