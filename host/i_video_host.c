/* One Off Doom: the host build's video, headless, and the per-tic checksum the demo tests compare.
 *
 * Built with id's code twice: in the port's host build (make host), and in the reference build of id's code with
 * the minimal patch (tools/ref, make goldens). Both print the same lines, so they can be compared tic for tic.
 *
 * With DOOMSUM set in the environment, I_StartFrame prints one line per frame while a level is on:
 *     tic N gt G rnd R prnd P mobjs M sum S fb F
 * G is gametic; R and P are M_Random's and P_Random's indexes; M the map objects; S a checksum of:
 *   - every map object: type, position, momentum, angle, flags, health, state and its tics;
 *   - every player in the game: health, armour, ammo and its maximums, weapons owned, the weapon up and the one
 *     coming, powers, keys, the kill, item and secret counts, the view height, and both weapon sprites' states;
 *   - every sector: floor and ceiling heights, light level and special.
 * and F, a checksum of the last frame drawn (I_FinishUpdate) and the palette it was shown with, so the renderer is
 * compared too.
 * Each checksum is Fletcher's over 16-bit words: A, the words' sum, and B, the sum of A after each word, both kept
 * to 16 bits, printed as B then A. A changed word changes A, and a moved one B. It has no multiply: on the OO-2,
 * FNV-1a's 32-bit multiply a byte cost about 107 M cycles a frame, four times the frame's drawing (D4).
 * It is weaker than FNV-1a: the sums are mod 2^16, so a word's high byte (a pixel in an odd column) counts its
 * position only mod 256 words, and some paired changes there cancel. A drawing fault nearly always touches even
 * columns too, so it is caught (D4's review, D4-5).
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
 * F the checksum of the screen's pixels (no palette), and ends DOOM: every picture checked, not just the title's.
 * The reference build (OO_REF, tools/ref/goldens.sh) draws it as id did, with V_DrawPatch; the port with V_DrawPage,
 * which reads a picture over 64 KB in pieces (v_video.c).
 *
 * -oodraw S... [-oowin W] (the port only) draws only in windows of W tics (35 if not given) from each tic line S,
 * with -nodraw's nodrawers off there and on elsewhere: a smoke test that checks every tic's state and the frames in
 * the windows (tools/demosum.py --draw). A window opens with no wipe (wipegamestate), as if drawing had never
 * stopped. The frame drawn at tic line T is on line T+1, so a window from S checks lines S+1 to S+W.
 *
 * -oopurge (the port only, never the reference) frees every purgeable block in the zone at each frame's start, so
 * every sprite, texture and flat is read again from the WAD while it is drawn: the cold cache, run with the demos to
 * measure the stack there. It changes no game state, so a demo must still match. With -oodraw, only in the last
 * window.
 *
 * -oolevel prints "oolevel: loaded" once, at the first frame with a level set up, so make profile can start
 * sampling there and leave the level's load out (tools/ooprof.py --start, #40).
 *
 * -oohold N [FILE] stops DOOM at the start of its frame N + 1 (counted from 1), the frame N drawn last, and prints
 *     oohold N
 * The host writes that frame and its palette as shown, through the gamma table (64,000 bytes, then 768), to FILE
 * and ends; the card keeps it on the screen until it is switched off, for a test's pixel steps (D5,
 * tools/mkpixels.py). -ookey F K posts key K (a
 * number, doomdef.h's: 27 is Escape) down at the start of frame F and up at frame F + 1, on both: the menu's test.
 *
 * On the card (D5) the video itself is src/oo2/i_video.c's; it calls I_SumFrame and I_NotePalette here
 * (i_video_host.h), and this file's own I_InitGraphics, I_FinishUpdate and the rest are the host's.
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
#include "d_event.h"
#include "d_main.h"
#include "i_video_host.h"
#ifdef OO_REF	/* id's doomdef.h, without the profile build's counting (src/port/ooprof.h) */
#define PROF_PUSH(p)
#define PROF_POP()
#define PROF_END()
#endif

extern int prndindex;
extern boolean singletics;	/* d_main.c's: -timedemo's one tic a frame */

static unsigned long tic;
static uint32_t frame;	/* the last frame's checksum */
static byte *palette_shown;	/* a copy: id passes a purgeable lump's memory. On the heap, zeroed: the OO-2's data
				   bank is 64 KB (D8, #13) */

static byte *Shown(void)
{
    if (!palette_shown && !(palette_shown = calloc(768, 1)))
        I_Error("I_NotePalette: no memory");
    return palette_shown;
}

