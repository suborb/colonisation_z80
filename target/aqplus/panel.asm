; For target/aqplus/panel.c.  In the page that is always at $8000, with the map it reads.
        SECTION BANK_5
        EXTERN  _terrain_map
        EXTERN  _seen_bits
        EXTERN  _quiet
        EXTERN  _panel_on
        EXTERN  _panel_lost
        EXTERN  panel_new
        EXTERN  any_new
        EXTERN  map_at
        EXTERN  at_left
        EXTERN  text_lo                 ; and the last, after it
        INCLUDE "build/aqplus/gen/pages.inc"
        defc    LETTERS = $F800         ; (plat_aqplus.asm)
        defc    TEXT = $F000
        defc    SHOW = $7B
        defc    MAIN2 = 58
        defc    P_VCTRL = $E0
        defc    P_BANK3 = $F3
        defc    P_SPRITE = $E4

; void plat_panel(uint8_t on)
        PUBLIC  _plat_panel
_plat_panel:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      a,l
        ld      hl,_panel_on
        cp      (hl)
        ret     z
        ld      (hl),a
        or      a
        ld      a,0
        jr      nz,pa_left
        ld      a,32
pa_left:
        ld      (at_left),a             ; pixels
        rrca
        rrca
        add     a,128                   ; (row 1)
        ld      (map_at),a
        ld      a,1
        ld      (panel_new),a
        ld      (_panel_lost),a
        ld      (any_new),a
; no letters at all
        in      a,(P_BANK3)
        push    af
        ld      a,TUNE_PAGE
        out     (P_BANK3),a
        ld      hl,LETTERS
        ld      de,LETTERS + 1
        ld      (hl),' '
        ld      bc,1999
        ldir
        pop     af
        out     (P_BANK3),a
        ld      hl,24 * 256
        ld      (text_lo),hl
        ret

; the frame of the view on the little map, sprites 6 to 9: one corner, turned.  b: the attributes, 0 when there is no panel
view_frame:
        ld      a,(_panel_on)
        or      a
        jr      z,vf_none
        ld      a,$FF
vf_none:
        ld      b,a
        ld      de,(view_at)
        ld      c,6
        ld      hl,vf_corners
vf_one: ld      a,c
        out     (P_SPRITE),a
        ld      a,(hl)
        inc     hl
        add     a,e
        out     (P_SPRITE + 1),a
        ld      a,1                     ; (it is right of 256)
        out     (P_SPRITE + 2),a
        ld      a,(hl)
        inc     hl
        add     a,d
        out     (P_SPRITE + 3),a
        ld      a,CORNER & $FF
        out     (P_SPRITE + 4),a
        ld      a,(hl)
        inc     hl
        and     b
        out     (P_SPRITE + 5),a
        inc     c
        ld      a,c
        cp      10
        jr      nz,vf_one
        ret
        defc    CORNER = 510
vf_corners:     defb    0, 0, $81, 8, 0, $83, 0, 3, $85, 8, 3, $87

; void plat_panel_view(uint8_t x, uint8_t y) __smallc: the view begins at that square
        PUBLIC  _plat_panel_view
_plat_panel_view:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        add     a,8
        ld      d,a
        inc     hl
        inc     hl
        ld      a,(hl)
        add     a,3
        ld      e,a
        ld      (view_at),de
        xor     a                       ; (it is seen with the map)
        ld      (text_lo),a
        ret
view_at:        defw    0

; void world_line(uint8_t *to, uint16_t at): the 58 squares of the map from `at` on (which is a multiple of 8, or follows the last call), a pixel each
        PUBLIC  _world_start
_world_start:                           ; hl = at
        push    hl
        ld      de,_terrain_map
        add     hl,de
        ld      (wl_ground),hl
        pop     hl
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        ld      de,_seen_bits
        add     hl,de
        ld      (wl_seen),hl
        ld      a,1
        ld      (wl_left),a
        ret
        PUBLIC  _world_line
_world_line:                            ; hl = to
        ex      de,hl
        ld      hl,(wl_seen)
        ld      a,(wl_left)
        ld      b,a
        ld      a,(wl_bits)
        ld      c,a
        exx
        ld      b,58
wl_square:
        exx
        djnz    wl_same
        ld      c,(hl)
        inc     hl
        ld      b,8
wl_same:
        rrc     c
        exx
        ld      a,1                     ; black: not seen
        jr      nc,wl_put
        ld      hl,(wl_ground)
        ld      a,(hl)
        ld      e,a
        and     $E0
        cp      5 << 5
        ld      a,24                    ; mountains
        jr      z,wl_put
        ld      a,e
        and     $A0
        cp      1 << 5
        ld      a,23                    ; hills
        jr      z,wl_put
        ld      a,e
        and     31
        ld      e,a
        ld      d,0
        ld      hl,wl_colour
        add     hl,de
        ld      a,(hl)
wl_put: exx
        ld      (de),a
        inc     de
        exx
        ld      hl,(wl_ground)
        inc     hl
        ld      (wl_ground),hl
        djnz    wl_square
        exx
        ld      (wl_seen),hl
        ld      a,b
        ld      (wl_left),a
        ld      a,c
        ld      (wl_bits),a
        ret
wl_colour:      defb    22, 20, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 2, 11, 11, 11, 11, 11, 11, 11
wl_ground:      defw    0
wl_seen:        defw    0
wl_left:        defb    0
wl_bits:        defb    0

; uint8_t plat_hidden(uint8_t *anew): sets the bytes of the squares of the map that something else was drawn over: 11 rows of 16, 20 bytes apart.  1 if there are any
        PUBLIC  _plat_hidden
        EXTERN  square_new
_plat_hidden:
        ld      de,square_new
        ex      de,hl                   ; de = to
        xor     a
        ld      (hi_any),a
        ld      c,11
hi_row: ld      b,16
hi_square:
        push    bc
        push    hl
        ld      a,(hl)
        inc     hl
        or      (hl)
        ld      bc,31
        add     hl,bc
        or      (hl)
        inc     hl
        or      (hl)
        pop     hl
        pop     bc
        rlca
        jr      nc,hi_not
        ld      a,1
        ld      (de),a
        ld      (hi_any),a
hi_not: inc     hl
        inc     hl
        inc     de
        djnz    hi_square
        push    bc
        ld      bc,32
        add     hl,bc
        ex      de,hl
        ld      bc,4
        add     hl,bc
        ex      de,hl
        pop     bc
        dec     c
        jr      nz,hi_row
        ld      a,(hi_any)
        ld      l,a
        ld      h,0
        ret
hi_any:         defb    0

; void plat_unwrite(uint8_t x, uint8_t row, uint8_t w) __smallc: the letters of a row that are in w pixels from x on go
        PUBLIC  _plat_unwrite
        EXTERN  text_blank
        EXTERN  _quiet
        EXTERN  r_x
        EXTERN  r_y
        EXTERN  r_w
        EXTERN  r_h
_plat_unwrite:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        ld      (r_w),a
        inc     hl
        inc     hl
        ld      a,(hl)
        add     a,a
        add     a,a
        add     a,a
        ld      (r_y),a
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (r_x),a
        ld      a,8
        ld      (r_h),a
        jp      text_blank

; ---- the text (plat_aqplus.asm)
; letter b in colour c (in the high four bits) at hl.  Keeps all but a
        PUBLIC  text_put
text_put:
        ld      (hl),b
        push    hl
        push    bc
        call    ink_of
        pop     bc
        ld      a,(hl)
        jr      c,tp_right
        and     $0F
        or      c
        jr      tp_ink
tp_right:
        rrca                            ; (with c at the bottom, and back)
        rrca
        rrca
        rrca
        and     $0F
        or      c
        rrca
        rrca
        rrca
        rrca
tp_ink: ld      (hl),a
        pop     hl
        ret
ink_of:                                 ; hl = where the colour of the letter at hl is, two to a byte; carry: the low half.  Uses bc
        ld      a,h
        and     7
        ld      h,a
        ld      bc,text_colours
        srl     h
        rr      l
        jr      c,io_right
        add     hl,bc
        ret
io_right:
        add     hl,bc
        scf
        ret

; bc letters from hl go to de (an even column, both)
        PUBLIC  text_moves
text_moves:
        in      a,(P_BANK3)
        push    af
        ld      a,TUNE_PAGE
        out     (P_BANK3),a
        push    bc
        push    de
        push    hl
        call    pl_move
        pop     hl
        call    ink_of
        ex      de,hl
        pop     hl
        call    ink_of
        ex      de,hl
        pop     bc
        srl     c                       ; (64 at most)
        call    pl_move
        pop     af
        out     (P_BANK3),a
        ret
pl_move:                                ; to the right (de after hl): the last first
        push    hl
        or      a
        sbc     hl,de
        pop     hl
        jr      c,pl_down
        ldir
        ret
pl_down:
        dec     bc
        add     hl,bc
        ex      de,hl
        add     hl,bc
        ex      de,hl
        inc     bc
        lddr
        ret

; what has changed is seen from now on.  Changes neither slot
        PUBLIC  text_show
text_show:
        ld      hl,(text_lo)
        ld      a,l
        inc     a
        ret     z
        ld      a,h
        sub     l
        inc     a
        ld      b,a                     ; rows
        ld      a,l
        ld      hl,255
        ld      (text_lo),hl
        ld      l,a
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,hl
        add     hl,de                   ; 80 * the first
        in      a,(P_BANK3)
        push    af
tx_row: push    bc
        push    hl
        ld      a,TUNE_PAGE
        out     (P_BANK3),a
        ld      de,LETTERS
        add     hl,de
        ld      de,text_row
        ld      bc,80
        ldir
        ld      a,$40 | MAIN2 + 1
        out     (P_BANK3),a
        pop     de
        push    de
        ld      a,d
        or      TEXT / 256
        ld      d,a
        ld      hl,text_row
        ld      c,80
        ldir
        pop     hl
        push    hl
        ld      a,h
        or      TEXT / 256
        ld      d,a
        ld      e,l
        call    ink_of
        ld      a,SHOW | $80
        out     (P_VCTRL),a
        ld      b,40
tx_ink: ld      a,(hl)
        and     $F0
        ld      (de),a
        inc     de
        ld      a,(hl)
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        ld      (de),a
        inc     de
        inc     hl
        djnz    tx_ink
        ld      a,SHOW
        out     (P_VCTRL),a
        pop     hl
        ld      de,80
        add     hl,de
        pop     bc
        djnz    tx_row
        pop     af
        out     (P_BANK3),a
        call    view_frame
        jp      cut
text_row:       defs    80
text_colours:   defs    1000

; ---- the text is always over the sprites, and so over the pointer, and what is dragged.  So the letters under it are shown without what the arrow or that covers: they are characters of their own, from 128 on, made as the pointer moves
        EXTERN  chars
        defc    CHARS_PAGE = 21
        defc    DRAGGED = 2             ; (plat.h)
; the arrow is at hl, d of the screen now; or (e = DRAGGED) what is dragged; or (e = 0) the arrow is not to be seen
        PUBLIC  cut_move
cut_move:
        ld      a,(cut_on)
        sub     DRAGGED
        or      e
        ret     z                       ; (the arrow is hidden because something is dragged)
        ld      bc,(cut_x)
        ld      a,(cut_on)
        cp      e
        jr      nz,cu_moved
        ld      a,(cut_y)
        cp      d
        jr      nz,cu_moved
        ld      a,l
        cp      c
        jr      nz,cu_moved
        ld      a,h
        cp      b
        ret     z
cu_moved:
        push    hl
        push    de
        xor     a                       ; the letters that were under it
        call    cut_cells
        pop     de
        pop     hl
        ld      (cut_x),hl
        ld      a,d
        ld      (cut_y),a
        ld      a,e
        ld      (cut_on),a
cut:    ld      a,(cut_on)
        or      a
        ret     z
        ld      hl,arrow_bits
        cp      DRAGGED
        jr      nz,cu_arrow
        ld      hl,_drag_bits
cu_arrow:
        ld      (cu_shape + 1),hl
        ld      a,(cut_set)             ; (not those that are on the screen)
        xor     16
        ld      (cut_set),a
