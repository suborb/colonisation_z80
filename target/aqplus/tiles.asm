; The picture on the Aquarius+.  The game draws as on the Next: into 256 x 192 bytes, each the Next's colour, but in ordinary memory (pages PICTURE on, 64 lines each).  What is drawn on is noted in squares of
; 8 x 8 pixels; tiles_show, once a frame, makes hardware tiles of 16 colours of those, and squares that are the same share one.  The letters are not in the picture but in the text layer over it.
;
; While something is drawn: the picture in slot 2 ($8000), what is drawn from in slot 3 ($C000).  So nothing here may touch bank 5, or a code bank once the page is changed.
;
; The tiles' tables are in the upper half of page TILES, $A000 in slot 2 (tools/aqplus.py makes the first ones):
        defc    T_EXACT = $A0           ; 256: which palettes (bits) have the colour
        defc    T_ERROR = $A1           ; 4 x 256: by palette, how far off its nearest is
        defc    T_FIRST = $A6           ; 256 low bytes and 256 high: the first tile with this sum, 0 for none
        defc    T_LEFT = $A8            ; 4 x 256: by palette, which of its colours, for the left one of two pixels
        defc    T_RIGHT = $AC           ;                                            ... for the right one: T_LEFT with bit 2
        defc    T_NEXT = $B0            ; by tile, 512 low bytes and 512 high: the next with the same sum
        defc    T_USED = $B4            ; the same: how many squares have it
        defc    T_SUM = $B8             ; 512
        defc    T_SQUARE = $BA          ; by square, 768 low bytes and 768 high: its entry in the video RAM's map: the tile, and the palette in bits 12 and 13; 0 for none yet

        SECTION code_user
        INCLUDE "target/aquarius/def/aqplus.def"
        EXTERN  _quiet
        EXTERN  pen
        EXTERN  find_page
        EXTERN  text_blank
        EXTERN  text_move
        EXTERN  page_was
        EXTERN  read_whole
        PUBLIC  _view_on
        defc    P_BANK2 = $F2
        defc    P_BANK3 = $F3
        defc    MAIN2 = 58
        defc    VIDEO_PAGE = 20
        defc    TRANSPARENT = $E3
        defc    P_VCTRL = $E0
        defc    P_PALETTE = $EA
        defc    SHOW = $7B              ; (plat_aqplus.asm)
        defc    SCRATCH = 95            ; the Next's page where pictures are unpacked
        defc    SHORT = 2               ; in square_new: it shows a tile that is only like its own
        defc    BLACK_TILE = 128        ; round the picture
        defc    BAR_TILE = 129          ; behind the bar
        defc    MAP_AT = $C000 + 128 + 8        ; the picture's first square in the map: row 1, column 4
        INCLUDE "build/aqplus/gen/pages.inc"

; ---- the start: every square of the map black, the bar's row, the free tiles
        PUBLIC  tiles_start
tiles_start:
        in      a,(P_BANK3)
        push    af
        ld      a,VIDEO_PAGE
        out     (P_BANK3),a
        ld      hl,$C000 + BLACK_TILE * 32
        ld      b,32
ts_black:
        ld      (hl),0
        inc     hl
        djnz    ts_black
        ld      b,32
ts_bar: ld      (hl),BAR_PEN * 17
        inc     hl
        djnz    ts_bar
        ld      hl,$C000
        ld      bc,40 * 256 + 25        ; (the rest of each row has tiles in it)
ts_row: push    bc
        push    hl
ts_cell:
        ld      (hl),BLACK_TILE
        inc     hl
        ld      (hl),0
        inc     hl
        djnz    ts_cell
        pop     hl
        ld      de,128
        add     hl,de
        pop     bc
        dec     c
        jr      nz,ts_row
        ld      hl,$C000 + 8
        ld      b,32
ts_top: ld      (hl),BAR_TILE
        inc     hl
        inc     hl
        djnz    ts_top
        pop     af
        out     (P_BANK3),a
        ld      hl,free                 ; which tiles are free: 130 to 503, the last of four in the map's first 25 rows, all of the rows after those
        ld      de,130
        ld      bc,504 - 130
        call    ts_free
        ld      de,100
        ld      bc,28
        call    ts_free
        ld      de,3
ts_gap: ld      bc,1
        call    ts_free
        inc     de
        inc     de
        inc     de
        ld      a,e
        cp      100
        jr      c,ts_gap
        ld      (free_top),hl
        ret
ts_free:                                ; bc tiles from de on
        ld      (hl),e
        inc     hl
        ld      (hl),d
        inc     hl
        inc     de
        dec     bc
        ld      a,b
        or      c
        jr      nz,ts_free
        ret

; ---- what is drawn on
; the rectangle r_x, r_y, r_w (0: 256), r_h: its squares have changed, and the letters that are wholly under it go
cover:
        ld      a,(la_page + 1)
        cp      PICTURE
        ret     nz                      ; (plat_aside)
        call    text_blank
; the squares only
changed:
        ld      a,(r_h)
        or      a
        ret     z
        ld      b,a
        ld      a,(r_y)
        cp      192
        ret     nc
        ld      c,a
        add     a,b
        jr      c,ch_low
        cp      192
        jr      c,ch_in
ch_low: ld      a,192
ch_in:  dec     a
        rrca
        rrca
        rrca
        and     31
        ld      b,a                     ; the last row
        ld      a,c
        rrca
        rrca
        rrca
        and     31
        ld      c,a                     ; the first
        ld      a,b
        sub     c
        inc     a
        ld      b,a                     ; rows
        ld      a,(r_x)
        ld      d,a
        rrca
        rrca
        rrca
        and     31
        ld      e,a                     ; the first column
        ld      a,(r_w)
        dec     a
        add     a,d
        jr      nc,ch_wide
        ld      a,255                   ; (no further than the right edge: what is after the squares is not ours)
ch_wide:
        rrca
        rrca
        rrca
        and     31
        sub     e
        inc     a
        ld      d,a                     ; columns
        ld      a,1
        ld      (any_new),a
        ld      l,c                     ; its row's note
        ld      h,0
        push    de
        ld      de,row_new
        add     hl,de
        pop     de
        push    bc
ch_note:
        ld      (hl),a
        inc     hl
        djnz    ch_note
        pop     bc
        ld      l,c
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      a,l
        or      e
        ld      l,a
        ld      a,d
        ld      de,square_new
        add     hl,de                   ; the first square
        ld      d,a
ch_row: push    bc
        push    hl
        ld      b,d
ch_square:
        ld      (hl),1
        inc     hl
        djnz    ch_square
        pop     hl
        ld      bc,32
        add     hl,bc
        pop     bc
        djnz    ch_row
        ret

; line a, pixel e of the picture: its page into slot 2, de = the address.  Keeps bc and hl
line_at:
        ld      d,a
        rlca
        rlca
        and     3
