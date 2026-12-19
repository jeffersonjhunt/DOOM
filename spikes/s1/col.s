; S1: R_DrawColumn's loop in 65816 assembly, to oocc's LARGE convention, into S2's tile layout: a screen column is a
; run of bytes 16 apart. Each gives exactly what its C reference in fixref.c gives.
;
;   void ColFull(uint8_t *dest, const uint8_t *src, const uint8_t *cmap, unsigned count, int32_t frac,
;                int32_t step);
;   void ColLow(uint8_t *dest, const uint8_t *src, const uint16_t *cmap2, unsigned count, int32_t frac,
;               int32_t step);
;
; dest in A and X, then src at 4,s, cmap at 8,s, count at 12,s, frac at 14,s and step at 18,s.
;
; dest is reached through DBR, set to its bank, and X, its offset: the stores are `sta n,x`, unrolled 16 rows at a
; time. So dest's column must not take X past $FFFF before its last store: dest's offset + 16 * (count - 1) <= $FFFF.
; (X may wrap after the last store; nothing is stored there.) src and cmap are reached
; by [dp],y. The fraction is stepped as far as it decides the texel: ColFull 24 bits, ColLow 32. Each gives what
; id's 32-bit step gives.
;
; ColLow is DOOM's low detail: each texel twice, side by side, one 16-bit store of a colour map entry made double.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _ColFull, _ColLow

        .include "oocc816.inc"
        .forceimport __oocc_model_large ; LARGE only: refused at link beside another model (oocc spec 9.1)
        .macpack longbranch

SRC     = r0
CMAP    = r1
FR      = r2                    ; frac: FR+2 is its integer part's low byte, all the texel needs
ST      = r3                    ; step

        .segment "CODE"

; The prologue: DBR to dest's bank, the arguments into the direct page, X dest's offset, Y the first texel's index,
; and the stack: the rows left over (count & 15) at 1,s, the blocks of 16 at 3,s, DBR as it was at 5,s.
.macro  PROLOGUE
        tay                     ; dest's offset
        phb
        txa
        sep     #$20
        .a8
        pha
        plb                     ; DBR: dest's bank
        rep     #$20
        .a16
        lda     5,s
        sta     SRC
        lda     7,s
        sta     SRC+2
        lda     9,s
        sta     CMAP
        lda     11,s
        sta     CMAP+2
        lda     15,s
        sta     FR
        lda     17,s
        sta     FR+2
        lda     19,s
        sta     ST
        lda     21,s
        sta     ST+2
        lda     13,s            ; count
        tyx
        tay
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        pha                     ; the blocks of 16
        tya
        and     #15
        pha                     ; the rows before them
        lda     FR+2
        and     #$7F
        tay
.endmacro

.macro  EPILOGUE
        pla
        pla
        plb
        rtl
.endmacro

; One full-detail pixel, at off from X, with the accumulator 8 bits and B 0 (so TAY gives Y 0-255).
.macro  PIX8    off
        lda     [SRC],y         ; the texel
        tay
        lda     [CMAP],y        ; lit
        sta     a:off,x         ; a: absolute through DBR, never the direct page
        clc                     ; frac += step, 24 bits of it: the texel needs no more
        lda     FR
        adc     ST
        sta     FR
        lda     FR+1
        adc     ST+1
        sta     FR+1
        lda     FR+2
        adc     ST+2
        sta     FR+2
        and     #$7F            ; the next texel's index
        tay
.endmacro

_ColFull:
        PROLOGUE
        lda     #0              ; B = 0 for the 8-bit loop
        sep     #$20
        .a8
frows:  lda     1,s             ; the rows over a block of 16, one at a time (at most 15: a byte)
        beq     fblk
        dec     a
        sta     1,s
        PIX8    0
        rep     #$21            ; 16 bits, carry clear
        .a16
        txa
        adc     #16
        tax
        lda     #0
        sep     #$20
        .a8
        bra     frows
fblk:   rep     #$20
        .a16
fnext:  lda     3,s
        jeq     fdone
        dec     a
        sta     3,s
        lda     #0
        sep     #$20
        .a8
        .repeat 16, i
        PIX8    i * 16
        .endrepeat
        rep     #$21
        .a16
        txa
        adc     #256
        tax
        brl     fnext
fdone:  EPILOGUE

; One low-detail pixel pair, with the accumulator 16 bits.
.macro  PIX16   off
        lda     [SRC],y         ; the texel, and the next byte
        and     #$00FF
        asl     a
        tay
        lda     [CMAP],y        ; lit, twice
        sta     a:off,x         ; a: absolute through DBR, never the direct page
        clc
        lda     FR
        adc     ST
        sta     FR
        lda     FR+2
        adc     ST+2
        sta     FR+2
        and     #$7F
        tay
.endmacro

_ColLow:
        PROLOGUE
lrows:  lda     1,s
        beq     lnext
        dec     a
        sta     1,s
        PIX16   0
        txa
        clc
        adc     #16
        tax
        bra     lrows
lnext:  lda     3,s
        jeq     ldone
        dec     a
        sta     3,s
        .repeat 16, i
        PIX16   i * 16
        .endrepeat
        txa
        clc
        adc     #256
        tax
        brl     lnext
ldone:  EPILOGUE
