; For the little map of the world, on both machines (target/aqplus/panel.asm, target/zxn/little.asm)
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