static int summing = -1;	/* -1 until the options are read */
static long quitafter;	/* -ooquit's N, or 0 */
static long frames;
static int purging;	/* -oopurge */
static int levelmark;	/* -oolevel: print one line at the first frame of a loaded level, for make profile (#40) */
static long holdat;	/* -oohold's N, or 0 */
static char *holdfile;	/* -oohold's FILE (the host's) */
static long keyat;	/* -ookey's F, or 0 */
static int keycode;	/* -ookey's K */
static long framesin;	/* the frames started, for -oohold and -ookey */
extern boolean nodrawers;	/* g_game.c's: -nodraw */
#ifndef OO_REF
#define MAXWIN 16
static long winat[MAXWIN];	/* -oodraw's tic lines */
static int nwin;
static long winlen = 35;	/* -oowin */
#endif

/* Fletcher's checksum over 16-bit words (uint16_t: the same arithmetic on every machine) */
typedef struct { uint16_t a, b; } fletcher_t;

static void words(fletcher_t *f, const byte *p, int32_t n)	/* n bytes, n even */
{
    uint16_t a = f->a, b = f->b;

    for (; n > 0; n -= 2, p += 2) {
        a += (uint16_t)(p[0] | (uint16_t)p[1] << 8);
        b += a;
    }
    f->a = a;
    f->b = b;
}

static void sum(fletcher_t *f, uint32_t v)
{
    f->a += (uint16_t)v;
    f->b += f->a;
    f->a += (uint16_t)(v >> 16);
    f->b += f->a;
}

static uint32_t done(fletcher_t *f)
{
    return (uint32_t)f->b << 16 | f->a;
}

static uint32_t stateof(state_t *s)
{
    return s ? (uint32_t)(s - states) : 0xFFFFFFFFUL;
}

void I_StartFrame(void)
{
    thinker_t *th;
    fletcher_t h = { 1, 0 };
    int n = 0, p, i;

    if (summing < 0) {
        summing = getenv("DOOMSUM") || M_CheckParm("-oosum");
        i = M_CheckParm("-ooquit");
        quitafter = i && i < myargc - 1 ? atol(myargv[i + 1]) : 0;
        if (M_CheckParm("-oosingle"))
            singletics = true;
        levelmark = M_CheckParm("-oolevel") != 0;
        i = M_CheckParm("-oohold");
        if (i && i < myargc - 1) {
            holdat = atol(myargv[i + 1]);
            if (i < myargc - 2 && myargv[i + 2][0] != '-')
                holdfile = myargv[i + 2];
        }
        i = M_CheckParm("-ookey");
        if (i && i < myargc - 2) {
            keyat = atol(myargv[i + 1]);
            keycode = atoi(myargv[i + 2]);
        }
#ifndef OO_REF
        purging = M_CheckParm("-oopurge") != 0;
        i = M_CheckParm("-oodraw");
        if (i) {
            for (i++; i < myargc && myargv[i][0] != '-'; i++) {
                if (nwin == MAXWIN)
                    I_Error("-oodraw: more than %d windows", MAXWIN);
                winat[nwin] = atol(myargv[i]);
                if (nwin && winat[nwin] <= winat[nwin - 1])
                    I_Error("-oodraw: the windows' tic lines must rise");
                nwin++;
            }
            if (!summing)
                I_Error("-oodraw needs -oosum: windows count the tic lines it prints");
        }
        i = M_CheckParm("-oowin");
        if (i && i < myargc - 1)
            winlen = atol(myargv[i + 1]);
#endif
        i = M_CheckParm("-oopage");
        if (i) {
            for (i++; i < myargc && myargv[i][0] != '-'; i++) {
                fletcher_t f = { 1, 0 };

                memset(screens[0], 0, (int32_t)SCREENWIDTH * SCREENHEIGHT);
#ifdef OO_REF
                V_DrawPatch(0, 0, 0, W_CacheLumpName(myargv[i], PU_CACHE));
#else
                V_DrawPage(0, myargv[i], PU_CACHE);
#endif
                words(&f, screens[0], (int32_t)SCREENWIDTH * SCREENHEIGHT);
                printf("oopage %s fb %08lx\n", myargv[i], (unsigned long)done(&f));
            }
            exit(0);
        }
    }
#ifndef OO_REF
    if (nwin && gamestate == GS_LEVEL && thinkercap.next) {
        /* -oodraw: draw this frame if this tic line is in a window */
        boolean was = nodrawers;

        nodrawers = true;
        for (i = 0; i < nwin; i++)
            if ((long)tic >= winat[i] && (long)tic < winat[i] + winlen)
                nodrawers = false;
        if (was && !nodrawers)
            wipegamestate = gamestate;	/* a window opens with no wipe */
        if (purging && !nodrawers && (long)tic >= winat[nwin - 1])
            Z_FreeTags(PU_PURGELEVEL, PU_CACHE);
    } else if (nwin) {
        /* before the first tic line: the frame that sets the level up wipes to it, so draw it if a window opens at
           tic line 0 */
        nodrawers = !(tic == 0 && winat[0] == 0);
        if (purging && !nodrawers && nwin == 1)
            Z_FreeTags(PU_PURGELEVEL, PU_CACHE);
    } else if (purging)
        Z_FreeTags(PU_PURGELEVEL, PU_CACHE);
#else
    (void)nodrawers;
#endif
    framesin++;
    if (holdat && framesin == holdat + 1) {
        printf("oohold %ld\n", holdat);
        I_HoldScreen(holdfile);
    }
    if (keyat && (framesin == keyat || framesin == keyat + 1)) {
        event_t ev;

        ev.type = framesin == keyat ? ev_keydown : ev_keyup;
        ev.data1 = keycode;
        ev.data2 = ev.data3 = 0;
        D_PostEvent(&ev);
    }
    if (levelmark && gamestate == GS_LEVEL && thinkercap.next) {
        printf("oolevel: loaded\n");
        levelmark = 0;
    }
    if (quitafter && frames++ >= quitafter)
        { PROF_END(); exit(0); }	/* the profile's frames not yet printed first (P1) */
#ifndef OO_REF
    if (gamestate == GS_LEVEL && thinkercap.next)
        I_SettingsTest();	/* -oosettings (host/i_savetest.c, D10) */
#endif
    if (!summing)
        return;
    /* gamestate starts at GS_LEVEL (0) before any level is set up, so check the thinker list is made too. */
    if (gamestate != GS_LEVEL || !thinkercap.next) {
        printf("page fb %08lx\n", (unsigned long)frame);
        return;
    }
#ifndef OO_REF
    PROF_PUSH(PR_TEST); I_SaveTest(&tic);	/* the profile's test part from here to the tic line (P1): the checksums, a save, a load; and the save test's options (host/i_savetest.c, D10): saves, a load, a dump at a tic line */
#endif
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
           (unsigned long)done(&h), (unsigned long)frame); PROF_POP();
}

