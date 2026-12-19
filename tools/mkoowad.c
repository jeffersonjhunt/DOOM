/* One Off Doom: writes the port's PWAD (src/port/oodata.h) from id's info.c and tables.c, built here with OO_MKDATA.
 *
 *   mkoowad OUT.WAD
 *
 * Every value is checked to fit its field in the file, and every action to be in actions.h's list. Built and run on
 * the build machine by the Makefile: the file is made from id's code, not from the WAD.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "doomdef.h"
#include "info.h"
#include "tables.h"
#include "oodata.h"

/* The actions info.c names: stubs here, numbered in actions.h's order as the game numbers them */
#define ACTION(n) void n () {}
#include "actions.h"
#undef ACTION
static actionf_v actions[] = {
#define ACTION(n) n,
#include "actions.h"
#undef ACTION
};
#define NUMACTIONS ((int)(sizeof(actions) / sizeof(actions[0])))

static unsigned char buf[1 << 20];
static long len;
static const char* what;        /* the record being written, for an error */

static void Fail (const char* why, long v)
{
    fprintf (stderr, "mkoowad: %s: %s (%ld)\n", what, why, v);
    exit (1);
}

static void Put16 (long v)
{
    if (v < -32768 || v > 32767)
        Fail ("doesn't fit 16 bits", v);
    buf[len++] = v & 255;
    buf[len++] = (v >> 8) & 255;
}

static void Put32 (long v)
{
    if (v < -2147483648L || v > 4294967295L)
        Fail ("doesn't fit 32 bits", v);
    buf[len++] = v & 255;
    buf[len++] = (v >> 8) & 255;
    buf[len++] = (v >> 16) & 255;
    buf[len++] = (v >> 24) & 255;
}

static void PutAction (actionf_t a)
{
    int k;

    if (!a.acp1)
    {
        Put16 (0);
        return;
    }
    for (k = 0; k < NUMACTIONS; k++)
        if ((actionf_p1)actions[k] == a.acp1)
        {
            Put16 (k + 1);
            return;
        }
    Fail ("an action not in actions.h", 0);
}

struct lump { const char* name; long pos, size; };
static struct lump dir[8];
static int nlumps;

static void Begin (const char* name)
{
    dir[nlumps].name = name;
    dir[nlumps].pos = len;
    what = name;
}

static void End (void)
{
    dir[nlumps].size = len - dir[nlumps].pos;
    nlumps++;
}

int main (int argc, char** argv)
{
    FILE* f;
    long i, dirpos;
    char name[8];

    if (argc != 2)
    {
        fprintf (stderr, "usage: mkoowad OUT.WAD\n");
        return 2;
    }
    len = 12;
    Begin (OO_FINETAN);
    for (i = 0; i < FINEANGLES / 2; i++) Put32 (finetangent[i]);
    End ();
    Begin (OO_FINESINE);
    for (i = 0; i < 5L * FINEANGLES / 4; i++) Put32 (finesine[i]);
    End ();
    Begin (OO_TANTOANG);
    for (i = 0; i < SLOPERANGE + 1; i++) Put32 ((long)tantoangle[i]);
    End ();
    Begin (OO_STATES);
    for (i = 0; i < NUMSTATES; i++)
    {
#define P16(f) Put16 (states[i].f);
#define P32(f) Put32 (states[i].f);
#define PACT(f) PutAction (states[i].f);
        OO_STATE_FIELDS (P16, P32, PACT)
#undef P16
#undef P32
    }
    End ();
    Begin (OO_MOBJINFO);
    for (i = 0; i < NUMMOBJTYPES; i++)
    {
#define P16(f) Put16 (mobjinfo[i].f);
#define P32(f) Put32 (mobjinfo[i].f);
        OO_MOBJINFO_FIELDS (P16, P32)
#undef P16
#undef P32
    }
    End ();

    dirpos = len;
    for (i = 0; i < nlumps; i++)
    {
        what = dir[i].name;
        Put32 (dir[i].pos);
        Put32 (dir[i].size);
        memset (name, 0, 8);
        strncpy (name, dir[i].name, 8);
        memcpy (buf + len, name, 8);
        len += 8;
    }
    memcpy (buf, "PWAD", 4);
    i = len;
    len = 4;
    what = "header";
    Put32 (nlumps);
    Put32 (dirpos);
    len = i;
    if (!(f = fopen (argv[1], "wb")) || fwrite (buf, 1, len, f) != (size_t)len || fclose (f))
    {
        perror (argv[1]);
        return 1;
    }
    printf ("mkoowad: %s: %d lumps, %ld bytes\n", argv[1], nlumps, len);
    return 0;
}