la_page:
        add     a,PICTURE               ; (plat_aside() writes here)
        out     (P_BANK2),a
        ld      a,d
        and     63
        or      $80
        ld      d,a
        ret

draw_start:
        in      a,(P_BANK3)
        ld      (page_was),a
        ret
draw_end:
        ld      a,(page_was)
        out     (P_BANK3),a
        ld      a,MAIN2
        out     (P_BANK2),a
        ret

; ---- squares of 16 x 16 of the map
_view_on:       defb    0

square:                                 ; (one call deeper, tx, ty, n on the stack) c = n, de = its first pixel; SPARE_ROW is off the screen, where things are unpacked
        xor     a
        ld      (_view_on),a
        call    draw_start
        ld      hl,4
        add     hl,sp
        ld      c,(hl)
        inc     hl
        inc     hl
        ld      a,(hl)                  ; ty
        inc     hl
        inc     hl
        ld      e,(hl)                  ; tx
        cp      12
        jr      nc,sq_spare
        rlca
        rlca
        rlca
        rlca
        ld      (r_y),a
        ld      a,e
        rlca
        rlca
        rlca
        rlca
        ld      (r_x),a
        ld      a,16
        ld      (r_w),a
        ld      (r_h),a
        push    bc
        call    cover
        pop     bc
        ld      a,(r_x)
        ld      e,a
        ld      a,(r_y)
        jr      line_at
sq_spare:
        ld      a,CACHE
        out     (P_BANK2),a
        ld      de,$A000
        ret

atlas_at:                               ; picture c of the atlas: hl, in slot 3
        ld      a,c
        rlca
        rlca
        and     3
        add     a,ATLAS
        out     (P_BANK3),a
        ld      a,c
        and     63
        or      $C0
        ld      h,a
        ld      l,0
        ret

; void plat_tile(uint8_t tx, uint8_t ty, uint8_t pic) __smallc
        PUBLIC  _plat_tile
_plat_tile:
        call    square
        call    atlas_at
        ld      a,16
pt_line:
        push    de
        REPT    16
        ldi
        ENDR
        pop     de
        inc     d
        dec     a
        jp      nz,pt_line
        jp      draw_end

        MACRO   OVER_PIXEL
        LOCAL   op_not
        ld      a,(hl)
        cp      c
        jr      z,op_not
        ld      (de),a
op_not: inc     l
        inc     e
        ENDM

; void plat_sprite(uint8_t tx, uint8_t ty, uint8_t pic) __smallc: TRANSPARENT is not drawn
        PUBLIC  _plat_sprite
_plat_sprite:
        call    square
        call    atlas_at
        ld      bc,16 * 256 | TRANSPARENT
ps_line:
        push    de
        REPT    16
        OVER_PIXEL
        ENDR
        pop     de
        inc     d
        dec     b
        jp      nz,ps_line
        jp      draw_end

; void plat_piece(uint8_t tx, uint8_t ty, uint8_t piece) __smallc: of the atlas's last page (tools/mkdata.py make_pieces()), which is made for $C000 and here is at $E000
        PUBLIC  _plat_piece
_plat_piece:
        call    square
        ld      a,ATLAS + 2
        out     (P_BANK3),a
        ld      l,c
        ld      h,0
        add     hl,hl
        ld      b,h
        ld      c,l
        add     hl,hl
        add     hl,bc                   ; 6 bytes each
        ld      a,h
        or      $E0
        ld      h,a
        ld      a,(hl)
        inc     hl
        add     a,e
        ld      e,a
        ld      a,(hl)
        inc     hl
        add     a,d
        ld      d,a                     ; its place
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        inc     hl
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        set     5,h
pp_line:
        push    bc
        push    de
        call    over
        pop     de
        pop     bc
        inc     d
        djnz    pp_line
        jp      draw_end

over:                                   ; c pixels from hl to de (c = 0: 256), but not the transparent ones
        ld      b,c
ov_pixel:
        ld      a,(hl)
        cp      TRANSPARENT
        jr      z,ov_not
        ld      (de),a
ov_not: inc     hl
        inc     e
        djnz    ov_pixel
        ret

; void plat_flag(uint8_t tx, uint8_t ty, uint8_t colour) __smallc: 5 x 5, a black edge round it
        PUBLIC  _plat_flag
_plat_flag:
        call    square
        ex      de,hl
        ld      e,l
        ld      b,c
        bit     7,b
        jr      nz,pf_large
        call    pf_edge
        call    pf_mid
        call    pf_mid
        call    pf_mid
        call    pf_edge
        jp      draw_end
pf_large:                               ; LARGE_FLAG: 7 x 7, for a letter
        res     7,b
        ld      d,5
        call    pf_wide_edge
pf_mids:
        ld      a,b
        call    pf_wide
        dec     d
        jr      nz,pf_mids
        call    pf_wide_edge
        jp      draw_end
pf_wide_edge:
        ld      a,1
pf_wide:
        ld      (hl),1
        inc     l
        ld      (hl),a
        inc     l
        ld      (hl),a
        inc     l
        ld      (hl),a
        inc     l
        ld      (hl),a
        inc     l
        ld      (hl),a
        inc     l
        ld      (hl),1
        ld      l,e
        inc     h
        ret
pf_edge:
        ld      a,b
        ld      b,1
        call    pf_mid
        ld      b,a
        ret
pf_mid: ld      (hl),1
        inc     l
        ld      (hl),b
        inc     l
        ld      (hl),b
        inc     l
        ld      (hl),b
        inc     l
        ld      (hl),1
        ld      l,e
        inc     h
        ret

; void plat_cursor(uint8_t tx, uint8_t ty, uint8_t colour) __smallc: a line round the square
        PUBLIC  _plat_cursor
_plat_cursor:
        call    square
        call    pc_line
        ld      b,14
pc_side:
        ld      a,c
        ld      (de),a
        ld      a,e
        add     a,15
        ld      l,a
        ld      h,d
        ld      (hl),c
        inc     d
        djnz    pc_side
        call    pc_line
        jp      draw_end
pc_line:
        ld      h,d
        ld      l,e
        ld      b,16
pc_pixel:
        ld      (hl),c
        inc     l
        djnz    pc_pixel
        inc     d
        ret

; void plat_shrink(uint8_t x, uint8_t y, uint8_t step) __smallc: the square off the screen, a pixel of every `step` each way
        PUBLIC  _plat_shrink
_plat_shrink:
        xor     a
        ld      (_view_on),a
        call    draw_start
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; step
        ld      (ks_col+1),a
        ld      (ks_row+1),a
        inc     hl
        inc     hl
        ld      b,(hl)                  ; y
        inc     hl
        inc     hl
        ld      c,(hl)                  ; x
        ld      e,a
        ld      a,16
ks_size:
        srl     e
        jr      c,ks_sized
        rra
        jr      ks_size
ks_sized:
        ld      (r_w),a
        ld      (r_h),a
        ld      a,c
        ld      (r_x),a
        ld      a,b
        ld      (r_y),a
        push    bc
        call    cover
        pop     bc
        ld      a,CACHE
        out     (P_BANK3),a
        ld      a,(ks_col+1)
        srl     a
        ld      (ks_first+1),a
        ld      h,a                     ; hl = the middle of the first `step` lines
ks_line:
        ld      e,c
        ld      a,b
        cp      192
        jp      nc,draw_end
        call    line_at
ks_first:
        ld      a,0
ks_pixel:
        ld      l,a
        set     5,h
        set     6,h
        set     7,h
        ex      af,af'
        ld      a,(hl)
        ld      (de),a
        ex      af,af'
        inc     e
ks_col: add     a,0
        cp      16
        jr      c,ks_pixel
        inc     b
        ld      a,h
        and     31
ks_row: add     a,0
        ld      h,a
        cp      16
        jr      c,ks_line
        jp      draw_end

; void plat_grow(uint8_t x, uint8_t y) __smallc: the square off the screen, 24x24: every second pixel and every second line twice
        PUBLIC  _plat_grow
_plat_grow:
        xor     a
        ld      (_view_on),a
        call    draw_start
        ld      hl,2
        add     hl,sp
        ld      b,(hl)                  ; y
        inc     hl
        inc     hl
        ld      c,(hl)                  ; x
        ld      a,b
        ld      (r_y),a
        ld      a,c
        ld      (r_x),a
        ld      a,24
        ld      (r_w),a
        ld      (r_h),a
        push    bc
        call    cover
        pop     bc
        ld      a,CACHE
        out     (P_BANK3),a
        ld      hl,$E000
kg_again:
        ld      a,1                     ; (an odd line is still to come once more)
        ld      (kg_more + 1),a
kg_line:
        ld      e,c
        ld      a,b
        call    line_at
        ld      l,0
kg_pair:
        ld      a,(hl)
        ld      (de),a
        inc     l
        inc     e
        ld      a,(hl)
        ld      (de),a
        inc     e
        ld      (de),a
        inc     l
        inc     e
        bit     4,l
        jr      z,kg_pair
        inc     b
        bit     0,h
        jr      z,kg_next
kg_more:
        ld      a,0
        dec     a
        ld      (kg_more + 1),a
        jr      z,kg_line
kg_next:
        inc     h
        bit     4,h
        jr      z,kg_again
        jp      draw_end

; void plat_edge(uint8_t x, uint8_t y) __smallc: that square's picture in black, one pixel larger on every side, for the picture itself to be drawn over
        PUBLIC  _plat_edge
_plat_edge:
        call    draw_start
        ld      hl,2
        add     hl,sp
        ld      b,(hl)                  ; y
        inc     hl
        inc     hl
        ld      a,(hl)                  ; x
        ld      (ke_x + 1),a
        ld      (r_x),a
        dec     b
        ld      a,b
        ld      (r_y),a
        ld      a,18
        ld      (r_w),a
        ld      (r_h),a
        push    bc
        call    cover
        pop     bc
        ld      a,CACHE
        out     (P_BANK3),a
        ld      c,3                     ; three times: a line higher, there, a line lower
ke_pass:
        push    bc
        ld      h,$E0
ke_line:
        ld      a,b
ke_x:   ld      e,0
        call    line_at
        ld      l,0
ke_pixel:
        ld      a,(hl)
        cp      TRANSPARENT
        jr      z,ke_not
        ld      a,1                     ; (black)
        dec     e
        ld      (de),a
        inc     e
        ld      (de),a
        inc     e
        ld      (de),a
        dec     e
ke_not: inc     e
        inc     l
        bit     4,l
        jr      z,ke_pixel
        inc     b
        inc     h
        bit     4,h
        jr      z,ke_line
        pop     bc
        inc     b
        dec     c
        jr      nz,ke_pass
        jp      draw_end

; void plat_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour) __smallc: w = 0 is 256
        PUBLIC  _plat_fill
_plat_fill:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      c,(hl)
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (r_h),a
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (r_w),a
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (r_y),a
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (r_x),a
        PUBLIC  fill
; r_x, r_y, r_w and r_h in colour c.  Keeps nothing
fill:
        push    bc
        call    cover
        pop     bc
        ld      a,(r_h)
        or      a
        ret     z
        ld      b,a
        ld      a,(r_y)
fi_line:
        cp      192
        jr      nc,fi_done
        push    af
        push    bc
        ld      l,a
        ld      a,(r_x)
        ld      e,a
        ld      a,l
        call    line_at
        ld      a,c
        ld      (de),a
        ld      h,d
        ld      l,e
        inc     de
        ld      a,(r_w)
        dec     a
        jr      z,fi_next
        ld      c,a
        ld      b,0
        ldir
fi_next:
        pop     bc
        pop     af
        inc     a
        djnz    fi_line
fi_done:
        ld      a,MAIN2
        out     (P_BANK2),a
        ret

; void plat_clear(uint8_t colour)
        PUBLIC  _plat_clear
_plat_clear:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)
        xor     a
        ld      (_view_on),a
        ld      (r_x),a
        ld      (r_y),a
        ld      (r_w),a
        ld      a,192
        ld      (r_h),a
        jr      fill

; void plat_blit(uint8_t x, uint8_t y, const uint8_t *desc) __smallc: desc = page, offset, w, h, which may be in the code bank
        PUBLIC  _plat_blit
_plat_blit:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        call    draw_start
        ld      hl,2
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      a,(hl)
        ld      (r_y),a
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (r_x),a
        ex      de,hl
        ld      a,(hl)
        ld      (blit_page),a
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      b,(hl)
        inc     hl
        ld      c,(hl)
        ld      l,a
        ld      a,b
        ld      (r_w),a
        ld      a,c
        ld      (r_h),a
        ld      a,l
        sub     52                      ; the town's art is packed
        cp      8
        jp      c,art_blit
        ld      a,l
        call    find_page
        jp      c,pb_done
        out     (P_BANK3),a
        push    de
        call    cover                   ; (it leaves slot 3 as it is)
        pop     hl
        ld      a,(r_h)
        or      a
        jr      z,pb_done
        ld      a,(blit_page)
        cp      SCRATCH                 ; one of the pictures that are packed?
        call    z,note_own
        ld      a,(r_h)
        ld      b,a
        ld      a,(r_y)
pb_line:
        cp      192
        jr      nc,pb_done
        push    af
        push    bc
        ld      b,a
        ld      a,(r_x)
        ld      e,a
        ld      a,b
        call    line_at
        ld      a,(r_w)
        ld      c,a
        call    over
        pop     bc
        pop     af
        inc     a
        djnz    pb_line
pb_done:
        jp      draw_end

note_own:                               ; a picture at hl: has it colours of its own?  (By its first pixel.)  Keeps hl
        push    hl
        ld      a,(r_w)
        ld      b,a
        ld      a,(r_x)
        ld      e,a
no_pixel:
        ld      a,(hl)
        cp      TRANSPARENT
        jr      nz,no_found
        inc     hl
        inc     e
        djnz    no_pixel
        pop     hl
        ret
no_found:
        pop     hl
        call    own_colour
        or      a
        ret     z
        ld      (own_noted),a
        ld      a,(r_y)
        ld      d,a
        ld      (own_pixel),de
        ret

; the same with a picture of the town's art, or a part of one: a = its page, 0 to 7, de = where in it (tools/aqplus.py pack_art() says how it is packed)
art_blit:
        add     a,a
        add     a,ART_AT % 256
        ld      l,a
        ld      a,ART_AT / 256
        adc     a,0
        ld      h,a
        ld      a,ART_PAGE
        out     (P_BANK3),a
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a                     ; its page's list
ab_find:
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        inc     hl
        ex      de,hl
        or      a
        sbc     hl,bc
        jr      nc,ab_found
        add     hl,bc
        ex      de,hl
        inc     hl
        inc     hl
        inc     hl
        jr      ab_find
ab_found:                               ; hl = how far into the picture
        ld      a,(de)
        ld      c,a
        inc     de
        ld      a,(de)
        ld      b,a
        inc     de
        ld      a,(de)
        ld      (ab_high+1),a
        ld      (ab_low+1),a
        ld      a,ART_PAGE
        bit     7,b
        jr      z,ab_page
        inc     a
        res     7,b
ab_page:
        out     (P_BANK3),a
        add     hl,bc                   ; in half bytes
        srl     h
        rr      l
        sbc     a,a
        ld      (ab_half),a             ; not 0: it begins with the low one
        set     7,h
        set     6,h
        push    hl
        call    cover                   ; (it leaves slot 3 as it is)
        pop     hl
        push    ix
        ld      a,(r_h)
        ld      ixh,a
        ld      a,(r_y)
        ld      b,$FF                   ; the palettes
ab_line:
        cp      192
        jr      nc,ab_done
        push    af
        ld      c,a
        ld      a,(r_x)
        ld      e,a
        ld      a,c
        call    line_at
        ld      a,(r_w)
        ld      ixl,a
        ld      a,(ab_half)
        or      a
        jr      nz,ab_second
ab_first:
        ld      a,(hl)
        rrca
        rrca
        rrca
        rrca
        and     15
        jr      z,ab_not1
ab_high:
        or      0
        ld      c,a
        ld      a,(bc)
        ld      (de),a
ab_not1:
        inc     e
        dec     ixl
        ld      a,1
        jr      z,ab_next
ab_second:
        ld      a,(hl)
        inc     hl
        and     15
        jr      z,ab_not2
ab_low: or      0
        ld      c,a
        ld      a,(bc)
        ld      (de),a
ab_not2:
        inc     e
        dec     ixl
        jp      nz,ab_first
        xor     a
ab_next:
        ld      (ab_half),a
        pop     af
        inc     a
        dec     ixh
        jr      nz,ab_line
ab_done:
        pop     ix
        jp      draw_end

; void plat_line(uint8_t from_x, uint8_t from_y, uint8_t to_x, uint8_t to_y) __smallc: 256 - from_x - to_x pixels of a line.  The picture moves by whole map squares, so with
; the first line of a row of 8 x 8 squares go its tiles and its letters, and nothing has to be made again
        PUBLIC  _plat_line
_plat_line:
        call    draw_start
        ld      hl,2
        add     hl,sp
        ld      b,(hl)                  ; to_y
        inc     hl
        inc     hl
        ld      e,(hl)                  ; to_x
        inc     hl
        inc     hl
        ld      c,(hl)                  ; from_y
        inc     hl
        inc     hl
        ld      l,(hl)                  ; from_x
        ld      h,c
        ld      d,b
        ld      a,d
        and     7
        jr      nz,pl_pixels
        push    hl
        push    de
        call    row_move
        pop     de
        pop     hl
        push    hl
        push    de
        call    text_move
        pop     de
        pop     hl
pl_pixels:                              ; from l, h to e, d
        ld      a,h
        rlca
        rlca
        and     3
        add     a,PICTURE
        out     (P_BANK3),a
        ld      a,h
        and     63
        or      $C0
        ld      h,a
        ld      a,d
        call    line_at
        xor     a
        sub     l
        sub     e
        ld      c,a
        ld      b,0
        jr      nz,pl_some
        inc     b
pl_some:
        ld      a,e
        or      a
        jr      z,pl_left
        ld      e,255                   ; to the right: the last pixel first
        dec     c
        ld      l,c
        inc     c
        lddr
        jp      draw_end
pl_left:
        ldir
        jp      draw_end

; the row of squares of line h from pixel l on becomes that of line d from e on
row_move:
        ld      a,TILES
        out     (P_BANK2),a
        ld      a,VIDEO_PAGE
        out     (P_BANK3),a
        xor     a
        sub     l
        sub     e
        rrca
        rrca
        rrca
        and     31
        jr      nz,rm_some
        ld      a,32
rm_some:
        ld      b,a                     ; how many
        ld      a,e
        or      a
        ld      a,1
        jr      z,rm_way
        ld      a,b                     ; to the right: the last first
        dec     a
        add     a,a
        add     a,a
        add     a,a
        push    af
        add     a,l
        ld      l,a
        pop     af
        add     a,e
        ld      e,a
        ld      a,-1
rm_way: ld      (rm_step),a
        push    de
        call    square_of
        ld      (rm_from),de
        pop     hl
        call    square_of
        ld      (rm_to),de
rm_square:
        push    bc
        ld      hl,(rm_from)
        ld      de,square_new
        add     hl,de
        ld      c,(hl)                  ; is it to be made anew?
        ld      hl,(rm_to)
        add     hl,de
        ld      (hl),c
        ld      hl,(rm_from)
        ld      a,h
        add     a,T_SQUARE
        ld      h,a
        ld      e,(hl)
        inc     h
        inc     h
        inc     h
        ld      d,(hl)                  ; de = what it has
        ld      a,d
        or      e
        call    nz,tile_more
        ld      hl,(rm_to)
        call    square_set
        ld      a,(rm_step)
        ld      e,a
        rla
        sbc     a,a
        ld      d,a
        ld      hl,(rm_from)
        add     hl,de
        ld      (rm_from),hl
        ld      hl,(rm_to)
        add     hl,de
        ld      (rm_to),hl
        pop     bc
        djnz    rm_square
        ld      a,(page_was)            ; (text_move reads nothing from it, but puts it back)
        out     (P_BANK3),a
        ret

square_of:                              ; de = the number of the square with pixel l of line h.  Keeps bc
        ld      a,h
        and     $F8
        ld      e,a
        ld      d,0
        ex      de,hl
        add     hl,hl
        add     hl,hl
        ld      a,e
        rrca
        rrca
        rrca
        and     31
        or      l
        ld      l,a
        ex      de,hl
        ret