/* The frame just drawn, before it is shown: its checksum, with the palette, for the next tic line */
void I_SumFrame(void)
{
    fletcher_t f = { 1, 0 };

    if (summing <= 0)	/* only with -oosum or DOOMSUM */
        return;
    PROF_PUSH(PR_TEST); words(&f, screens[0], (int32_t)SCREENWIDTH * SCREENHEIGHT);	/* the profile's test part (P1) */
    words(&f, Shown(), 768);
    frame = done(&f); PROF_POP();
}

/* The palette id asked for, as id gave it (before any gamma): the checksum's */
void I_NotePalette(byte *palette) { memcpy(Shown(), palette, 768); }

void I_ReadScreen(byte *scr) { memcpy(scr, screens[0], (size_t)SCREENWIDTH * SCREENHEIGHT); }

#ifndef __OODOS__	/* the card's are src/oo2/i_video.c (D5) and src/oo2/i_input.c (D7) */
void I_InitGraphics(void) {}
void I_ShutdownGraphics(void) {}
void I_StartTic(void) {}
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void) { I_SumFrame(); }
void I_SetPalette(byte *palette) { I_NotePalette(palette); }

/* -oohold: the last frame and its palette to FILE, and DOOM ends */
void I_HoldScreen(char *file)
{
    FILE *f;
    byte shown[768];
    int i;

    if (!file)
        I_Error("-oohold N FILE: the host needs FILE");
    for (i = 0; i < 768; i++)	/* the colours shown: through the gamma table, as id's drivers and the card's */
        shown[i] = gammatable[usegamma][Shown()[i]];
    f = fopen(file, "wb");
    if (!f || fwrite(screens[0], 1, (size_t)SCREENWIDTH * SCREENHEIGHT, f) != (size_t)SCREENWIDTH * SCREENHEIGHT
        || fwrite(shown, 1, 768, f) != 768 || fclose(f))
        I_Error("-oohold: can't write %s", file);
    exit(0);
}
#endif
