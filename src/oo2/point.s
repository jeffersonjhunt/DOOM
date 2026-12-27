; Which subsector a point is in, R_PointInSubsector, and its side test, R_PointOnSide, in 65816 assembly, to oocc's
; LARGE convention (oocc spec/abi-65816.md, sections 1-6 and 9). P3b (#73). Each gives exactly what id's C gives
; (doom/r_main.c, R_PointOnSideC and R_PointInSubsectorC): -oopointcheck runs both on every call, every node's side
; of the walk included, and stops DOOM on the first difference.
;
;   int R_PointOnSide(fixed_t x, fixed_t y, node_t *node);       x in A (low) and X (high), y at 4,s, node at 8,s
;   subsector_t *R_PointInSubsector(fixed_t x, fixed_t y);       x in A and X, y at 4,s
;   R_PointOnSideA, R_PointInSubsectorA: the same, without -oopointcheck's test (for the check itself)
;
; The side test is id's, step for step: a node along an axis by the point's side of it, then a quick answer from the
; signs where they settle it, and only then the two products, by FixedMul itself (src/oo2/fixed.s), so they are id's
; exactly; they are rare (a few calls a tic in DEMO1). Each signed compare takes its sign from the subtraction's N and
; V, as a 32-bit compare must. The walk finds a node from its number by shifts and adds (52 bytes a node), as the
; sight walk does (src/oo2/sight.s), where id's C multiplies (oocc's n816_mul16), and a subsector as 8 bytes a
; subsector; both arrays are each within one bank (oocc's rule: one object never crosses a bank). The offsets read here
; are the sight walk's, checked by p_sight.c's OO_AT typedefs.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _R_PointOnSide, _R_PointInSubsector, _R_PointOnSideA, _R_PointInSubsectorA
        .import _nodes, _numnodes, _subsectors, _oopoint
        .import _FixedMul, _R_PointOnSideCheck, _R_PointInSubsectorCheck

        .include "oocc816.inc"
        .forceimport __oocc_model_large
        .macpack longbranch

NP      = r4                    ; the node: a far pointer (callee-saved: kept for the caller)
PX      = r6                    ; the point: x
PY      = r7                    ; and y

NF_SUBSECTOR = $8000

N_X     = 0                     ; node_t: x, y, dx, dy (fixed_t), the boxes, then children[2] at 48; 52 bytes
N_Y     = 4
N_DX    = 8
N_DY    = 12
N_CHILD = 48

; pos's frame
DXL     = 1                     ; x - node->x
DXH     = 3
DYL     = 5                     ; y - node->y
DYH     = 7
LL      = 9                     ; left: FixedMul (node->dy >> 16, dx)
LH      = 11
PLOCAL  = 12

        .segment "CODE"

; int R_PointOnSide (fixed_t x, fixed_t y, node_t *node)
_R_PointOnSide:
        ldy     _oopoint        ; -oopointcheck (or not yet read): the check's C
        beq     _R_PointOnSideA
        jml     _R_PointOnSideCheck
_R_PointOnSideA:
        pei     (NP)              ; the registers pos uses, kept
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
        jsr     pos
        bra     out

; subsector_t *R_PointInSubsector (fixed_t x, fixed_t y)
_R_PointInSubsector:
        ldy     _oopoint
        beq     _R_PointInSubsectorA
        jml     _R_PointInSubsectorCheck
_R_PointInSubsectorA:
        pei     (NP)
        pei     (NP+2)
        pei     (PX)
        pei     (PX+2)
        pei     (PY)
        pei     (PY+2)            ; y now at 16,s
        sta     PX
        stx     PX+2
        lda     16,s
        sta     PY
        lda     18,s
        sta     PY+2
        lda     _numnodes       ; a single subsector: the first
        bne     walk
        lda     _subsectors
        ldx     _subsectors+2
        bra     out2
walk:   dec     a               ; the head node, numnodes - 1
loop:   bit     #NF_SUBSECTOR
        bne     leaf
        asl     a               ; &nodes[n]: nodes + 52 n (32n + 16n + 4n), in the nodes' bank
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
        ply
        ply
        clc
        adc     _nodes
        sta     NP
        lda     _nodes+2
        sta     NP+2
        jsr     pos             ; node->children[side]
        asl     a
        clc
        adc     #N_CHILD
        tay
        lda     [NP],y
        bra     loop
leaf:   and     #$7FFF          ; &subsectors[n & ~NF_SUBSECTOR], 8 bytes each, in their bank
        asl     a
        asl     a
        asl     a
        clc
        adc     _subsectors
        ldx     _subsectors+2
out2:   tay                     ; the pointer in Y and X while the registers come back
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

out:    tay                     ; the side in Y while the registers come back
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

; pos: the side of the point (PX, PY) of the node at [NP]: A = 0 (front) or 1 (back), id's R_PointOnSide. Changes
; r0-r3, A, X and Y.
pos:    ldy     #N_DX           ; node->dx 0: by x against node->x
        lda     [NP],y
        ldy     #N_DX+2
        ora     [NP],y
        bne     dxnz
        ldy     #N_X            ; node->x - x: its sign, by N and V
        lda     [NP],y
        sec
        sbc     PX
        ldy     #N_X+2
        lda     [NP],y
        sbc     PX+2
        bvc     px1
        eor     #$8000
px1:    bmi     xgt
        ldy     #N_DY+2         ; x <= node->x: node->dy > 0
        lda     [NP],y
        bmi     ret0
        bne     ret1
        ldy     #N_DY
        lda     [NP],y
        bne     ret1
        bra     ret0
xgt:    ldy     #N_DY+2         ; x > node->x: node->dy < 0
        lda     [NP],y
        bmi     ret1
        bra     ret0

dxnz:   ldy     #N_DY           ; node->dy 0: by y against node->y
        lda     [NP],y
        ldy     #N_DY+2
        ora     [NP],y
        bne     gen
        ldy     #N_Y            ; node->y - y
        lda     [NP],y
        sec
        sbc     PY
        ldy     #N_Y+2
        lda     [NP],y
        sbc     PY+2
        bvc     py1
        eor     #$8000
py1:    bmi     ygt
        ldy     #N_DX+2         ; y <= node->y: node->dx < 0
        lda     [NP],y
        bmi     ret1
        bra     ret0
ygt:    ldy     #N_DX+2         ; y > node->y: node->dx > 0 (it isn't 0 here)
        lda     [NP],y
        bmi     ret0
        bra     ret1

ret0:   lda     #0
        rts
ret1:   lda     #1
        rts

gen:    tsc                     ; the general case: a frame
        sec
        sbc     #PLOCAL
        tcs
        ldy     #N_X            ; dx = x - node->x
        lda     PX
        sec
        sbc     [NP],y
        sta     DXL,s
        ldy     #N_X+2
        lda     PX+2
        sbc     [NP],y
        sta     DXH,s
        ldy     #N_Y            ; dy = y - node->y
        lda     PY
        sec
        sbc     [NP],y
        sta     DYL,s
        ldy     #N_Y+2
        lda     PY+2
        sbc     [NP],y
        sta     DYH,s
        ldy     #N_DY+2         ; (node->dy ^ node->dx ^ dx ^ dy) & 0x80000000: the signs settle it
        lda     [NP],y
        ldy     #N_DX+2
        eor     [NP],y
        eor     DXH,s
        eor     DYH,s
        bpl     mul
        ldy     #N_DY+2         ; (node->dy ^ dx) & 0x80000000: left is negative, back
        lda     [NP],y
        eor     DXH,s
        bmi     gret1
        bra     gret0
mul:    lda     DXH,s           ; left = FixedMul (node->dy >> FRACBITS, dx): dx pushed, high word first
        pha
        lda     DXL+2,s
        pha
        ldx     #0              ; node->dy >> 16, in A and X: its high word, extended
        ldy     #N_DY+2
        lda     [NP],y
        bpl     mul1
        ldx     #$FFFF
mul1:   jsl     _FixedMul
        ply
        ply
        sta     LL,s
        txa
        sta     LH,s
        ldy     #N_DX+2         ; right = FixedMul (dy, node->dx >> FRACBITS): node->dx >> 16 pushed
        lda     [NP],y
        bmi     mul2
        pea     0
        bra     mul3
mul2:   pea     $FFFF
mul3:   ldy     #N_DX+2
        lda     [NP],y
        pha
        lda     DYH+4,s
        tax
        lda     DYL+4,s
        jsl     _FixedMul
        ply
        ply
        sec                     ; right < left: front
        sbc     LL,s
        txa
        sbc     LH,s
        bvc     mul4
        eor     #$8000
mul4:   bmi     gret0
gret1:  lda     #1
        bra     gout
gret0:  lda     #0
gout:   tay
        tsc
        clc
        adc     #PLOCAL
        tcs
        tya
        rts
