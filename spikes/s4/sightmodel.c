/* S4 (#71): the OO-AP overlay's sight walk, modelled on the host, and the questions a tic counted.
 *
 * Linked into a host build of DOOM of its own (spikes/s4/Makefile), never into DOOM.APP or build/host/doom. Seven of
 * id's files are compiled there with a name changed on the command line, so that these wrappers see the calls:
 *
 *   p_sight.c   P_CheckSight is S4_CheckSightId: P_CheckSight below runs id's, then the model, and compares
 *   p_setup.c   P_SetupLevel is S4_SetupLevelId: P_SetupLevel below runs id's, then cooks the level for the card
 *   p_tick.c    P_Ticker is S4_TickerId: a tic of play, for the counts a tic
 *   p_map.c     its R_PointInSubsector calls are S4_PIS_map, P_BlockLinesIterator S4_BlockLinesIterator, and
 *               P_TeleportMove's definition S4_TeleportMoveId
 *   p_maputl.c, p_mobj.c, g_game.c   their R_PointInSubsector calls are S4_PIS_maputl, _mobj, _game
 *
 * The model is the walk an overlay would run on the card (requirements.md, M5 form (b); ooap-requests.md, "The overlay
 * path", SIGHT): P_CrossBSPNode, P_CrossSubsector, P_DivlineSide and P_SightOpening's slopes, on the level's tables as
 * ooap-requests.md's M7 lays them out, packed into a 256 KB vector memory of 8-byte slots, and read from it by offset,
 * little-endian. Its arithmetic is 32-bit integers as the card's exact ops would give it: wrapping add and subtract
 * (M8.1), FixedMul as VFXMUL, FixedDiv as VFXDIV, and P_DivlineSide's 32-bit products. The tables are cooked from the
 * WAD's lumps, not from DOOM's structures, so the fields sight's walk reads are checked too (a node's partition and
 * children, a subsector, a seg's line and side, a line's points, flags, sides' sectors and mark, a sector's heights).
 * A line's box and slope type and the BLOCKMAP copy are laid out and sized but not read: the line pass's counts below
 * are taken on id's structures. The CPU's part stays the CPU's: REJECT, the
 * start of P_CheckSight (sightzstart, the slopes, strace, t2x, t2y) and validcount, which the card's question carries.
 * The sectors' heights are written to the card's table before a question, where they have changed since the last.
 *
 * The check: on every sight check of a demo, the model's answer, both slopes and sightcounts must be id's, or the run
 * stops with both (exit 1). The counts are printed at the end, as "s4 ..." lines. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "doomdef.h"
#include "doomstat.h"
#include "i_system.h"
#include "w_wad.h"
#include "m_bbox.h"
#include "p_local.h"
#include "r_state.h"

/* id's, as renamed for this build */
boolean S4_CheckSightId (mobj_t* t1, mobj_t* t2);
void S4_SetupLevelId (int episode, int map, int playermask, skill_t skill);
void S4_TickerId (void);
boolean S4_TeleportMoveId (mobj_t* thing, fixed_t x, fixed_t y);
extern fixed_t sightzstart, topslope, bottomslope, t2x, t2y;
extern divline_t strace;
extern int sightcounts[2];
extern byte* rejectmatrix;
extern fixed_t tmbbox[4];
boolean PIT_CheckLine (line_t* ld);

/* ---- the card's vector memory: 256 KB in 8-byte slots (ooap.h: OOAP_MEMSIZE 4, OOAP_SLOT 8) ---- */

#define VMEM	(256L * 1024)
#define SLOT	8
static uint8_t	vmem[VMEM];
static long	vtop;		/* the next free byte, a slot's start */

static long vtake (long bytes)
{
    long	at = vtop;

    vtop += (bytes + SLOT - 1) / SLOT * SLOT;
    if (vtop > VMEM)
	I_Error ("s4: the level needs %ld bytes, over the OO-AP's %ld", vtop, VMEM);
    return at;
}

