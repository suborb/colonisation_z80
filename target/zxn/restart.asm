; The game from its beginning, without switching off: everything the loader put into the memory is read again from the game's own file, which is still open (tools/sounds.py: attach()), and the program is entered.
; The part that does it goes to the bottom of the stack, the only memory of slots 2 to 5 that it does not read over.  In code bank L.
        SECTION BANK_40
        EXTERN  _nex_file
        defc    SAFE = $BC00            ; bank 2 has only the stack from here on (1024 bytes: tools/mem_check.py)
        defc    FIRST = 512             ; the .nex's header
        defc    AT = SAFE - restart     ; (what it reads or jumps to in its new place)

; void plat_restart(void): does not return, unless the file is not open
        PUBLIC  _plat_restart
_plat_restart:
        ld      a,(_nex_file)
        inc     a
        ret     z
        dec     a
        ld      (rs_handle),a
        di
        im      1
        nextreg $C0,0
        ld      a,$83                   ; no sound effect: the DMA stops; and no music
        out     ($6B),a
        ld      l,$FE
rs_chip:
        ld      bc,$FFFD
        out     (c),l
        ld      h,8
rs_quiet:
        ld      b,$FF
        out     (c),h
        ld      b,$BF
        xor     a
        out     (c),a
        inc     h
        ld      a,h
        cp      11
        jr      nz,rs_quiet
        inc     l
        jr      nz,rs_chip
        ld      hl,restart
        ld      de,SAFE
        ld      bc,restart_end - restart
        ldir
        jp      SAFE

restart:
        ld      sp,$BFFE
        ld      de,FIRST
rs_seek:                                ; from offset de on (all below 64 KB)
        ld      bc,0
        ld      ix,0
        ld      iy,$5C3A
        ld      l,0
        ld      a,(AT + rs_handle)
        rst     8
        defb    $9F                     ; F_SEEK
        jr      c,rs_failed
rs_next:
        ld      hl,(AT + rs_at)
        ld      a,(hl)
        inc     hl
        ld      (AT + rs_at),hl
        cp      255
        jr      z,rs_done
        ld      e,a                     ; the bank
        add     a,a
        nextreg $56,a
        inc     a
        nextreg $57,a
        ld      bc,$4000
        ld      a,e
        cp      2
        jr      nz,rs_read
        ld      b,$3C                   ; (not over this)
rs_read:
        push    bc
        push    de
        ld      ix,$C000
        ld      iy,$5C3A
        ld      a,(AT + rs_handle)
        rst     8
        defb    $9D                     ; F_READ
        pop     de
        pop     hl
        jr      c,rs_failed
        or      a
        sbc     hl,bc
        jr      nz,rs_failed
        ld      a,e
        cp      2
        jr      nz,rs_next
        ld      de,FIRST + 2 * $4000    ; past the rest of bank 2, the second in the file
        jr      rs_seek
rs_failed:
        nextreg 2,1                     ; the card has gone: the machine starts again
        jr      rs_failed
rs_done:
        di
        nextreg $56,0
        nextreg $57,1
        ld      a,(AT + rs_handle)
        ld      (_nex_file),a
        ld      sp,$BFFF
        jp      $8000
rs_handle:      defb    0
rs_at:          defw    AT + rs_banks
rs_banks:       defb    5, 2, 0, 1, 3, 4, 6                                     ; in the order of the file: tools/sounds.py checks it
                defb    12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29
                defb    30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 255
restart_end:
