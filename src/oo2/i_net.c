/* One Off Doom: the OO-2's network layer, in place of id's i_net.c (UDP sockets): a single player only. */
#include <stdlib.h>
#include <string.h>

#include "doomdef.h"
#include "doomstat.h"
#include "m_argv.h"
#include "i_system.h"
#include "d_net.h"
#include "i_net.h"

void I_InitNetwork (void)
{
    int		i;

    doomcom = malloc (sizeof (*doomcom));
    if (!doomcom)
	I_Error ("I_InitNetwork: no memory");
    memset (doomcom, 0, sizeof (*doomcom));

    i = M_CheckParm ("-dup");	/* id's options, as id's i_net.c reads them */
    if (i && i < myargc-1)
    {
	doomcom->ticdup = myargv[i+1][0]-'0';
	if (doomcom->ticdup < 1)
	    doomcom->ticdup = 1;
	if (doomcom->ticdup > 9)
	    doomcom->ticdup = 9;
    }
    else
	doomcom->ticdup = 1;
    doomcom->extratics = M_CheckParm ("-extratic") ? 1 : 0;

    if (M_CheckParm ("-net"))
	I_Error ("I_InitNetwork: the OO-2 has no network");
    netgame = false;
    doomcom->id = DOOMCOM_ID;
    doomcom->numplayers = doomcom->numnodes = 1;
    doomcom->deathmatch = false;
    doomcom->consoleplayer = 0;
}

void I_NetCmd (void)
{
    I_Error ("I_NetCmd: the OO-2 has no network");
}
