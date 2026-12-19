/* One Off Doom: reads the port's data from its PWAD into the zone (oodata.h). On the OO-2 and the host alike. */
#include <stdio.h>
#include <stdint.h>
#include "doomdef.h"
#include "doomtype.h"
#include "info.h"
#include "tables.h"
#include "i_system.h"
#include "w_wad.h"
#include "z_zone.h"
#include "oodata.h"

/* The actions, in actions.h's order: a state's action is its number here, plus 1 */
#define ACTION(n) void n ();
#include "actions.h"
#undef ACTION
static actionf_v actions[] = {
#define ACTION(n) n,
#include "actions.h"
#undef ACTION
};
#define NUMACTIONS ((int)(sizeof(actions) / sizeof(actions[0])))

static const byte* in;          /* the lump being read */
static uint32_t sum;            /* FNV-1a of every value stored, printed so a test can compare it with the host's */

static int32_t Take (int32_t v)
{
    int i;

    for (i = 0; i < 4; i++)
    {
        sum ^= (byte)(v >> (8 * i));
        sum *= 16777619UL;
    }
    return v;
}

static int32_t Get32 (void)
{
    uint32_t v;

    v = in[0] | ((uint32_t)in[1] << 8) | ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
    in += 4;
    return (int32_t)v;
}

static int Get16 (void)
{
    unsigned v;

    v = in[0] | ((unsigned)in[1] << 8);
    in += 2;
    return (int16_t)v;
}

/* The lump, checked to be n records of size bytes, cached until the caller frees it */
static void* Lump (char* name, int32_t n, int size)
{
    int lump;

    lump = W_GetNumForName (name);
    if (W_LumpLength (lump) != n * size)
        I_Error ("OO_LoadData: %s is %li bytes, not %li", name, (long)W_LumpLength (lump), (long)(n * size));
    in = W_CacheLumpNum (lump, PU_STATIC);
    return (void*)in;
}

static void* Longs (char* name, int32_t n)
{
    int32_t* t;
    void* l;
    int32_t i;

    l = Lump (name, n, 4);
    t = Z_Malloc (n * 4, PU_STATIC, 0);
    for (i = 0; i < n; i++)
        t[i] = Get32 ();
    Z_Free (l);
    return t;
}

/* An action's number from its function, 0 for none: the sum is of what was stored, not of what was read */
static int ActionNum (actionf_p1 f)
{
    int k;

    if (!f)
        return 0;
    for (k = 0; k < NUMACTIONS; k++)
        if ((actionf_p1)actions[k] == f)
            return k + 1;
    return -1;
}

#define SIZE16(f) + 2
#define SIZE32(f) + 4

void OO_LoadData (void)
{
    void* l;
    int i;
    int a;
    state_t* st;
    mobjinfo_t* mi;

    finetangent = Longs (OO_FINETAN, FINEANGLES / 2);
    finesine = Longs (OO_FINESINE, 5L * FINEANGLES / 4);
    finecosine = &finesine[FINEANGLES / 4];
    tantoangle = (angle_t*)Longs (OO_TANTOANG, SLOPERANGE + 1);

    l = Lump (OO_STATES, NUMSTATES, 0 OO_STATE_FIELDS (SIZE16, SIZE32, SIZE16));
    states = Z_Malloc ((int32_t)NUMSTATES * sizeof(*states), PU_STATIC, 0);
    for (i = 0; i < NUMSTATES; i++)
    {
        st = &states[i];
#define GET16(f) st->f = Get16 ();
#define GET32(f) st->f = Get32 ();
#define GETACT(f) a = Get16 (); \
        if (a < 0 || a > NUMACTIONS) I_Error ("OO_LoadData: state %i's action is %i", i, a); \
        st->f.acp1 = a ? (actionf_p1)actions[a - 1] : NULL;
        OO_STATE_FIELDS (GET16, GET32, GETACT)
#undef GET16
#undef GET32
    }
    Z_Free (l);

    l = Lump (OO_MOBJINFO, NUMMOBJTYPES, 0 OO_MOBJINFO_FIELDS (SIZE16, SIZE32));
    mobjinfo = Z_Malloc ((int32_t)NUMMOBJTYPES * sizeof(*mobjinfo), PU_STATIC, 0);
    for (i = 0; i < NUMMOBJTYPES; i++)
    {
        mi = &mobjinfo[i];
#define GET16(f) mi->f = Get16 ();
#define GET32(f) mi->f = Get32 ();
        OO_MOBJINFO_FIELDS (GET16, GET32)
#undef GET16
#undef GET32
    }
    Z_Free (l);

    /* The sum of every value as stored: a field too narrow for its value, under oocc or the host, changes it */
    sum = 2166136261UL;
    for (i = 0; i < FINEANGLES / 2; i++)
        Take (finetangent[i]);
    for (i = 0; i < 5 * (FINEANGLES / 4); i++)
        Take (finesine[i]);
    for (i = 0; i <= SLOPERANGE; i++)
        Take ((int32_t)tantoangle[i]);
    for (i = 0; i < NUMSTATES; i++)
    {
        st = &states[i];
#define SUMF(f) Take ((int32_t)st->f);
#define SUMACT(f) Take (ActionNum (st->f.acp1));
        OO_STATE_FIELDS (SUMF, SUMF, SUMACT)
#undef SUMF
    }
    for (i = 0; i < NUMMOBJTYPES; i++)
    {
        mi = &mobjinfo[i];
#define SUMF(f) Take ((int32_t)mi->f);
        OO_MOBJINFO_FIELDS (SUMF, SUMF)
#undef SUMF
    }
    printf ("OO_LoadData: tables, %i states, %i things: sum %08lx\n", NUMSTATES, NUMMOBJTYPES, (unsigned long)sum);
}
