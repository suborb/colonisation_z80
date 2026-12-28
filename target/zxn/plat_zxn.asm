; ZX Spectrum Next platform: Layer 2 (256x192, a byte a pixel: the pixel's palette entry).  Implements src/plat.h.
;
; Layer 2 is in 8 KB pages from ZXN_SCREEN_PAGE (16 KB bank 9, where NextReg $12 puts it by default), 32 lines of 256 bytes to a page.
; A 16x16 tile at a multiple of 16 lines is therefore inside one page: the page is mapped into MMU slot 7 ($E000, NextReg $57) while
; a tile is drawn.  The pictures are the atlas, 32 to an 8 KB page from ZXN_ATLAS_PAGE, whose page is mapped into slot 6 ($C000, NextReg $56).
; Both slots' own pages (the code bank's) are put back after.  The routines here, the variables and the stack are all below $C000.

        SECTION code_user

        defc    ZXN_SCREEN_PAGE = 18
        defc    ZXN_ATLAS_PAGE = 40     ; the atlas's first 8 KB page: banks 20 to 22 (tools/mkdata.py, target/zxn/data.asm)
        defc    CODE_PAGE_G = 70        ; (and G: bank 35)
        defc    CODE_PAGE_F = 68        ; (and F: bank 34)
        defc    CODE_PAGE_E = 66        ; (and of code bank E: bank 33)
        defc    CODE_PAGE_D = 62        ; (the first page of code bank D: bank 31)
        defc    CODE_PAGE = 50          ; slots 6 and 7 hold a code bank, assembled at $C000: A is bank 25 (pages 50 and 51: the colony screen and the economy), B bank 24
                                        ; (pages 48 and 49: Europe, the status line, the computer's units), C bank 23 (46 and 47: the Congress), D bank 31 (62 and 63: the natives).  code_page is the one there now.  The atlas, art and screen pages are mapped over it only inside the routines here, which are below $C000
        defc    TRANSPARENT = $E3       ; the pixel value of a sprite's transparent pixels (tools/mknext.py)

        INCLUDE "build/zxn/data/atlas.inc"     ; PIC_COAST (tools/mkdata.py)
        EXTERN  _palette                ; 256 palette entries, two bytes each (data.asm)

; void plat_init(void): 28 MHz, the palette, Layer 2 shown
        PUBLIC  _plat_init
_plat_init:
        nextreg $07,3                   ; CPU speed 28 MHz
        ld      a,CODE_PAGE - 2         ; (the palette is in code bank B)
        nextreg $56,a
        nextreg $57,CODE_PAGE - 1
        nextreg $43,%00010000           ; Layer 2's first palette is the one written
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
        ld      bc,$123B                ; Layer 2 on (256x192 is the default mode), over the ULA screen
        ld      a,2
        out     (c),a
        jp      pages_back              ; slot 6: the code bank (the loader leaves another page there)

; The destination of a cell: maps the cell's Layer 2 page into slot 7 and gives its first line's address.  In: the smallc arguments
; (tx, ty, n) are on the stack above a return address and the caller's, that is at sp+4.. (two calls deep: this one and the caller).
; Out: de = the destination of line 0, c = n.  tx 0 to 15, ty 0 to 11: the 16 lines of 16 pixels go to Layer 2
; line 16*ty, column 16*tx.  Line 16*ty is line 16*(ty&1) of page ZXN_SCREEN_PAGE + ty/2, which is at $E000 + $1000*(ty&1) in slot 7.
cell_dest:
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

; void plat_code(uint8_t b): code bank A (0), B (1), C (2), D (3), E (4), F (5), G (6), H (7), I (8) or J (9) in slots 6 and 7 from now on
        PUBLIC  _plat_code
_plat_code:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        cp      3
        jr      z,code_d
        jr      nc,code_efg             ; (and H and I, banks 36 and 37, after G)
        add     a,a
        neg
        add     a,CODE_PAGE
        jr      code_set
code_efg:                               ; (E, F, G, H, I and J are one after the other)
        add     a,a
        add     a,CODE_PAGE_E - 8
        jr      code_set
code_d: ld      a,CODE_PAGE_D
code_set:
        ld      (code_page),a

; Puts the code bank back in slots 6 and 7.
pages_back:
        ld      a,(code_page)
        nextreg $56,a
        inc     a
        nextreg $57,a
        ret

code_page:      defb    CODE_PAGE

; void plat_tile(uint8_t tx, uint8_t ty, uint8_t pic) __smallc: atlas picture `pic`, opaque
        PUBLIC  _plat_tile
_plat_tile:
        call    cell_dest
        call    pic_src
        ld      a,16
pt_line:
        push    de
        ld      bc,16
        ldir
        pop     de
        inc     d                       ; the next line is 256 bytes on
        dec     a
        jr      nz,pt_line
        jp      pages_back

; void plat_sprite(uint8_t tx, uint8_t ty, uint8_t pic) __smallc: atlas picture `pic`; pixels of TRANSPARENT are not drawn
        PUBLIC  _plat_sprite
_plat_sprite:
        call    cell_dest
        call    pic_src
        ld      c,16                    ; lines
ps_line:
        push    de
        ld      b,16
ps_pixel:
        ld      a,(hl)
        inc     hl
        cp      TRANSPARENT
        jr      z,ps_skip
        ld      (de),a
ps_skip:
        inc     de
        djnz    ps_pixel
        pop     de
        inc     d
        dec     c
        jr      nz,ps_line
        jp      pages_back

; void plat_quad(uint8_t tx, uint8_t ty, uint8_t pq) __smallc
; pq = coast piece (0-27) + 32 * quadrant (0 TL, 1 TR, 2 BL, 3 BR).  The 28 pieces are four to an atlas picture from PIC_COAST, 64 bytes (8 lines of 8) each;
; the 8x8 goes to the quadrant of the cell, pixels of TRANSPARENT are not drawn.
        PUBLIC  _plat_quad
_plat_quad:
        call    cell_dest
        ld      a,c
        rlca
        rlca
        rlca
        and     3                       ; the quadrant
        ld      b,a
        and     1
        jr      z,pq_left
        ld      a,e
        add     a,8                     ; the right half: 8 columns on
        ld      e,a
pq_left:
        bit     1,b
        jr      z,pq_top
        ld      a,d
        add     a,8                     ; the bottom half: 8 lines (8 * 256 bytes) on
        ld      d,a
pq_top:
        ld      a,c
        and     31                      ; the piece
        ld      b,a
        and     3
        rrca
        rrca                            ; (piece & 3) * 64
        push    af
        ld      a,b
        srl     a
        srl     a                       ; piece / 4: the picture it is in
        add     a,PIC_COAST
        ld      c,a
        call    pic_src                 ; hl = the start of that picture (l = 0)
        pop     af
        ld      l,a                     ; hl = the piece
        ld      c,8
pq_line:
        push    de
        ld      b,8
pq_pixel:
        ld      a,(hl)
        inc     hl
        cp      TRANSPARENT
        jr      z,pq_skip
        ld      (de),a
pq_skip:
        inc     de
        djnz    pq_pixel
        pop     de
        inc     d
        dec     c
        jr      nz,pq_line
        jp      pages_back

; void plat_flag(uint8_t tx, uint8_t ty, uint8_t colour) __smallc: a 5x5 flag in the cell's top left corner: an edge of palette entry 1 (black)
; round three lines of `colour`.  The five columns never leave the cell's 256-byte line (16*tx + 4 is at most 244), so only l changes along a line.
        PUBLIC  _plat_flag
_plat_flag:
        call    cell_dest
        ex      de,hl                   ; hl = the first line's address
        ld      b,c                     ; b = the fill
        ld      c,1                     ; c = the edge
        ld      e,l                     ; e = the column's low byte, for the start of each line
        call    pf_edge
        call    pf_mid
        call    pf_mid
        call    pf_mid
        call    pf_edge
        jp      pages_back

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

; void plat_char(uint8_t col, uint8_t row, uint8_t ch, uint8_t ink, uint8_t paper) __smallc
; The ROM's character set (8 bytes a character from $3D00 for character 32, bit 7 the left pixel) drawn in ink and paper into the 8x8 cell (col, row) of Layer 2.
; Row r is line 8r: page ZXN_SCREEN_PAGE + r/4, line 8*(r&3) of the page.  Uses all registers.
        PUBLIC  _plat_char
_plat_char:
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
        ld      a,e
        srl     a
        srl     a
        add     a,ZXN_SCREEN_PAGE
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
        rlca
        ld      e,a                     ; de = $E000 + 256 * 8 * (row & 3) + 8 * col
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
        ld      bc,$3D00
        add     hl,bc                   ; hl = the glyph in the ROM
        ld      c,8                     ; lines
pch_line:
        ld      a,(hl)
        inc     hl
        ld      (pch_byte),a
        push    de
        ld      b,8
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

pch_ink:        defb    0
pch_paper:      defb    0
pch_byte:       defb    0

; void plat_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour) __smallc: a rectangle of pixels, w = 0 meaning 256
        PUBLIC  _plat_fill
