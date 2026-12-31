; ZX Spectrum Next platform: Layer 2 (256x192, a byte a pixel: the pixel's palette entry).  Implements src/plat.h.
;
; Layer 2 is in 8 KB pages from ZXN_SCREEN_PAGE (16 KB bank 9, where NextReg $12 puts it by default), 32 lines of 256 bytes to a page.
; A 16x16 tile at a multiple of 16 lines is therefore inside one page: the page is mapped into MMU slot 7 ($E000, NextReg $57) while
; a tile is drawn.  The pictures are the atlas, 32 to an 8 KB page from ZXN_ATLAS_PAGE, whose page is mapped into slot 6 ($C000, NextReg $56).
; Both slots' own pages (the code bank's) are put back after.  The routines here, the variables and the stack are all below $C000.

        SECTION code_user

        defc    ZXN_SCREEN_PAGE = 18
        defc    ZXN_ATLAS_PAGE = 40     ; the atlas's first 8 KB page: banks 20 to 22 (tools/mkdata.py, target/zxn/data.asm)
        defc    CODE_PAGE = 50          ; slots 6 and 7 hold a code bank, assembled at $C000: A is bank 25 (pages 50 and 51: the colony screen and the economy), B bank 24
                                        ; (pages 48 and 49: Europe, the status line, the computer's units), C bank 23 (46 and 47: the Congress), D bank 31 (62 and 63: the natives).  code_page is the one there now.  The atlas, art and screen pages are mapped over it only inside the routines here, which are below $C000
        defc    TRANSPARENT = $E3       ; the pixel value of a sprite's transparent pixels (tools/mknext.py)

        EXTERN  _quiet
        EXTERN  _palette                ; 256 palette entries, two bytes each (data.asm)

; void plat_init(void): 28 MHz, the palette, Layer 2 shown
        PUBLIC  _plat_init
_plat_init:
        nextreg $07,3                   ; CPU speed 28 MHz
        nextreg $57,95                  ; (the palette is in the page off the screen, until something is drawn there)
        ld      a,%00100000             ; the first sprite palette, for a unit that slides (its pens 1 and 2 are the pointer's black and white too), ...
        call    pi_palette
        ld      a,%00010000             ; ... and Layer 2's first
        call    pi_palette
        jr      pi_on
pi_palette:
        nextreg $43,a
        nextreg $40,0                   ; from entry 0
        ld      hl,_palette
        ld      bc,512
pi_loop:
        ld      a,(hl)
        inc     hl
        nextreg $44,a
        dec     bc
        ld      a,b
        or      c
        jr      nz,pi_loop
        ret
pi_on:  ld      bc,$123B                ; Layer 2 on (256x192 is the default mode), over the ULA screen
        ld      a,2
        out     (c),a
        xor     a
        out     ($FE),a                 ; a black border
        ld      bc,$243B                ; the Next's other AYs on (NextReg $08 bit 1), the first of them chosen, on both sides
        ld      a,$08
        out     (c),a
        inc     b
        in      a,(c)
        or      2
        out     (c),a
        ld      bc,$FFFD
        ld      a,c
        or      2
        out     (c),a
        call    pages_back              ; slot 6: the code bank (the loader leaves another page there)

; ---- The music (target/zxn/player.asm): interrupts are for nothing else.  The Next's own interrupt mode 2 (NextReg $C0) takes the frame's vector from I * 256 + 22 plus the top three bits
; of $C0, so a table of one entry does; the ROM's handler never runs, and the ROM may be paged out.
; plat_file_open turns this off, and plat_file_close on again: NextZXOS has the ROM's interrupts on in its calls.
music_go:
        di
        push    af
        ld      a,frame_vector / 256
        ld      i,a
        im      2
        nextreg $C0,(frame_vector % 256) & $E0 | 1
        nextreg $C4,1                   ; the frame's interrupt and no other
        nextreg $C5,0
        nextreg $C6,0
        pop     af
        ei
        ret

; once a frame.  Whatever is in slots 6 and 7, and whichever NextReg somebody is about to read, stays as it is
        PUBLIC  frame_interrupt
frame_interrupt:
        push    af
        push    bc
        push    de
        push    hl
        push    ix
        ld      bc,$243B
        in      l,(c)
        ld      a,$56
        out     (c),a
        inc     b
        in      d,(c)
        dec     b
        inc     a
        out     (c),a
        inc     b
        in      e,(c)
        dec     b
        out     (c),l
        push    de
        nextreg $56,2
        nextreg $57,3
        call    tune_tick
        nextreg $56,0
        nextreg $57,1
        call    snd_tick
        pop     de
        ld      a,d
        nextreg $56,a
        ld      a,e
        nextreg $57,a
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        ei
        reti

; void plat_tune(uint8_t page, uint16_t off) __smallc: plays the tune packed there, from its beginning
        PUBLIC  _plat_tune
_plat_tune:
        pop     bc
        pop     de                      ; off
        pop     hl                      ; page
        push    hl
        push    de
        push    bc
        di
        nextreg $56,2
        nextreg $57,3
        ld      a,l
        call    tune_start
        call    pages_back
        ei
        ret

; void plat_sound(uint8_t n)
        PUBLIC  _plat_sound
_plat_sound:
        pop     bc
        pop     hl
        push    hl
        push    bc
        di
        nextreg $56,0
        nextreg $57,1
        ld      a,l
        call    snd_start
        jp      pages_back

        PUBLIC  _nex_file
_nex_file:      defb    255             ; the handle of the game's own file: the loader writes it here (tools/sounds.py: attach())
        PUBLIC  music_go
        EXTERN  snd_tick
        EXTERN  snd_start
        PUBLIC  _tune_on
_tune_on:       defb    0
        EXTERN  tune_tick
        EXTERN  tune_start
        EXTERN  frame_vector

; The destination of a cell: maps the cell's Layer 2 page into slot 7 and gives its first line's address.  In: the smallc arguments
; (tx, ty, n) are on the stack above a return address and the caller's, that is at sp+4.. (two calls deep: this one and the caller).
; Out: de = the destination of line 0, c = n.  tx 0 to 15, ty 0 to 11: the 16 lines of 16 pixels go to Layer 2
; line 16*ty, column 16*tx.  Line 16*ty is line 16*(ty&1) of page ZXN_SCREEN_PAGE + ty/2, which is at $E000 + $1000*(ty&1) in slot 7.
        PUBLIC  _view_on
_view_on:       defb    0
cell_dest:
        xor     a
        ld      (_view_on),a
        ld      hl,4
        add     hl,sp
        ld      c,(hl)                  ; n
        inc     hl
        inc     hl
        ld      a,(hl)                  ; ty
        inc     hl
        inc     hl
        ld      b,(hl)                  ; tx
        ld      e,a
        srl     a
        add     a,ZXN_SCREEN_PAGE
        nextreg $57,a
        ld      a,e
        and     1
        rlca
        rlca
        rlca
        rlca                            ; $10 for an odd row (the high byte of $1000)
        add     a,$E0
        ld      d,a
        ld      a,b
        rlca
        rlca
        rlca
        rlca
        ld      e,a                     ; de = $E000 + $1000*(ty&1) + 16*tx
        ret

; The picture n (in c): maps its atlas page into slot 6 and gives its address in hl (the page is n/32, the picture 256*(n&31) into it; the atlas has
; 192 pictures in 6 pages).
pic_src:
        ld      a,c
        rlca
        rlca
        rlca
        and     7                       ; n / 32
        add     a,ZXN_ATLAS_PAGE
        nextreg $56,a
        ld      a,c
        and     31
        add     a,$C0
        ld      h,a
        ld      l,0
        ret

; uint8_t plat_find(const uint8_t *p, uint8_t v, uint8_t from, uint8_t n) __smallc: the index of the first v from p[from] on, below n, or 255
        PUBLIC  _plat_find
_plat_find:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; n
        inc     hl
        inc     hl
        ld      e,(hl)                  ; from
        inc     hl
        inc     hl
        ld      d,(hl)                  ; v
        inc     hl
        inc     hl
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a                     ; p
        ld      a,c
        ld      b,c                     ; (n again)
        sub     e
        jr      c,find_none
        jr      z,find_none
        ld      c,a                     ; how many
        ld      a,d
        ld      d,0
        add     hl,de
        ld      e,b
        ld      b,d
        cpir
        jr      nz,find_none
        ld      a,e
        sub     c
        dec     a                       ; n - 1 - how many are left
        ld      l,a
        ld      h,0
        ret
find_none:
        ld      hl,255
        ret

; A call of a __banked function: the compiler makes it `call banked_call` with the function's address and the first of its bank's two pages after it, four bytes, and the arguments on the stack above.
; This takes the place of z88dk's own (libsrc/target/zxn/far/zxn_banked_call.asm), which enables interrupts and does not know of code_page.
; Who called and the page that was there go to a stack of their own, so that the function finds its arguments where it expects them.
        PUBLIC  banked_call
        defc    MOST_CALLS = 24         ; __banked calls inside one another (tools/game_check.py measures it)
banked_call:
        pop     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      c,(hl)
        inc     hl
        inc     hl                      ; hl = where to go on, de = the function, c = its page
        push    de
        ex      de,hl
        ld      hl,(calls_top)
        ld      (hl),e
        inc     hl
        ld      (hl),d
        inc     hl
        ld      a,(code_page)
        ld      (hl),a
        inc     hl
        ld      (calls_top),hl
        ld      a,c
        call    code_set
        pop     hl
        call    call_hl
        push    hl                      ; (the result is in hl, or dehl)
        ld      hl,(calls_top)
        dec     hl
        ld      a,(hl)
        dec     hl
        ld      b,(hl)
        dec     hl
        ld      c,(hl)
        ld      (calls_top),hl
        call    code_set
        pop     hl
        push    bc
        ret
call_hl:
        jp      (hl)

code_set:
        ld      (code_page),a
; Puts the code bank back in slots 6 and 7.
        PUBLIC  pages_back
pages_back:
        ld      a,(code_page)
        nextreg $56,a
        inc     a
        nextreg $57,a
        ret

; the small picture of character a, copied to hl, which goes on by 8: here in the main code, as the font takes the place of half the code bank
small_glyph:
        ex      de,hl
        sub     32
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      bc,$C000
        add     hl,bc
        nextreg $56,FONT_PAGE
        ld      bc,8
        ldir
        ex      de,hl
        jr      pages_back

small_glyphs:   defs    32
code_page:      defb    CODE_PAGE
calls_top:      defw    calls
        SECTION bss_user
        PUBLIC  calls
calls:  defs    3 * MOST_CALLS
        SECTION code_user

; void plat_tile(uint8_t tx, uint8_t ty, uint8_t pic) __smallc: atlas picture `pic`, opaque
        PUBLIC  _plat_tile
_plat_tile:
        call    cell_dest
        call    pic_src
        ld      a,16
pt_line:
        push    de
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        pop     de
        inc     d                       ; the next line is 256 bytes on
        dec     a
        jp      nz,pt_line
        jp      pages_back

; void plat_sprite(uint8_t tx, uint8_t ty, uint8_t pic) __smallc: atlas picture `pic`; pixels of TRANSPARENT are not drawn
        PUBLIC  _plat_sprite
_plat_sprite:
        call    cell_dest
        call    pic_src
        ld      bc,256                  ; pixels
ps_line:
        push    de
        ld      a,TRANSPARENT
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        ldix                            ; (hl) to (de), unless it is a
        pop     de
        inc     d
        ld      a,b
        or      c
        jp      nz,ps_line
        jp      pages_back

; void plat_piece(uint8_t tx, uint8_t ty, uint8_t piece) __smallc: a piece of the atlas's last page (tools/mkdata.py make_pieces()), its pixels of TRANSPARENT not drawn
        PUBLIC  _plat_piece
_plat_piece:
        call    cell_dest
        nextreg $56,ZXN_ATLAS_PAGE + 5
        ld      l,c
        ld      h,0
        add     hl,hl
        ld      b,h
        ld      c,l
        add     hl,hl
        add     hl,bc                   ; 6 bytes each
        ld      a,h
        add     a,$C0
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
        ld      l,a                     ; its pixels
pp_line:
        push    bc
        push    de
        ld      b,0
        ld      a,TRANSPARENT
        ldirx
        pop     de
        pop     bc
        inc     d
        djnz    pp_line
        jp      pages_back

; void plat_line(uint8_t from_x, uint8_t from_y, uint8_t to_x, uint8_t to_y) __smallc: moves 256 - from_x - to_x pixels of a line of Layer 2; from_x or to_x is 0
        PUBLIC  _plat_line
_plat_line:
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
        ld      a,b
        and     31
        or      $E0
        ld      d,a
        ld      a,c
        and     31
        or      $C0
        ld      h,a
        ld      a,b
        call    line_page
        nextreg $57,a
        ld      a,c
        call    line_page
        nextreg $56,a
        ld      bc,256
        ld      a,e
        add     a,l
        jr      z,pl_whole
        neg
        ld      c,a
        ld      b,0
pl_whole:
        ld      a,e
        or      a
        jr      z,pl_left
        ld      e,255                   ; to the right: the last pixel first
        ld      l,c
        dec     l
        lddr
        jp      pages_back
pl_left:
        ldir
        jp      pages_back
line_page:
        rlca
        rlca
        rlca
        and     7
        add     a,ZXN_SCREEN_PAGE
        ret

; void plat_flag(uint8_t tx, uint8_t ty, uint8_t colour) __smallc: a 5x5 flag in the cell's top left corner: an edge of palette entry 1 (black)
; round three lines of `colour`.  The five columns never leave the cell's 256-byte line (16*tx + 4 is at most 244), so only l changes along a line.
        PUBLIC  _plat_flag
_plat_flag:
        call    cell_dest
        ex      de,hl                   ; hl = the first line's address
        ld      b,c                     ; b = the fill
        ld      c,1                     ; c = the edge
        ld      e,l                     ; e = the column's low byte, for the start of each line
        bit     7,b
        jr      nz,pf_large
        call    pf_edge
        call    pf_mid
        call    pf_mid
        call    pf_mid
        call    pf_edge
        jp      pages_back

pf_large:                               ; LARGE_FLAG: 7x7, for a letter
        res     7,b
        ld      d,5
        call    pl_edge
pl_mids:
        call    pl_mid
        dec     d
        jr      nz,pl_mids
        call    pl_edge
        jp      pages_back
pl_edge:
        ld      a,c
        jr      pl_row
pl_mid: ld      a,b
pl_row: ld      (hl),c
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
        ld      (hl),c
        ld      l,e
        inc     h
        ret

pf_edge:                                ; five edge pixels, then the start of the next line
        ld      (hl),c
        inc     l
        ld      (hl),c
        inc     l
        ld      (hl),c
        inc     l
        ld      (hl),c
        inc     l
        ld      (hl),c
        ld      l,e
        inc     h
        ret

pf_mid:                                 ; edge, three fill, edge
        ld      (hl),c
        inc     l
        ld      (hl),b
        inc     l
        ld      (hl),b
        inc     l
        ld      (hl),b
        inc     l
        ld      (hl),c
        ld      l,e
        inc     h
        ret

; void plat_cursor(uint8_t tx, uint8_t ty, uint8_t colour) __smallc: a one pixel outline of the cell in `colour` (a palette entry)
        PUBLIC  _plat_cursor
_plat_cursor:
        call    cell_dest               ; de = line 0, c = colour
        ld      b,16
pc_top:
        ld      a,c
        ld      (de),a
        inc     e
        djnz    pc_top                  ; 16 pixels (the column byte never carries: 16*tx + 15 <= 255)
        ld      a,e
        sub     16
        ld      e,a
        inc     d
        ld      b,14
pc_side:
        ld      a,c
        ld      (de),a                  ; the left pixel
        ld      a,e
        add     a,15
        ld      l,a
        ld      h,d
        ld      (hl),c                  ; the right pixel
        inc     d
        djnz    pc_side
        ld      b,16
pc_bottom:
        ld      a,c
        ld      (de),a
        inc     e
        djnz    pc_bottom
        jp      pages_back

; Row r is line 8r: page ZXN_SCREEN_PAGE + r/4, line 8*(r&3) of the page.  Uses all registers.
; void plat_small(uint8_t col, uint8_t row, uint8_t ch, uint8_t ink, uint8_t paper) __smallc: character ch in the small letters (target/zxn/font_4x8.bin), in the 4x8 cell (col 0-63, row)
        PUBLIC  _plat_small
        defc    FONT_PAGE = 65
_plat_small:
        ld      a,(_quiet)              ; (ui.c steps through a list without showing it)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; paper
        ld      (pch_paper),a
        inc     hl
        inc     hl
        ld      a,(hl)                  ; ink
        ld      (pch_ink),a
        inc     hl
        inc     hl
        ld      c,(hl)                  ; the character
        inc     hl
        inc     hl
        ld      e,(hl)                  ; row
        inc     hl
        inc     hl
        ld      b,(hl)                  ; col
        call    glyph_at
        ld      c,8                     ; lines
        jr      pch_line

glyph_at:                               ; letter c for row e, column b: hl = its lines, de = where they go
        ld      a,e
        srl     a
        srl     a
        ld      hl,pb_page + 1          ; (plat_aside())
        add     a,(hl)
        nextreg $57,a
        ld      a,e
        and     3
        rlca
        rlca
        rlca                            ; 8 * (row & 3): the line in the page, so the high byte of the offset
        add     a,$E0
        ld      d,a
        ld      a,b
        rlca
        rlca
        ld      e,a                     ; de = $E000 + 256 * 8 * (row & 3) + 4 * col
        ld      a,c
        sub     32
        jr      c,pch_space
        cp      96
        jr      c,pch_glyph
pch_space:
        xor     a
pch_glyph:
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl                   ; 8 * (ch - 32)
        ld      a,FONT_PAGE
        nextreg $56,a
        ld      bc,$C000
        add     hl,bc                   ; hl = the glyph
        ret

pch_line:
        ld      a,(hl)
        inc     hl
        ld      (pch_byte),a
        push    de
        ld      b,4
pch_bit:
        ld      a,(pch_byte)
        rlca
        ld      (pch_byte),a            ; (the carry is the pixel: loads do not change it)
        ld      a,(pch_ink)
        jr      c,pch_put
        ld      a,(pch_paper)
pch_put:
        ld      (de),a
        inc     e
        djnz    pch_bit
        pop     de
        inc     d
        dec     c
        jr      nz,pch_line
        jp      pages_back

; void plat_sign(uint8_t col, uint8_t row, uint8_t ch, uint8_t ink) __smallc: the same over what is there, with a black edge that stays in the cell
        PUBLIC  _plat_sign
_plat_sign:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      (sg_above),a
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; ink
        ld      (pch_ink),a
        inc     hl
        inc     hl
        ld      c,(hl)                  ; the character
        inc     hl
        inc     hl
        ld      e,(hl)                  ; row
        inc     hl
        inc     hl
        ld      b,(hl)                  ; col
        call    glyph_at
        ld      b,8                     ; lines
sg_line:
        push    bc
        ld      a,(hl)
        and     $F0
        ld      c,a                     ; c = the letter's pixels
        rrca
        ld      b,a
        ld      a,c
        add     a,a
        or      b
        ld      b,a
        ld      a,(sg_above)
        or      b
        inc     hl
        or      (hl)                    ; (after the last line another letter's first, which is empty)
        ld      b,a                     ; b = those beside one, above or below
        ld      a,c
        ld      (sg_above),a
        push    de
        push    hl
        ld      h,4
sg_bit:
        sla     b
        ld      a,1                     ; (black)
        rl      l                       ; (keeps the carry: is it at the edge?)
        sla     c
        jr      nc,sg_edge
        ld      a,(pch_ink)
        jr      sg_put
sg_edge:
        bit     0,l
        jr      z,sg_next
sg_put:
        ld      (de),a
sg_next:
        inc     e
        dec     h
        jr      nz,sg_bit
        pop     hl
        pop     de
        inc     d
        pop     bc
        djnz    sg_line
        jp      pages_back
sg_above:       defb    0

pch_ink:        defb    0
pch_paper:      defb    0
pch_byte:       defb    0

; void plat_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour) __smallc: a rectangle of pixels, w = 0 meaning 256
        PUBLIC  _plat_fill
_plat_fill:
        ld      a,(_quiet)              ; (ui.c steps through a list without showing it)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; colour
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (pb_h),a                ; h
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (pb_w),a                ; w
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (pb_y),a                ; y
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (pb_x),a                ; x
pfl_row:
        ld      a,(pb_h)
        or      a
        jr      z,pfl_done
        dec     a
        ld      (pb_h),a
        ld      a,(pb_y)
        cp      192
        jr      nc,pfl_done
        call    pb_line
        ld      a,(pb_w)
        ld      b,a
pfl_pix:
        ld      a,c
        ld      (de),a
        inc     e
        djnz    pfl_pix
        ld      a,(pb_y)
        inc     a
        ld      (pb_y),a
        jr      pfl_row
pfl_done:
        jp      pages_back

; Maps the Layer 2 page of line (pb_y) into slot 7 and gives de = the address of pixel (pb_x, pb_y) there.  Keeps bc and hl.
pb_line:
        ld      a,(pb_y)
        ld      d,a
        srl     a
        srl     a
        srl     a
        srl     a
        srl     a                       ; y / 32
pb_page:
        add     a,ZXN_SCREEN_PAGE       ; (plat_aside() writes here)
        nextreg $57,a
        ld      a,d
        and     31
        add     a,$E0
        ld      d,a
        ld      a,(pb_x)
        ld      e,a
        ret

; void plat_aside(uint8_t on)
        PUBLIC  _plat_aside
_plat_aside:
        ld      a,l
        or      a
        ld      a,ZXN_SCREEN_PAGE
        jr      z,as_set
        ld      a,95
as_set: ld      (pb_page + 1),a
        ret

; void plat_slide_start(void): the cell off the screen (SPARE_ROW) is the sliding picture: pattern 17, sprite 0, under the bar and the pointer
        PUBLIC  _plat_slide_start
_plat_slide_start:
        nextreg $56,95
        ld      bc,$303B
        ld      a,17
        out     (c),a
        ld      hl,$C000
        ld      de,16 * 256 + $5B
pss_line:
        ld      b,16
        ld      c,e
pss_pixel:
        outi                            ; (it counts b down)
        jr      nz,pss_pixel
        ld      l,b
        inc     h
        dec     d
        jr      nz,pss_line
        jp      pages_back

; void plat_slide(uint8_t x, uint8_t y, uint8_t show) __smallc
        PUBLIC  _plat_slide
_plat_slide:
        ld      hl,2
        add     hl,sp
        ld      e,(hl)                  ; show
        inc     hl
        inc     hl
        ld      a,(hl)
        add     a,32
        ld      d,a                     ; y
        inc     hl
        inc     hl
        ld      bc,$303B
        xor     a
        out     (c),a
        ld      a,(hl)
        add     a,32
        ld      bc,$57
        out     (c),a
        out     (c),d
        ld      a,0
        rla
        out     (c),a                   ; x's top bit
        ld      a,e
        rrca
        and     $80
        or      17
        out     (c),a                   ; pattern 17
        ret

; void plat_blit(uint8_t x, uint8_t y, const uint8_t *desc) __smallc: the sprite whose descriptor (page, offset low, offset high, w, h) is at desc.  The descriptor may be
; in slot 6, which the sprite's page replaces, so it is read first.
        PUBLIC  _plat_blit
_plat_blit:
        ld      a,(_quiet)              ; (ui.c steps through a list without showing it)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; de = the descriptor
        inc     hl
        ld      a,(hl)
        ld      (pb_y),a
        inc     hl
        inc     hl
        ld      a,(hl)
        ld      (pb_x),a
        ex      de,hl                   ; hl = the descriptor
        ld      a,(hl)                  ; page
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; de = offset in the page
        inc     hl
        ld      b,(hl)                  ; w
        inc     hl
        ld      c,(hl)                  ; h
        ld      (pb_h),bc               ; pb_h = h, pb_w = w
        nextreg $56,a
        ld      a,d
        add     a,$C0
        ld      h,a
        ld      l,e                     ; hl = the sprite's first pixel
pbl_row:
        ld      a,(pb_h)
        or      a
        jr      z,pbl_done
        dec     a
        ld      (pb_h),a
        ld      a,(pb_y)
        cp      192
        jr      nc,pbl_done
        call    pb_line
        ld      a,(pb_w)
        ld      c,a
        ld      b,0
        or      a
        jr      nz,pbl_pix
        inc     b                       ; (0: 256)
pbl_pix:
        ld      a,TRANSPARENT
        ldirx                           ; the bytes that are not a
        ld      a,(pb_y)
        inc     a
        ld      (pb_y),a
        jr      pbl_row
pbl_done:
        jp      pages_back

pb_h:   defb    0                       ; (pb_h and pb_w are written together: keep them in this order)
pb_w:   defb    0
pb_x:   defb    0
pb_y:   defb    0

; void plat_unpack(uint8_t page, uint16_t off, uint8_t to) __smallc: zx0 data at offset off of page `page`, unpacked into page `to`
        EXTERN  asm_dzx0_standard
        PUBLIC  _plat_unpack
_plat_unpack:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        nextreg $57,a
        inc     hl
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      a,(hl)
        add     a,$C0
        ld      d,a
        inc     hl
        ld      a,(hl)
        nextreg $56,a
        ex      de,hl                   ; hl = the packed bytes
        ld      de,$E000
        call    asm_dzx0_standard
        jp      pages_back

; void plat_peek(uint8_t page, uint16_t off, uint8_t *dest, uint16_t len) __smallc: len bytes of 8 KB page `page` from offset off, copied to dest
        PUBLIC  _plat_peek
_plat_peek:
        call    page_args
        ldir
        jp      pages_back

; void plat_poke(uint8_t page, uint16_t off, const uint8_t *src, uint16_t len) __smallc: the same the other way
        PUBLIC  _plat_poke
_plat_poke:
        call    page_args
        ex      de,hl
        ldir
        jp      pages_back

; The arguments of plat_peek and plat_poke (one call deeper): maps the page into slot 6; bc = len, de = the memory address, hl = the address in the page
page_args:
        ld      hl,10
        add     hl,sp
        ld      a,(hl)
        nextreg $56,a
        ld      hl,4
        add     hl,sp
        ld      c,(hl)
        inc     hl
        ld      b,(hl)                  ; len
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; the memory address
        inc     hl
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a                     ; off
        ld      a,h
        add     a,$C0
        ld      h,a
        ret

; void plat_clear(uint8_t colour): the whole of Layer 2 (six 8 KB pages) set to a palette entry
        PUBLIC  _plat_clear
_plat_clear:
        xor     a
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      c,(hl)
        ld      b,6
        ld      a,ZXN_SCREEN_PAGE
pcl_page:
        nextreg $57,a
        push    af
        ld      hl,$E000
        ld      de,$E001
        ld      (hl),c
        push    bc
        ld      bc,$1FFF
        ldir
        pop     bc
        pop     af
        inc     a
        djnz    pcl_page
        jp      pages_back

; void plat_frame(void): returns as raster line 192 (the first below the picture) starts.  The interrupt is the music's, so the line
; is polled: NextReg $1F is the low byte of the line being drawn (the Next has under 320 lines, so 192 is reached once a frame).
        PUBLIC  _plat_frame
_plat_frame:
        ld      bc,$243B
        ld      a,$1F
        out     (c),a
        inc     b                       ; $253B: the register's value
pf_leave:
        in      a,(c)                   ; if the line is 192 already, wait for it to pass (a frame is not skipped)
        cp      192
        jr      z,pf_leave
pf_wait:
        in      a,(c)
        cp      192
        jr      nz,pf_wait
        ret

; ---- Saved games: esxDOS calls (RST 8), which NextZXOS and esxDOS both answer.  The ROM is in slots 0 and 1 and its system variables are untouched, as they expect; the calls may use any register and
; may turn interrupts on.
        defc    F_OPEN = $9A
        defc    F_CLOSE = $9B
        defc    F_READ = $9D
        defc    F_WRITE = $9E
        defc    F_UNLINK = $AD
        defc    F_RENAME = $B0

file_name:      defm    "colony1.sav"
                defb    0
file_new:       defm    "colony.new"
                defb    0
file_handle:    defb    0
file_writing:   defb    0
        PUBLIC  _file_error
_file_error:    defb    0

; uint8_t plat_file_open(uint8_t slot, uint8_t write)
        PUBLIC  _plat_file_open
_plat_file_open:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; write
        ld      (file_writing),a
        inc     hl
        inc     hl
        ld      c,(hl)                  ; slot
        call    music_hold
        ld      hl,opened
        push    hl                      ; (where file_end returns to)
        ld      hl,file_name + 6
        ld      b,a
        ld      a,'1'
        add     a,c
        ld      (hl),a
        ld      a,b
        or      a
        ld      hl,file_name
        ld      b,$01                   ; read what is there
        jr      z,pfo_go
        ld      hl,file_new
        ld      b,$0E                   ; write a new file, in place of any old one
pfo_go: push    ix
        push    iy
        push    hl
        pop     ix
        ld      iy,$5C3A
        ld      a,'*'
        rst     8
        defb    F_OPEN
        ld      (file_handle),a
        jr      file_end

opened: ld      a,l
        or      a
        ret     nz
        jp      music_go                ; (it is not open)

; uint8_t plat_file_read(uint8_t *to, uint8_t len): all of it, or 0
        PUBLIC  _plat_file_read
_plat_file_read:
        call    file_args
        push    ix
        push    iy
        push    hl
        pop     ix
        ld      iy,$5C3A
        ld      a,(file_handle)
        push    bc
        rst     8
        defb    F_READ
        jr      file_count

; uint8_t plat_file_write(const uint8_t *from, uint8_t len)
        PUBLIC  _plat_file_write
_plat_file_write:
        call    file_args
        push    ix
        push    iy
        push    hl
        pop     ix
        ld      iy,$5C3A
        ld      a,(file_handle)
        push    bc
        rst     8
        defb    F_WRITE
file_count:                             ; bc: how many bytes it did; on the stack: how many it should have
        pop     hl
        jr      c,file_end
        or      a
        sbc     hl,bc
        jr      z,file_end
        scf
file_end:                               ; carry: it went wrong
        ld      (_file_error),a         ; (then this says why: an esxDOS error number)
        di
        pop     iy
        pop     ix
        ld      hl,0
        ret     c
        inc     l
        ret

file_args:                              ; hl = the memory, bc = the length (one call deeper)
        ld      hl,4
        add     hl,sp
        ld      c,(hl)
        ld      b,0
        inc     hl
        inc     hl
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        ret

; uint8_t plat_file_close(uint8_t keep)
        PUBLIC  _plat_file_close
_plat_file_close:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)
        ld      hl,music_go
        push    hl
        push    ix
        push    iy
        ld      iy,$5C3A
        push    bc
        ld      a,(file_handle)
        rst     8
        defb    F_CLOSE
        pop     bc
        jr      c,file_end
        ld      a,(file_writing)
        and     c
        jr      z,file_end              ; (carry is clear)
        ld      a,'*'
        ld      ix,file_name
        rst     8
        defb    F_UNLINK                ; (it may not exist)
        ld      a,'*'
        ld      ix,file_new
        ld      de,file_name
        rst     8
        defb    F_RENAME
        jr      file_end

        SECTION BANK_34                 ; with its only caller's caller, src/disk.c

music_hold:                             ; keeps a and bc; hl is lost
        di
        push    af
        push    bc
        im      1
        nextreg $C0,0
        ld      a,$83                   ; no sound effect either: the DMA stops
        out     ($6B),a
        ld      l,$FE                   ; the volumes to 0: the second AY's, then the first's
mh_chip:
        ld      bc,$FFFD
        out     (c),l
        ld      h,8
mh_next:
        ld      b,$FF
        out     (c),h
        ld      b,$BF
        xor     a
        out     (c),a
        inc     h
        ld      a,h
        cp      11
        jr      nz,mh_next
        inc     l
        jr      nz,mh_chip
        pop     bc
        pop     af
        ret

; ---- The front end's part (src/ui.c), in its code bank L with it: the keyboard, the mouse, the pointer and the bar over the picture.
        SECTION BANK_23

; void plat_shrink(uint8_t x, uint8_t y, uint8_t step) __smallc: the cell off the screen (SPARE_ROW, the start of page 95) to pixel (x, y), one pixel of `step` each way.
; This is in a code bank, so the pages go where the ROM is (the frame's interrupt has no need of it)
        PUBLIC  _plat_shrink
_plat_shrink:
        xor     a
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; step
        ld      (ks_col+1),a
        ld      (ks_row+1),a
        srl     a
        ld      (ks_first+1),a
        ld      c,a
        inc     hl
        inc     hl
        ld      b,(hl)                  ; y
        inc     hl
        inc     hl
        ld      e,(hl)                  ; x
        ld      h,c                     ; hl = line step / 2 of the cell: a line is 256 bytes
        nextreg $50,95
ks_line:
        ld      a,b
        rlca
        rlca
        rlca
        and     7
        add     a,ZXN_SCREEN_PAGE
        nextreg $51,a
        ld      a,b
        and     31
        or      $20
        ld      d,a                     ; de = the pixel, in $2000-$3FFF
        push    de
ks_first:
        ld      a,0
ks_pixel:
        ld      l,a
        ld      c,(hl)
        ex      af,af'
        ld      a,c
        ld      (de),a
        ex      af,af'
        inc     e
ks_col: add     a,0
        cp      16
        jr      c,ks_pixel
        pop     de
        inc     b
        ld      a,h
ks_row: add     a,0
        ld      h,a
        cp      16
        jr      c,ks_line
ks_end: nextreg $50,$FF
        nextreg $51,$FF
        ret

; void plat_grow(uint8_t x, uint8_t y) __smallc: that cell to pixel (x, y), 24x24: every second pixel and every second line twice
        PUBLIC  _plat_grow
_plat_grow:
        xor     a
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      b,(hl)                  ; y
        inc     hl
        inc     hl
        ld      e,(hl)                  ; x
        ld      hl,0
        nextreg $50,95
kg_again:
        ld      c,1                     ; (an odd line is still to come once more)
kg_line:
        ld      a,b
        rlca
        rlca
        rlca
        and     7
        add     a,ZXN_SCREEN_PAGE
        nextreg $51,a
        ld      a,b
        and     31
        or      $20
        ld      d,a
        push    de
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
        pop     de
        inc     b
        bit     0,h
        jr      z,kg_next
        dec     c
        jr      z,kg_line
kg_next:
        inc     h
        bit     4,h
        jr      z,kg_again
        jr      ks_end

        SECTION BANK_24
; The strip of target/zxn/strip.c, 256 x 16 pixels in the border below the picture: sprites and patterns 18 to 33.
; void strip_send(void): their patterns, from the page off the screen (where the ROM is: this is in a code bank)
        PUBLIC  _strip_send
_strip_send:
        nextreg $50,95
        ld      bc,$303B
        ld      a,18
        out     (c),a
        ld      hl,0
        ld      c,$5B
sp_sprite:
        push    hl
        ld      d,16
sp_line:
        push    hl
        ld      b,16
sp_pixel:
        outi                            ; (it counts b down)
        jr      nz,sp_pixel
        pop     hl
        inc     h
        dec     d
        jr      nz,sp_line
        pop     hl
        ld      a,l
        add     a,16
        ld      l,a
        jr      nz,sp_sprite
        nextreg $50,$FF
        ret

; void rom_page(uint8_t page) __z88dk_fastcall: the page at $0000 (255: the ROM)
        PUBLIC  _rom_page
_rom_page:
        ld      a,l
        nextreg $50,a
        ret

; void strip_show(uint8_t on) __z88dk_fastcall
        PUBLIC  _strip_show
_strip_show:
        ld      a,l
        rrca
        and     $80
        or      18
        ld      e,a                     ; shown, and the pattern
        ld      bc,$303B
        ld      a,18
        out     (c),a
        ld      c,$57
        ld      d,224                   ; y: just under the picture
        ld      hl,32
st_sprite:
        out     (c),l                   ; x
        out     (c),d
        out     (c),h                   ; x's top bit
        out     (c),e
        inc     e
        ld      a,l
        add     a,16
        ld      l,a
        jr      nc,st_same
        inc     h
st_same:
        cp      32
        jr      nz,st_sprite
        ret

        SECTION BANK_31
; void plat_edge(uint8_t x, uint8_t y) __smallc: that cell's picture in black, one pixel larger on every side, for the picture itself to be drawn over
        PUBLIC  _plat_edge
_plat_edge:
        ld      hl,2
        add     hl,sp
        ld      b,(hl)                  ; y
        inc     hl
        inc     hl
        ld      a,(hl)                  ; x
        ld      (ke_x + 1),a
        nextreg $50,95
        dec     b
        ld      c,3                     ; three times: a line higher, there, a line lower
ke_pass:
        push    bc
        ld      h,0
ke_line:
        ld      a,b
        rlca
        rlca
        rlca
        and     7
        add     a,ZXN_SCREEN_PAGE
        nextreg $51,a
        ld      a,b
        and     31
        or      $20
        ld      d,a
ke_x:   ld      e,0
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
        nextreg $50,$FF
        nextreg $51,$FF
        ret

        SECTION code_user

; uint8_t plat_shift(void): Caps Shift
        PUBLIC  _plat_shift
_plat_shift:
        ld      bc,$FEFE
        in      a,(c)
        cpl
        and     1
        ld      l,a
        ld      h,0
        ret

; uint8_t plat_arrows(void): the arrows held, as in plat.h: Caps Shift with 5 to 8
        PUBLIC  _plat_arrows
_plat_arrows:
        ld      hl,0
        ld      bc,$FEFE
        in      a,(c)
        rra
        ret     c
        ld      b,$EF                   ; 0 9 8 7 6 from bit 0
        in      a,(c)
        cpl
        and     $1C
        rrca
        ld      l,a                     ; 2 right, 4 up, 8 down
        ld      b,$F7                   ; 5 is bit 4
        in      a,(c)
        and     $10
        ret     nz
        inc     l
        ret

; uint8_t plat_key(void): the key held now, as in plat.h; 0 for none
        PUBLIC  _plat_key
_plat_key:
        ld      hl,key_table
        ld      bc,$FEFE
        ld      de,0                    ; e = the key, d = the shifts: 1 Caps, 2 Symbol
pk_row: in      a,(c)
        cpl
        push    bc
        ld      b,5
pk_bit: rra
        jr      nc,pk_next
        ld      c,a
        ld      a,(hl)
        cp      3
        jr      nc,pk_key
        or      d
        ld      d,a
        jr      pk_had
pk_key: ld      e,a
pk_had: ld      a,c
pk_next:
        inc     hl
        djnz    pk_bit
        pop     bc
        rlc     b
        jr      c,pk_row                ; (the bit that is 0 comes round into carry after the last row)
        ld      h,0
        ld      a,e
        or      a
        jr      nz,pk_some
        ld      l,a
        ld      a,d
        cp      3                       ; both shifts and nothing else
        ret     nz
        ld      l,5
        ret
pk_some:
        ld      l,a
        bit     1,d
        jr      nz,pk_symbol
        bit     0,d
        ret     z
        cp      'a'
        jr      c,pk_digit
        res     5,l                     ; a capital
        ret
pk_digit:
        ld      l,27
        cp      ' '
        ret     z                       ; Caps and Space: Break
        cp      '1'
        ret     z                       ; Edit
        ld      l,1
        cp      '5'
        ret     z                       ; the cursor keys
        inc     l
        cp      '8'
        ret     z
        inc     l
        cp      '7'
        ret     z
        inc     l
        cp      '6'
        ret     z
        ld      l,8
        cp      '0'
        ret     z                       ; Delete
        ld      l,a
        ret
pk_symbol:
        set     7,l
        ret

key_table:                              ; a half row each, bit 0 first
        defb    1,"zxcv", "asdfg", "qwert", "12345", "09876", "poiuy", 13,"lkjh", ' ',2,"mnb"

        SECTION BANK_40

; void plat_mouse(void): the Kempston mouse's counters, as they are; and its buttons, 1 the left and 2 the right
        PUBLIC  _plat_mouse
        PUBLIC  _mouse_x
        PUBLIC  _mouse_y
        PUBLIC  _mouse_b
_plat_mouse:
        ld      bc,$FBDF
        in      a,(c)
        ld      (_mouse_x),a
        ld      b,$FF
        in      a,(c)
        ld      (_mouse_y),a
        ld      b,$FA
        in      a,(c)
        cpl
        and     3
        ld      c,a                     ; bit 0 the right button, bit 1 the left
        rrca
        and     1
        ld      b,a
        ld      a,c
        and     1
        rlca
        or      b
        ld      (_mouse_b),a
        ret

        SECTION BANK_32                 ; (there is room, after the small letters)
; void plat_pointer_start(void): the sprites' pens, the arrow (pattern 0), the bar's sprites (patterns and sprites 1 to 16) over the picture, the mouse's speed
        defc    PEN_CLEAR = $E3
        PUBLIC  _plat_pointer_start
_plat_pointer_start:
        ld      a,$0A                   ; peripheral 5: the mouse at its default speed
        call    read_reg
        and     $FC
        or      1
        nextreg $0A,a
        ld      a,$43
        call    read_reg
        ld      e,a
        and     $0F
        or      $20                     ; the first sprite palette
        nextreg $43,a
        nextreg $40,1
        nextreg $41,$00                 ; pen 1 black
        nextreg $41,$FF                 ; pen 2 white
        nextreg $41,$49                 ; pen 3 the bar: dark grey
        ld      a,e
        nextreg $43,a
        ld      bc,$303B
        xor     a
        out     (c),a                   ; pattern 0
        ld      hl,arrow_rows
        ld      c,16
ps2_row:
        push    bc
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; the outline
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      b,(hl)                  ; the fill
        inc     hl
        push    hl
        ld      h,b
        ld      l,c
        ld      b,16
ps2_px: ld      a,PEN_CLEAR
        add     hl,hl
        jr      nc,ps2_line
        ld      a,2
ps2_line:
        ex      de,hl
        add     hl,hl
        ex      de,hl
        jr      nc,ps2_put
        cp      2
        jr      z,ps2_put
        ld      a,1
ps2_put:
        out     ($5B),a
        djnz    ps2_px
        pop     hl
        pop     bc
        dec     c
        jr      nz,ps2_row
        ld      bc,$303B
        ld      a,1
        out     (c),a                   ; sprites from 1 on
        ld      e,a
        ld      hl,32
ps2_bar:
        ld      bc,$57
        out     (c),l                   ; x
        ld      a,16
        out     (c),a                   ; y: just over the picture
        out     (c),h                   ; x's top bit
        ld      a,e
        or      $80
        out     (c),a                   ; shown, its pattern
        ld      a,l
        add     a,16
        ld      l,a
        jr      nc,ps2_same
        inc     h
ps2_same:
        inc     e
        ld      a,e
        cp      17
        jr      c,ps2_bar
        ld      a,$15
        call    read_reg
        or      3                       ; sprites shown, over the border too
        nextreg $15,a
        ret

read_reg:                               ; a = NextReg a
        ld      bc,$243B
        out     (c),a
        inc     b
        in      a,(c)
        ret

arrow_rows:                             ; outline, fill: a word each, the leftmost pixel the top bit
        defw    $8000,$0000, $C000,$0000, $A000,$4000, $9000,$6000
        defw    $8800,$7000, $8400,$7800, $8200,$7C00, $8100,$7E00
        defw    $8080,$7F00, $8040,$7F80, $83E0,$7C00, $9200,$6C00
        defw    $A900,$4600, $C900,$0600, $8480,$0300, $0700,$0000

        SECTION BANK_40

; void plat_pointer(uint8_t x, uint8_t y, uint8_t show) __smallc: the arrow's tip (sprite 64, over the bar's and the strip's) at x, y - 16 of the picture
        PUBLIC  _plat_pointer
_plat_pointer:
        ld      bc,$303B
        ld      a,64
        out     (c),a
        ld      hl,2
        add     hl,sp
        ld      e,(hl)                  ; show
        inc     hl
        inc     hl
        ld      a,(hl)
        add     a,16
        ld      d,a                     ; y
        inc     hl
        inc     hl
        ld      a,(hl)
        add     a,32
        ld      bc,$57
        out     (c),a
        out     (c),d
        ld      a,0
        rla
        out     (c),a                   ; x's top bit
        ld      a,e
        rrca
        and     $80
        out     (c),a                   ; pattern 0
        ret

; void plat_bar(const char *text): a line of up to 64 small letters over the picture, white on grey, in the middle of the bar's 16 lines
        PUBLIC  _plat_bar
_plat_bar:
        push    ix
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; de = the text
        ld      bc,$303B
        ld      a,1
        out     (c),a                   ; pattern 1 on
        ld      b,16
pb2_sprite:                             ; four letters
        push    bc
        ld      hl,small_glyphs
        ld      ix,pb2_rules
        ld      b,4
pb2_glyph:
        ld      (ix+0),0
        ld      a,(de)
        or      a
        jr      z,pb2_space             ; (spaces from here on)
        inc     de
        cp      '|'
        jr      nz,pb2_get
        ld      (ix+0),$20              ; a black line down the whole bar
pb2_space:
        ld      a,32
pb2_get:
        inc     ix
        push    bc
        push    de
        call    small_glyph
        pop     de
        pop     bc
        djnz    pb2_glyph
        push    de
        ld      c,0
pb2_line:                               ; c: the line, 0 to 15; the letters are in 4 to 11
        ld      ix,pb2_rules
        ld      a,c
        sub     4
        ld      l,a
        ld      h,0
        ld      de,small_glyphs
        add     hl,de
        ld      b,4
pb2_four:
        push    bc
        ld      a,c
        sub     4
        cp      8
        ld      e,0
        jr      nc,pb2_none
        ld      e,(hl)
pb2_none:
        ld      bc,8
        add     hl,bc                   ; the same line of the next letter
        ld      d,(ix+0)
        inc     ix
        ld      b,4
pb2_px: ld      a,3
        sla     e
        jr      nc,pb2_rule
        ld      a,2
pb2_rule:
        sla     d
        jr      nc,pb2_put
        ld      a,1
pb2_put:
        out     ($5B),a
        djnz    pb2_px
        pop     bc
        djnz    pb2_four
        inc     c
        bit     4,c
        jr      z,pb2_line
        pop     de
        pop     bc
        dec     b
        jp      nz,pb2_sprite
        pop     ix
        ret
pb2_rules:      defs    4

_mouse_x:       defb    0
_mouse_y:       defb    0
_mouse_b:       defb    0

