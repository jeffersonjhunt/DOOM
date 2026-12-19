; FixedMul and FixedDiv in 65816 assembly, to oocc's LARGE convention (oocc spec/abi-65816.md, sections 1-6 and 9):
; spike S1's (spikes/s1), in the OO-2 build from D3. Each gives exactly what its C reference, doom/m_fixed.c's
; (FixedMulC and FixedDivC under oocc), gives; DOOMTEST (src/test/doomtest.c) compares them on the card. The one
; difference: FixedDiv of INT_MIN, where the C calls I_Error as linuxdoom does and this gives the quotient's low 32
; bits (spikes/s1/README.md); DOOM never divides INT_MIN in play.
;
;   int32_t FixedMul(int32_t a, int32_t b);   a in A (low) and X (high), b at 4,s; the result in A and X.
;   int32_t FixedDiv(int32_t a, int32_t b);   the same.
;
; FixedMul multiplies magnitudes, 16 bits by 16, by quarter squares: x*y = q(x+y) - q(|x-y|), q(s) = floor(s*s/4),
; read from a table of 131,072 entries read at start (src/oo2/fxtab.c, from FXTAB.BIN in DOOM.APP). Its low words are in four banks from
; fx_tbank, its high words in the four after: entry s's at 2s from the first bank of each. A product whose factor is
; zero is skipped, so a factor under 65,536 costs two products, not four.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _FixedMul, _FixedDiv, _fx_tbank

        .include "oocc816.inc"
        .forceimport __oocc_model_large ; LARGE only: refused at link beside another model (oocc spec 9.1)
        .macpack longbranch     ; jeq: the zero skips jump over whole products

; The pointers to the table, in the scratch direct page. Each is 24 bits: the low word is written for each look-up,
; the bank once a call. P0L and P0H reach entries 0-65535 (banks T and T+4), P1L and P1H 65536-131071 (T+2, T+6).
; [P0L],y with the low word and Y both s reaches T:0000 + 2s, as the 65816 carries Y's sum into the bank.
P0L     = r0
P0H     = r1
P1L     = r2
P1H     = r3

        .segment "DATA"
_fx_tbank:
        .word   0               ; the table's first bank: OO_FixedLoad sets it before the first FixedMul

        .segment "CODE"

; --- FixedMul's frame: the locals, then the return address, then b. ---
F_T     = 1                     ; q(|x-y|), low word
F_TH    = 3                     ;   high word
F_PL    = 5                     ; a product, low word
F_PH    = 7                     ;   high word
F_MLO   = 9                     ; the middle 32 bits, bits 16-47 of |a| * |b|
F_MHI   = 11
F_FLO   = 13                    ; bits 0-15 of |a| * |b|: whether a negative result rounds down
F_SGN   = 15                    ; a's high word ^ b's: bit 15, the result's sign
F_UBL   = 17                    ; |b|
F_UBH   = 19
F_UAL   = 21                    ; |a|: pushed by the prologue
F_UAH   = 23
F_RET   = 25                    ; 3 bytes
F_BL    = 28                    ; b, the caller's
F_BH    = 30
F_LOCAL = 20                    ; the bytes reserved below a

; MUL16 x, y, full: x * y, the two 16-bit factors at x,s and y,s, both nonzero, into F_PL (and F_PH if full).
.macro  MUL16 xo, yo, full
        .local  big, done, pos
        lda     xo,s            ; d = |x - y|, 0-65535: P0's half
        sec
        sbc     yo,s
        bcs     pos
        eor     #$FFFF
        inc     a
pos:    sta     P0L
.if full
        sta     P0H
.endif
        tay
        lda     [P0L],y
        sta     F_T,s
.if full
        lda     [P0H],y
        sta     F_TH,s
.endif
        lda     xo,s            ; s = x + y, 17 bits: the carry picks P0 or P1
        clc
        adc     yo,s
        tay
        bcs     big
        sta     P0L
.if full
        sta     P0H
.endif
        lda     [P0L],y
        sec
        sbc     F_T,s
        sta     F_PL,s
.if full
        lda     [P0H],y
        sbc     F_TH,s
        sta     F_PH,s
.endif
        bra     done
big:    sta     P1L
.if full
        sta     P1H
.endif
        lda     [P1L],y
        sec
        sbc     F_T,s
        sta     F_PL,s