; ---- the tiles.  All of this with TILES in slot 2 and the video RAM in slot 3
; square hl (0 to 767) has entry de from now on (its use is counted already); the tile it had has one use fewer
square_set:
        push    hl
        ld      a,h
        add     a,T_SQUARE
        ld      h,a
        ld      c,(hl)
        ld      (hl),e
        inc     h
        inc     h
        inc     h
        ld      b,(hl)
        ld      (hl),d
        pop     hl
        push    bc
        ld      a,l                     ; the map: rows of 128 bytes
        and     31
        ld      c,a
        ld      a,l
        and     $E0
        ld      l,a
        add     hl,hl
        add     hl,hl                   ; 128 * the row
        ld      b,0
        add     hl,bc
        add     hl,bc
        ld      bc,MAP_AT
        add     hl,bc
        ld      (hl),e
        inc     hl
        ld      (hl),d
        pop     de
; one use fewer of the tile of entry de.  Keeps nothing
tile_less:
        ld      a,d
        and     1
        ld      d,a
        or      e
        ret     z
        ld      h,d
        ld      l,e
        ld      a,h
        or      T_USED
        ld      h,a
        ld      a,(hl)
        dec     (hl)
        inc     h
        inc     h
        or      a
        jr      nz,tl_low
        dec     (hl)
        ret
tl_low: dec     a
        ret     nz
        or      (hl)
        ret     nz                      ; still in use
        ld      a,d
        or      T_SUM
        ld      h,a
        ld      l,(hl)                  ; its sum
        ld      h,T_FIRST
        ld      c,(hl)
        inc     h
        ld      b,(hl)                  ; bc = the first tile with that
        ld      a,c
        cp      e
        jr      nz,tl_walk
        ld      a,b
        cp      d
        jr      nz,tl_walk
        push    hl
        call    next_of                 ; it is the first: the next is now
        pop     hl
        ld      (hl),b
        dec     h
        ld      (hl),c
        jr      tl_free
tl_walk:                                ; bc is another: go on from it
        ld      a,b
        or      T_NEXT
        ld      h,a
        ld      l,c
        ld      c,(hl)
        inc     h
        inc     h
        ld      b,(hl)
        ld      a,c
        cp      e
        jr      nz,tl_walk
        ld      a,b
        cp      d
        jr      nz,tl_walk
        push    hl
        call    next_of
        pop     hl
        ld      (hl),b
        dec     h
        dec     h
        ld      (hl),c
tl_free:
        ld      hl,(free_top)
        ld      (hl),e
        inc     hl
        ld      (hl),d
        inc     hl
        ld      (free_top),hl
        ret
next_of:                                ; bc = the one after tile de
        ld      a,d
        or      T_NEXT
        ld      h,a
        ld      l,e
        ld      c,(hl)
        inc     h
        inc     h
        ld      b,(hl)
        ret

tile_more:                              ; one use more of the tile of entry de.  Keeps de and bc
        ld      a,d
        and     1
        or      T_USED
        ld      h,a
        ld      l,e
        inc     (hl)
        ret     nz
        inc     h
        inc     h
        inc     (hl)
        ret

; void tiles_show: makes tiles of all that has changed
        PUBLIC  tiles_show
tiles_show:
        ld      a,(any_short)
        or      a
        call    nz,short_again
        ld      a,(any_new)
        or      a
        ret     z
        call    which_palettes
        xor     a
        ld      (any_new),a
        push    ix
        in      a,(P_BANK3)
        ld      (show_was),a
        ld      a,TILES
        out     (P_BANK2),a
        ld      a,2 * 32
        ld      (sky_at),a
        ld      hl,row_new + 23         ; from the bottom up: when there are not enough tiles, it is the top that goes short: a town's sky, not its people and goods
        ld      bc,24 * 256 + 23
sh_row: ld      a,(hl)
        or      a
        jr      z,sh_no_row
        ld      (hl),0
        push    hl
        push    bc
        ld      l,c
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      (sh_square),hl
        ld      de,square_new
        add     hl,de
        ld      b,32
sh_one: ld      a,(hl)
        dec     a
        jr      nz,sh_same              ; (nothing new, or SHORT)
        ld      (hl),a
        push    hl
        push    bc
        call    make_square
        pop     bc
        pop     hl
sh_same:
        inc     hl
        push    hl
        ld      hl,(sh_square)
        inc     hl
        ld      (sh_square),hl
        pop     hl
        djnz    sh_one
        pop     bc
        pop     hl
sh_no_row:
        dec     hl
        dec     c
        djnz    sh_row
        ld      a,(show_was)
        out     (P_BANK3),a
        ld      a,MAIN2
        out     (P_BANK2),a
        ld      a,SHOW                  ; (which_palettes may have hidden the tiles)
        out     (P_VCTRL),a
        pop     ix
        ret

; a woodcut and a founding father have palettes of their own, for as long as they are on the screen: plat_blit notes where one of their pixels is
which_palettes:
        ld      a,(own_noted)
        or      a
        jr      z,wp_want               ; 0: the usual ones
        ld      de,(own_pixel)
        ld      a,d
        call    line_at
        ld      a,(de)
        call    own_colour
        ld      (own_noted),a
        ld      b,a
        ld      a,MAIN2
        out     (P_BANK2),a
        ld      a,b
wp_want:
        ld      hl,_tiles_set
        cp      (hl)
        ret     z
        ld      (hl),a
        ld      e,a
        ld      a,SHOW & $F9            ; no tiles until they have been made anew
        out     (P_VCTRL),a
        in      a,(P_BANK3)
        push    af
        ld      a,SETS
        out     (P_BANK3),a
        ld      a,TILES
        out     (P_BANK2),a
        ld      hl,$E000
        ld      bc,2304 + 128 + 64
        ld      a,e
        or      a
        jr      z,wp_copy
wp_next:
        add     hl,bc
        dec     a
        jr      nz,wp_next
wp_copy:
        ld      de,T_EXACT * 256
        ld      bc,5 * 256
        ldir
        ld      de,T_LEFT * 256
        ld      bc,4 * 256
        ldir
        push    hl
        ld      hl,T_LEFT * 256
        ld      de,T_RIGHT * 256
wp_right:
        ld      a,(hl)
        rrca
        rrca
        rrca
        rrca
        ld      (de),a
        inc     hl
        inc     e
        jr      nz,wp_right
        inc     d
        ld      a,d
        cp      T_RIGHT + 4
        jr      nz,wp_right
        pop     hl
        ld      bc,128 * 256
wp_colour:
        ld      a,c
        out     (P_PALETTE),a
        ld      a,(hl)
        out     (P_PALETTE + 1),a
        inc     hl
        inc     c
        djnz    wp_colour
        ld      de,colour8
        ld      bc,64
        ldir
        ld      hl,square_new           ; all of the squares
        ld      de,square_new + 1
        ld      bc,767
        ld      (hl),1
        ldir
        ld      hl,row_new
        ld      de,row_new + 1
        ld      bc,23
        ld      (hl),1
        ldir
        pop     af
        out     (P_BANK3),a
        ld      a,MAIN2
        out     (P_BANK2),a
        ret

