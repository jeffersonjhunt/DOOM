/* One Off Doom: the OO-2's video (D5, #10).
 *
 * DOOM draws straight into the video card. Two 320 x 240 I8 surfaces in the card's memory, each mapped at a 64 KB
 * bank's start (VSF_BANK, OODOS 2.15), so DOOM's 200 rows, 64,000 bytes, lie in one bank: oocc's pointer arithmetic
 * stays within a bank, and id's drawing addresses the screen as screens[0] + y * 320 + x (a 320-wide I8 surface's
 * pitch is exactly 320, OODOS 2.15). Layer 0 shows one of them as bitmap 256 with VCF_WIDE: 320 across, doubled to
 * 640. Its vertical scroll is 220, so the surface's rows 0-199 show in the middle of the screen's 240, with its rows
 * 200-239, which stay 0 (black), as the bars above and below. Nothing of id's drawing changes.
 *
 * screens[0] is always the hidden surface. I_FinishUpdate:
 *   - shows it: VID_LAYER names it, from the next frame, and VID_VSYNC waits for that frame to start;
 *   - then has the card copy it into the other surface (COPY, 320 x 200), which is hidden now, and points
 *     screens[0] there, mapped again: a draw command that names a surface takes it back from the program, whose
 *     address holds no longer (the Programmer's Guide, chapter 8, "The aperture"; D5's review, R1).
 * id draws the status bar and the view's border only when they change, expecting the screen to keep the last frame;
 * the copy keeps that true, on the card and with no time of the CPU's (the owner, 2026-12-21, #10).
 *
 * The screen is 640 x 480 (VID_OPENM, the card's mode of that size): its timing is the one every display takes, and
 * the tests' pixel steps count in it. I_SetPalette writes id's palette, through the gamma table, as the card's 12-bit
 * $0RGB entries.
 *
 * The test options (-oosum's checksums, -oohold, the rest) are host/i_video_host.c's, which the card links too; this
 * file gives it each frame (I_SumFrame) and palette (I_NotePalette) and holds the screen for -oohold. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <os.h>
#include "doomdef.h"
#include "doomstat.h"
#include "i_system.h"
#include "i_video.h"
#include "v_video.h"
#include "i_video_host.h"

#define FRAMEROWS	240	/* the surfaces' rows: WIDE needs 320 x 240 at least */
#define SCROLL		220	/* layer 0's vertical scroll: rows 0-199 in the middle of the 240 shown */

static unsigned surf[2];	/* the two surfaces */
static int hidden;	/* the one screens[0] is */
static int open;	/* the display held */

/* A VID_ call's error ends DOOM, naming it */
static void Check (unsigned e, const char *what)
{
    if (e)
	I_Error ("%s: error %u", what, e);
}

/* Surface s mapped, at a bank's start with a pitch of 320 (VSF_BANK, OODOS 2.15): screens[0] */
static void Map (unsigned s)
{
    void *a;

    Check (vid_map (s, &a), "vid_map (DOOM's screen)");
    if ((uint32_t)a & 0xFFFFUL)
	I_Error ("vid_map: a surface at %06lx, not at a bank's start", (unsigned long)(uint32_t)a);
    screens[0] = a;
}

/* The card's mode of 640 x 480 */
static unsigned Mode640 (void)
{
    struct vid_mode m;
    unsigned i, n;

    m.len = sizeof m;
    Check (vid_mode (0, &m), "I_InitGraphics: vid_mode");
    n = m.count;
    for (i = 0; i < n; i++)
    {
	m.len = sizeof m;
	Check (vid_mode (i, &m), "I_InitGraphics: vid_mode");
	if (m.width == 640 && m.height == 480)
	    return i;
    }
    I_Error ("I_InitGraphics: the card has no 640 x 480 mode");
    return 0;
}