_plat_fill:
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
        add     a,ZXN_SCREEN_PAGE
        nextreg $57,a
        ld      a,d
        and     31
        add     a,$E0
        ld      d,a
        ld      a,(pb_x)
        ld      e,a
        ret

; void plat_blit(uint8_t x, uint8_t y, const uint8_t *desc) __smallc: the sprite whose descriptor (page, offset low, offset high, w, h) is at desc.  The descriptor may be
; in slot 6, which the sprite's page replaces, so it is read first.
        PUBLIC  _plat_blit
_plat_blit:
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
        ld      b,a
pbl_pix:
        ld      a,(hl)
        inc     hl
        cp      TRANSPARENT
        jr      z,pbl_skip
        ld      (de),a
pbl_skip:
        inc     e
        djnz    pbl_pix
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

; uint16_t plat_keys(void): the keys held now.  Low byte the eight directions as DIR_*: W north, E north-east, D east, C south-east, X south, Z south-west, A west, Q north-west
; (the letters round S make a compass).  High byte: Space select, T end turn, B build a colony, Enter open / look, S ships, G good, L load, U unload.
        PUBLIC  _plat_keys
        EXTERN  _more_keys
_plat_keys:
        ld      d,0                     ; directions
        ld      e,0                     ; actions
        ld      bc,$FBFE                ; Q W E R T
        in      a,(c)
        bit     1,a
        jr      nz,pk1
        set     0,d                     ; W: north
