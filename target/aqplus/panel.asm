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
        EXTERN  text_none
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
        call    text_none
        ld      b,0                     ; the little map's frame is not to be seen

; the frame of the view on the little map, sprites 6 to 9: one corner, turned.  b: the attributes, d, e: where
view_frame:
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
vf_corners:     defb    0, 0, $81, 8, 0, $83, 0, 4, $85, 8, 4, $87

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
        ld      b,$FF
        jr      view_frame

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

; uint8_t plat_hidden(uint8_t *anew): sets the bytes of the squares of the map that something else was drawn over: 12 rows of 16, 20 bytes apart.  1 if there are any
        PUBLIC  _plat_hidden
        EXTERN  square_new
_plat_hidden:
        ld      de,square_new
        ex      de,hl                   ; de = to
        xor     a
        ld      (hi_any),a
        ld      c,12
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