static int16_t rd16 (long a) { return (int16_t)(vmem[a] | vmem[a + 1] << 8); }
static int32_t rd32 (long a)
{
    return (int32_t)((uint32_t)vmem[a] | (uint32_t)vmem[a + 1] << 8 | (uint32_t)vmem[a + 2] << 16
		     | (uint32_t)vmem[a + 3] << 24);
}
static void wr16 (long a, int v) { vmem[a] = (uint8_t)v; vmem[a + 1] = (uint8_t)(v >> 8); }
static void wr32 (long a, int32_t v)
{
    uint32_t	u = (uint32_t)v;

    vmem[a] = (uint8_t)u; vmem[a + 1] = (uint8_t)(u >> 8); vmem[a + 2] = (uint8_t)(u >> 16);
    vmem[a + 3] = (uint8_t)(u >> 24);
}

/* the tables' handles (offsets) and their records' sizes (ooap-requests.md, M7) */
#define NODE	16	/* 0 x, 2 y, 4 dx, 6 dy (map units); 8, 10 children; 12 reserved */
#define SUB	4	/* 0 numsegs, 2 firstseg */
#define SEGR	4	/* 0 line, 2 side */
#define LINER	32	/* 0 v1.x 2 v1.y 4 v2.x 6 v2.y; 8 left 10 right 12 bottom 14 top; 16 flags; 18, 20 the sides'
			   sectors (-1 none); 22 slopetype; 23 reserved; 24 the walks' mark, INT32; 28 reserved */
#define SECR	8	/* 0 floorheight, 4 ceilingheight, FIXED */
static long	hnode, hsub, hseg, hline, hsec, hbmap;
static int	knodes, ksubs, ksegs, klines, ksecs;
static long	kbmap, ksight, kall;	/* the bytes: the blockmap's lump, sight's tables, all */

/* ---- the card's exact arithmetic ---- */

static int32_t isub (int32_t a, int32_t b) { return (int32_t)((uint32_t)a - (uint32_t)b); }	/* M8.1 */
static int32_t iadd (int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }
static int32_t imul (int32_t a, int32_t b) { return (int32_t)((uint32_t)a * (uint32_t)b); }	/* low 32 bits */
static int32_t fu (int v) { return (int32_t)((uint32_t)(int32_t)v << 16); }	/* a map unit made 16.16 */

static int32_t vfxmul (int32_t a, int32_t b)	/* VFXMUL: id's FixedMul, the low 32 bits of the shifted product */
{
    return (int32_t)(uint32_t)(((int64_t)a * (int64_t)b) >> 16);
}

static int32_t iabs (int32_t a) { return a < 0 ? (int32_t)(0u - (uint32_t)a) : a; }	/* C's: abs(INT32_MIN) is itself */

static int32_t vfxdiv (int32_t a, int32_t b)	/* VFXDIV: id's first test, then a * 65536 / b, truncated */
{
    if ((iabs (a) >> 14) >= iabs (b))
	return (a ^ b) < 0 ? INT32_MIN : INT32_MAX;
    return (int32_t)(uint32_t)((int64_t)a * 65536 / b);
}

/* ---- cooking a level: the WAD's map lumps into the card's tables ---- */

static uint8_t* lump (int n, long* len)
{
    uint8_t*	p;

    *len = W_LumpLength (n);
    p = malloc (*len ? *len : 1);
    if (!p)
	I_Error ("s4: no memory");
    W_ReadLump (n, p);
    return p;
}

static int le16 (const uint8_t* p) { return (int16_t)(p[0] | p[1] << 8); }

static char	cooked[9];

