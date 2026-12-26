# What One Off Doom asks of the OO-AP

**Summary.** One Off Doom spends most of each game tic on two kinds of questions about the level's geometry: whether
one thing can see another (`P_CheckSight`), and whether a moving thing's box hits a line or a thing
(`P_CheckPosition` and the point-in-subsector walk under it). In DEMO1 they are **38%** and **18%** of a tic, and
the tic as a whole needs **3.9 times** the 65816's second to run at DOOM's 35 tics a second (P1 and P2,
[requirements.md](requirements.md#p2-the-requirements-ranked)). The answers must be id's, bit for bit, and come in
id's order, or the demos stop matching. So the OO-AP would answer them one at a time while the CPU waits, and three
properties decide what it is worth: that its integer arithmetic is exact, that a small question comes back quickly,
and that the level's geometry stays in its vector memory. This document asks for those, one section a request, each
written to become one ooap issue in its Feature template. Everything here is a proposal for the owner to review with
the OO-AP's designer: the interfaces especially are for the designer to change.

| Request | What DOOM gains (DEMO1) | Depends on | Priority |
| --- | --- | --- | --- |
| [M1: FixedMul and FixedDiv by the scalar registers](#m1-fixedmul-and-fixeddiv-by-the-scalar-registers) | 0.79 M cycles a frame (*estimate*, the low end; 1.30 high), of which 0.062 M a tic (*measured* share, at the 30-cycle target); 0.48 to 0.50 frames a second alone; 10.26 to 10.52 at the end of the stack | the card fitted (M2); nearly all of it is in SDK 0.6.0 | 1: small, and mostly there |
| [M8.1: exact 32-bit add, subtract and compare on vectors](#m81-exact-32-bit-add-subtract-and-compare) | makes form (a)'s box tests possible as jobs: 0.056 M a tic at 50 µs a question (*estimate*) | – | 2: needed by any exact job |
| [M6: a low-latency path for a small job](#m6-a-low-latency-path-for-a-small-job) | sets every question's gain: M5 takes 0.49 / 0.56 / 0.58 M off a tic at 200 / 50 / 10 µs a question (*estimate*) | – | 2: it decides M5's worth |
| [The overlay path: UCLOAD and overlays in the emulator](#the-overlay-path-ucload-and-overlays-in-the-emulator) | sight, 0.425 M a tic at 50 µs (*measured* count, *estimate* latency), and the point-in-subsector walk, 0.081 M (*derived* count) | ooap's overlay work (APE4); M6 | 1: the largest gain |
| [M8.2-M8.5: the side tests as single ops](#m82-m85-the-side-tests-as-single-ops) | each test one exact op, not several jobs and a read-back; part of the 0.56 M above | the overlay path, or built in | 3: inside the overlay, or after it |
| [M7: vector memory for the level](#m7-vector-memory-for-the-level) | none of its own: the largest level needs about 86 KB (*estimate*), and 256 KB is fitted | – | 4: met; asks only to keep it, and for a file load |

**What M5, all of it, would do:** with the requests above, sight and collision on the card (requirement M5) take
DEMO1's logic from 2.84 to **1.34 times** the CPU at 35 tics a second, stacked on the port's own work and the
platform's other rows (*estimate*, at 50 µs a question). Taken out of that stack, the stack's frame rate falls from
10.5 to 7.3 frames a second in DEMO1 (one tic a frame, as P1's scenes ran). No other row moves the logic as far.

**The figures' marks:** *measured* is from a run (P1's frames, P2's 2,002 samples of DEMO1's tic, or the host's
call counts in findings §16); *derived* is computed from measured counts with an assumption named beside it; an
*estimate* rests on a figure no one has measured yet, named. A second is the 65816's 10.227 M cycles, at 10.23 MHz.

## How the requests are ordered and depend on each other

1. **M1** stands alone, and SDK 0.6.0 has nearly all of it: the port's unit X3 can use it on the emulator now.
2. **M8.1 and M6** come next: every exact question needs M8.1's integers, and every question pays M6's latency.
   Kit oo2/0.15 runs jobs, so the port's spike S4 can measure a job's round trip there today, with exact ops only
   (VFXMUL), and say what M6 must beat.
3. **The overlay path** carries the largest gain, sight. It waits on ooap's overlay work (APE4); until then S4
   models the overlay's walk on the host, against id's C.
4. **M8.2-M8.5** are the operations inside DOOM's overlay. Built in as job ops they would also serve form (a) before
   overlays exist; inside the overlay they are its microcode.
5. **M7** is met by today's 256 KB. It asks that the size stays, and for a way to load a level by DMA.

## The constraint every request serves

DOOM's game logic is deterministic: id's demos replay the game from recorded input, and any difference in any
answer makes the replay diverge. So the card's answer to each question must be **exactly** what id's C computes,
including its overflows and its oddities, and the questions must be answered **in id's order**: a monster checks
sight against positions that thinkers earlier in the same tic have moved, and against floors that moving sectors
have changed. The base case is therefore one question at a time, with the CPU waiting for each answer. Batching is
allowed only where the order provably doesn't matter: one `P_CheckPosition`'s tests against the level's static
lines, for one.

The questions a tic, DEMO1 (P2; requirements.md, "The questions a tic, and the gain"):

| Question | Of the tic (2,002 samples) | Questions a tic | Cost on the CPU now | Left on the CPU at 10 / 50 / 200 µs a question |
| --- | ---: | ---: | ---: | --- |
| Sight (`P_CheckSight`'s walk) | 761 samples, 38.0%, 0.436 M cycles, *measured* | 22.0, *measured* (37,618 calls in DEMO1, on the host) | 19,800 cycles, about 1.9 ms | 0.002 / 0.011 / 0.045 M |
| A point's subsector (`R_PointInSubsector`) | 151 samples, 7.5%, 0.087 M, *measured* | about 12, *derived*, rough | about 7,200 cycles | 0.001 / 0.006 / 0.025 M |
| A box against the blockmap's lines and things | half of 221 samples, 0.063 M, *estimate* (half the iterators' time is the pure test) | about 13, *derived*, rough | about 4,900 cycles | 0.001 / 0.007 / 0.027 M |
| **All** | 0.586 M a tic | about 47, about 1,650 a second | | 0.005 / 0.024 / 0.096 M |

The two derived counts should agree (each `P_CheckPosition` makes one subsector walk), and S4 counts both. At 1,650
questions a second, the waiting alone is a third of the CPU's second at 200 µs a question, 8% at 50 µs, and under 2%
at 10 µs.

## M1: FixedMul and FixedDiv by the scalar registers

**What is asked:** that a program holding the OO-AP can compute id's 16.16 `FixedMul` and `FixedDiv`, bit for bit,
through the scalar registers in a few dozen 65816 cycles, and that ooap's contract states the operations' exact
semantics and their time.

**The semantics.** id's `m_fixed.c`, which the card's FXMUL and FXDIV (`OOAP_C_FXMUL` $20, `OOAP_C_FXDIV` $21) and
the jobs VFXMUL and VFXDIV already name. The operands and the result are signed 32-bit integers holding 16.16
values, little-endian in OPBUF (A at 0-3, B at 4-7, the result at 0-3):

```c
typedef int32_t fixed_t;
#define FRACBITS 16

fixed_t FixedMul (fixed_t a, fixed_t b)
{
    /* the 64-bit product, shifted arithmetically, its low 32 bits kept: it wraps, it never saturates */
    return (fixed_t)(((int64_t)a * (int64_t)b) >> FRACBITS);
}

fixed_t FixedDiv (fixed_t a, fixed_t b)
{
    /* id's overflow test, with C's 32-bit abs(): abs(INT32_MIN) is INT32_MIN, so a = INT32_MIN fails the test */
    if ((abs (a) >> 14) >= abs (b))
        return (a ^ b) < 0 ? INT32_MIN : INT32_MAX;
    /* FixedDiv2: the quotient of a * 65536 by b, truncated toward zero; the test above keeps it in 32 bits */
    return (fixed_t)(((int64_t)a << FRACBITS) / b);
}
```

- **Edge cases:** FixedMul wraps on overflow, as id's `long long` does. FixedDiv's overflow is its own first test,
  INT32_MIN or INT32_MAX by the operands' signs, and b = 0 always takes it, except a = INT32_MIN with b = 0. id calls
  `I_Error` there, and kit 0.15 answers $80000000 (ooap's `docs/ref.md`). DOOM never divides INT32_MIN by 0 as far
  as the port knows, and the check below would show it if it did. No flag, no rounding mode and no saturation
  applies to either operation.
- **Kit oo2/0.15 already does this:** its `fixed_mul` and `fixed_div` are this C on 32-bit integers. id's
  `FixedDiv2` uses a double; the port's C reference uses the integer form above, and spike S1 found it equal to the
  double on tens of millions of inputs (findings §9).

**The interface, a proposal.** What the port would do, per call, holding the card through OODOS's group $15 as
oocc's `ooap.h` does (no system call an operation): write A and B to OPBUF (two 16-bit stores each), write $20 or
$21 to CMD, wait until STATUS's BUSY clears, read the result (two 16-bit loads). About 40 cycles of the 65816's
loads and stores with the data bank set to the card's (*estimate*), plus the wait. Asked of ooap:

- the time from the CMD write to the result, in the card's cycles, stated in the contract, so the port can tell
  whether to poll at all;
- whether a read of OPBUF while BUSY holds the CPU (/WAIT, as requirement M1 says) instead of the program polling;
- whether a write to OPBUF's last byte can start a command chosen beforehand, saving the CMD write a call.

**Why DOOM needs it.** A FixedMul in the port's assembly costs 465-716 cycles and a FixedDiv 1,000-1,800 (S1,
*measured*). At M1's target of about 30 cycles a call they take **5.4% of a tic** (0.062 M cycles in DEMO1,
*measured* share), and 0.73-1.24 M cycles of each frame's rendering set-up (*estimate*, from D6's profile). M1 is
the ranking's fourth row: 0.79 M a frame off DEMO1 at the low end, 24 M cycles a second at 30 frames and 35 tics
(39 at the high end). At today's protocol path of about 11 µs a call (findings §7) the tic's part is about 5.0%;
the rendering's part needs the faster path more, as it makes many more calls.

**How the port proves it.** Every FixedMul and FixedDiv of the three demos computed both ways, by the card and by
the port's C reference (`FixedMulC`, `FixedDivC`), and compared; any difference stops the game with both answers
(as `-oosightcheck` does for the sight walk). The demos must then sync on the card with the C references off. The
time per call is measured on the emulator and reported, not pinned.

**Depends on:** the OO-AP fitted and reachable (M2: oo-2 issue 1, ooap's APE6, OODOS's group $15). Nothing else.

**Open questions for the designer:** is the scalar path's time on the card fixed, or does a running job delay it?
Is the 11 µs in findings §7 the protocol's or the registers'?

**Out of scope:** an oocc library entry for FixedMul: the port drives the registers itself, in assembly.

## M8.1: exact 32-bit add, subtract and compare

**What is asked:** vector operations that add, subtract and compare signed 32-bit integers exactly, wrapping on
overflow as C's `int32_t` arithmetic does on the OO-2's compiler, on `OOAP_FMT_FIXED` and `OOAP_FMT_INT32` elements.

**Why it is asked.** In kit oo2/0.15, VADD, VSUB, VCLAMP, VMIN, VMAX and VGATHER load each 16.16 element into the
card's float value and store the result back: rounded to 24 bits under CONTROL's SINGLE, and saturating with
OPERR, not wrapping, where a result passes 32 bits (the emulator's `ooap_jobs.cpp`). Only VFXMUL, VFXDIV and
VFXRECIP are exact. VCLAMP can give a sign, but the sign of a float difference: two distinct 32-bit values can round
to the same float, and an overflowed difference saturates where C's wraps. DOOM's side tests are a subtract, two
FixedMuls and a compare, so as jobs today they aren't exact.

**The semantics:**

```c
int32_t iadd (int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }   /* wraps */
int32_t isub (int32_t a, int32_t b) { return (int32_t)((uint32_t)a - (uint32_t)b); }   /* wraps */
int32_t icmp (int32_t a, int32_t b) { return a < b ? -1 : a > b ? 1 : 0; }             /* signed */
```

- On 16.16 the bits are the same as on INT32: the point plays no part.
- No rounding mode, no SINGLE, no exception flag and **no saturation** applies. INT32_MIN − 1 is INT32_MAX.
- A gather (VGATHER) of 16.16 or INT32 elements moves the bits unchanged, whatever CONTROL says.

**The interface, a proposal.** Either VADD, VSUB and VGATHER defined as integer operations when FMT is FIXED or
INT32, or new job ops, say VIADD, VISUB and VICMP (D = icmp(A, B), as INT32, or packed bytes of −1, 0, 1). An
arithmetic shift right by PARAM bits (VISAR) is wanted too if sight is ever done as jobs rather than an overlay, for
`P_DivlineSide`'s and `P_InterceptVector2`'s shifts of values computed on the card.

**Why DOOM needs it.** Without exact integers no question can be answered bit for bit by jobs: form (a)'s box tests
(0.063 M cycles a tic, *estimate*; 0.056 M saved at 50 µs a question) depend on it, and so does any form (a) part of
sight.

**How the port proves it.** A test on the emulator of every op on the edges (0, ±1, INT32_MIN, INT32_MAX, their
sums' and differences' wraps), against the C above; then the box tests of the three demos, compared with id's
`P_BoxOnLineSide` on every call.

**Depends on:** nothing. **Open question:** is changing VADD's and VSUB's meaning on FIXED better than new ops, for
programs that rely on today's saturation?

## M6: a low-latency path for a small job

**What is asked:** a way to give the OO-AP a small job, or one overlay op, with its operands, and have its answer
back in about 10 µs plus the operation's own time, without the ring, the reply event or a system call.

**The semantics.** Those of the job or overlay op it carries, unchanged: this request is about the path only. The
answer must be complete when the CPU reads it, and the job must see every write the CPU made to vector memory
before it (a sector's new floor height, for one), in order.

**The interface, a proposal.** A register window beside OPBUF for one job descriptor (the 24 bytes of `OOAP_J_*`)
and up to 32 bytes of operands (a sight question is 36: strace's x, y, dx, dy, the target's x and y, the eye's z,
and the two slopes; M8.2's box test 16, plus the line list's handle). A write to a doorbell register runs it at once,
or as soon as the ring's current job ends. STATUS gains a bit for "the register job is done", and the reply's 4
bytes (`OOAP_JR_DONE`, `OOAP_JR_FIRST`) and up to 16 bytes of results appear in a result window. The program holds
the card through OODOS's group $15, as for M1. An alternative the designer may prefer: OODOS giving the program the
card's ring directly, if a job's round trip that way is near 10 µs.

**Why DOOM needs it.** M5's about 47 questions a tic in DEMO1 are about 1,650 a second at 35 tics, each answered
before the game goes on (the table above). The latency decides what M5 is worth: it takes 0.58 M cycles off a tic at
10 µs a question, 0.56 at 50 and 0.49 at 200 (*estimate*), and the waiting alone is under 2% of the CPU's second at
10 µs, 8% at 50 and a third at 200. Sight, at 19,800 cycles a question now, keeps most of its gain at any of them;
the small questions (7,200 and 4,900 cycles) lose a quarter to nearly half of theirs at 200 µs.

**How the port proves it.** S4 (#71) times a job of exact ops (VFXMUL) on the emulator today, from the program,
split into the arithmetic and the transport. The same measurement on the new path, against it, is the proof.

**Depends on:** nothing; M5 depends on it. **Open questions:** does a register job share the sequencer with the
ring's jobs, and if so how long can a long job make a register job wait? Can the CPU write vector memory directly
(the sector heights), or only by a transfer?

## The overlay path: UCLOAD and overlays in the emulator

**What is asked:** UCLOAD and overlay ops ($80-$BF) working in the emulator, as ooap's overlay work (APE4) defines
them, so that DOOM's two walks can be one overlay op each.

**Why it is asked.** Kit oo2/0.15 answers every overlay op with `E_NOUCODE` ("UCLOAD is APE4's", the emulator's
`ooap_jobs.cpp`). Sight crosses the segs of only the subsectors its BSP walk visits, in the walk's order, stopping
at the first blocking line: as jobs it would take a round trip a node. As one overlay op it is one question.

**The semantics.** The two walks, exactly as id's C in this repo's `doom/` (id's code; the port's changes there
are marked and change no answer):

- **SIGHT:** `P_CheckSight` from its `validcount++` on (`doom/p_sight.c`): `P_CrossBSPNode (numnodes-1)`, with
  `P_CrossSubsector`, `P_DivlineSide` (M8.3), `P_InterceptVector2` and the openings' slopes. Its inputs are
  `strace` (x, y, dx, dy), `t2x`, `t2y`, `sightzstart`, `topslope` and `bottomslope`, which the CPU computes as id
  does; its answers are the boolean and the two slopes as they end (they are globals that `p_map.c` shares, and the
  port's check compares them). REJECT's lookup stays on the CPU, before the question.
- **POINTINSUB:** `R_PointInSubsector` (`doom/r_main.c`): from node `numnodes-1`, `R_PointOnSide` (M8.2) at each
  node until a child has `NF_SUBSECTOR` (bit 15) set; the answer is the subsector's number. With no nodes it is 0.

The edge cases are id's: `P_CrossBSPNode` treats `bspnum == -1` as subsector 0; `P_DivlineSide`'s "on the line"
(2) counts as side 0 at a node; `P_InterceptVector2` returns 0 for parallel lines, and FixedDiv's overflow (M1)
then gives the slope; every subtract wraps (M8.1). `validcount`: the walk marks each line it tests and skips a line
already marked in the same check. A mark of the card's own, a number a check, is equivalent, since id only compares
it with the current check's; a mark narrower than 32 bits must be cleared when it wraps (DEMO1 makes 37,618 checks).
The sectors' floor and ceiling heights change as the game runs, so the CPU writes a sector's heights to vector
memory when they change, before the next question.

**The interface, a proposal.** One overlay, `DOOM.MC`, loaded by UCLOAD once at the start, holding SIGHT, POINTINSUB
and M8.2-M8.5, each an op number in $80-$BF; ooap's design already sketches a `DOOM.MC` with rendering jobs
(WALLCOLS, PLANEROWS, SPRITEPROJ). The level's tables in vector memory, by handles given in the job (M7's layout).
The question by M6's path, the answer in its result window.

**Why DOOM needs it.** Sight is the largest part of a tic: 38.0% of DEMO1's (0.436 M cycles, *measured*), already
in assembly on the CPU (findings §22). At 50 µs a question the card leaves 0.011 M of it, taking 0.425 M off a tic,
14.9 M cycles a second at 35 tics (*estimate* on the latency; the count, 22.0 a tic, *measured*). POINTINSUB takes
0.081 M more (*derived* count).

**How the port proves it.** S4 models the walk on the host first, on the packed layout, against id's C on every
sight check of the three demos. On the card, the port runs id's walk and the card's on every check, compares the
boolean and both slopes, and stops on any difference with both answers, as `-oosightcheck` does for the assembly
walk; then the demos sync with the card alone. The same for POINTINSUB on every call.

**Depends on:** ooap's APE4; M6 for its gain; M7 for the tables; M8.1-M8.3 inside the microcode.

**Open questions:** Who writes `DOOM.MC`: ooap, or the port with ooap's microcode tools? How large may an overlay be,
and can one overlay hold all of DOOM's ops (there is one overlay bank, `OOAP_U_OVERLAY`)? What does a walk of about
ten nodes and a few dozen segs cost in the card's cycles?

## M8.2-M8.5: the side tests as single ops

**What is asked:** DOOM's four side tests as exact operations, each over a list of lines or nodes held in vector
memory: inside `DOOM.MC`, or built in as job ops if the designer prefers, which form (a) could use before overlays
exist. Each is id's code, with FixedMul as in M1 and every subtract wrapping as in M8.1.

**M8.2, `P_PointOnLineSide` and `R_PointOnSide`** (`doom/p_maputl.c`, `doom/r_main.c`). The answer is 0 (front) or
1 (back):

```c
int P_PointOnLineSide (fixed_t x, fixed_t y, line_t* line)
{
    fixed_t dx, dy, left, right;
    if (!line->dx) { if (x <= line->v1->x) return line->dy > 0; return line->dy < 0; }
    if (!line->dy) { if (y <= line->v1->y) return line->dx < 0; return line->dx > 0; }
    dx = (x - line->v1->x);
    dy = (y - line->v1->y);
    left = FixedMul (line->dy >> FRACBITS, dx);
    right = FixedMul (dy, line->dx >> FRACBITS);
    if (right < left) return 0;
    return 1;
}
```

`R_PointOnSide` is the same on a node (`node->x`, `node->y`, `node->dx`, `node->dy`), with one shortcut before the
products, which must be kept as written:

```c
    if ((node->dy ^ node->dx ^ dx ^ dy) & 0x80000000)
        return ((node->dy ^ dx) & 0x80000000) ? 1 : 0;
```

**M8.3, `P_DivlineSide`** (`doom/p_sight.c`), sight's test. The answer is 0, 1 or 2 (on the line). Its products are
of the integer parts, a 32-bit multiply that wraps, not FixedMul. And id's second case compares **x** with
`node->y` (`if (x==node->y)`): a slip in id's code, which the card must keep, or the demos diverge:

```c
int P_DivlineSide (fixed_t x, fixed_t y, divline_t* node)
{
    fixed_t dx, dy, left, right;
    if (!node->dx) { if (x == node->x) return 2; if (x <= node->x) return node->dy > 0; return node->dy < 0; }
    if (!node->dy) { if (x == node->y) return 2; if (y <= node->y) return node->dx < 0; return node->dx > 0; }
    dx = (x - node->x);
    dy = (y - node->y);
    left = (node->dy >> FRACBITS) * (dx >> FRACBITS);
    right = (dy >> FRACBITS) * (node->dx >> FRACBITS);
    if (right < left) return 0;
    if (left == right) return 2;
    return 1;
}
```

**M8.4, `P_BoxOnLineSide`** (`doom/p_maputl.c`). The answer is 0, 1, or −1 when the box crosses the line. The test
is chosen by the line's `slopetype`; the horizontal and vertical cases are strict compares, flipped by the sign of
the line's dx or dy; the sloped cases take `P_PointOnLineSide` at two corners chosen by the slope:

```c
int P_BoxOnLineSide (fixed_t* tmbox, line_t* ld)     /* tmbox: BOXTOP 0, BOXBOTTOM 1, BOXLEFT 2, BOXRIGHT 3 */
{
    int p1, p2;
    switch (ld->slopetype)
    {
      case ST_HORIZONTAL: p1 = tmbox[BOXTOP] > ld->v1->y;  p2 = tmbox[BOXBOTTOM] > ld->v1->y;
                          if (ld->dx < 0) { p1 ^= 1; p2 ^= 1; } break;
      case ST_VERTICAL:   p1 = tmbox[BOXRIGHT] < ld->v1->x; p2 = tmbox[BOXLEFT] < ld->v1->x;
                          if (ld->dy < 0) { p1 ^= 1; p2 ^= 1; } break;
      case ST_POSITIVE:   p1 = P_PointOnLineSide (tmbox[BOXLEFT], tmbox[BOXTOP], ld);
                          p2 = P_PointOnLineSide (tmbox[BOXRIGHT], tmbox[BOXBOTTOM], ld); break;
      case ST_NEGATIVE:   p1 = P_PointOnLineSide (tmbox[BOXRIGHT], tmbox[BOXTOP], ld);
                          p2 = P_PointOnLineSide (tmbox[BOXLEFT], tmbox[BOXBOTTOM], ld); break;
    }
    if (p1 == p2) return p1;
    return -1;
}
```

**M8.5, the box against the things,** `PIT_CheckThing`'s first test: a thing is a candidate when
`abs (thing->x - tmx) < blockdist && abs (thing->y - tmy) < blockdist`, with `blockdist = thing->radius +
tmthing->radius`, all wrapping 32-bit, and `abs (INT32_MIN)` INT32_MIN as in C. The things move every tic, so their
positions come with the question, not from vector memory.

**The interface, a proposal.** For M8.2-M8.4: A, a list of line or node numbers (INT16 or INT32); B, the table's
handle (M7's layout); the point or the box as the job's operands (M6's window); D, one answer a line, as INT8. For
M8.5: A, the things' x, y and radius, sent with the question; the mover's x, y and radius as operands; D, one byte a
thing. With these, one `P_CheckPosition` is one question: the CPU sends the box and the cells' lists, and reads back
the answers.

**What the CPU keeps, and why the answer is still exact.** The card answers which lines and things the box touches;
the CPU then does what id does with each, in id's order. Form (a) is exact only if the CPU replays the card's
answers **in id's order** (the blockmap's cells, then each cell's list), **skips the lines already seen** in this
check (`validcount`, as `P_BlockLinesIterator` does, so a line in two cells counts once), and **stops at the first
failure**, as id's iterators do, so no later line or thing has its side effects (`spechit`, a missile's damage).
The card may test every candidate; the CPU reads its answers in that order.

**Why DOOM needs it.** Each test is a handful of operations; as today's jobs it would be several jobs and a
read-back, each paying M6's latency, and not exact (M8.1). One op a test keeps a question exact and to one round
trip. The box tests are about 0.063 M cycles of DEMO1's tic (*estimate*), about 13 checks a tic (*derived*).

**How the port proves it.** Each op against id's function on every call in the three demos, compared, stopping on
any difference; and the edge cases tested on their own: dx or dy of 0, a point on the line, `left == right`,
`P_DivlineSide`'s x-against-y case, boxes touching a line exactly, and coordinates whose differences wrap.

**Depends on:** M8.1 (inside them); the overlay path, or the designer's choice to build them in.
**Open question:** built in, or in `DOOM.MC` only?

## M7: vector memory for the level

**What is asked:** that the OO-AP keeps at least its 256 KB of vector memory, and that a level's cooked geometry
can be loaded into it from a file by DMA, as the OO-2's other cards load bulk data.

**What DOOM puts in it** (an *estimate*: the counts from the WAD's lumps, the packed layout assumed; a KB is 1,024
bytes): nodes 24 bytes (the partition line in 16.16, the two children), subsectors 4, segs 4, lines 16 (the two
points, the flags, the two sectors, the mark), sectors 8 (floor and ceiling); for collision, each line's box and slope
8 more, and the blockmap as it is in the WAD. The things' positions go with each question, not in memory.

| Map | Nodes | Subsectors | Segs | Lines | Sectors | Sight's set | With collision's |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| E2M7, the largest | 817 | 818 | 2,438 | 1,764 | 323 | 62.0 KB | 85.7 KB |
| E2M2 | 724 | 725 | 2,268 | 1,610 | 245 | 55.7 KB | 80.4 KB |
| E1M6 | 605 | 606 | 1,862 | 1,352 | 250 | 46.9 KB | 72.9 KB |

So the largest level fits with about 170 KB left for the overlay's working space and the questions. More memory, as
the OO-AP is still being designed, would let the level stay nearer id's own layout (E2M7's map lumps are 183.8 KB
raw) with REJECT beside it, and less cooking; it is not needed for the gains above.

**The interface, a proposal.** A transfer from an open file into a handle's memory, from the file's position, by
DMA, like OODOS's `VID_FLOAD` for the video card; and small writes (8 bytes, a sector's heights) in order with the
questions (M6).

**How the port proves it.** The largest map loaded and every question of the three demos answered from it.

**Depends on:** nothing. **Open question:** does the 256 KB hold the overlay's own working space, or is that
separate?

## Links

- [requirements.md](requirements.md#p2-the-requirements-ranked): the ranking, with M1 and M5-M8, and "M5 in detail".
- [profile.md](profile.md): P1's frames and P2's split of a tic ("Where a tic goes (P2)").
- [findings.md](findings.md): §7 (the OO-AP in SDK 0.6.0 and kit 0.15), §9 (S1), §16 and §22 (the sight walk).
- [PLAN.md](../PLAN.md): S4, the spike that measures the job path and models the overlay (#71).
