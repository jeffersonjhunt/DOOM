; A block's lines, P_BlockLinesIterator, and a move's test, P_CheckPosition, in 65816 assembly, to oocc's LARGE
; convention (oocc spec/abi-65816.md, sections 1-6 and 9). P3b (#73). Each does what id's C does (doom/p_maputl.c's
; P_BlockLinesIteratorC, doom/p_map.c's P_CheckPositionC, the references). Their proof is the demos' tests: a
; fault planted in either desyncs them (#73).
;
;   boolean P_BlockLinesIterator(int x, int y, boolean (*func)(line_t*));   x in A, y at 4,s, func at 6,s
;   boolean P_CheckPosition(mobj_t *thing, fixed_t x, fixed_t y);          thing in A (low) and X (bank), x at 4,s,
;                                                                          y at 8,s
;
; The iterator is id's: a block outside the map is done; else its list in the blockmap, each line not yet seen this
; validcount marked and given to func, which can end the walk. The block's place is y*bmapwidth + x as an int, and its
; list an offset from blockmaplump, as oocc's C has them, in the blockmap's bank (a lump: one object, so one bank).
; A line's number makes its address as r_state.h's LINE does, lines + (n << LINELOG), a 32-bit sum: the lines are
; whole banks (I_AllocBig) and a line never crosses one. func is called as oocc calls through a pointer (its __callr0:
; the target pushed, less one, and an RTL to it).
;
; P_CheckPosition is id's, step for step: the globals it sets, the subsector's floor and ceiling, validcount, and the
; two walks over the blocks, things by C (P_BlockThingsIterator, PIT_CheckThing) and lines by the iterator here with
; id's PIT_CheckLine. A block's number is a fixed_t's >> MAPBLOCKSHIFT (23) as an int: its high word >> 7, an arithmetic
; shift, where oocc's C shifts the 32 bits one at a time. The offsets read here are checked by p_map.c's OO_AT typedefs.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _P_BlockLinesIterator, _P_CheckPosition
        .import _bmapwidth, _bmapheight, _blockmap, _blockmaplump, _lines, _validcount
        .import _tmthing, _tmflags, _tmx, _tmy, _tmbbox, _tmfloorz, _tmceilingz, _tmdropoffz, _ceilingline
        .import _numspechit, _bmaporgx, _bmaporgy
        .import _R_PointInSubsector, _P_BlockThingsIterator, _PIT_CheckThing, _PIT_CheckLine

        .include "oocc816.inc"
        .forceimport __oocc_model_large
        .macpack longbranch

LP      = r4                    ; the iterator's list: a far pointer (callee-saved: kept across func)
FN      = r5                    ; and func

L_VALID = $33                   ; line_t's validcount (int32_t)
LINELOG = 6                     ; r_state.h: a line is 64 bytes, padded

M_RADIUS = $3D                  ; mobj_t
M_FLAGS = $60
MF_NOCLIP = $1000

BOXTOP    = 0                   ; tmbbox's, as fixed_t
BOXBOTTOM = 4
BOXLEFT   = 8
BOXRIGHT  = 12

MAXRADIUSH = $0020              ; MAXRADIUS, 32*FRACUNIT: its high word

        .segment "CODE"

; boolean P_BlockLinesIterator (int x, int y, boolean (*func)(line_t*))
_P_BlockLinesIterator:
        pei     (LP)
        pei     (LP+2)
        pei     (FN)
        pei     (FN+2)          ; 8 bytes: y at 12,s, func at 14,s
        cmp     _bmapwidth      ; x < 0 or x >= bmapwidth: as unsigned, bmapwidth being 1 to 32767
        jcs     true
        tax                     ; x, kept
        lda     12,s
        cmp     _bmapheight
        jcs     true
        sta     r0              ; offset = y*bmapwidth + x: an int's product, its low 16 bits
        lda     _bmapwidth
        sta     r1
        txa
mul:    lsr     r0
        bcc     mul1
        clc
        adc     r1
mul1:   asl     r1
        ldy     r0
        bne     mul
        asl     a               ; offset = *(blockmap+offset): a short's, in the blockmap's bank
        clc
        adc     _blockmap
        sta     r0
        lda     _blockmap+2
        sta     r0+2
        lda     [r0]
        asl     a               ; list = blockmaplump + offset
        clc
        adc     _blockmaplump
        sta     LP
        lda     _blockmaplump+2
        sta     LP+2
        lda     14,s
        sta     FN
        lda     16,s
        sta     FN+2
loop:   lda     [LP]            ; *list != -1
        cmp     #$FFFF
        beq     true
        tay                     ; ld = LINE(*list): lines + (n << 6), 32 bits, n a line's number (0 to 32767)
        xba                     ; the high word: n >> 10
        and     #$00FF
        lsr     a
        lsr     a
        sta     r0+2
        tya
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     _lines
        sta     r0
        lda     r0+2
        adc     _lines+2
        sta     r0+2
        ldy     #L_VALID        ; ld->validcount == validcount: already checked
        lda     [r0],y
        cmp     _validcount
        bne     mark
        ldy     #L_VALID+2
        lda     [r0],y
        cmp     _validcount+2
        beq     next
mark:   lda     _validcount     ; ld->validcount = validcount
        ldy     #L_VALID
        sta     [r0],y
        lda     _validcount+2
        ldy     #L_VALID+2
        sta     [r0],y
        phk                     ; func (ld): the return, as JSL pushes it, then the target less one, for an RTL
        per     back-1
        sep     #$20
        .a8
        lda     FN+2
        pha
        rep     #$20
        .a16
        lda     FN
        dec     a
        pha
        lda     r0
        ldx     r0+2
        rtl
back:   cmp     #0
        beq     false
next:   lda     LP              ; list++, in its bank
        inc     a
        inc     a
        sta     LP
        jmp     loop
true:   lda     #1
        bra     out
false:  lda     #0
out:    tay
        pla
        sta     FN+2
        pla
        sta     FN
        pla
        sta     LP+2
        pla
        sta     LP
        tya
        rtl

; P_CheckPosition's
BX      = r4                    ; the block, x and y
BY      = r4+2
XH      = r5                    ; the last block's x and y
YH      = r5+2
YL      = r6                    ; the first block's y
                                ; (r6+2 and r7: kept, not used)
TP      = 20                    ; with r4-r7 pushed: x at 20,s, y at 24,s
TY      = 24

; the block of a fixed_t in A (low) and X (high) less org (a global, 32 bits), less the high word D: an int,
; v >> 23, of the 32-bit difference. A becomes it; changes X and Y.
.macro  BLOCK   org, d
        sec
        sbc     org
        txa
        sbc     org+2
        .if     d <> 0
        sec
        sbc     #d
        .endif
        cmp     #$8000          ; >> 7, arithmetic
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
.endmacro

; the same, plus the high word D
.macro  BLOCKP  org, d
        sec
        sbc     org
        txa
        sbc     org+2
        clc
        adc     #d
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
        cmp     #$8000
        ror     a
.endmacro

; boolean P_CheckPosition (mobj_t *thing, fixed_t x, fixed_t y)
_P_CheckPosition:
        sta     _tmthing        ; tmthing = thing
        stx     _tmthing+2
        sta     r0
        stx     r0+2
        pei     (r4)
        pei     (r4+2)
        pei     (r5)
        pei     (r5+2)
        pei     (r6)
        pei     (r6+2)
        pei     (r7)
        pei     (r7+2)
        ldy     #M_FLAGS        ; tmflags = thing->flags
        lda     [r0],y
        sta     _tmflags
        ldy     #M_FLAGS+2
        lda     [r0],y
        sta     _tmflags+2
        lda     TP,s            ; tmx = x
        sta     _tmx
        lda     TP+2,s
        sta     _tmx+2
        lda     TY,s            ; tmy = y
        sta     _tmy
        lda     TY+2,s
        sta     _tmy+2
        ldy     #M_RADIUS       ; the radius in r1
        lda     [r0],y
        sta     r1
        ldy     #M_RADIUS+2
        lda     [r0],y
        sta     r1+2
        lda     _tmy            ; tmbbox[BOXTOP] = y + radius
        clc
        adc     r1
        sta     _tmbbox+BOXTOP
        lda     _tmy+2
        adc     r1+2
        sta     _tmbbox+BOXTOP+2
        lda     _tmy            ; tmbbox[BOXBOTTOM] = y - radius
        sec
        sbc     r1
        sta     _tmbbox+BOXBOTTOM
        lda     _tmy+2
        sbc     r1+2
        sta     _tmbbox+BOXBOTTOM+2
        lda     _tmx            ; tmbbox[BOXRIGHT] = x + radius
        clc
        adc     r1
        sta     _tmbbox+BOXRIGHT
        lda     _tmx+2
        adc     r1+2
        sta     _tmbbox+BOXRIGHT+2
        lda     _tmx            ; tmbbox[BOXLEFT] = x - radius
        sec
        sbc     r1
        sta     _tmbbox+BOXLEFT
        lda     _tmx+2
        sbc     r1+2
        sta     _tmbbox+BOXLEFT+2
        lda     _tmy+2          ; newsubsec = R_PointInSubsector (x, y)
        pha
        lda     _tmy
        pha
        lda     _tmx
        ldx     _tmx+2
        jsl     _R_PointInSubsector
        ply
        ply
        sta     r0              ; its sector
        stx     r0+2
        lda     [r0]
        tax
        ldy     #2
        lda     [r0],y
        sta     r0+2
        stx     r0
        stz     _ceilingline    ; ceilingline = NULL
        stz     _ceilingline+2
        lda     [r0]            ; tmfloorz = tmdropoffz = sector->floorheight
        sta     _tmfloorz
        sta     _tmdropoffz
        ldy     #2
        lda     [r0],y
        sta     _tmfloorz+2
        sta     _tmdropoffz+2
        ldy     #4              ; tmceilingz = sector->ceilingheight
        lda     [r0],y
        sta     _tmceilingz
        ldy     #6
        lda     [r0],y
        sta     _tmceilingz+2
        inc     _validcount     ; validcount++
        bne     cp1
        inc     _validcount+2
cp1:    stz     _numspechit     ; numspechit = 0
        lda     _tmflags        ; MF_NOCLIP: done
        and     #MF_NOCLIP
        jne     cptrue

        lda     _tmbbox+BOXLEFT ; the things' blocks: the box, MAXRADIUS more each way
        ldx     _tmbbox+BOXLEFT+2
        BLOCK   _bmaporgx, MAXRADIUSH
        sta     BX
        lda     _tmbbox+BOXRIGHT
        ldx     _tmbbox+BOXRIGHT+2
        BLOCKP  _bmaporgx, MAXRADIUSH
        sta     XH
        lda     _tmbbox+BOXBOTTOM
        ldx     _tmbbox+BOXBOTTOM+2
        BLOCK   _bmaporgy, MAXRADIUSH
        sta     YL
        lda     _tmbbox+BOXTOP
        ldx     _tmbbox+BOXTOP+2
        BLOCKP  _bmaporgy, MAXRADIUSH
        sta     YH
tx:     lda     BX              ; for (bx=xl ; bx<=xh ; bx++)
        sec
        sbc     XH
        beq     tx1
        bvc     tx0
        eor     #$8000
tx0:    bpl     lines
tx1:    lda     YL
        sta     BY
ty:     lda     BY              ; for (by=yl ; by<=yh ; by++)
        sec
        sbc     YH
        beq     ty1
        bvc     ty0
        eor     #$8000
ty0:    bpl     txn
ty1:    pea     .hiword(_PIT_CheckThing)    ; P_BlockThingsIterator (bx, by, PIT_CheckThing)
        pea     .loword(_PIT_CheckThing)
        lda     BY
        pha
        lda     BX
        jsl     _P_BlockThingsIterator
        ply
        ply
        ply
        cmp     #0
        jeq     cpfalse
        inc     BY
        bra     ty
txn:    inc     BX
        bra     tx

lines:  lda     _tmbbox+BOXLEFT ; the lines' blocks: the box
        ldx     _tmbbox+BOXLEFT+2
        BLOCK   _bmaporgx, 0
        sta     BX
        lda     _tmbbox+BOXRIGHT
        ldx     _tmbbox+BOXRIGHT+2
        BLOCK   _bmaporgx, 0
        sta     XH
        lda     _tmbbox+BOXBOTTOM
        ldx     _tmbbox+BOXBOTTOM+2
        BLOCK   _bmaporgy, 0
        sta     YL
        lda     _tmbbox+BOXTOP
        ldx     _tmbbox+BOXTOP+2
        BLOCK   _bmaporgy, 0
        sta     YH
lx:     lda     BX
        sec
        sbc     XH
        beq     lx1
        bvc     lx0
        eor     #$8000
lx0:    bpl     cptrue
lx1:    lda     YL
        sta     BY
ly:     lda     BY
        sec
        sbc     YH
        beq     ly1
        bvc     ly0
        eor     #$8000
ly0:    bpl     lxn
ly1:    pea     .hiword(_PIT_CheckLine)     ; P_BlockLinesIterator (bx, by, PIT_CheckLine)
        pea     .loword(_PIT_CheckLine)
        lda     BY
        pha
        lda     BX
        jsl     _P_BlockLinesIterator
        ply
        ply
        ply
        cmp     #0
        beq     cpfalse
        inc     BY
        bra     ly
lxn:    inc     BX
        bra     lx

cptrue: lda     #1
        bra     cpout
cpfalse:
        lda     #0
cpout:  tay
        pla
        sta     r7+2
        pla
        sta     r7
        pla
        sta     r6+2
        pla
        sta     r6
        pla
        sta     r5+2
        pla
        sta     r5
        pla
        sta     r4+2
        pla
        sta     r4
        tya
        rtl