pk1:    bit     2,a
        jr      nz,pk2
        set     1,d                     ; E: north-east
pk2:    bit     0,a
        jr      nz,pk3
        set     7,d                     ; Q: north-west
pk3:    bit     4,a
        jr      nz,pk4
        set     1,e                     ; T: end turn
pk4:    ld      b,$FD                   ; A S D F G
        in      a,(c)
        bit     1,a
        jr      nz,pk4s
        set     4,e                     ; S: ships
pk4s:   bit     4,a
        jr      nz,pk4g
        set     5,e                     ; G: the next good
pk4g:
        bit     2,a
        jr      nz,pk5
        set     2,d                     ; D: east
pk5:    bit     0,a
        jr      nz,pk6
        set     6,d                     ; A: west
pk6:    ld      b,$FE                   ; Caps Z X C V
        in      a,(c)
        bit     1,a
        jr      nz,pk7
        set     5,d                     ; Z: south-west
pk7:    bit     2,a
        jr      nz,pk8
        set     4,d                     ; X: south
pk8:    bit     3,a
        jr      nz,pk9
        set     3,d                     ; C: south-east
pk9:    ld      b,$7F                   ; B N M Sym Space
        in      a,(c)
        bit     0,a
        jr      nz,pk10
        set     0,e                     ; Space: select
pk10:   bit     4,a
        jr      nz,pk11
        set     2,e                     ; B: build
pk11:   ld      b,$BF                   ; H J K L Enter
        in      a,(c)
        bit     0,a
        jr      nz,pk12
        set     3,e                     ; Enter
pk12:   bit     1,a
        jr      nz,pk13
        set     6,e                     ; L: load
pk13:   ld      b,$DF                   ; Y U I O P
        in      a,(c)
        bit     3,a
        jr      nz,pk14
        set     7,e                     ; U: unload
pk14:   cpl
        and     3                       ; P, O
        ld      (_more_keys),a
        ld      h,e
        ld      l,d
        ret

; void plat_frame(void): returns as raster line 192 (the first below the picture) starts.  Interrupts are off, so the line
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
