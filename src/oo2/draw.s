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
;
; And the span drawers, R_DrawSpan and R_DrawSpanLow (P3a, #73), from r_draw.c's ds_ globals, each exactly what id's
; C gives (R_DrawSpanC and R_DrawSpanLowC): DOOMTEST compares the two (src/test/drawtest.c). Each is id's, step for
; step; the notes are at the span drawers, below the columns.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _R_DrawColumn, _R_DrawColumnLow, _R_DrawSpan, _R_DrawSpanLow
        .import _R_DrawColumnC, _R_DrawColumnLowC, _R_DrawSpanC, _R_DrawSpanLowC, _FixedMul
        .import _dc_x, _dc_yl, _dc_yh, _dc_iscale, _dc_texturemid, _dc_source, _dc_colormap
        .import _ds_y, _ds_x1, _ds_x2, _ds_colormap, _ds_xfrac, _ds_yfrac, _ds_xstep, _ds_ystep, _ds_source
        .import _centery, _ylookup, _columnofs

        .include "oocc816.inc"
        .forceimport __oocc_model_large
        .macpack longbranch

SRC     = r0                    ; dc_source
CMAP    = r1                    ; dc_colormap
FR      = r2                    ; frac: FR+2 is its integer part's low byte, all the texel needs
ST      = r3                    ; dc_iscale

SCREENWIDTH = 320
SCREENHEIGHT = 200

        .segment "BSS"
dest:   .res    4               ; the column's first pixel: its offset, then its bank
pix:    .res    2               ; count + 1, the pixels to draw (a span's: the steps it draws)
skip:   .res    2               ; a span's: the pixels of its first block of 16 not drawn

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


; The span drawers (P3a, #73), id's R_DrawSpan and R_DrawSpanLow:
;
;   void R_DrawSpan(void);        void R_DrawSpanLow(void);       both from r_draw.c's ds_ globals, as id's
;
; - A span out of range (id's RANGECHECK: ds_x2 < ds_x1, ds_x1 < 0, ds_x2 >= 320 or (unsigned)ds_y > 200) goes to
;   id's C, which stops DOOM with id's message. The check is on ds_x1 and ds_x2 as they come, in both details, as id's.
; - Low detail doubles ds_x1 and ds_x2 in place, as id's C does (r_plane.c's R_MapPlane sets both again before every
;   span, and nothing reads them after). Its count is taken before the doubling, as DOS DOOM's and Chocolate Doom's:
;   ds_x2 - ds_x1 + 1 steps of two pixels, from 2 * ds_x1. linuxdoom's, taken after it, drew 4n - 2 bytes for a
;   span of n, over the walls to its right (findings §33); r_draw.c's C is fixed the same way. Full detail draws
;   ds_x2 - ds_x1 + 1 steps of one.
; - dest = ylookup[ds_y] + columnofs[ds_x1], and from there one pixel a step, rightwards.
; - Each pixel is ds_colormap[ds_source[spot]], spot = ((yfrac >> 10) & (63 * 64)) + ((xfrac >> 16) & 63), and
;   then xfrac += ds_xstep, yfrac += ds_ystep. ds_xfrac and ds_yfrac are left as they were.
; - Only bits 0-21 of each fraction decide the texel, and a carry runs only upwards, so a fraction is stepped as far
;   as it decides the texel and no further (S1):
;   - x's in two words: its low word, and its high word masked to its 6 bits, (xfrac >> 16) & 63, after each step;
;   - y's shifted left by 6 (yfrac << 6, and ds_ystep << 6), so its 6 bits are its high word's bits 6-11, already
;     where spot wants them: spot = (y's high word & $0FC0) | x's high word. y's high word isn't masked, as its low
;     6 bits are y's fraction's bits 10-15.
;   DOOMTEST's random spans (src/test/drawtest.c) show it exact, byte for byte, against id's C.
;
; The loop is 16 pixels unrolled, entered at the pixel that leaves a whole number of blocks: a span of n steps runs
; (n + 15) / 16 blocks, the first from its pixel (-n) & 15. The blocks address the screen as $FFF0 + i (low detail
; $FFE0 + 2i and + 1) with X, through DBR set to dest's bank less one: the 65816's absolute,X carries into the next
; bank, so X starts at dest's offset + 16 less the pixels skipped (low detail 2 a pixel), never below 0. So a span
; must not take X past $FFFF, which holds for DOOM's frames, each at a bank's start (VSF_BANK): the last row's span
; writes no further than $F9FF, the last row's last byte.

SSRC    = r0                    ; ds_source
SCMAP   = r1                    ; ds_colormap
XF      = r2                    ; xfrac: its low word, and (xfrac >> 16) & 63 at XF+2
YF      = r3                    ; yfrac << 6
XS      = r4                    ; ds_xstep (r4 and r5 are callee-saved: kept on the stack)
YS      = r5                    ; ds_ystep << 6

; SCHECK c: id's RANGECHECK; out of range goes to c (id's C), before anything is changed.
.macro  SCHECK  c
        .local  toc
        sec
        lda     _ds_x2
        sbc     _ds_x1
        bvc     :+
        eor     #$8000          ; the signed comparison, ds_x2 < ds_x1, when the subtraction overflows
:       bmi     toc
        lda     _ds_x1
        bmi     toc             ; ds_x1 < 0
        lda     _ds_x2
        cmp     #SCREENWIDTH    ; ds_x2 >= ds_x1 >= 0 here, so unsigned
        bcs     toc
        lda     _ds_y
        cmp     #SCREENHEIGHT + 1 ; (unsigned)ds_y > SCREENHEIGHT, as id's
        bcc     :+
toc:    jml     c
:
.endmacro

; SSETUP w: the steps into pix, dest, the sources and the fractions into the direct page; r4 and r5 on the stack.
; w is the pixels a step, 1 or 2: 2 doubles ds_x1 and ds_x2 after the count, as r_draw.c's R_DrawSpanLowC.
.macro  SSETUP  w
        sec
        lda     _ds_x2
        sbc     _ds_x1
        inc     a
        sta     pix             ; count + 1, at least 1; low detail's before the doubling (findings §33)
        .if     w = 2
        asl     _ds_x1          ; ds_x1 <<= 1, ds_x2 <<= 1: id's, in place
        asl     _ds_x2
        .endif
        lda     _ylookup
        sta     r0
        lda     _ylookup+2
        sta     r0+2
        lda     _ds_y
        asl     a
        asl     a
        tay
        lda     [r0],y
        sta     dest
        iny
        iny
        lda     [r0],y
        sta     dest+2
        lda     _columnofs
        sta     r0
        lda     _columnofs+2
        sta     r0+2
        lda     _ds_x1
        asl     a
        tay
        lda     [r0],y
        clc
        adc     dest
        sta     dest
        bcc     :+
        inc     dest+2
:       pei     (r4)
        pei     (r4+2)
        pei     (r5)
        pei     (r5+2)
        lda     _ds_source
        sta     SSRC
        lda     _ds_source+2
        sta     SSRC+2
        lda     _ds_colormap
        sta     SCMAP
        lda     _ds_colormap+2
        sta     SCMAP+2
        lda     _ds_xfrac
        sta     XF
        lda     _ds_xfrac+2
        and     #63
        sta     XF+2
        lda     _ds_xstep
        sta     XS
        lda     _ds_xstep+2
        sta     XS+2
        lda     _ds_yfrac       ; yfrac << 6, as (yfrac << 8) >> 2: bits 24-31 of yfrac don't decide the texel
        xba
        and     #$FF00
        sta     YF
        lda     _ds_yfrac+1
        lsr     a
        ror     YF
        lsr     a
        ror     YF
        sta     YF+2
        lda     _ds_ystep       ; ds_ystep << 6, the same way
        xba
        and     #$FF00
        sta     YS
        lda     _ds_ystep+1
        lsr     a
        ror     YS
        lsr     a
        ror     YS
        sta     YS+2
.endmacro

; SPIX off, w: one step at off from X: spot, the fractions stepped, then the pixel, w of them side by side. In with
; the accumulator 16 bits and carry clear, and out the same.
.macro  SPIX    off, w
        lda     YF+2
        and     #$0FC0
        ora     XF+2
        tay                     ; spot
        lda     YF
        adc     YS
        sta     YF
        lda     YF+2
        adc     YS+2
        sta     YF+2
        clc
        lda     XF
        adc     XS
        sta     XF
        lda     XF+2
        adc     XS+2
        and     #63             ; so B is 0 below, for TAY
        sta     XF+2
        sep     #$20
        .a8
        lda     [SSRC],y        ; the texel
        tay
        lda     [SCMAP],y       ; lit
        sta     a:off,x         ; a: absolute through DBR, never the direct page
        .if     w = 2
        sta     a:off+1,x
        .endif
        rep     #$21            ; 16 bits, carry clear
        .a16
.endmacro

; SLOOP w: the blocks, entered at the pixel the first block starts from; then r4 and r5 back, and out.
.macro  SLOOP   w
        .local  blk, tbl
        phb
        lda     pix
        clc
        adc     #15
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        pha                     ; the blocks, at 1,s
        lda     pix
        eor     #$FFFF
        inc     a
        and     #15
        sta     skip            ; the first block's pixels left out
        asl     a
        tax
        lda     f:tbl,x
        pha                     ; its entry, for RTS
        lda     #16
        sec
        sbc     skip
        .if     w = 2
        asl     a
        .endif
        clc
        adc     dest
        tay                     ; X to be: dest's offset + (16 - skip) * w
        lda     dest+2
        dec     a               ; DBR: dest's bank less one (above)
        sep     #$20
        .a8
        pha
        plb
        rep     #$21
        .a16
        tyx
        rts                     ; into the block, carry clear
blk:
        .repeat 16, i
        .ident(.sprintf("sp%d_%d", w, i)):
        SPIX    $10000 - 16 * w + i * w, w
        .endrepeat
        txa
        adc     #16 * w
        tax
        lda     1,s
        dec     a
        sta     1,s
        jne     blk
        pla
        plb
        pla
        sta     r5+2
        pla
        sta     r5
        pla
        sta     r4+2
        pla
        sta     r4
        rtl
tbl:
        .repeat 16, i
        .word   .ident(.sprintf("sp%d_%d", w, i)) - 1
        .endrepeat
.endmacro

_R_DrawSpan:
        SCHECK  _R_DrawSpanC
        SSETUP  1
        SLOOP   1

_R_DrawSpanLow:
        SCHECK  _R_DrawSpanLowC
        SSETUP  2
        SLOOP   2