own_colour:                             ; a: whose is the colour a?  1 the woodcuts', 2 the fathers', 0 another
        sub     FATHERS
        cp      CUTS + 16 - FATHERS
        jr      nc,oc_no
        cp      CUTS - FATHERS
        ld      a,1
        ret     nc
        inc     a
        ret
oc_no:  xor     a
        ret

; squares that found no tile: again, when there are some
short_again:
        ld      hl,(free_top)
        ld      de,free + 2 * 32
        or      a
        sbc     hl,de
        ret     c
        xor     a
        ld      (any_short),a
        inc     a
        ld      (any_new),a
        ld      hl,square_new
        ld      de,row_new
        ld      c,24
sa_row: ld      b,32
sa_square:
        ld      a,(hl)
        cp      SHORT
        jr      nz,sa_not
        ld      a,1
        ld      (hl),a
        ld      (de),a
sa_not: inc     hl
        djnz    sa_square
        inc     de
        dec     c
        jr      nz,sa_row
        ret

make_square:                            ; the square (sh_square)
        ld      hl,(sh_square)
        ld      a,l
        and     $E0
        ld      d,a                     ; (the row is hl / 32: its low 3 bits are here, its high 2 in h)
        ld      a,h
        add     a,PICTURE
        out     (P_BANK3),a
        ld      a,d
        rrca
        rrca                            ; 8 * (the row & 7)
        or      $C0
        ld      d,a
        ld      a,l
        and     31
        add     a,a
        add     a,a
        add     a,a
        ld      e,a                     ; de = its first pixel
        ld      (ms_pixels),de
        ld      h,T_EXACT               ; which palettes have all its colours?
        ld      c,15
        ld      b,8
ms_look:
        REPT    8
        ld      a,(de)
        ld      l,a
        ld      a,c
        and     (hl)
        ld      c,a
        inc     e
        ENDR
        ld      a,c
        or      a
        jr      z,ms_none
        ld      a,e
        sub     8
        ld      e,a
        inc     d
        djnz    ms_look
        ld      a,c
        ld      c,-1
ms_first:
        inc     c
        rrca
        jr      nc,ms_first
        jr      ms_palette
ms_none:                                ; none: the one that is least wrong
        ld      hl,$FFFF
        ld      (ms_best),hl
        ld      c,3
ms_try: ld      de,(ms_pixels)
        ld      a,T_ERROR
        add     a,c
        ld      h,a
        push    bc
        exx
        ld      hl,0
        ld      d,h
        exx
        ld      b,8
ms_error:
        REPT    8
        ld      a,(de)
        ld      l,a
        ld      a,(hl)
        inc     e
        exx
        ld      e,a
        add     hl,de
        exx
        ENDR
        ld      a,e
        sub     8
        ld      e,a
        inc     d
        djnz    ms_error
        exx
        push    hl
        exx
        pop     hl
        pop     bc
        ld      de,(ms_best)
        or      a
        sbc     hl,de
        jr      nc,ms_worse
        add     hl,de
        ld      (ms_best),hl
        ld      a,c
        ld      (ms_which),a
ms_worse:
        dec     c
        jp      p,ms_try
        ld      a,(ms_which)
        ld      c,a
ms_palette:                             ; c = the palette
        ld      a,c
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        ld      (ms_colours),a
        ld      a,c
        or      T_LEFT
        ld      h,a
        ld      de,(ms_pixels)
        ld      ix,pattern
        ld      b,8
        exx
        ld      c,0                     ; the sum
        exx
ms_line:
        REPTI   at, 0, 1, 2, 3
        ld      a,(de)
        ld      l,a
        ld      c,(hl)
        inc     e
        set     2,h
        ld      a,(de)
        ld      l,a
        ld      a,(hl)
        res     2,h
        inc     e
        or      c
        ld      (ix+at),a
        exx
        rrc     c
        add     a,c
        ld      c,a
        exx
        ENDR
        ld      a,e
        sub     8
        ld      e,a
        inc     d
        inc     ix
        inc     ix
        inc     ix
        inc     ix
        dec     b
        jp      nz,ms_line
        ld      a,VIDEO_PAGE
        out     (P_BANK3),a
        exx
        ld      a,c
        exx
        ld      (ms_sum),a
        ld      l,a                     ; is there such a tile?
        ld      h,T_FIRST
        ld      e,(hl)
        inc     h
        ld      d,(hl)
ms_find:
        ld      a,d
        or      e
        jr      z,ms_new
        push    de
        ex      de,hl
        call    pattern_of
        ld      de,pattern
        ld      b,32
ms_same:
        ld      a,(de)
        cp      (hl)
        jr      nz,ms_other
        inc     hl
        inc     de
        djnz    ms_same
        pop     de
ms_have:                                ; de = the tile
        call    tile_more
        jr      ms_set
ms_other:
        pop     de
        call    next_of
        ld      d,b
        ld      e,c
        jr      ms_find
ms_new: ld      hl,(sh_square)          ; the tile it had may be free now
        ld      a,h
        add     a,T_SQUARE
        ld      h,a
        ld      e,(hl)
        ld      (hl),0
        inc     h
        inc     h
        inc     h
        ld      d,(hl)
        ld      (hl),0
        call    tile_less
ms_pop: ld      hl,(free_top)
        ld      de,free
        or      a
        sbc     hl,de
        jp      z,ms_full
        add     hl,de
        dec     hl
        ld      d,(hl)
        dec     hl
        ld      e,(hl)
        ld      (free_top),hl
        push    de
        ld      h,d
        ld      l,e
        call    pattern_of
        ex      de,hl
        ld      hl,pattern
        ld      bc,32
        ldir
        pop     de
        ld      a,(ms_sum)              ; the first with its sum
        ld      c,a
        ld      a,d
        or      T_SUM
        ld      h,a
        ld      l,e
        ld      (hl),c
        ld      a,d
        or      T_NEXT
        ld      h,a
        push    hl
        ld      l,c
        ld      h,T_FIRST
        ld      c,(hl)
        ld      (hl),e
        inc     h
        ld      b,(hl)
        ld      (hl),d
        pop     hl
        ld      (hl),c
        inc     h
        inc     h
        ld      (hl),b
        ld      a,d
        or      T_USED
        ld      h,a
        ld      (hl),1
        inc     h
        inc     h
        ld      (hl),0
ms_set: ld      a,(ms_colours)
        or      d
        ld      d,a
        ld      hl,(sh_square)
        jp      square_set
ms_full:                                ; no tile left: one from the sky, or one that is most like it, in that one's colours
        call    from_sky
        jr      c,ms_pop
        ld      hl,(short_of)
        inc     hl
        ld      (short_of),hl
        ld      hl,(sh_square)
        ld      de,square_new
        add     hl,de
        ld      a,SHORT
        ld      (hl),a
        ld      (any_short),a
        call    alike
        call    tile_more
        ld      a,d
        and     $30
        ld      (ms_colours),a
        jr      ms_set

