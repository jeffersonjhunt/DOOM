; The thinkers' walk, P_RunThinkers, and P_MobjThinker's common case, in 65816 assembly, to oocc's LARGE convention
; (oocc spec/abi-65816.md, sections 1-6 and 9). P3b (#73). Each does what id's C does (doom/p_tick.c, doom/p_mobj.c):
; -oothinkcheck checks the walk against id's step by step (P_ThinkStep) and runs every mobj both ways
; (P_MobjThinkerCheck), stopping DOOM on the first difference.
;
;   void P_RunThinkers(void);
;   void P_MobjThinker(mobj_t *mobj);              mobj in A (low) and X (bank): what a thinker's function is called as
;   boolean P_MobjThinkerFast(mobj_t *mobj);       the common case alone: 1 taken, 0 left to id's C untouched
;
; The walk is id's: from thinkercap.next to thinkercap, a thinker whose function is -1 is taken out of the list and
; freed, one with a function is called, and the next is read from the thinker after its call (or its free: Z_Free
; leaves the block's bytes, as id's C relies on). A mobj's function, P_MobjThinker, is called directly: its common
; case here, with no call, and the rest by id's C, P_MobjThinkerC. Any other thinker's function is called as oocc
; calls through a pointer (its __callr0: the target pushed, less one, and an RTL to it).
;
; P_MobjThinker's common case, which takes most mobjs every tic: no momentum and not a lost soul's flight
; (P_XYMovement not called), on its floor and not moving up or down (P_ZMovement not called), and then either a
; state that goes on this tic, its tics not -1 and not 1 (tics less one, and no new state), or one that never ends,
; -1, where id's C goes on only to count a nightmare respawn, for a monster with respawnmonsters on. Anything else,
; the assembly having changed nothing, is id's C from its start: so the slow cases are id's, exactly. The offsets
; read here are checked by p_mobj.c's OO_AT typedefs when it compiles.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _P_RunThinkers, _P_MobjThinker, _P_MobjThinkerFast
        .import _thinkercap, _respawnmonsters, _oothink
        .import _P_MobjThinkerC, _P_MobjThinkerCheck, _P_ThinkInit, _P_ThinkStart, _P_ThinkStep, _Z_Free

        .include "oocc816.inc"
        .forceimport __oocc_model_large
        .macpack longbranch

TH      = r4                    ; the walk's thinker: a far pointer (callee-saved, so kept across the calls)

T_NEXT  = 4                     ; thinker_t: prev at 0, next at 4, function at 8
T_FUNC  = 8
M_Z     = $14                   ; mobj_t
M_FLOORZ = $35
M_MOMX  = $45
M_MOMY  = $49
M_MOMZ  = $4D
M_TICS  = $5A
M_FLAGSH = $62                  ; flags' high word
MF_SKULLFLYH  = $0100           ; MF_SKULLFLY, $1000000, in the high word
MF_COUNTKILLH = $0040           ; MF_COUNTKILL, $400000

        .segment "CODE"

; fast: the common case of the mobj at [r0]: C set if taken (its tics changed, nothing else), C clear if left to id's
; C, nothing changed. Changes A and Y.
fast:   ldy     #M_MOMX         ; momx, momy, MF_SKULLFLY: P_XYMovement
        lda     [r0],y
        ldy     #M_MOMX+2
        ora     [r0],y
        bne     no
        ldy     #M_MOMY
        lda     [r0],y
        ldy     #M_MOMY+2
        ora     [r0],y
        bne     no
        ldy     #M_FLAGSH
        lda     [r0],y
        and     #MF_SKULLFLYH
        bne     no
        ldy     #M_Z            ; z != floorz, momz: P_ZMovement
        lda     [r0],y
        ldy     #M_FLOORZ
        cmp     [r0],y
        bne     no
        ldy     #M_Z+2
        lda     [r0],y
        ldy     #M_FLOORZ+2
        cmp     [r0],y
        bne     no
        ldy     #M_MOMZ
        lda     [r0],y
        ldy     #M_MOMZ+2
        ora     [r0],y
        bne     no
        ldy     #M_TICS
        lda     [r0],y
        cmp     #$FFFF
        beq     still
        cmp     #1              ; its last tic: a new state, id's C
        beq     no
        dec     a
        sta     [r0],y
        sec
        rts
still:  ldy     #M_FLAGSH       ; -1: nothing more but a monster's nightmare respawn
        lda     [r0],y
        and     #MF_COUNTKILLH
        beq     yes
        lda     _respawnmonsters
        and     #$00FF
        bne     no
yes:    sec
        rts
no:     clc
        rts

; boolean P_MobjThinkerFast (mobj_t *mobj): the common case alone, for -oothinkcheck
_P_MobjThinkerFast:
        sta     r0
        stx     r0+2
        jsr     fast
        lda     #0
        rol     a
        rtl

; void P_MobjThinker (mobj_t *mobj): a mobj's thinker
_P_MobjThinker:
        sta     r0
        stx     r0+2
        jsr     fast
        bcc     mslow
        rtl
mslow:  lda     r0
        ldx     r0+2
        jml     _P_MobjThinkerC

; void P_RunThinkers (void): the walk
_P_RunThinkers:
        pei     (TH)
        pei     (TH+2)
        lda     _oothink        ; -oothinkcheck read once
        bpl     opts
        jsl     _P_ThinkInit
opts:   lda     _oothink
        beq     start
        jsl     _P_ThinkStart
start:  lda     _thinkercap+T_NEXT
        sta     TH
        lda     _thinkercap+T_NEXT+2
        sta     TH+2
loop:   lda     _oothink
        beq     head
        lda     TH
        ldx     TH+2
        jsl     _P_ThinkStep
head:   lda     TH              ; back at thinkercap: the end
        cmp     #.loword(_thinkercap)
        bne     body
        lda     TH+2
        cmp     #.bankbyte(_thinkercap)
        jeq     done
body:   ldy     #T_FUNC         ; the function, in r0
        lda     [TH],y
        sta     r0
        ldy     #T_FUNC+2
        lda     [TH],y
        sta     r0+2
        cmp     #$FFFF          ; -1: to be removed
        bne     live
        lda     r0
        cmp     #$FFFF
        beq     remove
live:   lda     r0+2            ; a mobj's
        cmp     #.bankbyte(_P_MobjThinker)
        bne     other
        lda     r0
        cmp     #.loword(_P_MobjThinker)
        bne     other
        lda     _oothink
        bne     mcheck
        lda     TH
        sta     r0
        lda     TH+2
        sta     r0+2
        jsr     fast
        bcs     next
        lda     TH
        ldx     TH+2
        jsl     _P_MobjThinkerC
        bra     next
mcheck: lda     TH
        ldx     TH+2
        jsl     _P_MobjThinkerCheck
        bra     next
other:  lda     r0              ; none (0): not called
        ora     r0+2
        beq     next
        phk                     ; the return, as JSL pushes it: the bank, then the address less one
        per     next-1
        sep     #$20            ; the target less one, as __callr0 pushes it, for the RTL below
        .a8
        lda     r0+2
        pha
        rep     #$20
        .a16
        lda     r0
        dec     a
        pha
        lda     TH
        ldx     TH+2
        rtl
remove: lda     [TH]            ; prev in r1, next in r0
        sta     r1
        ldy     #2
        lda     [TH],y
        sta     r1+2
        ldy     #T_NEXT
        lda     [TH],y
        sta     r0
        ldy     #T_NEXT+2
        lda     [TH],y
        sta     r0+2
        lda     r1              ; next->prev = prev
        sta     [r0]
        lda     r1+2
        ldy     #2
        sta     [r0],y
        lda     r0              ; prev->next = next
        ldy     #T_NEXT
        sta     [r1],y
        lda     r0+2
        ldy     #T_NEXT+2
        sta     [r1],y
        lda     TH
        ldx     TH+2
        jsl     _Z_Free
next:   ldy     #T_NEXT         ; currentthinker = currentthinker->next
        lda     [TH],y
        tax
        ldy     #T_NEXT+2
        lda     [TH],y
        sta     TH+2
        stx     TH
        jmp     loop
done:   pla
        sta     TH+2
        pla
        sta     TH
        rtl