.if full
        lda     [P1H],y
        sbc     F_TH,s
        sta     F_PH,s
.endif
done:
.endmacro

_FixedMul:
        phx                     ; a, which becomes |a|
        pha
        tsc
        sec
        sbc     #F_LOCAL
        tcs
        txa
        eor     F_BH,s
        sta     F_SGN,s
        txa                     ; |a|
        bpl     apos
        lda     #0
        sec
        sbc     F_UAL,s
        sta     F_UAL,s
        lda     #0
        sbc     F_UAH,s
        sta     F_UAH,s
apos:   lda     F_BL,s          ; |b|
        sta     F_UBL,s
        lda     F_BH,s
        sta     F_UBH,s
        bpl     bpos
        lda     #0
        sec
        sbc     F_UBL,s
        sta     F_UBL,s
        lda     #0
        sbc     F_UBH,s
        sta     F_UBH,s
bpos:   lda     _fx_tbank       ; the pointers' banks: T, T+2, T+4, T+6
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

        lda     #0              ; |a|'s low * |b|'s low: bits 0-31, of which 16-31 start the middle
        sta     F_MHI,s
        sta     F_MLO,s
        sta     F_FLO,s
        lda     F_UAL,s
        jeq     p2
        lda     F_UBL,s
        jeq     p2
        MUL16   F_UAL, F_UBL, 1
        lda     F_PL,s
        sta     F_FLO,s
        lda     F_PH,s
        sta     F_MLO,s

p2:     lda     F_UAL,s         ; |a|'s low * |b|'s high, at bit 16: the whole product is in the middle
        jeq     p3
        lda     F_UBH,s
        jeq     p3
        MUL16   F_UAL, F_UBH, 1
        lda     F_PL,s
        clc
        adc     F_MLO,s
        sta     F_MLO,s
        lda     F_PH,s
        adc     F_MHI,s
        sta     F_MHI,s

p3:     lda     F_UAH,s         ; |a|'s high * |b|'s low, at bit 16
        jeq     sign            ; |a|'s high 0: the last two products are 0
        lda     F_UBL,s
        jeq     p4
        MUL16   F_UAH, F_UBL, 1
        lda     F_PL,s
        clc
        adc     F_MLO,s
        sta     F_MLO,s
        lda     F_PH,s
        adc     F_MHI,s
        sta     F_MHI,s

p4:     lda     F_UBH,s         ; |a|'s high * |b|'s high, at bit 32: only its low word reaches bit 47
        jeq     sign
        MUL16   F_UAH, F_UBH, 0
        lda     F_PL,s
        clc
        adc     F_MHI,s
        sta     F_MHI,s

sign:   lda     F_SGN,s         ; negative: -(|a|*|b|) >> 16, which is -middle, less 1 if the low bits aren't 0
        bpl     done
        sec
        lda     F_FLO,s
        beq     exact
        clc
exact:  lda     #0
        sbc     F_MLO,s
        sta     F_MLO,s
        lda     #0
        sbc     F_MHI,s
        sta     F_MHI,s
done:   lda     F_MHI,s
        tax
        lda     F_MLO,s
        tay
        tsc
        clc
        adc     #F_LOCAL+4
        tcs
        tya
        rtl

; --- FixedDiv. q, r and |b| in the scratch direct page; the sign on the stack. ---
DQ      = r0                    ; the dividend's low 32 bits, shifting out, as the quotient shifts in
DR      = r1                    ; the remainder
DB      = r2                    ; |b|
D_SGN   = 1                     ; on the stack, above the return address: b is then at 6,s
D_BL    = 6
D_BH    = 8

_FixedDiv:
        sta     DQ              ; |a| into DQ
        stx     DQ+2
        txa
        eor     6,s             ; b's high word, at 6,s before the push
        pha                     ; the sign: a's high ^ b's
        txa
        bpl     dapos
        lda     #0
        sec
        sbc     DQ
        sta     DQ
        lda     #0
        sbc     DQ+2
        sta     DQ+2
dapos:  lda     D_BL,s          ; |b|
        sta     DB
        lda     D_BH,s
        sta     DB+2
        bpl     dbpos
        lda     #0
        sec
        sbc     DB
        sta     DB
        lda     #0
        sbc     DB+2
        sta     DB+2
        cmp     #$8000          ; |INT_MIN| is INT_MIN: id's clamp, (abs(a) >> 14) >= abs(b), always holds
        bne     dbpos
        lda     DB
        beq     clamp