; a square below the rows 2 to 5 may have the tile of one there (right of a town's land: the sky and the hills), if nothing else shows it.  That one is made anew when its row comes, after this: it goes short, not the
; people and the houses.  Until then it is as the one to the left of it.  Carry: there is a free tile now
from_sky:
        ld      hl,(sh_square)          ; b: not from its own row, nor one below it
        ld      b,6 * 32
        ld      a,h
        or      a
        jr      nz,fs_from
        ld      a,l
        and     $E0
        cp      b
        jr      nc,fs_from
        ld      b,a
fs_from:
        ld      a,(sky_at)
fs_look:
        cp      b
        ret     nc                      ; none
        ld      l,a
        inc     a
        ld      (sky_at),a
        ld      c,a
        ld      a,l
        and     31
        cp      9
        jr      c,fs_next
        call    entry_of
        ld      a,d
        and     1
        or      e
        jr      z,fs_next
        ld      a,d
        and     1
        or      T_USED
        ld      h,a
        push    hl
        ld      l,e
        ld      a,(hl)
        inc     h
        inc     h
        dec     a
        or      (hl)
        pop     hl
        jr      nz,fs_next
        dec     l
        call    entry_of
        inc     l
        ld      a,d
        and     1
        or      e
        jr      z,fs_next
        push    hl
        call    tile_more
        pop     hl
        push    hl
        push    de
        ld      h,0
        push    hl
        ld      de,square_new
        add     hl,de
        ld      (hl),1
        pop     hl
        ld      a,l
        rlca
        rlca
        rlca
        and     7
        ld      e,a
        ld      d,0
        ld      hl,row_new
        add     hl,de
        ld      (hl),1
        pop     de
        pop     hl
        ld      h,0
        call    square_set
        scf
        ret
fs_next:
        ld      a,c
        jr      fs_look

entry_of:                               ; de = the entry of square l of the first 256.  Keeps l and bc
        ld      h,T_SQUARE
        ld      e,(hl)
        ld      h,T_SQUARE + 3
        ld      d,(hl)
        ret

pattern_of:                             ; hl = the address of tile hl's 32 bytes
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        set     7,h
        set     6,h
        ret

; de = the entry of the square in its row or the two below that is most like the one in `pattern`, by 16 of its pixels: how many bits of their colours (colour8: tools/aqplus.py, steps()) are not the same
alike:
        ld      hl,pattern
        ld      de,wanted
        ld      b,16
        ld      a,(ms_colours)
        ld      c,a
al_want:
        ld      a,(hl)
        and     15
        or      c
        push    hl
        ld      hl,colour8
        add     a,l
        ld      l,a
        jr      nc,al_page
        inc     h
al_page:
        ld      a,(hl)
        ld      (de),a
        inc     de
        pop     hl
        inc     hl
        inc     hl
        ld      a,b                     ; (other columns in the lower half)
        cp      9
        jr      nz,al_on
        inc     hl
al_on:  djnz    al_want
        ld      a,255
        ld      (al_best),a
        ld      hl,(sh_square)          ; from the first square of its row (of row 21 at most) on
        ld      a,l
        and     $E0
        ld      l,a
        ld      de,21 * 32
        or      a
        sbc     hl,de
        add     hl,de
        jr      c,al_from
        ex      de,hl
al_from:
        ld      b,96
al_square:
        push    bc
        push    hl
        ld      a,h
        add     a,T_SQUARE
        ld      h,a
        ld      e,(hl)
        inc     h
        inc     h
        inc     h
        ld      d,(hl)
        ld      a,d
        and     1
        or      e
        jr      z,al_not
        push    de
        ld      a,d
        and     $30
        ld      (al_colours),a
        ld      a,d
        and     1
        ld      h,a
        ld      l,e
        call    pattern_of
        ld      a,(sh_square + 1)       ; below the sky not one of a single colour: it is a hole in a roof
        or      a
        jr      nz,al_flat
        ld      a,(sh_square)
        cp      5 * 32
        jr      c,al_any
al_flat:
        push    hl
        ld      a,(hl)
        ld      b,31
al_flat1:
        inc     hl
        cp      (hl)
        jr      nz,al_flat2
        djnz    al_flat1
al_flat2:
        pop     hl
        jr      nz,al_any
        ld      a,(al_best)             ; (unless there is no other)
        inc     a
        jr      nz,al_worse
        ld      a,254
        jr      al_better
al_any: ld      de,wanted
        ld      bc,16 * 256
al_pixel:
        push    bc
        ld      a,(al_colours)
        ld      c,a
        ld      a,(hl)
        and     15
        or      c
        inc     hl
        inc     hl
        push    hl
        ld      hl,colour8
        add     a,l
        ld      l,a
        jr      nc,al_page2
        inc     h
al_page2:
        ld      a,(de)
        inc     de
        xor     (hl)
        ld      hl,bits8
        add     a,l
        ld      l,a
        jr      nc,al_page3
        inc     h
al_page3:
        ld      a,(hl)
        pop     hl
        pop     bc
        add     a,c
        ld      c,a
        ld      a,(al_best)
        cp      c
        jr      c,al_worse              ; (already)
        ld      a,b
        cp      9
        jr      nz,al_on2
        inc     hl
al_on2: djnz    al_pixel
        ld      a,c
al_better:
        ld      (al_best),a
        pop     de
        ld      (al_which),de
        jr      al_not
al_worse:
        pop     de
al_not: pop     hl
        inc     hl
        pop     bc
        dec     b
        jp      nz,al_square
        ld      de,(al_which)
        ret

; ---- the sliding picture: sprites 2 to 5, patterns 506 to 509, each in the palette that suits it best
        defc    SLIDE_TILE = 506
        defc    P_SPRITE = $E4
; void plat_aside(uint8_t on): the cell is at $A000 of page CACHE: line 32
        PUBLIC  _plat_aside
_plat_aside:
        ld      a,l
        or      a
        ld      a,PICTURE
        jr      z,as_set
        ld      a,CACHE
as_set: ld      (la_page + 1),a
        ret

; void plat_slide_start(void): what is in the cell off the screen
        PUBLIC  _plat_slide_start
_plat_slide_start:
        push    ix
        call    draw_start
        ld      a,TILES
        out     (P_BANK2),a
        xor     a
sl_quarter:
        ld      (sl_which),a
        rrca                            ; its first pixel: 8 for the right ones, 8 lines for the lower ones
        ld      e,0
        jr      nc,sl_left
        ld      e,8
sl_left:
        rrca
        ld      d,$E0
        jr      nc,sl_upper
        ld      d,$E8
sl_upper:
        ld      (ms_pixels),de
        ld      a,CACHE
        out     (P_BANK3),a
        ld      hl,$FFFF
        ld      (ms_best),hl
        ld      c,3
sl_try: ld      hl,0                    ; how far off is palette c?
        ld      (sl_sum),hl
        ld      de,(ms_pixels)
        ld      b,64
sl_error:
        ld      a,(de)
        cp      TRANSPARENT
        jr      z,sl_next
        ld      l,a
        ld      a,T_LEFT
        or      c
        ld      h,a
        ld      a,(hl)
        or      a
        jr      z,sl_nought
        ld      a,T_ERROR
        add     a,c
        ld      h,a
        ld      a,(hl)
        jr      sl_add
sl_nought:                              ; (its colour 0)
        push    bc
        ld      b,0
        ld      hl,slide_cost
        add     hl,bc
        ld      a,(hl)
        pop     bc
sl_add: ld      hl,(sl_sum)
        add     a,l
        ld      l,a
        jr      nc,sl_low
        inc     h
sl_low: ld      (sl_sum),hl
sl_next:
        call    sl_step
        djnz    sl_error
        ld      hl,(sl_sum)
        ld      de,(ms_best)
        or      a
        sbc     hl,de
        jr      nc,sl_worse
        add     hl,de
        ld      (ms_best),hl
        ld      a,c
        ld      (ms_which),a
sl_worse:
        dec     c
        jp      p,sl_try
        ld      a,(ms_which)            ; its attributes: shown, the palette, the pattern's top bit
        ld      c,a
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        or      $81
        ld      b,a
        ld      a,(sl_which)
        ld      e,a
        ld      d,0
        ld      hl,sl_look
        add     hl,de
        ld      (hl),b
        ld      hl,slide_ink
        ld      b,d
        add     hl,bc
        ld      a,(hl)
        ld      (sl_ink+1),a
        ld      a,T_LEFT
        or      c
        ld      h,a
        ld      de,(ms_pixels)
        ld      ix,pattern
        ld      b,64
sl_pixel:
        ld      a,(de)
        ld      l,a
        cp      TRANSPARENT
        ld      a,0
        jr      z,sl_put
        ld      a,(hl)
        rrca
        rrca
        rrca
        rrca
        or      a
        jr      nz,sl_put
sl_ink: ld      a,0
sl_put: bit     0,b
        jr      nz,sl_right
        rlca
        rlca
        rlca
        rlca
        ld      (ix+0),a
        jr      sl_put_next
sl_right:
        or      (ix+0)
        ld      (ix+0),a
        inc     ix
sl_put_next:
        call    sl_step
        djnz    sl_pixel
        ld      a,VIDEO_PAGE
        out     (P_BANK3),a
        ld      a,(sl_which)
        ld      l,a
        ld      h,0
        ld      de,SLIDE_TILE
        add     hl,de
        call    pattern_of
        ex      de,hl
        ld      hl,pattern
        ld      bc,32
        ldir
        ld      a,(sl_which)
        inc     a
        cp      4
        jp      c,sl_quarter
        pop     ix
        jp      draw_end

sl_step:                                ; de: the next of 8 x 8 pixels, b counts them down
        inc     e
        ld      a,b
        dec     a
        and     7
        ret     nz
        ld      a,e
        sub     8
        ld      e,a
        inc     d
        ret

; void plat_slide(uint8_t x, uint8_t y, uint8_t show) __smallc: at (x, y) of the picture, which begins 8 lines down
        PUBLIC  _plat_slide
_plat_slide:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)
        inc     hl
        inc     hl
        ld      a,(hl)
        add     a,8
        ld      d,a
        inc     hl
        inc     hl
        ld      e,(hl)
        ld      hl,sl_look
        ld      b,0                     ; the quarter
