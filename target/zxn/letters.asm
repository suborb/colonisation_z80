; The letters on the wood (src/wood.c), and the pictures that fill the screen, which are read from the end of the .nex.  The first are in the main code, with
; their pixels in slot 6 and the screen in slot 7; the second at the start of code bank G: all of it must be below $E000, as the screen's pages go to slot 7 while it runs.
        SECTION code_user
        EXTERN  _quiet
        EXTERN  _small_letters
        EXTERN  _nex_file
        EXTERN  pages_back
        EXTERN  music_go
        defc    ZXN_SCREEN_PAGE = 18
        defc    WHITE_INK = 8           ; INK of src/game.h: only this and the next have a shadow
        defc    TEXT_INK = 20
        defc    BLACK_INK = 1
        defc    ROWS = 9                ; tools/letters.py

        defc    LETTER_PAGE = 86        ; assets/common/letters.bin (data.asm)
        defc    letter_rows = $C000

; void plat_letter(uint8_t x, uint8_t row, uint8_t ch, uint8_t ink) __smallc: one letter at pixel x of row `row` of characters, over what is there; a white or a light brown one has a black shadow
        PUBLIC  _plat_letter
        EXTERN  _view_on
_plat_letter:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; ink
        inc     hl
        inc     hl
        ld      a,(hl)                  ; ch
        inc     hl
        inc     hl
        ld      d,(hl)                  ; row
        inc     hl
        inc     hl
        ld      e,(hl)                  ; x
        sub     32
        ret     z
        cp      96
        ret     nc
        ld      l,a
        ld      h,0
        ld      a,d
        ld      d,h
        push    de                      ; (x)
        ld      e,l
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,de                   ; 9 * the letter
        ld      de,letter_rows
        add     hl,de
        ld      de,96 * ROWS
        ld      b,a
        ld      a,(_small_letters)
        or      a
        jr      z,lt_set
        add     hl,de
lt_set: pop     de
        ld      a,b
        add     a,a
        add     a,a
        add     a,a
        ld      d,a                     ; d = the line, e = x
        nextreg $56,LETTER_PAGE
        ld      a,c
        cp      TEXT_INK
        jr      z,lt_shade
        cp      WHITE_INK
        jr      nz,lt_ink
lt_shade:
        push    bc
        push    hl
        push    de
        inc     d
        inc     e
        ld      c,BLACK_INK
        call    lt_draw
        pop     de
        pop     hl
        pop     bc
lt_ink: call    lt_draw
        jp      pages_back

lt_draw:                                ; the rows at hl in colour c, the first at line d, pixel e
        ld      a,ROWS
lt_row: ld      (lt_left),a
        ld      a,d
        cp      192
        ret     nc
        push    de
        rlca
        rlca
        rlca
        and     7
        add     a,ZXN_SCREEN_PAGE
        nextreg $57,a
        ld      a,d
        or      $E0
        ld      d,a                     ; $E000 + 256 * (the line & 31) + x
        ld      b,(hl)
        inc     hl
lt_pix: sla     b
        jr      nc,lt_skip
        ld      a,c
        ld      (de),a
lt_skip:
        inc     e
        ld      a,b
        or      a
        jr      nz,lt_pix
        pop     de
        inc     d
        ld      a,(lt_left)
        dec     a
        jr      nz,lt_row
        ret
lt_left:        defb    0

        SECTION BANK_35
; uint8_t plat_screen(uint8_t n): the whole screen from the .nex itself, picture n: 0 when it is not there.  tools/sounds.py: attach() puts them there and writes where they begin
        PUBLIC  _plat_screen
_plat_screen:
        xor     a
        ld      (_view_on),a
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      c,l
        ld      hl,1
        ld      a,(_quiet)
        or      a
        ret     nz
        dec     l
        ld      a,c                     ; picture n is pieces 6 n on
        add     a,a
        add     a,c
        add     a,a
        ld      c,a
        ld      b,6
        ld      a,ZXN_SCREEN_PAGE

; What follows the sounds at the end of the .nex: the two pictures, and then the woodcuts (tools/sounds.py: attach()).
; In: b pieces of 8 KB from piece c on, into the pages from a on.  Out: hl = 1, or 0 when they are not there
        PUBLIC  read_pieces
read_pieces:
        ld      (ps_now),a
        add     a,b
        ld      (ps_end),a
        ld      hl,0
        ld      a,(_nex_file)
        inc     a
        ret     z
        push    ix
        push    iy
        di
        im      1                       ; for NextZXOS, as in sounds.asm: the music holds its notes, and the sound effect stops
        nextreg $C0,0
        ld      a,$83
        out     ($6B),a
        ld      l,c
        add     hl,hl                   ; 8192 * c is 256 * 32 * c
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,(screens_at + 1)
        add     hl,de
        ld      b,0
        ld      c,h
        ld      d,l
        ld      a,(screens_at)
        ld      e,a                     ; bcde = where
        ld      ix,0                    ; (from the beginning, for esxDOS and for NextZXOS)
        ld      iy,$5C3A
        ld      l,0
        ld      a,(_nex_file)
        rst     8
        defb    $9F                     ; F_SEEK
        jr      c,ps_out
ps_page:
        ld      a,(ps_now)
        nextreg $57,a
        ld      ix,$E000
        ld      iy,$5C3A
        ld      bc,8192
        ld      a,(_nex_file)
        rst     8
        defb    $9D                     ; F_READ
        jr      c,ps_out
        ld      a,b
        cp      $20
        scf
        jr      nz,ps_out
        ld      hl,ps_now
        inc     (hl)
        ld      a,(ps_end)
        cp      (hl)
        jr      nz,ps_page
        or      a
ps_out: di
        pop     iy
        pop     ix
        ld      hl,0
        jr      c,ps_done
        inc     l
ps_done:
        push    hl
        call    pages_back
        call    music_go
        pop     hl
        ret
ps_end:         defb    0
ps_now:         defb    0
        PUBLIC  screens_at
screens_at:     defm    "TITL"
