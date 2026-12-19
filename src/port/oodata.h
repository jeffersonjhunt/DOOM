/* One Off Doom: the port's own data, in its PWAD (OODOOM.WAD), made by tools/mkoowad.c from id's info.c and
 * tables.c. They are 96 KB, more than the OO-2's 64 KB data bank holds, so the game reads them into the zone at start
 * (OO_LoadData). The host build reads the same file, so its demos test it.
 *
 * Every number is little-endian. A field of 16 bits is signed. A state's action is its number in actions.h's list
 * (made from info.c by the Makefile), plus 1; 0 is no action.
 */
#ifndef __OODATA__
#define __OODATA__

/* Each lump's name, and how many of its entries the game expects */
#define OO_FINETAN      "FINETAN"       /* finetangent: FINEANGLES/2 longs */
#define OO_FINESINE     "FINESINE"      /* finesine: 5*FINEANGLES/4 longs */
#define OO_TANTOANG     "TANTOANG"      /* tantoangle: SLOPERANGE+1 longs */
#define OO_STATES       "STATES"        /* states: NUMSTATES records of OO_STATE_FIELDS */
#define OO_MOBJINFO     "MOBJINFO"      /* mobjinfo: NUMMOBJTYPES records of OO_MOBJINFO_FIELDS */

/* A record's fields, in the file's order: F16 two bytes, F32 four, FACT an action (two) */
#define OO_STATE_FIELDS(F16, F32, FACT) \
    F16(sprite) F32(frame) F32(tics) FACT(action) F16(nextstate) F32(misc1) F32(misc2)
#define OO_MOBJINFO_FIELDS(F16, F32) \
    F16(doomednum) F16(spawnstate) F16(spawnhealth) F16(seestate) F16(seesound) F16(reactiontime) \
    F16(attacksound) F16(painstate) F16(painchance) F16(painsound) F16(meleestate) F16(missilestate) \
    F16(deathstate) F16(xdeathstate) F16(deathsound) F32(speed) F32(radius) F32(height) F32(mass) F16(damage) \
    F16(activesound) F32(flags) F16(raisestate)

void OO_LoadData (void);        /* after W_Init: read the five lumps into the zone */

#endif
