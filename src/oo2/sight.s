; The sight check in 65816 assembly, to oocc's LARGE convention (oocc spec/abi-65816.md, sections 1-6 and 9): its
; side test, P_DivlineSide (D3, findings section 16), and its walk, P_CrossBSPNode with P_CrossSubsector's loop (#40).
; Each gives exactly what id's C gives (doom/p_sight.c): DOOMTEST (src/test/doomtest.c) compares P_DivlineSide with
; P_DivlineSideC on the card, and DOOM's -oosightcheck compares the walk with id's C walk on every sight check
; (test/sight.test).
;
;   int P_DivlineSide(fixed_t x, fixed_t y, divline_t *node);   x in A (low) and X (high), y at 4,s, node at 8,s
;   boolean P_CrossBSPNode(int bspnum);                          bspnum in A
;
; The side test returns 0 (front), 1 (back) or 2 (on), as id's does, id's quirk included: with node->dy 0 it compares
; x, not y, with node->y. Its two products are of 16-bit values, a fixed_t's top half (x >> FRACBITS), so each lies in
; -(2^30 - 2^15) to 2^30 and fits 32 bits, and right - left within +-(2^31 - 2^15) never overflows. Where the
; products' signs settle which is larger (they differ, or one is 0), it doesn't multiply. Otherwise FixedMul's
; quarter-square table gives each, x*y = q(x+y) - q(|x-y|) on magnitudes (src/oo2/fixed.s, fxtab.c), where oocc's
; general multiply loops over 32 bits.
;
; The walk is id's, step for step. A node is found from its number by shifts and adds (52 bytes a node), and a seg
; from its number as SEG() does (r_state.h); the side test is called directly. P_CrossSubsector's part after a
; two-sided line between different floors or ceilings is crossed is id's C, P_SightOpening (doom/p_sight.c): it runs
; for few lines, and divides. The offsets read here are checked by p_sight.c's OO_AT typedefs when it compiles.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _P_DivlineSide, _P_CrossBSPNode
        .import _fx_tbank
        .import _strace, _t2x, _t2y, _validcount, _nodes, _subsectors, _segs
        .import _P_SightOpening

        .include "oocc816.inc"
        .forceimport __oocc_model_large
        .macpack longbranch

P0L     = r0                    ; the table's pointers, as fixed.s's: q(s)'s low word at T:0000 + 2s, its high word
P0H     = r1                    ; at (T+4):0000 + 2s; P1 for s from 65536 (banks T+2 and T+6). The banks are set by
P1L     = r2                    ; TBANKS, once a call, and again after a call to C, which may change r0-r3
P1H     = r3
NP      = r4                    ; the side test's divline: a far pointer (callee-saved: kept for the caller)
FP      = r5                    ; a subsector, seg or line: a far pointer
PX      = r6                    ; the side test's point: x
PY      = r7                    ; and y

NF_SUBSECTOR = $8000
ML_TWOSIDED  = 4

.macro  TBANKS
        lda     _fx_tbank
        sta     P0L+2
        inc     a
        inc     a
        sta     P1L+2
        inc     a
        inc     a
        sta     P0H+2
        inc     a
        inc     a
        sta     P1H+2
.endmacro

; side's frame
SLL     = 1                     ; left
SLH     = 3
SRL     = 5                     ; right
SRH     = 7
T       = 9                     ; q(|a-b|), and a scratch word
TH      = 11
SG      = 13                    ; a product's sign, in bit 15
FA      = 15                    ; node->dy >> 16
FB      = 17                    ; (x - node->x) >> 16
FC      = 19                    ; (y - node->y) >> 16
FD      = 21                    ; node->dx >> 16
SLOCAL  = 22

; SMUL ua, ub, dl, dh: ua,s * ub,s, each a signed 16-bit value, into dl,s and dh,s (32 bits, exact). Changes ua and ub.
.macro  SMUL ua, ub, dl, dh
        .local  zero, apos, bpos, pos, big, got, done
        lda     ua,s
        eor     ub,s
        sta     SG,s
        lda     ua,s
        beq     zero
        bpl     apos
        eor     #$FFFF
        inc     a
        sta     ua,s