static void cook (const char* name)
{
    int		base = W_GetNumForName ((char*)name);
    long	nv, nl, ns, nseg, nss, nn, nsec, nb;
    uint8_t*	vx = lump (base + ML_VERTEXES, &nv);
    uint8_t*	ld = lump (base + ML_LINEDEFS, &nl);
    uint8_t*	sd = lump (base + ML_SIDEDEFS, &ns);
    uint8_t*	sg = lump (base + ML_SEGS, &nseg);
    uint8_t*	ss = lump (base + ML_SSECTORS, &nss);
    uint8_t*	nd = lump (base + ML_NODES, &nn);
    uint8_t*	se = lump (base + ML_SECTORS, &nsec);
    uint8_t*	bm = lump (base + ML_BLOCKMAP, &nb);
    int		i;

    memset (vmem, 0, sizeof vmem);
    vtop = 0;
    knodes = nn / 28; ksubs = nss / 4; ksegs = nseg / 12; klines = nl / 14; ksecs = nsec / 26; kbmap = nb;
    hnode = vtake ((long)knodes * NODE);
    hsub = vtake ((long)ksubs * SUB);
    hseg = vtake ((long)ksegs * SEGR);
    hline = vtake ((long)klines * LINER);
    hsec = vtake ((long)ksecs * SECR);
    ksight = vtop;
    hbmap = vtake (kbmap);
    kall = vtop;

    for (i = 0; i < knodes; i++)	/* mapnode_t: x y dx dy, two boxes of four, two children */
    {
	const uint8_t*	m = nd + 28L * i;
	long		r = hnode + (long)NODE * i;

	wr16 (r + 0, le16 (m + 0)); wr16 (r + 2, le16 (m + 2));
	wr16 (r + 4, le16 (m + 4)); wr16 (r + 6, le16 (m + 6));
	wr16 (r + 8, le16 (m + 24)); wr16 (r + 10, le16 (m + 26));
    }
    for (i = 0; i < ksubs; i++)		/* mapsubsector_t: numsegs, firstseg */
    {
	wr16 (hsub + (long)SUB * i, le16 (ss + 4L * i));
	wr16 (hsub + (long)SUB * i + 2, le16 (ss + 4L * i + 2));
    }
    for (i = 0; i < ksegs; i++)		/* mapseg_t: v1 v2 angle linedef side offset */
    {
	wr16 (hseg + (long)SEGR * i, le16 (sg + 12L * i + 6));
	wr16 (hseg + (long)SEGR * i + 2, le16 (sg + 12L * i + 8));
    }
    for (i = 0; i < klines; i++)	/* maplinedef_t: v1 v2 flags special tag sidenum[2]; mapsidedef_t's sector at 28 */
    {
	const uint8_t*	m = ld + 14L * i;
	long		r = hline + (long)LINER * i;
	int		v1 = (uint16_t)le16 (m), v2 = (uint16_t)le16 (m + 2), k;
	int		x1 = le16 (vx + 4L * v1), y1 = le16 (vx + 4L * v1 + 2);
	int		x2 = le16 (vx + 4L * v2), y2 = le16 (vx + 4L * v2 + 2);
	int32_t		dx = isub (fu (x2), fu (x1)), dy = isub (fu (y2), fu (y1));

	wr16 (r + 0, x1); wr16 (r + 2, y1); wr16 (r + 4, x2); wr16 (r + 6, y2);
	wr16 (r + 8, x1 < x2 ? x1 : x2); wr16 (r + 10, x1 < x2 ? x2 : x1);	/* P_LoadLineDefs' bbox */
	wr16 (r + 12, y1 < y2 ? y1 : y2); wr16 (r + 14, y1 < y2 ? y2 : y1);
	wr16 (r + 16, le16 (m + 4));
	for (k = 0; k < 2; k++)
	{
	    int	side = le16 (m + 10 + 2 * k);

	    wr16 (r + 18 + 2 * k, side == -1 ? -1 : le16 (sd + 30L * side + 28));
	}
	vmem[r + 22] = !dx ? ST_VERTICAL : !dy ? ST_HORIZONTAL : vfxdiv (dy, dx) > 0 ? ST_POSITIVE : ST_NEGATIVE;
    }
    for (i = 0; i < ksecs; i++)		/* mapsector_t: floorheight ceilingheight ... */
    {
	wr32 (hsec + (long)SECR * i, fu (le16 (se + 26L * i)));
	wr32 (hsec + (long)SECR * i + 4, fu (le16 (se + 26L * i + 2)));
    }
    memcpy (vmem + hbmap, bm, kbmap);	/* the WAD's BLOCKMAP as it is */

    free (vx); free (ld); free (sd); free (sg); free (ss); free (nd); free (se); free (bm);
    strncpy (cooked, name, 8);
    printf ("s4 cooked %s: nodes %d subsectors %d segs %d lines %d sectors %d blockmap %ld B;"
	    " sight's tables %ld B, all %ld B of %ld\n", name, knodes, ksubs, ksegs, klines, ksecs, kbmap,
	    ksight, kall, VMEM);
    if (knodes != numnodes || ksubs != numsubsectors || ksegs != numsegs || klines != numlines
	|| ksecs != numsectors)
	I_Error ("s4: %s cooked with other counts than DOOM loaded", name);
}