; the letters where it is: cut, as the characters from a on; or (0) as they are.  Changes neither slot
cut_cells:
        ld      (cut_next),a
        in      a,(P_BANK3)
        push    af
        ld      hl,(cut_x)
        ld      a,l
        and     3
        neg
        add     a,4
        ld      (cut_shift),a
        srl     h
        rr      l
        srl     l
        ld      a,80                    ; (not past the right edge)
        sub     l
        cp      5
        jr      c,cu_edge
        ld      a,5
cu_edge:
        ld      (cut_wide),a
        ld      a,(cut_y)
        ld      c,a
        and     7
        neg
        ld      (cut_line),a
        ld      a,c
        and     $F8                     ; 80 * the row
        ld      e,a
        ld      d,h
        ex      de,hl
        add     hl,hl
        ld      b,h
        ld      c,l
        add     hl,hl
        add     hl,hl
        add     hl,bc
        add     hl,de
cu_row: push    hl
        ld      a,(cut_wide)
        ld      b,a
        ld      a,(cut_shift)
        push    af
cu_cell:
        push    bc
        push    hl
        ld      de,LETTERS
        add     hl,de
        jr      c,cu_off                ; (below the screen)
        ld      a,TUNE_PAGE
        out     (P_BANK3),a
        ld      c,(hl)
        ld      a,(cut_next)
        or      a
        jr      z,cu_put
        ld      a,c
        cp      ' ' + 1
        jr      c,cu_put
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,chars
        add     hl,de
        ex      de,hl                   ; its eight lines
        ld      a,CHARS_PAGE
        out     (P_BANK3),a
        ld      hl,cut_next
        ld      a,(hl)
        inc     (hl)
        push    af
        ld      l,a
        ld      h,$18
        add     hl,hl
        add     hl,hl
        add     hl,hl                   ; $C000 + 8 * the character
        ld      a,(cut_line)
        ld      c,a
        ld      b,8
cu_line:
        push    bc
        push    hl
        ld      a,c
        ld      c,0
        cp      16
        jr      nc,cu_none
        add     a,a
cu_shape:
        ld      hl,arrow_bits
        add     a,l
        ld      l,a
        jr      nc,cu_same
        inc     h
cu_same:
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        ld      a,(cut_shift)
        ld      b,a
        xor     a
cu_shift:
        add     hl,hl
        adc     a,a
        djnz    cu_shift
        rrca                            ; the four pixels over the letter
        rrca
        rrca
        rrca
        ld      h,a
        ld      b,4
cu_pixel:                               ; (one of them is two of a letter)
        add     hl,hl
        sbc     a,a
        add     a,a
        rl      c
        add     a,a
        rl      c
        djnz    cu_pixel
cu_none:
        ld      a,(de)
        inc     de
        or      c
        xor     c
        pop     hl
        ld      (hl),a
        inc     hl
        pop     bc
        inc     c
        djnz    cu_line
        pop     bc
        ld      c,b
cu_put: ld      a,$40 | MAIN2 + 1
        out     (P_BANK3),a
        pop     hl
        push    hl
        ld      a,h
        or      TEXT / 256
        ld      h,a
        ld      (hl),c
cu_off: ld      hl,cut_shift
        ld      a,(hl)
        add     a,4
        ld      (hl),a
        pop     hl
        inc     hl
        pop     bc
        dec     b
        jp      nz,cu_cell
        pop     af
        ld      (cut_shift),a
        pop     hl
        ld      de,80
        add     hl,de
        ld      a,(cut_line)
        add     a,8
        ld      (cut_line),a
        dec     a                       ; (-7 to 0 at first; until 16 or more)
        cp      15
        jp      c,cu_row
        pop     af
        out     (P_BANK3),a
        ret
arrow_bits:     defw    $8000, $C000, $E000, $F000, $F800, $FC00, $FE00, $FF00, $FF00, $F800, $DC00, $9C00, $0E00, $0E00, $0400, $0000
        PUBLIC  _drag_bits
_drag_bits:     defs    32              ; (drag.c)
cut_x:          defw    0
cut_y:          defb    0
cut_on:         defb    0
cut_set:        defb    128
cut_next:       defb    0
cut_shift:      defb    0
cut_line:       defb    0
cut_wide:       defb    0