apos:   lda     ub,s
        beq     zero
        bpl     bpos
        eor     #$FFFF
        inc     a
        sta     ub,s
bpos:   lda     ua,s            ; q(|a-b|)
        sec
        sbc     ub,s
        bcs     pos
        eor     #$FFFF
        inc     a
pos:    sta     P0L
        sta     P0H
        tay
        lda     [P0L],y
        sta     T,s
        lda     [P0H],y
        sta     TH,s
        lda     ua,s            ; q(a+b): at most 65536, the carry picking P1
        clc
        adc     ub,s
        tay
        bcs     big
        sta     P0L
        sta     P0H
        lda     [P0L],y
        sec
        sbc     T,s
        sta     dl,s
        lda     [P0H],y
        sbc     TH,s
        sta     dh,s
        bra     got
big:    sta     P1L
        sta     P1H
        lda     [P1L],y
        sec
        sbc     T,s
        sta     dl,s
        lda     [P1H],y
        sbc     TH,s
        sta     dh,s
got:    lda     SG,s
        bpl     done
        lda     #0
        sec
        sbc     dl,s
        sta     dl,s
        lda     #0
        sbc     dh,s
        sta     dh,s
        bra     done
zero:   lda     #0
        sta     dl,s
        sta     dh,s
done:
.endmacro

        .segment "CODE"

; int P_DivlineSide (fixed_t x, fixed_t y, divline_t *node): the side test, for C
_P_DivlineSide:
        pei     (NP)              ; the registers side uses, kept
        pei     (NP+2)
        pei     (PX)
        pei     (PX+2)
        pei     (PY)
        pei     (PY+2)            ; 12 bytes: y now at 16,s, node at 20,s
        sta     PX
        stx     PX+2
        lda     16,s
        sta     PY
        lda     18,s
        sta     PY+2
        lda     20,s
        sta     NP
        lda     22,s
        sta     NP+2
        TBANKS
        jsr     side
        tay
        pla
        sta     PY+2
        pla
        sta     PY
        pla
        sta     PX+2
        pla
        sta     PX
        pla
        sta     NP+2
        pla
        sta     NP
        tya
        rtl

; boolean P_CrossBSPNode (int bspnum): the walk, for C
_P_CrossBSPNode:
        pei     (NP)              ; the registers the walk uses, kept
        pei     (NP+2)
        pei     (FP)
        pei     (FP+2)
        pei     (PX)
        pei     (PX+2)
        pei     (PY)
        pei     (PY+2)
        tax
        TBANKS
        txa
        jsr     bsp
        tay
        pla
        sta     PY+2
        pla
        sta     PY
        pla
        sta     PX+2
        pla
        sta     PX
        pla
        sta     FP+2
        pla
        sta     FP
        pla
        sta     NP+2
        pla
        sta     NP
        tya
        rtl

; side: the side of the point (PX, PY) of the divline at [NP]: A = 0 (front), 1 (back) or 2 (on), id's
; P_DivlineSide. Needs TBANKS. Changes r0-r3's low words, A and Y.
side:   tsc
        sec
        sbc     #SLOCAL
        tcs
        ldy     #8              ; node->dx 0
        lda     [NP],y
        ldy     #10
        ora     [NP],y
        bne     dxnz
        ldy     #0              ; x == node->x: 2
        lda     PX
        cmp     [NP],y
        bne     dx1
        ldy     #2
        lda     PX+2
        cmp     [NP],y
        jeq     ret2
dx1:    ldy     #0              ; x < node->x (they differ): the sign of x - node->x, corrected for overflow
        lda     PX
        sec
        sbc     [NP],y
        ldy     #2
        lda     PX+2
        sbc     [NP],y
        bvc     dx2
        eor     #$8000
dx2:    bmi     dxle
        ldy     #14             ; x > node->x: node->dy < 0
        lda     [NP],y
        jmi     ret1
        jmp     ret0
dxle:   ldy     #14             ; x <= node->x: node->dy > 0
        lda     [NP],y
        jmi     ret0
        jne     ret1
        ldy     #12
        lda     [NP],y
        jne     ret1
        jmp     ret0