/* Layer 0 shows surface s (VLW_ names what is written) */
static void Show (unsigned which, unsigned s)
{
    struct vid_layer l;

    memset (&l, 0, sizeof l);
    l.len = sizeof l;
    l.layer = 0;
    l.which = which;
    l.flags = VLF_ON;
    l.config = VLT_BITMAP256 | VCF_WIDE;
    l.map = s;
    l.vscroll = SCROLL;
    Check (vid_layer (&l), "vid_layer (DOOM's screen)");
}

void I_ShutdownGraphics (void)
{
    if (open)
    {
	open = 0;
	vid_close ();
    }
}

static void Close (void)
{
    I_ShutdownGraphics ();
}

void I_InitGraphics (void)
{
    struct vid_info vi;
    struct vid_surface b;
    struct vid_layer l;
    int i;

    vi.len = sizeof vi;
    Check (vid_info (&vi), "I_InitGraphics: vid_info");
    if ((vi.vfeatures & (VFE_WIDE256 | VFE_BANK)) != (VFE_WIDE256 | VFE_BANK))
	I_Error ("I_InitGraphics: the video card has no WIDE bitmap or BANK surfaces (firmware %u.%u; 1.1 has both)",
		 vi.fw_major, vi.fw_minor);
    Check (vid_openm (Mode640 ()), "I_InitGraphics: vid_openm");
    open = 1;
    atexit (Close);
    for (i = 0; i < 2; i++)
    {
	b.len = sizeof b;
	b.width = SCREENWIDTH;
	b.height = FRAMEROWS;
	b.format = VFMT_I8;
	b.flags = VSF_CLEAR | VSF_BANK;
	Check (vid_alloc (&b, &surf[i]), "I_InitGraphics: vid_alloc");
	if (b.pitch != SCREENWIDTH)
	    I_Error ("I_InitGraphics: a surface's pitch is %u, not 320", b.pitch);
    }
    /* layer 1 off: only DOOM's on the screen */
    memset (&l, 0, sizeof l);
    l.len = sizeof l;
    l.layer = 1;
    l.which = VLW_ON;
    Check (vid_layer (&l), "I_InitGraphics: vid_layer");
    Show (VLW_ON | VLW_CONFIG | VLW_MAP | VLW_SCROLL, surf[1]);
    hidden = 0;
    I_FreeBig (screens[0]);	/* V_Init's screen in RAM, unused from here (D5's review, R5) */
    Map (surf[0]);
}

void I_UpdateNoBlit (void)
{
}

void I_FinishUpdate (void)
{
    uint16_t copy[8];
    unsigned e;

    I_SumFrame ();
    Show (VLW_MAP, surf[hidden]);
    vid_vsync ();
    copy[0] = surf[hidden];	/* the frame just shown, */
    copy[1] = 0;
    copy[2] = 0;
    copy[3] = surf[hidden ^ 1];	/* into the one now hidden */
    copy[4] = 0;
    copy[5] = 0;
    copy[6] = SCREENWIDTH;
    copy[7] = SCREENHEIGHT;
    e = vid_draw (VOP_COPY, copy, sizeof copy);
    if (e)
	I_Error ("I_FinishUpdate: the card's COPY: error %u", e);
    hidden ^= 1;
    Map (surf[hidden]);
}

void I_SetPalette (byte *palette)
{
    static uint16_t *rgb;	/* from the heap: the data bank is nearly full */
    const byte *g = gammatable[usegamma];
    int i;

    I_NotePalette (palette);
    if (!rgb && !(rgb = malloc (256 * sizeof *rgb)))
	I_Error ("I_SetPalette: no room for the palette");
    for (i = 0; i < 256; i++, palette += 3)
	rgb[i] = (uint16_t)(g[palette[0]] >> 4) << 8 | (uint16_t)(g[palette[1]] >> 4) << 4 | g[palette[2]] >> 4;
    if (open)
	vid_palset (0, 256, rgb);
}

/* -oohold: the frame stays shown until the OO-2 is switched off */
void I_HoldScreen (char *file)
{
    (void)file;
    fflush (stdout);
    for (;;)
	vid_vsync ();
}
