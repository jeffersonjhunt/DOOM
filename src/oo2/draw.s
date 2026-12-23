; The renderer's column drawers in 65816 assembly, to oocc's LARGE convention (oocc spec/abi-65816.md, sections 1-6
; and 9): R_DrawColumn and R_DrawColumnLow (D6, #11), from spike S1's loops (spikes/s1/col.s) at the screen's stride
; of 320. Each gives exactly what id's C gives (doom/r_draw.c, R_DrawColumnC and R_DrawColumnLowC under oocc):
; DOOMTEST (src/test/doomtest.c) compares the two on the card.
;
;   void R_DrawColumn(void);      void R_DrawColumnLow(void);     both from r_draw.c's dc_ globals, as id's
;
; Each is id's, step for step:
; - count = dc_yh - dc_yl; a column under a pixel draws nothing.
; - A column out of the screen (RANGECHECK, doomdef.h) goes to id's C, which stops DOOM with id's message. So does a
;   low-detail column whose two screen columns aren't side by side (columnofs), which id's C draws as two.
; - frac = dc_texturemid + (dc_yl - centery) * dc_iscale. The product is taken by FixedMul (fixed.s) of
;   (dc_yl - centery) << 16 and dc_iscale: its 64-bit product shifted back by 16 is the plain product, whose low
;   32 bits are what id's 32-bit multiply gives. dc_yl is 0-199 here, so the shift fits.
; - dest = ylookup[dc_yl] + columnofs[dc_x], and each pixel is dc_colormap[dc_source[(frac >> 16) & 127]], down a
;   row of 320. The fraction is stepped as far as it decides the texel, 24 bits (S1).
; - R_DrawColumnLow finds its columns at 2 * dc_x, leaving dc_x as it was (r_draw.c), and stores each pixel at dest
;   and dest + 1.
;
; The screen is reached through DBR, set to dest's bank, and X, its offset (S1): so the column must not take X past
; $FFFF, which holds for DOOM's frames, each at a bank's start (src/oo2/i_video.c, VSF_BANK).

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _R_DrawColumn, _R_DrawColumnLow
        .import _R_DrawColumnC, _R_DrawColumnLowC, _FixedMul
        .import _dc_x, _dc_yl, _dc_yh, _dc_iscale, _dc_texturemid, _dc_source, _dc_colormap
        .import _centery, _ylookup, _columnofs

        .include "oocc816.inc"
        .forceimport __oocc_model_large
        .macpack longbranch

SRC     = r0                    ; dc_source
CMAP    = r1                    ; dc_colormap
FR      = r2                    ; frac: FR+2 is its integer part's low byte, all the texel needs
ST      = r3                    ; dc_iscale

SCREENWIDTH = 320

        .segment "BSS"
dest:   .res    4               ; the column's first pixel: its offset, then its bank
pix:    .res    2               ; count + 1, the pixels to draw

        .segment "CODE"

; CHECK c: count, then id's RANGECHECK, as id's C: under a pixel returns, out of the screen goes to c (id's C).
; Leaves the 16-bit count + 1 in pix.
.macro  CHECK   c
        .local  toc
        sec
        lda     _dc_yh
        sbc     _dc_yl
        sta     pix
        lda     _dc_yh+2
        sbc     _dc_yl+2
        bpl     :+
        rtl                     ; count < 0
:       lda     _dc_x
        cmp     #SCREENWIDTH    ; unsigned, as id's (unsigned)dc_x
        bcs     toc
        lda     _dc_yl+2        ; dc_yl < 0
        bmi     toc
        lda     _dc_yh+2        ; dc_yh >= dc_yl >= 0 here, so dc_yh >= 200 is a high word or a low word over 199
        bne     toc
        lda     _dc_yh
        cmp     #200
        bcc     :+
toc:    jml     c
:       inc     pix
.endmacro

; ROWPTR: dest's bank and offset from ylookup[dc_yl], into dest. Changes r0.
.macro  ROWPTR
        lda     _ylookup
        sta     r0
        lda     _ylookup+2
        sta     r0+2
        lda     _dc_yl
        asl     a
        asl     a
        tay
        lda     [r0],y
        sta     dest
        iny
        iny
        lda     [r0],y
        sta     dest+2
.endmacro

; FRAC: frac = dc_texturemid + (dc_yl - centery) * dc_iscale, into FR; ST is dc_iscale. FixedMul may change r0-r3.
.macro  FRAC
        lda     _dc_iscale+2
        pha
        lda     _dc_iscale
        pha
        sec
        lda     _dc_yl
        sbc     _centery
        tax                     ; (dc_yl - centery) << 16: its high word
        lda     #0
        jsl     _FixedMul
        ply
        ply
        clc
        adc     _dc_texturemid
        sta     FR
        txa
        adc     _dc_texturemid+2
        sta     FR+2
        lda     _dc_iscale
        sta     ST
        lda     _dc_iscale+2
        sta     ST+2
.endmacro

; LOOP pixel: the sources into the direct page, DBR to dest's bank, X dest's offset, Y the first texel, and the
; stack: the rows over the blocks of 16 at 1,s, the blocks at 3,s, DBR as it was at 5,s. Then the rows, one at a
; time, and the blocks, 16 rows unrolled, each row a pixel macro at its offset.
.macro  LOOP    pixel
        .local  rows, blk, next, done
        lda     _dc_source
        sta     SRC
        lda     _dc_source+2
        sta     SRC+2
        lda     _dc_colormap
        sta     CMAP
        lda     _dc_colormap+2
        sta     CMAP+2
        phb
        lda     pix
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        pha                     ; the blocks of 16
        lda     pix
        and     #15
        pha                     ; the rows before them
        ldx     dest
        lda     dest+2
        sep     #$20
        .a8
        pha
        plb                     ; DBR: dest's bank
        rep     #$20
        .a16
        lda     FR+2
        and     #$7F
        tay
        lda     #0              ; B = 0 for the 8-bit loop, so TAY gives Y 0-255
        sep     #$20
        .a8
rows:   lda     1,s             ; at most 15: a byte
        beq     blk
        dec     a
        sta     1,s
        pixel   0
        rep     #$21            ; 16 bits, carry clear
        .a16
        txa
        adc     #SCREENWIDTH
        tax
        lda     #0
        sep     #$20
        .a8
        bra     rows
blk:    rep     #$20
        .a16
next:   lda     3,s
        jeq     done
        dec     a
        sta     3,s
        lda     #0
        sep     #$20
        .a8
        .repeat 16, i
        pixel   i * SCREENWIDTH
        .endrepeat
        rep     #$21
        .a16
        txa
        adc     #16 * SCREENWIDTH
        tax
        brl     next
done:   pla
        pla
        plb
        rtl
.endmacro

; The fraction stepped, 24 bits of it, and Y the next texel's index; the accumulator 8 bits.
.macro  STEP
        clc
        lda     FR
        adc     ST
        sta     FR
        lda     FR+1
        adc     ST+1
        sta     FR+1
        lda     FR+2
        adc     ST+2
        sta     FR+2
        and     #$7F
        tay
.endmacro

; One full-detail pixel at off from X.
.macro  PIXF    off
        lda     [SRC],y         ; the texel
        tay
        lda     [CMAP],y        ; lit
        sta     a:off,x         ; a: absolute through DBR, never the direct page
        STEP
.endmacro

; One low-detail pixel, twice, side by side.
.macro  PIXL    off
        lda     [SRC],y
        tay
        lda     [CMAP],y
        sta     a:off,x
        sta     a:off+1,x
        STEP
.endmacro

_R_DrawColumn:
        CHECK   _R_DrawColumnC
        ROWPTR
        lda     _columnofs
        sta     r0
        lda     _columnofs+2
        sta     r0+2
        lda     _dc_x
        asl     a
        tay
        lda     [r0],y
        clc
        adc     dest
        sta     dest
        bcc     :+
        inc     dest+2
:       FRAC
        LOOP    PIXF

_R_DrawColumnLow:
        CHECK   _R_DrawColumnLowC
        lda     _columnofs      ; columnofs[2 * dc_x + 1] must be columnofs[2 * dc_x] + 1, or id's C draws it
        sta     r0
        lda     _columnofs+2
        sta     r0+2
        lda     _dc_x
        asl     a
        asl     a
        tay
        lda     [r0],y
        inc     a
        iny
        iny
        cmp     [r0],y
        beq     :+
        jml     _R_DrawColumnLowC
:       ROWPTR                  ; dc_x is left alone (r_draw.c: id's doubled it, once per sprite post)
        lda     _columnofs
        sta     r0
        lda     _columnofs+2
        sta     r0+2
        lda     _dc_x
        asl     a
        asl     a
        tay
        lda     [r0],y
        clc
        adc     dest
        sta     dest
        bcc     :+
        inc     dest+2
:       FRAC
        LOOP    PIXL