void P_SetupLevel (int episode, int map, int playermask, skill_t skill)
{
    char	name[9];

    S4_SetupLevelId (episode, map, playermask, skill);
    if (gamemode == commercial)
	sprintf (name, "MAP%02i", map);
    else
	sprintf (name, "E%iM%i", episode, map);
    cook (name);
}

/* ---- the counts ---- */

struct count { double n, max; };
static void add (struct count* c, double v) { c->n += v; if (v > c->max) c->max = v; }

static int	intic;		/* inside P_Ticker */
static long	tics;
static struct count sight, walks, sectorwrites, pis, checks, lineqs;
static struct count tsight, twalks, tpis, tchecks, tlineqs;	/* this tic's, and the most in a tic */
static double	tw_sight, tw_walks, tw_pis, tw_checks, tw_lineqs;

/* sight's walk, per question: nodes, subsectors, segs, lines tested, side tests, lines crossed, openings, divides */
static struct count wnodes, wsubs, wsegs, wlines, wsides, wcross, wopen, wdiv;
static double	q_nodes, q_subs, q_segs, q_lines, q_sides, q_cross, q_open, q_div;
/* a point's subsector: nodes a walk */
static struct count pnodes;
/* the blockmap's line pass, per question: cells, lines tested (unmarked), hits; over 8 hits */
static struct count bcells, blines, bhits;
static long	boverflow;
static long	nsame;
static int	differed;

void P_Ticker (void)
{
    tw_sight = tw_walks = tw_pis = tw_checks = tw_lineqs = 0;
    intic = 1;
    S4_TickerId ();
    intic = 0;
    tics++;
    add (&tsight, tw_sight); add (&twalks, tw_walks); add (&tpis, tw_pis); add (&tchecks, tw_checks);
    add (&tlineqs, tw_lineqs);
}

/* ---- the model's walk: what the overlay would run, on the card's tables ---- */

struct mdiv { int32_t x, y, dx, dy; };
static struct mdiv	mstrace;
static int32_t		mt2x, mt2y, mzstart, mtop, mbottom, mvc;

static int mside (int32_t x, int32_t y, const struct mdiv* node)	/* P_DivlineSide, as M8.3 has it */
{
    int32_t	dx, dy, left, right;

    q_sides++;
    if (!node->dx)
    {
	if (x == node->x)
	    return 2;
	if (x <= node->x)
	    return node->dy > 0;
	return node->dy < 0;
    }
    if (!node->dy)
    {
	if (x == node->y)	/* id's: x, not y */
	    return 2;
	if (y <= node->y)
	    return node->dx < 0;
	return node->dx > 0;
    }
    dx = isub (x, node->x);
    dy = isub (y, node->y);
    left = imul (node->dy >> FRACBITS, dx >> FRACBITS);
    right = imul (dy >> FRACBITS, node->dx >> FRACBITS);
    if (right < left)
	return 0;
    if (left == right)
	return 2;
    return 1;
}

static int32_t mintercept (const struct mdiv* v2, const struct mdiv* v1)	/* P_InterceptVector2 */
{
    int32_t	num, den;

    den = isub (vfxmul (v1->dy >> 8, v2->dx), vfxmul (v1->dx >> 8, v2->dy));
    if (den == 0)
	return 0;
    num = iadd (vfxmul (isub (v1->x, v2->x) >> 8, v1->dy), vfxmul (isub (v2->y, v1->y) >> 8, v1->dx));
    q_div++;
    return vfxdiv (num, den);
}