sp_one: ld      a,b
        add     a,2
        out     (P_SPRITE),a
        ld      a,b
        and     1
        rlca
        rlca
        rlca
        add     a,32
        add     a,e
        out     (P_SPRITE + 1),a
        ld      a,0
        rla
        out     (P_SPRITE + 2),a        ; x's top bit
        ld      a,b
        and     2
        rlca
        rlca
        add     a,d
        out     (P_SPRITE + 3),a
        ld      a,b
        add     a,SLIDE_TILE & $FF
        out     (P_SPRITE + 4),a
        inc     c
        dec     c
        ld      a,0
        jr      z,sp_hide
        ld      a,(hl)
sp_hide:
        out     (P_SPRITE + 5),a
        inc     hl
        inc     b
        bit     2,b
        jr      z,sp_one
        ret

; uint8_t plat_screen(uint8_t n): a picture that fills the screen, from its file: 0 when it is not there
        PUBLIC  _plat_screen
_plat_screen:
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      a,(_quiet)
        or      a
        ld      h,a
        ld      a,l
        ld      l,1
        ret     nz
        ld      (_view_on),a
        add     a,'0'
        ld      (sc_number),a
        xor     a
        ld      (_view_on),a
        ld      (r_x),a
        ld      (r_y),a
        ld      (r_w),a
        ld      a,192
        ld      (r_h),a
        call    draw_start
        ld      hl,sc_name
        ld      bc,sc_name_end - sc_name
        ld      de,PICTURE * 256 + 3
        call    read_whole
        push    af
        call    draw_end
        pop     af
        ld      hl,0
        ret     c
        push    hl
        call    cover
        pop     hl
        inc     l
        ret
sc_name:        defm    "picture"
sc_number:      defm    "0.dat"
                defb    0
sc_name_end:

        SECTION data_user
        INCLUDE "build/aqplus/gen/colours.inc"      ; (colour8 changes with the palettes)

        SECTION data_user
free_top:       defw    0

        SECTION bss_user
sl_which:       defs    1               ; the quarter
sl_sum:         defs    2
sl_look:        defs    4               ; each one's attributes
        PUBLIC  r_x
        PUBLIC  r_y
        PUBLIC  r_w
        PUBLIC  r_h
        PUBLIC  _tiles_short
_tiles_short:                              ; how many squares had to do with one that is like them
short_of:       defw    0
r_x:            defb    0
r_y:            defb    0
r_w:            defb    0
r_h:            defb    0
any_new:        defb    0
any_short:      defb    0
row_new:        defs    24
square_new:     defs    768
free:           defs    2 * 434
sky_at:         defb    0
pattern:        defs    34
wanted:         defs    16
show_was:       defb    0
sh_square:      defw    0
ms_pixels:      defw    0
ms_best:        defw    0
ms_which:       defb    0
ms_colours:     defb    0
ms_sum:         defb    0
ab_half:        defb    0
blit_page:      defb    0
own_noted:      defb    0               ; which set of palettes the picture noted last wants, and where it is: x, y
own_pixel:      defw    0
        PUBLIC  _tiles_set
_tiles_set:     defb    0               ; which is in use
rm_step:        defb    0
rm_from:        defw    0
rm_to:          defw    0
al_best:        defb    0
al_which:       defw    0
al_colours:     defb    0