dxnz:   ldy     #12             ; node->dy 0
        lda     [NP],y
        ldy     #14
        ora     [NP],y
        bne     gen
        ldy     #4              ; x (id's: not y) == node->y: 2
        lda     PX
        cmp     [NP],y
        bne     dy1
        ldy     #6
        lda     PX+2
        cmp     [NP],y
        jeq     ret2
dy1:    ldy     #4              ; node->y < y: the sign of node->y - y, corrected for overflow
        lda     [NP],y
        sec
        sbc     PY
        ldy     #6
        lda     [NP],y
        sbc     PY+2
        bvc     dy2
        eor     #$8000
dy2:    bmi     dygt
        ldy     #10             ; y <= node->y: node->dx < 0
        lda     [NP],y
        jmi     ret1
        jmp     ret0
dygt:   ldy     #10             ; y > node->y: node->dx > 0 (it isn't 0 here)
        lda     [NP],y
        jmi     ret0
        jmp     ret1

gen:    ldy     #14             ; the four factors: left = FA * FB, right = FC * FD
        lda     [NP],y
        sta     FA,s
        ldy     #10
        lda     [NP],y
        sta     FD,s
        ldy     #0              ; (x - node->x) >> 16: the difference's high word
        lda     PX
        sec
        sbc     [NP],y
        ldy     #2
        lda     PX+2
        sbc     [NP],y
        sta     FB,s
        ldy     #4              ; (y - node->y) >> 16
        lda     PY
        sec
        sbc     [NP],y
        ldy     #6
        lda     PY+2
        sbc     [NP],y
        sta     FC,s

        lda     FA,s            ; the signs, where they settle it
        beq     lzero
        lda     FB,s
        beq     lzero
        eor     FA,s
        bmi     lneg
        lda     FC,s            ; left > 0: right <= 0 is front
        jeq     ret0
        lda     FD,s
        jeq     ret0
        eor     FC,s
        jmi     ret0
        bra     mul
lneg:   lda     FC,s            ; left < 0: right >= 0 is back
        jeq     ret1
        lda     FD,s
        jeq     ret1
        eor     FC,s
        jpl     ret1
        bra     mul
lzero:  lda     FC,s            ; left 0: right < 0 is front, > 0 back, 0 on
        jeq     ret2
        lda     FD,s
        jeq     ret2
        eor     FC,s
        jmi     ret0
        jmp     ret1

mul:    SMUL    FA, FB, SLL, SLH
        SMUL    FC, FD, SRL, SRH
        lda     SRL,s           ; right - left: its sign, and whether 0. It can't overflow (above); the V check is a guard
        sec
        sbc     SLL,s
        sta     T,s
        lda     SRH,s
        sbc     SLH,s
        bvc     cmp1
        eor     #$8000          ; overflowed: not 0
        bmi     ret0
        bra     ret1
cmp1:   bmi     ret0            ; right < left: front
        ora     T,s
        beq     ret2            ; equal: on
ret1:   lda     #1              ; back
        bra     sout
ret0:   lda     #0
        bra     sout
ret2:   lda     #2
sout:   tay
        tsc
        clc
        adc     #SLOCAL
        tcs
        tya
        rts

; bsp: P_CrossBSPNode (A): A = 1 if the trace crosses it, else 0, with Z by A. Needs TBANKS.
; Its frame, once made: the side the start is on at 1,s, the node at 3,s.
bsp:    bit     #NF_SUBSECTOR
        jne     leaf
        asl     a               ; the node: nodes + 52 bspnum (32n + 16n + 4n), in the nodes' bank
        asl     a
        pha                     ; 4n
        asl     a
        asl     a
        pha                     ; 16n
        asl     a               ; 32n
        clc
        adc     1,s
        clc
        adc     3,s
        clc
        adc     _nodes
        sta     3,s             ; the node
        sta     NP
        lda     _nodes+2
        sta     NP+2
        lda     _strace         ; the start's side
        sta     PX
        lda     _strace+2
        sta     PX+2
        lda     _strace+4
        sta     PY
        lda     _strace+6
        sta     PY+2
        jsr     side
        cmp     #2              ; on: 0, so the trace crosses both sides
        bne     bside
        lda     #0
