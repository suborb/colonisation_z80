;Map routines for colonization..sigh!
;2/8/98
;ATM just the inner loop routine..

                MODULE  drawmap

                INCLUDE "colon_defs.def"

                XDEF    drw_block
                XDEF    drw_over_blk

                

;Decided what to plot to screen
;Entry: ix= addy of map square

.dopiece
        ld      a,(ix+1)
        and     7
        jr      z,do_normal
        dec     a
        jr      z,do_treasure
        dec     a
        jr      z,do_special
        dec     a
        jr      z,do_indcol
        dec     a
        jr      z,do_eurocol

.do_normal
        ld      a,(ix+0)
.do_normal1
        bit     7,(ix+1)
        jr      nz,do_normal2
.do_undesc
        ld      a,spr_undisc    ;EXTERN dec
.do_normal2
        ld      hl,(mappos)
        jp      drw_block

.do_treasure
        ld      a,spr_treasure  ;EXTERN
        jr      do_normal1

.do_special
        call    do_normal
        bit     7,(ix+1)
        ret     z
        ld      a,(ix)
        and     @11111000
        rra
        rra
        rra
        ld      l,a
        ld      h,0
        add     hl,hl
        ld      de,spec_spr_tab         ;DEFINE
        add     hl,de
        ld      a,(hl)
        ld      hl,(mappos)
        jp      drw_over_blk

;Building sprites
;0-15 = indian colony types...
;16 = town
;17 = stockade
;18 = fort
;19 = fortress


;Draw an indian colony..
;Should ideally take account of capital status

.do_indcol
        ld      a,(ix+2)
        rrca
        rrca
        rrca
        rrca
        and     @00001111
.do_indcol1
        bit     7,(ix+1)
        jr      z,do_undesc
        ld      hl,(mappos)
        jp      drw_col_spr

;Should take account of nation and what we know about the colony..
;(no space ATM)
.do_eurocol
        ld      a,(ix+2)
        call    find_eurocol    ;exits with colony in iy
        ld      a,(iy+col_flags)
        rrca
        rrca
        rrca
        rrca
        and     @00000011       ;Get last known status
        add     16              ;Get to eurocolony sprites
        jr      do_indcol1


;This contains sprites and the effect type (16*2)
;Must define!

.spec_spr_tab
        defs    32


