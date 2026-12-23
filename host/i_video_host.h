/* One Off Doom: what host/i_video_host.c shares with the card's video (src/oo2/i_video.c, D5) */
#ifndef I_VIDEO_HOST_H
#define I_VIDEO_HOST_H

#include "doomtype.h"

void I_SumFrame(void);			/* the frame just drawn: its checksum, for -oosum's lines */
void I_NotePalette(byte *palette);	/* the palette id set, for the checksum */
void I_HoldScreen(char *file);		/* -oohold: the host writes FILE and ends; the card keeps the frame shown */
void I_SaveTest(unsigned long *tic);
void I_SettingsTest(void);		/* -oosettings: the settings and the first save's name (host/i_savetest.c, D10) */	/* -oosaveat, -ooloadat, -oodumpat: the save test (host/i_savetest.c, D10) */

#endif