bside:  sta     1,s
        asl     a               ; cross the starting side: node->children[side]
        clc
        adc     #48
        tay
        lda     [NP],y
        jsr     bsp
        beq     bno
        lda     3,s             ; the node again
        sta     NP
        lda     _nodes+2
        sta     NP+2
        lda     _t2x            ; the end's side: the same, and the line doesn't touch the other side
        sta     PX
        lda     _t2x+2
        sta     PX+2
        lda     _t2y
        sta     PY
        lda     _t2y+2
        sta     PY+2
        jsr     side
        cmp     1,s
        beq     byes
        lda     1,s             ; cross the ending side, node->children[side ^ 1], in this call's place
        eor     #1
        asl     a
        clc
        adc     #48
        tay
        lda     [NP],y
        ply
        ply
        jmp     bsp
bno:    ply
        ply
        lda     #0
        rts
byes:   ply
        ply
        lda     #1
        rts
leaf:   cmp     #$FFFF          ; -1: subsector 0
        bne     leaf1
        lda     #0
        bra     sub
leaf1:  and     #$7FFF

; sub: P_CrossSubsector (A) as bsp returns: 1 if the trace crosses the subsector, else 0, with Z by A.
CNT     = 1                     ; the segs left
SEGL    = 3                     ; the seg: a far pointer
SEGB    = 5
LINL    = 7                     ; its line
LINB    = 9
DVX     = 11                    ; divl: the line's v1, and v2 - v1
DVXH    = 13
DVY     = 15
DVYH    = 17
DVDX    = 19
DVDXH   = 21
DVDY    = 23
DVDYH   = 25
V2X     = 27                    ; the line's v2
V2XH    = 29
V2Y     = 31
V2YH    = 33
S1      = 35                    ; the first end's side
DB      = 37                    ; the data bank: strace's
SUBLOCAL = 38

sub:    tax
        tsc
        sec
        sbc     #SUBLOCAL
        tcs
        phb                     ; the data bank, from DBR
        phb
        pla
        and     #$00FF
        sta     DB,s
        txa
        asl     a               ; &subsectors[num]: subsectors + 8 num, in their bank
        asl     a
        asl     a
        clc
        adc     _subsectors
        sta     FP
        lda     _subsectors+2
        sta     FP+2
        ldy     #4              ; numlines
        lda     [FP],y
        sta     CNT,s
        jeq     subyes
        ldy     #6              ; firstline: SEG(i) = segs + 32 i, across banks
        lda     [FP],y
        tax
        xba
        and     #$00FF
        lsr     a
        lsr     a
        lsr     a
        sta     SEGB,s          ; i >> 11
        txa
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     _segs
        sta     SEGL,s
        lda     SEGB,s
        adc     _segs+2
        sta     SEGB,s

sloop:  lda     SEGL,s          ; line = seg->linedef
        sta     FP
        lda     SEGB,s
        sta     FP+2
        ldy     #20
        lda     [FP],y
        sta     LINL,s
        tax
        ldy     #22
        lda     [FP],y
        sta     LINB,s
        sta     FP+2
        stx     FP
        ldy     #51             ; checked already, from the other side? (line_t.validcount: 51, an odd offset)
        lda     [FP],y
        cmp     _validcount
        bne     fresh
        ldy     #53
        lda     [FP],y
        cmp     _validcount+2
        jeq     snext
