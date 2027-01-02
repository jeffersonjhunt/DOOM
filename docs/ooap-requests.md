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

**Where they are filed:** the owner filed them with ooap on 2026-12-27: ooap issue 22, the overview, and one issue a
request, ooap issues 23-28 (the table's last column). Spike S4 (#71) measured some of their figures since; they are
marked so below, for the owner to carry into those issues.

| Request | What DOOM gains (DEMO1) | Depends on | Priority | ooap issue |
| --- | --- | --- | --- | --- |
| [M1: FixedMul and FixedDiv by the scalar registers](#m1-fixedmul-and-fixeddiv-by-the-scalar-registers) | 0.79 M cycles a frame (*estimate*, the low end; 1.30 high), of which 0.062 M a tic (*derived*: measured samples at the assumed 30 cycles a call); 0.48 to 0.50 frames a second alone (*estimate*); 10.26 to 10.52 at the end of the stack (*derived*: the stack with M1 left out) | the card fitted (M2); nearly all of it is in SDK 0.6.0 | 1: small, and mostly there | 23 |
| [M8.1: exact 32-bit add, subtract and compare on vectors](#m81-exact-32-bit-add-subtract-and-compare) | none alone; every exact question on the card needs it, and the walks below are built on it | – | 2: needed by any exact job | 24 |
| [M6: a low-latency path for a small job](#m6-a-low-latency-path-for-a-small-job) | sets every question's gain: M5 takes 0.49 / 0.56 / 0.58 M off a tic at 200 / 50 / 10 µs a question (*estimate*) | a program's way to the job path (S4: none under OODOS 2.14) | 2: it decides M5's worth | 25 |
| [The overlay path: UCLOAD and the three walks](#the-overlay-path-ucload-and-the-three-walks) | sight, 0.425 M a tic at 50 µs (*measured* count, *estimate* latency); the point-in-subsector walk, 0.081 M (*derived* count); the blockmap's line tests, 0.056 M (*derived* count, *estimate* share). S4 *measured* the counts since: 17.2, 15.5 and 8.1 questions a tic (below) | ooap's overlay work (APE4: delivered in SDK 0.13.0, #97, not yet used); M6, M7 and M8.1; M8.2-M8.4 as its own parts | 1: the largest gain | 26 |
| [M8.2-M8.4: the side tests as single ops](#m82-m84-the-side-tests-as-single-ops) | inside `DOOM.MC`, part of the overlay path's gain above; as built-in job ops, one exact op a test, not several jobs and a read-back | inside `DOOM.MC`: part of the overlay path's deliverable; as built-in job ops: M8.1 only | 3: with the overlay, or before it as job ops | 27 |
| [M7: vector memory for the level](#m7-vector-memory-for-the-level) | none of its own: the largest level needs 93.1 KB (*measured* by S4, all 27 maps), and 256 KB is fitted | – | 4: met; asks only to keep it, and for a file load | 28 |

**What M5, all of it, would do:** with the requests above, sight and collision on the card (requirement M5) take
DEMO1's logic from 2.84 to **1.34 times** the CPU at 35 tics a second, stacked on the port's own work and the
platform's other rows (*estimate*, at 50 µs a question). Taken out of that stack, the stack's frame rate falls from
10.5 to 7.3 frames a second in DEMO1 (*derived*: the stack with M5 left out, one tic a frame, as P1's scenes ran).
No other row moves the logic as far.

**The figures' marks:** *measured* is from a run (P1's frames, P2's 2,002 samples of DEMO1's tic, the host's
call counts in findings §16, or S4's counts on the host, findings §35); *derived* is computed from measured figures with an assumption named beside it; an
*estimate* rests on a figure no one has measured yet, named. A second is the 65816's 10.227 M cycles, at 10.23 MHz.

## How the requests are ordered and depend on each other

1. **M1** stands alone, and SDK 0.6.0 has nearly all of it: the port's unit X3 can use it on the emulator now.
2. **M8.1 and M6** come next: every exact question needs M8.1's integers, and every question pays M6's latency.
   Kits oo2/0.15 and 0.16 ran jobs, but S4 found no way for a program to send one: OODOS 2.14 and 2.16 gave the holder
   the scalar unit only (M6, below). OODOS 2.18 gives it the jobs (SDK 0.13.0, #97), not yet used, so what M6 must
   beat is still unmeasured.
3. **The overlay path** carries the largest gain, sight. ooap's overlay work (APE4) is delivered in SDK 0.13.0 (#97),
   not yet used; S4 modelled the
   overlay's sight walk on the host, on M7's layout in the card's exact arithmetic, and it gave id's answer on every
   sight check of the three demos. Its three walks are built from M8.2-M8.4, which are then
   part of what the overlay delivers.
4. **M8.2-M8.4 as built-in job ops** would serve before overlays exist. Built that way they depend on M8.1 only.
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
| Sight (`P_CheckSight`'s walk) | 761 samples, 38.0%, 0.436 M cycles, *measured* | 22.0 checks, *measured* (37,618 calls in DEMO1, on the host); 17.2 past REJECT, the card's questions (S4, *measured*) | 19,800 cycles, about 1.9 ms | 0.002 / 0.011 / 0.045 M |
| A point's subsector (`R_PointInSubsector`) | 151 samples, 7.5%, 0.087 M, *measured* | about 12, *derived*, rough; 15.5 (S4, *measured*) | about 7,200 cycles | 0.001 / 0.006 / 0.025 M |
| A box against the blockmap's lines | half of 221 samples, 0.063 M, *estimate* (half the iterators' time is the pure test) | about 13, *derived*, rough; 8.1 line passes (S4, *measured*) | about 4,900 cycles | 0.001 / 0.007 / 0.027 M |
| **All** | 0.586 M a tic | about 47, about 1,650 a second; **at most 40.8, 1,427 a second** (S4, *measured*, an upper bound) | | 0.005 / 0.024 / 0.096 M; at S4's counts at most 0.004 / 0.021 / 0.083 M (*derived*) |

**S4's counts** (*measured* on the host, in tics of play, findings §35; DEMO1 / DEMO2 / DEMO3): sight questions past
REJECT 17.2 / 11.8 / 13.5 a tic, at most 34 / 38 / 33; a point's subsector 15.5 / 14.3 / 6.0 walks, by every caller,
`P_CheckPosition` only part of them (9.6 / 8.7 / 3.4 checks); the blockmap's line passes 8.1 / 7.9 / 3.0. In all 40.8 /
34.1 / 22.4 questions a tic, an upper bound: `P_TryMove`'s `P_SetThingPosition` walks the point its `P_CheckPosition` just walked, and the CPU has that answer already. At DEMO1's 1,427 questions a second at most, the waiting alone is at most 28.5% of the CPU's second at
200 µs a question, 7.1% at 50 µs and 1.4% at 10 µs (*derived*; the latency an *estimate*).

## M1: FixedMul and FixedDiv by the scalar registers

**What is asked:** that a program holding the OO-AP can compute id's 16.16 `FixedMul` and `FixedDiv`, bit for bit,
through the scalar registers in a few dozen 65816 cycles, and that ooap's contract states the operations' exact
semantics, their answer where id's has none, and their time.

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
    /* id's overflow test, with C's 32-bit abs(): abs(INT32_MIN) is INT32_MIN, which changes who takes it */
    if ((abs (a) >> 14) >= abs (b))
        return (a ^ b) < 0 ? INT32_MIN : INT32_MAX;
    /* FixedDiv2: the quotient a * 65536 / b, truncated toward zero, when it fits in 32 bits */
    if (b == 0)
        I_Error ("FixedDiv: divide by zero");      /* id's answer: the game stops */
    int64_t q = (int64_t)a * 65536 / b;
    if (q < INT32_MIN || q > INT32_MAX)
        I_Error ("FixedDiv: divide by zero");      /* the same */
    return (fixed_t)q;
}
```

- **FixedMul** wraps on overflow, as id's `long long` does. No flag, rounding mode or saturation applies.
- **FixedDiv's first test** answers INT32_MIN or INT32_MAX by the operands' signs. b = 0 takes it for every a but
  INT32_MIN, and b = INT32_MIN for every a (its `abs` is negative). For any a other than INT32_MIN, passing the test
  keeps the quotient within 32 bits.
- **Where id stops the game:** a = INT32_MIN takes the first test only when b is INT32_MIN too, as `abs` leaves it
  negative, so otherwise it reaches `FixedDiv2`. There the quotient fits only for |b| of 65,536 or more (b = −65,536
  gives +2^31, which doesn't). For b = 0, and for every smaller |b|, id calls `I_Error`; for b = 1 the true quotient is
  −2^47. **Asked:** one defined answer for all of these, proposed as $80000000 with OPERR (the quotient out of range) or
  DZ (b = 0). DOOM is not known to reach them. The port's compare check (below) would catch it if it did, as the C
  reference calls `I_Error`.
- **Kits oo2/0.15 and 0.16:** its `fixed_mul` was the FixedMul above. Its `fixed_div` took id's first test, answered
  $80000000 for b = 0 (ooap's `docs/ref.md`), and otherwise truncated `a * 65536 / b` to its low 32 bits, with no
  range check. So INT32_MIN / 1 gave 0. Where id's quotient fits, the two agreed.
- **Kit oo2/0.17** (SDK 0.13.0, #97; ooap's host contract 0.4, its D1) answers what is asked: INT32_MIN over
  0 < b < 65,536 is $80000000 and over −65,536 ≤ b < 0 is $7FFFFFFF, each with OPERR (so INT32_MIN / 1 is
  $80000000), and b = 0 is id's answer by a's sign, with DZ. Delivered, not yet used.
- **The port's C reference,** `FixedDivC` in `doom/m_fixed.c`, is a 32-bit shift-and-subtract, as oocc has no 64-bit
  integers. It keeps id's first test, and calls `I_Error` where id does: for b = 0, and where the quotient doesn't
  fit. id's `FixedDiv2` divides in double. Spike S1 compared the two on tens of millions of inputs and found them
  equal (findings §9).

**The interface, a proposal.** What the port would do, per call, holding the card through OODOS's group $15 as
oocc's `ooap.h` does (no system call an operation): write A and B to OPBUF (two 16-bit stores each), write $20 or
$21 to CMD, wait until STATUS's BUSY clears, and read the result (two 16-bit loads). With the data bank set to the
card's, that is about 40 cycles of the 65816's loads and stores (*estimate*), plus the wait. The kit's model gives
the wait: FXMUL 30 card cycles, FXDIV 45 and FXRECIP 40 (the emulator's `ooap.cpp`, `Ooap::run`). Asked of ooap:

- that the contract states these times, so the port can tell whether to poll at all;
- whether a read of OPBUF while BUSY holds the CPU (/WAIT, as requirement M1 says) instead of the program polling;
- whether a write to OPBUF's last byte can start a command chosen beforehand, saving the CMD write a call.

**Why DOOM needs it.** A FixedMul in the port's assembly costs 465-716 cycles and a FixedDiv 1,000-1,800 (S1,
*measured*). At M1's target of about 30 cycles a call they take **5.4% of a tic**, 0.062 M cycles in DEMO1. That is
*derived*: the measured samples in FixedMul and FixedDiv, at the assumed cycle count. They also take 0.73-1.24 M cycles
of each frame's rendering set-up (*estimate*, from D6's profile). M1 is the ranking's fifth row, and third in the
owner's order: 0.79 M a frame off DEMO1 at the low end, and 24 M cycles a second at 30 frames and 35 tics (39 at the
high end). At about 11 µs a call, the protocol path findings §7 gives, the tic's part is about 5.0% (*derived* the same
way). The rendering's part needs the faster path more, as it makes many more calls.

**How the port proves it.** Every FixedMul and FixedDiv of the three demos computed both ways, by the card and by
the port's C reference (`FixedMulC`, `FixedDivC`), and compared; any difference stops the game with both answers
(as `-oosightcheck` does for the sight walk). The demos must then sync on the card with the C references off. The
time per call is measured on the emulator and reported, not pinned.

**Depends on:** the OO-AP fitted and reachable (M2: oo-2 issue 1, ooap's APE6, OODOS's group $15). Nothing else.

**Open question for the designer:** will the hardware match the kit's 30, 45 and 40 card cycles, and is that time
fixed, or can a running job delay a scalar command? (Findings §7's 11 µs a call predates oocc's direct use of the
registers; X3 measures the path as the port drives it.)

**Out of scope:** an oocc library entry for FixedMul: the port drives the registers itself, in assembly.

## M8.1: exact 32-bit add, subtract and compare

**What is asked:** vector operations that add, subtract and compare signed 32-bit integers exactly, wrapping on
overflow as C's `int32_t` arithmetic does on the OO-2's compiler, on `OOAP_FMT_FIXED` and `OOAP_FMT_INT32` elements.

**Why it is asked.** In kits oo2/0.15 and 0.16, VADD, VSUB, VCLAMP, VMIN, VMAX and VGATHER load each 16.16 element into the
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

**Why DOOM needs it.** Without exact integers no question can be answered bit for bit, by jobs or by microcode built
on the same units: every gain in the questions table rests on it.

**How the port proves it.** A test on the emulator of every op on the edges (0, ±1, INT32_MIN, INT32_MAX, their
sums' and differences' wraps), against the C above; then the walks below, compared with id's C on every call.

**Depends on:** nothing. **Open question:** is changing VADD's and VSUB's meaning on FIXED better than new ops, for
programs that rely on today's saturation?

## M6: a low-latency path for a small job

**What is asked:** a way to give the OO-AP a small job, or one overlay op, with its operands, and have its answer
back in about 10 µs plus the operation's own time, without the ring, the reply event or a system call.

**The semantics.** Those of the job or overlay op it carries, unchanged: this request is about the path only. The
answer must be complete when the CPU reads it, and the job must see every write the CPU made to vector memory
before it (a sector's new floor height, for one), in order.

**The interface, a proposal.** A new register block, beside today's $00-$7F or a page beyond them, its place left to
the designer, of **128 bytes**:

| Part | Bytes | What |
| --- | ---: | --- |
| The job | 24 | one job descriptor, as `OOAP_J_*` |
| The operands | 40 | the question's own: a sight question is the largest, 40 (`strace`'s x, y, dx and dy, `t2x`, `t2y`, `sightzstart`, the two slopes, and `validcount`); the blockmap's line question is 28 |
| The results | 24 | the reply's 4 bytes (`OOAP_JR_DONE`, `OOAP_JR_FIRST`) and up to 20 of the operation's own: the blockmap's line question needs 18 |
| A doorbell, and a status byte | 2 | a write to the doorbell runs the job at once, or as soon as the ring's current job ends; the status byte says when its results are complete |
| Reserved | 38 | |

The program holds the card through OODOS's group $15, as for M1. An alternative the designer may prefer: OODOS giving
the program the card's ring directly, if a job's round trip that way is near 10 µs.

**Why DOOM needs it.** M5's about 47 questions a tic in DEMO1 are about 1,650 a second at 35 tics, each answered
before the game goes on (the table above). The latency decides what M5 is worth: it takes 0.58 M cycles off a tic at
10 µs a question, 0.56 at 50 and 0.49 at 200 (*estimate*), and the waiting alone is under 2% of the CPU's second at
10 µs, 8% at 50 and a third at 200. Sight, at 19,800 cycles a question now, keeps most of its gain at any of them;
the small questions (7,200 and 4,900 cycles) lose a quarter to nearly half of theirs at 200 µs.

**A program's way to the job path, first** (S4, #71, findings §35). S4 meant to time a job of exact ops (VFXMUL) on
kit oo2/0.15, which runs jobs: the card says so (`OOAP_F_JOBS`). But JOB is a command of the device protocol, in its
ring, with its operands in vector memory by handles, and OODOS 2.14's group `$15` gives the program the scalar unit
only: "its jobs, isn't a device in 2.14", and the holder never writes the protocol's registers. So no program can
send a job then (OODOS 2.16 and kit 0.16 too, 2026-12-29), and the latency is still unknown. DOOM issue 80 (S4b) times it with oodos issue 272's OO-AP jobs for the holder and oocs issue 63's `oo2-test --ooap`, both delivered in SDK 0.13.0 (#97) and not yet used. **Asked as well,** and delivered by those two: a program's way to the job path and to vector
memory, by the registers proposed above, or by OODOS (a job call, or the ring given to the holder), and `oo2-test`
able to turn the emulator's OO-AP on (it ran without `--ooap`).

**How the port proves it.** A job of exact ops (VFXMUL) of 1, 8 and 64 elements timed from the program over 1,000
round trips, split into the arithmetic (30 card cycles a multiply) and the transport, today's path against the new
one: S4's first part, once a program can send a job.

**Depends on:** nothing; M5 depends on it. **Open questions:** does a register job share the sequencer with the
ring's jobs, and if so how long can a long job make a register job wait? Can the CPU write vector memory directly
(the sector heights), or only by a transfer?

## The overlay path: UCLOAD and the three walks

**What is asked:** UCLOAD and overlay ops ($80-$BF) working in the emulator, as ooap's overlay work (APE4) defines
them, so that each of DOOM's three walks is one overlay op: one question, one answer. **Delivered in SDK 0.13.0**
(#97: kit oo2/0.17's emulator runs them on the microcode engine, and OODOS 2.18 gives the holder `AP_UCLOAD` and
`AP_UCFLOAD`), not yet used.

**Why it is asked.** Kits oo2/0.15 and 0.16 answered every overlay op with `E_NOUCODE` ("UCLOAD is APE4's", the
emulator's `ooap_jobs.cpp`). Each walk visits what the last step decided, in id's order, and can stop early: sight
crosses the segs of only the subsectors its BSP walk visits, stopping at the first blocking line. As jobs a walk would
take a round trip a step.

**The semantics.** The three walks, exactly as id's C in this repo's `doom/` (id's code; the port's changes there
are marked and change no answer). Each uses M8.1's integers and M8.2-M8.4's tests. The level's tables are M7's.

- **SIGHT:** `P_CheckSight` from its `validcount++` on (`doom/p_sight.c`): `P_CrossBSPNode (numnodes-1)`, with
  `P_CrossSubsector`, `P_DivlineSide` (M8.3), `P_InterceptVector2` and the openings' slopes. Its inputs are
  `strace` (x, y, dx, dy), `t2x`, `t2y`, `sightzstart`, `topslope`, `bottomslope` and the CPU's `validcount`, all
  computed by the CPU as id does. Its answers are the boolean and the two slopes as they end: they are globals that
  `p_map.c` shares, and the port's check compares them. REJECT's lookup stays on the CPU, before the question. The
  node step is id's, as written (`doom/p_sight.c`, `P_CrossBSPNode`):

  ```c
      side = P_DivlineSide (strace.x, strace.y, (divline_t *)bsp);
      if (side == 2)
          side = 0;    // an "on" should cross both sides
      if (!P_CrossBSPNode (bsp->children[side]) )
          return false;
      if (side == P_DivlineSide (t2x, t2y,(divline_t *)bsp))
          return true;    // the line doesn't touch the other side
      return P_CrossBSPNode (bsp->children[side^1]);
  ```

  Only the start point's 2 becomes 0. The target's answer is compared as it comes, so a target on the partition
  (2) never equals `side`, and the walk always crosses the other child.
- **POINTINSUB:** `R_PointInSubsector` (`doom/r_main.c`): from node `numnodes-1`, `R_PointOnSide` (M8.2) at each
  node until a child has `NF_SUBSECTOR` (bit 15) set; the answer is the subsector's number. With no nodes it is 0.
- **BLOCKLINES:** `P_CheckPosition`'s pass over the lines (`doom/p_map.c`), with `P_BlockLinesIterator`
  (`doom/p_maputl.c`) and the test that opens `PIT_CheckLine` (M8.4). The CPU sends the box (`tmbbox`), the cell range
  it computes as id does (`xl`, `xh`, `yl`, `yh`, from the box without `MAXRADIUS`) and its `validcount`. The card
  walks the cells in id's order, `bx` from `xl` to `xh` outside and `by` from `yl` to `yh` inside, skipping a cell
  outside the blockmap as id does. Each cell's list runs from the cell's offset to the −1 that ends it, the leading 0
  entry included, which id reads as line 0. A line whose mark equals `validcount` is skipped; any other is marked,
  then tested. The answer is the hit lines' numbers, in that order: the lines M8.4 says the box touches.
  - **The reply:** a count, an overflow flag, and up to 8 line numbers (INT16), 18 bytes in M6's result window.
  - **On overflow** (more than 8 hits), the CPU runs id's own line pass for that check, from the start. That is
    exact: the card's marks are its own, the CPU's `line_t` marks are untouched, and nothing has moved since the
    question. Continuing on the card instead would keep the walk's state between questions and need a second kind
    of question. Its cost falls only on the rare check with more than 8 lines straddled; how rare is not measured
    (S4, *measured*: no line pass of the three demos had more than 8 hits; at most 7, and 0.3-0.5 on average).
  - **What the CPU keeps:** with each hit, in the card's order, the rest of `PIT_CheckLine` (the one-sided and
    blocking lines, `P_LineOpening`, `spechit`), stopping at the first that returns false, as id's iterator does.
    So no later line has its side effects, and the answer is id's.

**Where the walks fit in `P_CheckPosition`.** id's order is: `R_PointInSubsector` (POINTINSUB); `validcount++`; the
things in every cell of the box widened by `MAXRADIUS` (`bx` outside, `by` inside), which stays on the CPU; then the
lines, over the cells of the box itself (BLOCKLINES). The things' pass can return false, and then the lines' question
isn't asked. The two passes don't use the same cells: the things' range is wider by `MAXRADIUS` on each side.

**`validcount`:** id marks each line a walk tests with the current `validcount` and skips a line already marked, and
only ever compares a mark with the current number. The card keeps a mark a line (M7) and sets it to the `validcount`
the CPU sends with each SIGHT and BLOCKLINES question. That is equivalent to id's: no mark on the card can equal a
later question's number, and the CPU's own marks keep serving its other walks. The sectors' floor and ceiling heights
change as the game runs, so the CPU writes a sector's heights to vector memory when they change, before the next
question.

**Things on the card: an open question, not asked yet.** `PIT_CheckThing` stays on the CPU in the first version. Its
order is id's: the flags test (`MF_SOLID|MF_SPECIAL|MF_SHOOTABLE`), then the distance test (`abs (thing->x - tmx) >=
blockdist || abs (thing->y - tmy) >= blockdist`, where `blockdist = thing->radius + tmthing->radius`), then
`thing == tmthing`, then the side effects. On the card, each thing would take about 16 bytes (x, y, radius, flags),
7.4 KB for E1M6's 463 map things and more as things spawn. The blockmap's chains of things would have to be kept as
well. Every thing that moves would cost a write of its position and, when it changes cells, of its links, each tic,
in order with the questions. How many things move a tic is not measured.

**The interface, a proposal.** One overlay, `DOOM.MC`, loaded by UCLOAD once at the start, holding SIGHT,
POINTINSUB and BLOCKLINES, each an op number in $80-$BF; ooap's design already sketches a `DOOM.MC` with rendering
jobs (WALLCOLS, PLANEROWS, SPRITEPROJ). The level's tables in vector memory, by handles given in the job (M7's
layout). The question by M6's path, its operands and its answer in M6's windows.

**Why DOOM needs it.** Sight is the largest part of a tic: 38.0% of DEMO1's (0.436 M cycles, *measured*), already
in assembly on the CPU (findings §22). At 50 µs a question the card leaves 0.011 M of it, taking 0.425 M off a tic,
14.9 M cycles a second at 35 tics (*estimate* on the latency; the count, 22.0 a tic, *measured*). POINTINSUB takes
0.081 M more (*derived* count) and BLOCKLINES 0.056 M (*derived* count; *estimate* of the share that is the test).

**How the port proves it.** S4 modelled SIGHT on the host first, on M7's layout in the card's exact arithmetic, and it
gave id's answer, both slopes and `sightcounts` on every sight check of the three demos (37,618, 48,403 and 65,014;
findings §35); POINTINSUB and BLOCKLINES were counted, not modelled. On the card, the port runs id's walk and the card's on every call, compares the answers (for SIGHT
the boolean and both slopes; for BLOCKLINES the list), and stops on any difference with both answers, as
`-oosightcheck` does for the assembly walk; then the demos sync with the card alone.

**Depends on:** ooap's APE4 (delivered in SDK 0.13.0, #97, not yet used); M6 for its gain; M7 for the tables; M8.1
inside the microcode; M8.2-M8.4, inside `DOOM.MC`, are part of this deliverable.

**Open questions:** Who writes `DOOM.MC`: ooap, or the port with ooap's microcode tools? How large may an overlay be,
and can one overlay hold all of DOOM's ops (there is one overlay bank, `OOAP_U_OVERLAY`)? What does a walk cost in the card's cycles? S4 *measured* what one visits: in DEMO1 a sight question 13.0
nodes, 10.3 segs, 9.2 lines and 40.2 side tests on average (at most 72 nodes and 445 side tests), and 1.0 divides; a
point's subsector 8.8 nodes; a line pass 1.8 cells and 9.3 lines. Should things go on the card later (above)?

## M8.2-M8.4: the side tests as single ops

**What is asked:** DOOM's three side tests as exact operations over a list of lines or nodes held in vector memory.
Inside `DOOM.MC` they are the walks' own parts, and part of the overlay path's deliverable. The designer may also
build them in as job ops, which would serve before overlays exist. Each is id's code, with FixedMul as in M1 and
every subtract wrapping as in M8.1.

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

**M8.4, a box against a line:** `PIT_CheckLine`'s bounding-box reject (`doom/p_map.c`), then `P_BoxOnLineSide`
(`doom/p_maputl.c`). The reject's compares are not strict: a box that only touches the line's box is rejected.

```c
    if (tmbbox[BOXRIGHT] <= ld->bbox[BOXLEFT]
        || tmbbox[BOXLEFT] >= ld->bbox[BOXRIGHT]
        || tmbbox[BOXTOP] <= ld->bbox[BOXBOTTOM]
        || tmbbox[BOXBOTTOM] >= ld->bbox[BOXTOP] )
        return true;                    /* not a hit */
    if (P_BoxOnLineSide (tmbbox, ld) != -1)
        return true;                    /* not a hit */
    /* a hit: the CPU does the rest of PIT_CheckLine */
```

So **a line is a hit when the boxes overlap and `P_BoxOnLineSide` is −1.** `P_BoxOnLineSide` picks its test by the
line's `slopetype`. The horizontal and vertical cases are strict compares, flipped by the sign of the line's dx or
dy. The sloped cases take `P_PointOnLineSide` at two corners chosen by the slope:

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

A line's `slopetype` and `bbox` are stored as `P_LoadLineDefs` computes them (`doom/p_setup.c`), with
`ST_HORIZONTAL` 0, `ST_VERTICAL` 1, `ST_POSITIVE` 2 and `ST_NEGATIVE` 3 (`doom/r_defs.h`):

```c
    ld->dx = v2->x - v1->x;
    ld->dy = v2->y - v1->y;
    if (!ld->dx)
        ld->slopetype = ST_VERTICAL;
    else if (!ld->dy)
        ld->slopetype = ST_HORIZONTAL;
    else
    {
        if (FixedDiv (ld->dy , ld->dx) > 0)
            ld->slopetype = ST_POSITIVE;
        else
            ld->slopetype = ST_NEGATIVE;
    }
    if (v1->x < v2->x) { ld->bbox[BOXLEFT] = v1->x; ld->bbox[BOXRIGHT] = v2->x; }
    else               { ld->bbox[BOXLEFT] = v2->x; ld->bbox[BOXRIGHT] = v1->x; }
    if (v1->y < v2->y) { ld->bbox[BOXBOTTOM] = v1->y; ld->bbox[BOXTOP] = v2->y; }
    else               { ld->bbox[BOXBOTTOM] = v2->y; ld->bbox[BOXTOP] = v1->y; }
```

**The interface, a proposal, for job ops.** A, a list of line or node numbers (INT16); B, the table's handle (M7's
layout); the point or the box as the job's operands (M6's window); D, one answer a line, as INT8. Inside `DOOM.MC`
they are the microcode's own routines, with no interface of their own.

**Why DOOM needs it.** Each test is a handful of operations; as today's jobs it would be several jobs and a
read-back, each paying M6's latency, and not exact (M8.1). One op a test keeps a question exact and to one round
trip, and inside the overlay they are what the three walks are made of.

**How the port proves it.** Each op against id's function on every call in the three demos, compared, stopping on
any difference; and the edge cases tested on their own: dx or dy of 0, a point on the line, `left == right`,
`P_DivlineSide`'s x-against-y case, boxes touching a line's box exactly, and coordinates whose differences wrap.

**Depends on:** inside `DOOM.MC`, they are part of the overlay path's deliverable; as built-in job ops, M8.1 only.
**Open question:** built in, or in `DOOM.MC` only?

## M7: vector memory for the level

**What is asked:** that the OO-AP keeps at least its 256 KB of vector memory, and that a level's cooked geometry
can be loaded into it from a file by DMA, as the OO-2's other cards load bulk data.

**What DOOM puts in it** (*measured* by S4 for all 27 maps, from the WAD's lumps, in this layout; a KB is 1,024 bytes).
S4's sight model reads the nodes, subsectors, segs and sectors and the lines' points, flags, sides' sectors and mark,
and gives id's answers on them; a line's box and slope type and the blockmap are laid out and sized, not yet read.
All fields are little-endian. "Map units" are the WAD's own 16-bit integers: id's loader makes each one 16.16 by
shifting it left 16 bits (`P_LoadVertexes`, `P_LoadNodes`), so the card does the same, exactly, when it reads one.
Each table is an array of records in consecutive slots, packed as the record's size allows:

| Table | Bytes a record | Fields, in order (offset: field, format) | Packing |
| --- | ---: | --- | --- |
| Nodes | 16 | 0: x, 2: y, 4: dx, 6: dy, INT16 map units (`P_LoadNodes`); 8: children[0], 10: children[1], INT16, bit 15 `NF_SUBSECTOR`; 12: reserved, 4 | two slots a node |
| Subsectors | 4 | 0: numlines (`numsegs`), 2: firstline (`firstseg`), INT16 (`P_LoadSubsectors`) | two a slot |
| Segs | 4 | 0: the line's number, INT16; 2: side, INT16, 0 or 1 (`P_LoadSegs`): the seg's front sector is the line's sector on that side, and its back sector, for a two-sided line, the other | two a slot |
| Lines | 32 | 0: v1.x, 2: v1.y, 4: v2.x, 6: v2.y, INT16 map units; 8: bbox left, 10: right, 12: bottom, 14: top, INT16 map units; 16: flags, INT16; 18: the sector of side 0, 20: of side 1, INT16, −1 for none (`P_LoadLineDefs`); 22: slopetype, INT8; 23: reserved; 24: the walks' mark, INT32; 28: reserved, 4 | four slots a line |
| Sectors | 8 | 0: floorheight, 4: ceilingheight, FIXED, written by the CPU when they change | one slot a sector |
| Blockmap | the lump's | the WAD's `BLOCKMAP` as it is: INT16 origin x and y, columns, rows, then an offset a cell and the cells' lists (`P_LoadBlockMap`) | four entries a slot |

A line's dx and dy are its points' differences, made 16.16 with the 32-bit wrap of id's `ld->dx = v2->x - v1->x`;
a node's are stored. REJECT stays on the CPU and isn't counted; nor are the things, whose positions stay on the CPU.

| Map | Nodes | Subsectors | Segs | Lines | Sectors | Blockmap | Sight's tables | All |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| E2M7, the largest | 817 | 818 | 2,438 | 1,764 | 323 | 10,248 B | 83.1 KB | 93.1 KB |
| E2M2 | 724 | 725 | 2,268 | 1,610 | 245 | 12,382 B | 75.2 KB | 87.3 KB |
| E1M6 | 605 | 606 | 1,862 | 1,352 | 250 | 15,804 B | 63.3 KB | 78.7 KB |

Every map fits: the largest, E2M7, with 162.9 KB left for the overlay's working space and the questions; the median map
is 54.4 KB, and 16 of the 27 need under 56 KB (S4's README has them all). The CPU's writes of sectors' heights are few: 0.05-0.20 sectors a tic
changed between questions in the three demos (S4, *measured*). More memory, as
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
- [PLAN.md](../PLAN.md): S4, the spike that models the overlay's walk and counts the questions (#71);
  [spikes/s4](../spikes/s4/README.md), its method and figures; findings §35.