static int mcrosssub (int num)	/* P_CrossSubsector, with P_SightOpening */
{
    long	sub = hsub + (long)SUB * num;
    int		count = rd16 (sub), i = rd16 (sub + 2);

    q_subs++;
    for (; count; i++, count--)
    {
	long		seg = hseg + (long)SEGR * i;
	int		ln = rd16 (seg), side = rd16 (seg + 2);
	long		line = hline + (long)LINER * ln;
	int32_t		v1x, v1y, v2x, v2y, opentop, openbottom, frac, slope;
	int32_t		ff, fc, bf, bc;
	struct mdiv	divl;
	int		s1, s2, fs, bs;

	q_segs++;
	if (rd32 (line + 24) == mvc)
	    continue;
	wr32 (line + 24, mvc);
	q_lines++;
	v1x = fu (rd16 (line)); v1y = fu (rd16 (line + 2));
	v2x = fu (rd16 (line + 4)); v2y = fu (rd16 (line + 6));
	s1 = mside (v1x, v1y, &mstrace);
	s2 = mside (v2x, v2y, &mstrace);
	if (s1 == s2)
	    continue;
	divl.x = v1x; divl.y = v1y;
	divl.dx = isub (v2x, v1x); divl.dy = isub (v2y, v1y);
	s1 = mside (mstrace.x, mstrace.y, &divl);
	s2 = mside (mt2x, mt2y, &divl);
	if (s1 == s2)
	    continue;
	q_cross++;
	if (!(rd16 (line + 16) & ML_TWOSIDED))
	    return false;
	fs = rd16 (line + 18 + 2 * side);
	bs = rd16 (line + 18 + 2 * (side ^ 1));
	if (fs < 0 || bs < 0)
	    I_Error ("s4: line %d is two-sided with no sector on a side", ln);
	ff = rd32 (hsec + (long)SECR * fs); fc = rd32 (hsec + (long)SECR * fs + 4);
	bf = rd32 (hsec + (long)SECR * bs); bc = rd32 (hsec + (long)SECR * bs + 4);
	if (ff == bf && fc == bc)
	    continue;
	q_open++;
	opentop = fc < bc ? fc : bc;
	openbottom = ff > bf ? ff : bf;
	if (openbottom >= opentop)
	    return false;
	frac = mintercept (&mstrace, &divl);
	if (ff != bf)
	{
	    q_div++;
	    slope = vfxdiv (isub (openbottom, mzstart), frac);
	    if (slope > mbottom)
		mbottom = slope;
	}
	if (fc != bc)
	{
	    q_div++;
	    slope = vfxdiv (isub (opentop, mzstart), frac);
	    if (slope < mtop)
		mtop = slope;
	}
	if (mtop <= mbottom)
	    return false;
    }
    return true;
}

static int mcrossnode (int bspnum)	/* P_CrossBSPNode */
{
    long	node;
    struct mdiv	d;
    int		side;

    if (bspnum & NF_SUBSECTOR)
    {
	if (bspnum == -1)
	    return mcrosssub (0);
	return mcrosssub (bspnum & ~NF_SUBSECTOR);
    }
    q_nodes++;
    node = hnode + (long)NODE * bspnum;
    d.x = fu (rd16 (node)); d.y = fu (rd16 (node + 2));
    d.dx = fu (rd16 (node + 4)); d.dy = fu (rd16 (node + 6));
    side = mside (mstrace.x, mstrace.y, &d);
    if (side == 2)
	side = 0;
    if (!mcrossnode ((uint16_t)rd16 (node + 8 + 2 * side)))
	return false;
    if (side == mside (mt2x, mt2y, &d))
	return true;
    return mcrossnode ((uint16_t)rd16 (node + 8 + 2 * (side ^ 1)));
}

/* the CPU's writes: each sector's heights, where they changed since the card's copy */
static int syncsectors (void)
{
    int		i, n = 0;

    for (i = 0; i < numsectors; i++)
    {
	long	r = hsec + (long)SECR * i;

	if (rd32 (r) != sectors[i].floorheight || rd32 (r + 4) != sectors[i].ceilingheight)
	{
	    wr32 (r, sectors[i].floorheight);
	    wr32 (r + 4, sectors[i].ceilingheight);
	    n++;
	}
    }
    return n;
}