fresh:  lda     _validcount
        ldy     #51
        sta     [FP],y
        lda     _validcount+2
        ldy     #53
        sta     [FP],y
        ldy     #0              ; v1: the point, and divl's x and y
        lda     [FP],y
        sta     NP
        ldy     #2
        lda     [FP],y
        sta     NP+2
        ldy     #0
        lda     [NP],y
        sta     PX
        sta     DVX,s
        ldy     #2
        lda     [NP],y
        sta     PX+2
        sta     DVXH,s
        ldy     #4
        lda     [NP],y
        sta     PY
        sta     DVY,s
        ldy     #6
        lda     [NP],y
        sta     PY+2
        sta     DVYH,s
        ldy     #4              ; v2
        lda     [FP],y
        sta     NP
        ldy     #6
        lda     [FP],y
        sta     NP+2
        ldy     #0
        lda     [NP],y
        sta     V2X,s
        ldy     #2
        lda     [NP],y
        sta     V2XH,s
        ldy     #4
        lda     [NP],y
        sta     V2Y,s
        ldy     #6
        lda     [NP],y
        sta     V2YH,s
        lda     #.loword(_strace) ; the line's ends against the trace
        sta     NP
        lda     DB,s
        sta     NP+2
        jsr     side
        sta     S1,s
        lda     V2X,s
        sta     PX
        lda     V2XH,s
        sta     PX+2
        lda     V2Y,s
        sta     PY
        lda     V2YH,s
        sta     PY+2
        jsr     side
        cmp     S1,s
        jeq     snext           ; the line isn't crossed
        lda     V2X,s           ; divl.dx, divl.dy
        sec
        sbc     DVX,s
        sta     DVDX,s
        lda     V2XH,s
        sbc     DVXH,s
        sta     DVDXH,s
        lda     V2Y,s
        sec
        sbc     DVY,s
        sta     DVDY,s
        lda     V2YH,s
        sbc     DVYH,s
        sta     DVDYH,s
        tsc                     ; the trace's ends against the line: divl, on the stack, in bank 0
        clc
        adc     #DVX
        sta     NP
        stz     NP+2
        lda     _strace
        sta     PX
        lda     _strace+2
        sta     PX+2
        lda     _strace+4
        sta     PY
        lda     _strace+6
        sta     PY+2
        jsr     side
        sta     S1,s
        lda     _t2x
        sta     PX
        lda     _t2x+2
        sta     PX+2
        lda     _t2y
        sta     PY
        lda     _t2y+2
        sta     PY+2
        jsr     side
        cmp     S1,s
        jeq     snext           ; the line isn't crossed
        lda     LINL,s          ; not two-sided: stop
        sta     FP
        lda     LINB,s
        sta     FP+2
        ldy     #16
        lda     [FP],y
        and     #ML_TWOSIDED
        jeq     subno
        lda     SEGL,s          ; front and back sectors, in PX and PY
        sta     FP
        lda     SEGB,s
        sta     FP+2
        ldy     #24
        lda     [FP],y
        sta     PX
        ldy     #26
        lda     [FP],y
        sta     PX+2
        ldy     #28
        lda     [FP],y
        sta     PY
        ldy     #30
        lda     [FP],y
        sta     PY+2
        ldy     #0              ; no wall to block sight: the same floor and ceiling heights
        lda     [PX],y
        cmp     [PY],y
        bne     wall
        ldy     #2
        lda     [PX],y
        cmp     [PY],y
        bne     wall
        ldy     #4
        lda     [PX],y
        cmp     [PY],y
        bne     wall
        ldy     #6
        lda     [PX],y
        cmp     [PY],y
        jeq     snext
wall:   tsc                     ; P_SightOpening (front, back, &divl), id's C
        clc
        adc     #DVX
        pea     0               ; divl: its bank, then its address
        pha
        pei     (PY+2)            ; back
        pei     (PY)
        lda     PX              ; front, in A and X
        ldx     PX+2
        jsl     _P_SightOpening
        tay
        tsc
        clc
        adc     #8
        tcs
        TBANKS                  ; the C may have changed r0-r3
        tya
        jeq     subno
snext:  lda     SEGL,s          ; the next seg: 32 bytes on, a carry into its bank
        clc
        adc     #32
        sta     SEGL,s
        lda     SEGB,s
        adc     #0
        sta     SEGB,s
        lda     CNT,s
        dec     a
        sta     CNT,s
        jne     sloop
subyes: lda     #1
        bra     subout
subno:  lda     #0
subout: tay
        tsc
        clc
        adc     #SUBLOCAL
        tcs
        tya
        rts