dbpos:  lda     DQ+2            ; a = INT_MIN: abs(a) >> 14 is negative, under every |b| left: no clamp
        cmp     #$8000
        bne     notmin
        lda     DQ
        beq     amin
notmin: lda     DQ+2            ; (|a| >> 14) >= |b|, |a| < 2^31: its high word is |a|'s bit 30
        and     #$4000
        bne     tbig
        lda     DQ              ; its low word: |a|'s bits 14-29
        asl     a
        lda     DQ+2
        rol     a
        sta     DR
        lda     DQ
        asl     a
        asl     a
        lda     DR
        rol     a               ; (|a| >> 14) & $FFFF
        ldx     DB+2
        bne     divide          ; |b| >= 65536 > it
        cmp     DB
        bcc     divide
clamp:  pla                     ; (a ^ b) < 0 ? INT_MIN : INT_MAX
        bmi     cmin
        lda     #$FFFF
        ldx     #$7FFF
        rtl
cmin:   lda     #0
        ldx     #$8000
        rtl
tbig:   lda     DB+2            ; (|a| >> 14) >= 65536: clamp unless |b| is larger
        cmp     #2
        bcs     divide          ; |b| >= 131072 > it
        cmp     #1
        bne     clamp           ; |b| < 65536
        lda     DQ              ; |b| = 65536 + low: compare the low words: |a|'s bits 14-29 against |b|'s low
        asl     a
        lda     DQ+2
        rol     a
        sta     DR
        lda     DQ
        asl     a
        asl     a
        lda     DR
        rol     a
        cmp     DB
        bcs     clamp

; Past the clamp, |b| < 2^31 and |a| >> 16 < |b|: the remainder starts as |a|'s high word, and the dividend left is
; |a|'s low word and 16 zeros (fixref.c).
divide: lda     DQ+2
        sta     DR
        stz     DR+2
        lda     DQ
        sta     DQ+2
        stz     DQ
        bra     dmain

; a = INT_MIN: the remainder of 2^15 by |b|, a bit at a time. (Where |b| <= 65535, or b = -65536, the quotient
; overflows and id's FixedDiv2 calls I_Error; here it gives the quotient's low 32 bits.)
amin:   stz     DR+2
        lda     DB+2
        bne     ahigh           ; |b| > 2^15: the remainder is 2^15
        lda     #1
        cmp     DB
        bcc     :+
        sbc     DB
:       ldx     #15
abit:   asl     a
        cmp     DB
        bcc     :+
        sbc     DB
:       dex
        bne     abit
        sta     DR
        bra     amain
ahigh:  lda     #$8000
        sta     DR
amain:  stz     DQ              ; then the dividend left is 0 (|a|'s low word) and 16 zeros
        stz     DQ+2

dmain:  lda     DB+2
        jne     d32

; |b| < 65536: the remainder is in A, 16 bits, and its 17th, out of ROL, is the carry. Each step shifts the last
; step's quotient bit into DQ from the carry: the 33rd ROL shifts in the last, and out the carry from before.
        lda     DR
        .repeat 32
        rol     DQ
        rol     DQ+2
        rol     a
        bcs     :+              ; 17 bits: over |b|
        cmp     DB
        bcc     :++             ; quotient bit 0, in the carry
:       sbc     DB
        sec                     ; quotient bit 1
:
        .endrepeat
        rol     DQ
        rol     DQ+2
        brl     dsign

; |b| >= 65536: the remainder is 32 bits, under 2^31, so its double never carries out.
d32:    ldx     #32
dloop:  rol     DQ
        rol     DQ+2
        rol     DR
        rol     DR+2
        lda     DR+2
        cmp     DB+2
        bcc     dnext           ; quotient bit 0, in the carry
        bne     dsub
        lda     DR
        cmp     DB
        bcc     dnext
dsub:   lda     DR
        sbc     DB
        sta     DR
        lda     DR+2
        sbc     DB+2
        sta     DR+2
        sec
dnext:  dex
        bne     dloop
        rol     DQ
        rol     DQ+2

dsign:  pla
        bpl     dret
        lda     #0
        sec
        sbc     DQ
        tay
        lda     #0
        sbc     DQ+2
        tax
        tya
        rtl
dret:   lda     DQ
        ldx     DQ+2
        rtl