boolean P_CheckSight (mobj_t* t1, mobj_t* t2)
{
    int		c0 = sightcounts[0], c1 = sightcounts[1];
    int		m0 = 0, m1 = 0;
    boolean	id, m;
    int32_t	pnum;
    int		s1, s2;

    id = S4_CheckSightId (t1, t2);

    /* the CPU's part, as id's P_CheckSight: REJECT, then the question's operands */
    s1 = t1->subsector->sector->secnum;
    s2 = t2->subsector->sector->secnum;
    pnum = (int32_t)s1 * numsectors + s2;
    if (rejectmatrix[pnum >> 3] & (1 << (pnum & 7)))
    {
	m0 = 1;
	m = false;
    }
    else
    {
	m1 = 1;
	add (&sectorwrites, syncsectors ());
	mvc = validcount;	/* id's walk ran with this one: the card's question carries it */
	mzstart = t1->z + t1->height - (t1->height >> 2);
	mtop = (t2->z + t2->height) - mzstart;
	mbottom = t2->z - mzstart;
	mstrace.x = t1->x; mstrace.y = t1->y;
	mt2x = t2->x; mt2y = t2->y;
	mstrace.dx = t2->x - t1->x; mstrace.dy = t2->y - t1->y;
	q_nodes = q_subs = q_segs = q_lines = q_sides = q_cross = q_open = q_div = 0;
	m = mcrossnode (numnodes - 1);
	add (&wnodes, q_nodes); add (&wsubs, q_subs); add (&wsegs, q_segs); add (&wlines, q_lines);
	add (&wsides, q_sides); add (&wcross, q_cross); add (&wopen, q_open); add (&wdiv, q_div);
    }
    if (sightcounts[0] - c0 != m0 || sightcounts[1] - c1 != m1 || m != id
	|| (m1 && (mtop != topslope || mbottom != bottomslope)))
    {
	printf ("s4 DIFFERENT at check %ld, tic %ld (gametic %d), %s: model %d top %lx bottom %lx counts +%d +%d;"
		" id's %d top %lx bottom %lx counts +%d +%d\n", nsame + 1, tics, gametic, cooked,
		m, (unsigned long)(uint32_t)mtop, (unsigned long)(uint32_t)mbottom, m0, m1,
		id, (unsigned long)(uint32_t)topslope, (unsigned long)(uint32_t)bottomslope,
		sightcounts[0] - c0, sightcounts[1] - c1);
	differed = 1;	/* no report, so no "the same" line */
	fflush (stdout);
	exit (1);
    }
    nsame++;
    if (intic)
    {
	tw_sight++;
	add (&sight, 1);
	if (m1) { tw_walks++; add (&walks, 1); }
    }
    return id;
}

/* ---- a point's subsector, by its caller, and P_CheckPosition ---- */

static int	inteleport, cppending;
static long	pisload;

static subsector_t* pointsub (fixed_t x, fixed_t y)
{
    int		n = numnodes - 1, k = 0;

    if (!intic)
    {
	pisload++;
	return R_PointInSubsector (x, y);
    }
    if (numnodes)
	while (!(n & NF_SUBSECTOR))	/* id's walk, counted */
	{
	    node_t*	node = &nodes[n];

	    n = node->children[R_PointOnSide (x, y, node)];
	    k++;
	}
    tw_pis++;
    add (&pis, 1);
    add (&pnodes, k);
    return R_PointInSubsector (x, y);
}

subsector_t* S4_PIS_maputl (fixed_t x, fixed_t y) { return pointsub (x, y); }	/* P_SetThingPosition: from P_TryMove, P_SpawnMobj and the rest */
subsector_t* S4_PIS_mobj (fixed_t x, fixed_t y) { return pointsub (x, y); }	/* P_NightmareRespawn, P_RespawnSpecials: none in the three demos */
subsector_t* S4_PIS_game (fixed_t x, fixed_t y) { return pointsub (x, y); }	/* G_CheckSpot: net and deathmatch respawns, from G_Ticker, outside P_Ticker */
subsector_t* S4_PIS_map (fixed_t x, fixed_t y)	/* P_CheckPosition, and P_TeleportMove */
{
    if (intic && !inteleport)
    {
	tw_checks++;
	add (&checks, 1);
	cppending = 1;
    }
    return pointsub (x, y);
}

boolean P_TeleportMove (mobj_t* thing, fixed_t x, fixed_t y)
{
    boolean	r;

    inteleport = 1;
    r = S4_TeleportMoveId (thing, x, y);
    inteleport = 0;
    return r;
}

static int32_t*	bmarks;		/* the card's own marks, for the line pass's question */
static int	nbmarks;

/* The card's whole answer to one BLOCKLINES question (ooap-requests.md, "The overlay path"): every cell of the box in
 * id's order, each line once, the hits those that M8.4 says the box touches. Counted on id's structures; nothing is
 * changed. The CPU stops at its first PIT_CheckLine false, but the card answers them all. */
