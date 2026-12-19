; P_DivlineSide in 65816 assembly, to oocc's LARGE convention (oocc spec/abi-65816.md, sections 1-6 and 9): the
; sight check's side test, 44% of game logic's time in C (findings section 16). It gives exactly what id's C
; gives (doom/p_sight.c, P_DivlineSideC under oocc); DOOMTEST (src/test/doomtest.c) compares them on the card.
;
;   int P_DivlineSide(fixed_t x, fixed_t y, divline_t *node);   x in A (low) and X (high), y at 4,s, node at 8,s
;
; Returns 0 (front), 1 (back) or 2 (on), as id's does, id's quirk included: with node->dy 0 it compares x, not y,
; with node->y. Its two products are of 16-bit values, a fixed_t's top half (x >> FRACBITS), so each lies in
; -(2^30 - 2^15) to 2^30 and fits 32 bits, and right - left within +-(2^31 - 2^15) never overflows: FixedMul's quarter-square table gives it, x*y = q(x+y) - q(|x-y|) on magnitudes
; (src/oo2/fixed.s, fxtab.c), where oocc's general multiply loops over 32 bits.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _P_DivlineSide
        .import _fx_tbank

        .include "oocc816.inc"
        .forceimport __oocc_model_large
        .macpack longbranch

P0L     = r0                    ; the table's pointers, as fixed.s's: q(s)'s low word at T:0000 + 2s, its high word
P0H     = r1                    ; at (T+4):0000 + 2s; P1 for s from 65536 (banks T+2 and T+6)
P1L     = r2
P1H     = r3

; The frame: the locals, then x (pushed), the return address, y and node.
NXL     = 1                     ; a copy of *node
NXH     = 3
NYL     = 5
NYH     = 7
NDXL    = 9
NDXH    = 11
NDYL    = 13
NDYH    = 15
LL      = 17                    ; left
LH      = 19
RL      = 21                    ; right
RH      = 23
T       = 25                    ; q(|a-b|), and a scratch word
TH      = 27
SG      = 29                    ; a product's sign, in bit 15
UA      = 31                    ; a product's factors: signed, then their magnitudes
UB      = 33
LOCAL   = 34
XL      = 35                    ; x, pushed by the prologue
XH      = 37
YL      = 42                    ; above the return address (39-41)
YH      = 44
NPL     = 46                    ; node: its address, then its bank
NPB     = 48

; SMUL dl, dh: UA,s * UB,s, each a signed 16-bit value, into dl,s and dh,s (32 bits, exact).
.macro  SMUL dl, dh
        .local  zero, apos, bpos, pos, big, got, done
        lda     UA,s
        eor     UB,s
        sta     SG,s
        lda     UA,s
        beq     zero
        bpl     apos
        eor     #$FFFF
        inc     a
        sta     UA,s
apos:   lda     UB,s
        beq     zero
        bpl     bpos
        eor     #$FFFF
        inc     a
        sta     UB,s
bpos:   lda     UA,s            ; q(|a-b|)
        sec
        sbc     UB,s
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
        lda     UA,s            ; q(a+b): at most 65536, the carry picking P1
        clc
        adc     UB,s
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

_P_DivlineSide:
        phx                     ; x
        pha
        tsc
        sec
        sbc     #LOCAL
        tcs
        lda     NPL,s           ; *node, copied
        sta     r0
        lda     NPB,s
        sta     r0+2
        ldy     #0
        lda     [r0],y
        sta     NXL,s
        ldy     #2
        lda     [r0],y
        sta     NXH,s
        ldy     #4
        lda     [r0],y
        sta     NYL,s
        ldy     #6
        lda     [r0],y
        sta     NYH,s
        ldy     #8
        lda     [r0],y
        sta     NDXL,s
        ldy     #10
        lda     [r0],y
        sta     NDXH,s
        ldy     #12
        lda     [r0],y
        sta     NDYL,s
        ldy     #14
        lda     [r0],y
        sta     NDYH,s

        lda     NDXL,s          ; node->dx 0
        ora     NDXH,s
        bne     dxnz
        lda     XL,s            ; x == node->x: 2
        cmp     NXL,s
        bne     dx1
        lda     XH,s
        cmp     NXH,s
        jeq     ret2
dx1:    lda     XL,s            ; x < node->x (they differ): the sign of x - node->x, corrected for overflow
        sec
        sbc     NXL,s
        lda     XH,s
        sbc     NXH,s
        bvc     dx2
        eor     #$8000
dx2:    bmi     dxle
        lda     NDYH,s          ; x > node->x: node->dy < 0
        jmi     ret1
        jmp     ret0
dxle:   lda     NDYH,s          ; x <= node->x: node->dy > 0
        jmi     ret0
        jne     ret1
        lda     NDYL,s
        jne     ret1
        jmp     ret0

dxnz:   lda     NDYL,s          ; node->dy 0
        ora     NDYH,s
        bne     gen
        lda     XL,s            ; x (id's: not y) == node->y: 2
        cmp     NYL,s
        bne     dy1
        lda     XH,s
        cmp     NYH,s
        jeq     ret2
dy1:    lda     NYL,s           ; node->y < y: the sign of node->y - y, corrected for overflow
        sec
        sbc     YL,s
        lda     NYH,s
        sbc     YH,s
        bvc     dy2
        eor     #$8000
dy2:    bmi     dygt
        lda     NDXH,s          ; y <= node->y: node->dx < 0
        jmi     ret1
        jmp     ret0
dygt:   lda     NDXH,s          ; y > node->y: node->dx > 0 (it isn't 0 here)
        jmi     ret0
        jmp     ret1

gen:    lda     _fx_tbank       ; the table's banks: T, T+2, T+4, T+6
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
        lda     NDYH,s          ; left = (node->dy >> 16) * ((x - node->x) >> 16)
        sta     UA,s
        lda     XL,s
        sec
        sbc     NXL,s
        lda     XH,s
        sbc     NXH,s
        sta     UB,s
        SMUL    LL, LH
        lda     YL,s            ; right = ((y - node->y) >> 16) * (node->dx >> 16)
        sec
        sbc     NYL,s
        lda     YH,s
        sbc     NYH,s
        sta     UA,s
        lda     NDXH,s
        sta     UB,s
        SMUL    RL, RH
        lda     RL,s            ; right - left: its sign, and whether 0. It can't overflow (above); the V check is a guard
        sec
        sbc     LL,s
        sta     T,s
        lda     RH,s
        sbc     LH,s
        bvc     cmp1
        eor     #$8000          ; overflowed: not 0
        bmi     ret0
        bra     ret1
cmp1:   bmi     ret0            ; right < left: front
        ora     T,s
        beq     ret2            ; equal: on
ret1:   ldy     #1              ; back
        bra     out
ret0:   ldy     #0
        bra     out
ret2:   ldy     #2
out:    tsc
        clc
        adc     #LOCAL+4
        tcs
        tya
        rtl
