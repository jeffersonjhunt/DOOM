/* One Off Doom: the profile build's counting (P1, #17). make PROFILE=1 builds DOOM with OO_PROFILE, and these
 * macros call src/port/ooprof.c; without it every one is empty, and DOOM.816 is the same, byte for byte.
 *
 * The time of each frame is cut into the parts of docs/requirements.md's table, by the clock (OODOS's TM_MS on the
 * card): each part runs from the point that enters it to the point that leaves it, and what runs between two such
 * points belongs to the part entered last. So the parts are nested: the view is the BSP's, and wall set-up, planes
 * and sprites are entered inside it; the pixel fill inside each of those. What no part claims is "other": since P3b
 * (#73) only the main loop's own work, as input, the pacing's wait, sound effects and music have parts. Every
 * tick of the clock belongs to exactly one part, so the parts add up to the frame (docs/profile.md, "The method").
 *
 * A probe never has a line of its own: it shares the line of id's code it wraps, so no line moves and __LINE__
 * (Z_ChangeTag's check) is the same without PROFILE (tools/oocheck.py --probes checks it).
 *
 *   PROF_PUSH(P)	enter part P, until the PROF_POP that matches it
 *   PROF_POP()	back to the part before
 *   PROF_COLUMN()	enter the pixel fill for a column about to be drawn (dc_yl to dc_yh): the walls', the sky's or
 *			the sprites', by the part it is entered from (wall, planes, sprites; any other is a bad fill);
 *			PROF_POP leaves it
 *   PROF_SPAN()	the same for a span (ds_x1 to ds_x2): the floors' and ceilings', entered from planes only
 *   PROF_MELT()	the melt wipe starts: enter "other" for it, and leave this frame out of the counts
 *   PROF_VIEW()	at the view's end: counts its sprites, wall segments and planes, for the figures a frame
 *   PROF_FRAME()	at the top of the main loop: one frame ends and the next begins
 *   PROF_END()	DOOM is about to end (-timedemo's end, -ooquit): print the frames not yet printed
 */
#ifndef __OOPROF__
#define __OOPROF__

#ifdef OO_PROFILE

/* The parts, in the order the line prints them (tools/frameprof.py reads them by name) */
enum {
    PR_OTHER,	/* what no part below claims: the loop, input, sound, the wipe */
    PR_LOGIC,	/* G_Ticker: a tic of game logic */
    PR_BSP,	/* the view: R_RenderBSPNode, R_AddLine, the clipping, and the view's set-up */
    PR_WALL,	/* R_StoreWallRange and R_RenderSegLoop but the fill; masked walls' set-up */
    PR_PLANES,	/* R_DrawPlanes but the fill: R_MakeSpans, R_MapPlane */
    PR_SPRITES,	/* R_ProjectSprite, sorting, R_DrawSprite's clipping, the weapon's set-up */
    PR_FILLWALL,	/* the column drawer, for walls */
    PR_FILLPLANE,	/* the span drawer: floors and ceilings */
    PR_FILLSKY,	/* the column drawer, for the sky */
    PR_FILLSPRITE,	/* the column drawer, for sprites and the weapon */
    PR_2D,	/* D_Display but the view and the flip: the status bar, the HUD, the menus, the border */
    PR_FLIP,	/* I_FinishUpdate: the frame shown, the wait for the vertical blank, the card's copy */
    PR_TEST,	/* the test options' work: -oosum's checksums, -oosaveat's save and -ooloadat's load */
    /* P1's "other", split (P3b, #73): each entered from the main loop, and PR_OTHER is what is left, the loop's own
       work: I_StartFrame, M_Ticker, the demo's advance, NetUpdate's clock, the profile's own frame line, a melt */
    PR_INPUT,	/* I_StartTic, D_ProcessEvents, G_BuildTiccmd: OODOS's input events read, DOOM's posted, the tic built */
    PR_WAIT,	/* I_StartTic's pacing: a quick frame waits for the next tic's time (never under -timedemo) */
    PR_SFX,	/* S_UpdateSounds: the sound effects' positions and ends, once a frame */
    PR_MUSIC,	/* the music's feeding: i_sound.c's Pace and its loads, from I_SubmitSound and the card's NEED */
    PR_PARTS
};

void PR_Push (int part);
void PR_Pop (void);
void PR_Column (void);
void PR_Span (void);
void PR_Melt (void);
void PR_View (void);
void PR_Frame (void);
void PR_End (void);

#define PROF_PUSH(p)	PR_Push (p)
#define PROF_POP()	PR_Pop ()
#define PROF_COLUMN()	PR_Column ()
#define PROF_SPAN()	PR_Span ()
#define PROF_MELT()	PR_Melt ()
#define PROF_VIEW()	PR_View ()
#define PROF_FRAME()	PR_Frame ()
#define PROF_END()	PR_End ()

#else

#define PROF_PUSH(p)
#define PROF_POP()
#define PROF_COLUMN()
#define PROF_SPAN()
#define PROF_MELT()
#define PROF_VIEW()
#define PROF_FRAME()
#define PROF_END()

#endif

#endif