static void blockquestion (void)
{
    int		xl = (tmbbox[BOXLEFT] - bmaporgx) >> MAPBLOCKSHIFT;
    int		xh = (tmbbox[BOXRIGHT] - bmaporgx) >> MAPBLOCKSHIFT;
    int		yl = (tmbbox[BOXBOTTOM] - bmaporgy) >> MAPBLOCKSHIFT;
    int		yh = (tmbbox[BOXTOP] - bmaporgy) >> MAPBLOCKSHIFT;
    int		bx, by, cells = 0, tested = 0, hits = 0;

    if (nbmarks != numlines)
    {
	free (bmarks);
	bmarks = calloc (numlines, sizeof *bmarks);
	nbmarks = numlines;
    }
    for (bx = xl; bx <= xh; bx++)
	for (by = yl; by <= yh; by++)
	{
	    short*	list;

	    if (bx < 0 || by < 0 || bx >= bmapwidth || by >= bmapheight)
		continue;
	    cells++;
	    for (list = blockmaplump + blockmap[by * bmapwidth + bx]; *list != -1; list++)
	    {
		line_t*	ld = LINE (*list);

		if (bmarks[*list] == validcount)
		    continue;
		bmarks[*list] = validcount;
		tested++;
		if (tmbbox[BOXRIGHT] <= ld->bbox[BOXLEFT] || tmbbox[BOXLEFT] >= ld->bbox[BOXRIGHT]
		    || tmbbox[BOXTOP] <= ld->bbox[BOXBOTTOM] || tmbbox[BOXBOTTOM] >= ld->bbox[BOXTOP])
		    continue;
		if (P_BoxOnLineSide (tmbbox, ld) == -1)
		    hits++;
	    }
	}
    add (&bcells, cells);
    add (&blines, tested);
    add (&bhits, hits);
    if (hits > 8)
	boverflow++;
}

boolean S4_BlockLinesIterator (int x, int y, boolean (*func) (line_t*))
{
    if (func == PIT_CheckLine && cppending && intic)
    {
	cppending = 0;
	tw_lineqs++;
	add (&lineqs, 1);
	blockquestion ();
    }
    return P_BlockLinesIterator (x, y, func);
}

/* ---- the report ---- */

static void pertic (const char* what, struct count* c, struct count* t)	/* in all, a tic, the most in one tic */
{
    printf ("s4 %-36s %9.0f %8.2f %8.0f\n", what, c->n, c->n / tics, t->max);
}

static void per (const char* what, struct count* c, double over)	/* in all, an average, the most in one */
{
    printf ("s4 %-36s %9.0f %8.2f %8.0f\n", what, c->n, over ? c->n / over : 0, c->max);
}

static void report (void)
{
    if (!tics || differed)
	return;
    printf ("s4 the same: %ld sight checks, model and id's: answer, slopes and sightcounts\n", nsame);
    printf ("s4 %ld tics of play; %s's vector memory: sight's tables %ld B, all %ld B\n", tics, cooked, ksight, kall);
    printf ("s4 %-36s %9s %8s %8s\n", "", "in all", "a tic", "most");
    pertic ("sight checks (P_CheckSight)", &sight, &tsight);
    pertic ("  sight questions (past REJECT)", &walks, &twalks);
    pertic ("a point's subsector (walks)", &pis, &tpis);
    pertic ("P_CheckPosition", &checks, &tchecks);
    pertic ("  line passes (BLOCKLINES questions)", &lineqs, &tlineqs);
    printf ("s4 %-36s %9s %8s %8s\n", "", "in all", "each", "most");
    per ("sight: nodes", &wnodes, walks.n);
    per ("sight: subsectors", &wsubs, walks.n);
    per ("sight: segs", &wsegs, walks.n);
    per ("sight: lines tested", &wlines, walks.n);
    per ("sight: side tests", &wsides, walks.n);
    per ("sight: lines crossed", &wcross, walks.n);
    per ("sight: openings with a step", &wopen, walks.n);
    per ("sight: divides", &wdiv, walks.n);
    per ("sight: sector heights written", &sectorwrites, walks.n);
    per ("subsector: nodes", &pnodes, pis.n);
    per ("line pass: cells", &bcells, lineqs.n);
    per ("line pass: lines tested", &blines, lineqs.n);
    per ("line pass: hits", &bhits, lineqs.n);
    printf ("s4 line passes with over 8 hits: %ld; subsector walks outside play (loading): %ld\n", boverflow, pisload);
    printf ("s4 sector heights written a tic: %.2f\n", sectorwrites.n / tics);
}

/* DOOM's -timedemo ends with I_Error, which exits: report then */
static void start (void) __attribute__ ((constructor));
static void start (void) { atexit (report); }
