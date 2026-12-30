; Aquarius+ platform.  Implements src/plat.h: until now the start, the calls between banks, the keyboard, the mouse and the text; pictures are only
; coloured cells and letters (the tables of tools/aqplus.py), and there is no sound and no file but colony.dat.
;
; Memory: $0000 the bootstrap (z88dk's), $0200 the stack, $1000-$7FFF the program and its variables, $8000 bank 5 (data.asm), $C000 a code bank or what is read.
; What the routines here read from slot 3 has gone while another page is there; slot 2 is also taken by plat_unpack.
;
; The screen: 80 x 25 characters of 8 x 8 (half as wide as high).  The game's 256 x 192 pixels are columns 8 to 71 and rows 1 to 24; the bar is row 0.

        SECTION code_user
        INCLUDE "target/aquarius/def/aqplus.def"

        defc    P_VCTRL = $E0
        defc    P_SPRITE = $E4          ; and $E5 to $E9: x, its top bit, y, the pattern, the attributes
        defc    P_PALETTE = $EA
        defc    P_LINE = $EC
        defc    P_BANK2 = $F2
        defc    P_BANK3 = $F3
        defc    P_SYSTEM = $FB
        defc    P_KEYS = $FF
        defc    VIDEO_PAGE = 20
        defc    CHARS_PAGE = 21
        defc    MAIN2 = 58              ; what is in slot 2 but for plat_unpack: bank 5
        defc    TEXT = $F000            ; in slot 3, when bit 6 of its register is set
        defc    SHOW = $69              ; text, 80 columns, sprites, the border the last character's; bit 7: the colours are at TEXT and not the letters
        defc    CMD_GETMOUSE = $0C
        defc    CMD_OPEN = $10
        defc    CMD_READ = $12
        defc    CMD_CLOSEALL = $1F

        EXTERN  __esp_send_cmd
        EXTERN  __esp_send_byte
        EXTERN  __esp_send_bytes
        EXTERN  __esp_read_byte
        EXTERN  __esp_read_bytes
        EXTERN  _quiet

; void plat_init(void): the speed, the text's letters and colours, the banks from colony.dat
        PUBLIC  _plat_init
_plat_init:
        di
        in      a,(P_SYSTEM)
        or      $0C                     ; 28 MHz; the machine's own Z80 (the menu's setting) goes at 7
        and     $0F
        out     (P_SYSTEM),a
        ld      a,CHARS_PAGE
        out     (P_BANK3),a
        ld      hl,chars
        ld      de,$C000
        ld      bc,2048
        ldir
        ld      hl,text_palette
        ld      bc,32 * 256
pi_pen: ld      a,c
        out     (P_PALETTE),a
        ld      a,(hl)
        out     (P_PALETTE + 1),a
        inc     hl
        inc     c
        djnz    pi_pen
        ld      b,64                    ; no sprites
pi_sprite:
        ld      a,b
        dec     a
        out     (P_SPRITE),a
        xor     a
        out     (P_SPRITE + 5),a
        djnz    pi_sprite
        ld      a,SHOW
        out     (P_VCTRL),a
        ld      a,$40 | MAIN2 + 1       ; all of the text: spaces on black
        out     (P_BANK3),a
        ld      c,' '
        call    text_all
        ld      a,SHOW | $80
        out     (P_VCTRL),a
        ld      c,0
        call    text_all
        ld      a,SHOW
        out     (P_VCTRL),a
        ld      hl,dat_name
        ld      bc,dat_name_end - dat_name
        call    file_open
        jp      m,pi_failed
        ld      (dat_file),a
        ld      hl,dat_pages
pi_page:
        ld      a,(hl)
        or      a
        jr      z,pi_loaded
        inc     hl
        push    hl
        out     (P_BANK3),a
        ld      a,CMD_READ
        call    __esp_send_cmd
        ld      a,(dat_file)
        call    __esp_send_byte
        xor     a
        call    __esp_send_byte
        ld      a,$40
        call    __esp_send_byte
        call    __esp_read_byte
        or      a
        jp      m,pi_failed
        call    __esp_read_byte
        ld      c,a
        call    __esp_read_byte
        ld      b,a
        ld      hl,$C000
        call    __esp_read_bytes
        bit     7,h                     ; all 16 KB: hl has gone round to 0
        pop     hl
        jr      z,pi_page
pi_failed:                              ; colony.dat is not there, or too short
        ld      hl,failed
        ld      de,TEXT + 80 + 8
        ld      a,$40 | MAIN2 + 1
        out     (P_BANK3),a
        ld      bc,failed_end - failed
        push    bc
        ldir
        ld      a,SHOW | $80
        out     (P_VCTRL),a
        pop     bc
        ld      hl,TEXT + 80 + 8
pi_white:
        ld      (hl),WHITE_PEN << 4
        cpi
        jp      pe,pi_white
        ld      a,SHOW
        out     (P_VCTRL),a
        halt
pi_loaded:
        ld      a,CMD_CLOSEALL
        call    __esp_send_cmd
        jp      __esp_read_byte

text_all:
        ld      hl,TEXT
        ld      de,TEXT + 1
        ld      (hl),c
        ld      bc,2047
        ldir
        ret

file_open:                              ; the name at hl, bc bytes with its 0, to read: a = its number, or minus why not
        ld      a,CMD_OPEN
        call    __esp_send_cmd
        xor     a
        call    __esp_send_byte
        call    __esp_send_bytes
        call    __esp_read_byte
        or      a
        ret

dat_name:       defm    "colony.dat"
                defb    0
dat_name_end:
failed:         defm    "colony.dat could not be read"
failed_end:
dat_file:       defb    0

; void plat_restart(void): the bootstrap once more, which reads the program again
        PUBLIC  _plat_restart
_plat_restart:
        di
        ld      a,CMD_CLOSEALL
        call    __esp_send_cmd
        call    __esp_read_byte
        ld      a,MAIN2 + 1
        out     (P_BANK3),a
        jp      $0080

; ---- a call of a __banked function: four bytes after `call banked_call`: its address, its page, 0.  See the Next's.
        PUBLIC  banked_call
        defc    MOST_CALLS = 24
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
        in      a,(P_BANK3)
        ld      (hl),a
        inc     hl
        ld      (calls_top),hl
        ld      a,c
        out     (P_BANK3),a
        pop     hl
        call    call_hl
        push    hl                      ; (the result is in hl, or dehl)
        ld      hl,(calls_top)
        dec     hl
        ld      a,(hl)
        out     (P_BANK3),a
        dec     hl
        ld      b,(hl)
        dec     hl
        ld      c,(hl)
        ld      (calls_top),hl
        pop     hl
        push    bc
        ret
call_hl:
        jp      (hl)
calls_top:      defw    calls

; ---- what is in the other pages.  The game's pages are the Next's, of 8 KB
; In: a = such a page, de = an offset.  Out: a = the page here, de = the address in slot 3; carry when it is not in the memory
find_page:
        srl     a
        jr      nc,fp_even
        set     5,d                     ; the upper half
fp_even:
        ld      hl,page_of
        add     a,l
        ld      l,a
        jr      nc,fp_same
        inc     h
fp_same:
        ld      a,d
        or      $C0
        ld      d,a
        ld      a,(hl)
        cp      1
        ret

; void plat_peek(uint8_t page, uint16_t off, uint8_t *dest, uint16_t len) __smallc
        PUBLIC  _plat_peek
_plat_peek:
        call    page_args
        ret     c
        ldir
        jr      page_back

; void plat_poke(uint8_t page, uint16_t off, const uint8_t *src, uint16_t len) __smallc
        PUBLIC  _plat_poke
_plat_poke:
        call    page_args
        ret     c
        ex      de,hl
        ldir
page_back:
        ld      a,(page_was)
        out     (P_BANK3),a
        ret

page_args:                              ; bc = len, de = the memory, hl = the address in the page, which is there; or carry
        in      a,(P_BANK3)
        ld      (page_was),a
        ld      hl,10
        add     hl,sp
        ld      a,(hl)
        dec     hl
        ld      d,(hl)
        dec     hl
        ld      e,(hl)
        call    find_page
        ret     c
        out     (P_BANK3),a
        push    de
        ld      hl,6
        add     hl,sp
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        pop     hl
        or      a
        ret

; void plat_unpack(uint8_t page, uint16_t off, uint8_t to) __smallc: the page `to` comes into slot 2 for this
        EXTERN  asm_dzx0_standard
        PUBLIC  _plat_unpack
_plat_unpack:
        in      a,(P_BANK3)
        ld      (page_was),a
        ld      hl,6
        add     hl,sp
        ld      a,(hl)
        dec     hl
        ld      d,(hl)
        dec     hl
        ld      e,(hl)
        push    hl
        call    find_page
        pop     hl
        ret     c
        push    de
        ld      b,a
        dec     hl
        dec     hl
        ld      a,(hl)
        ld      de,0
        call    find_page
        pop     hl                      ; the packed bytes
        ret     c
        out     (P_BANK2),a
        ld      a,b
        out     (P_BANK3),a
        res     6,d                     ; $8000 or $A000
        call    asm_dzx0_standard
        ld      a,MAIN2
        out     (P_BANK2),a
        jr      page_back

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

; void plat_frame(void): returns as the first line below the picture starts
        PUBLIC  _plat_frame
_plat_frame:
        in      a,(P_LINE)
        cp      216
        jr      z,_plat_frame
pf_wait:
        in      a,(P_LINE)
        cp      216
        jr      nz,pf_wait
        ret

; ---- the text.  Between text_on and text_off the letters are in slot 3 at TEXT, and nothing may be read from a code bank above $F000
text_on:
        in      a,(P_BANK3)
        ld      (page_was),a
        or      $40
        out     (P_BANK3),a
        ret

; letter b in colours c (ink, paper) at hl.  Keeps all but a
text_put:
        ld      (hl),b
text_colour:
        ld      a,SHOW | $80
        out     (P_VCTRL),a
        ld      (hl),c
        ld      a,SHOW
        out     (P_VCTRL),a
        ret

; the same, but the paper stays
text_over:
        ld      (hl),b
text_ink:
        ld      a,SHOW | $80
        out     (P_VCTRL),a
        ld      a,(hl)
        xor     c
        and     $0F
        xor     c
        ld      (hl),a
        ld      a,SHOW
        out     (P_VCTRL),a
        ret

; hl = the address of the game's row a (0 to 23), column e (0 to 63).  Uses d
cell_at:
        inc     a
        ld      l,a
        add     a,a
        add     a,a
        add     a,l
        ld      l,a                     ; 5 * the row, at most 120
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      a,e
        add     a,8
        ld      e,a
        ld      d,TEXT / 256
        add     hl,de
        ret

pen:                                    ; a = the text's colour for the Next's colour a.  Keeps the rest
        push    hl
        ld      hl,pen_of
        add     a,l
        ld      l,a
        jr      nc,pen_same
        inc     h
pen_same:
        ld      a,(hl)
        pop     hl
        ret

; void plat_small(uint8_t col, uint8_t row, uint8_t ch, uint8_t ink, uint8_t paper) __smallc
        PUBLIC  _plat_small
_plat_small:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; paper
        call    pen
        ld      c,a
        inc     hl
        inc     hl
        ld      a,(hl)                  ; ink
        call    pen
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        or      c
        ld      c,a
        inc     hl
        inc     hl
        ld      b,(hl)
        inc     hl
        inc     hl
        ld      a,(hl)                  ; row
        inc     hl
        inc     hl
        ld      e,(hl)                  ; col
        cp      24
        ret     nc
        call    cell_at
        call    text_on
        call    text_put
        jp      page_back

; void plat_letter(uint8_t x, uint8_t row, uint8_t ch, uint8_t ink) __smallc: over what is there
        PUBLIC  _plat_letter
_plat_letter:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; ink
        call    pen
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        ld      c,a
        inc     hl
        inc     hl
        ld      b,(hl)                  ; ch
        inc     hl
        inc     hl
        ld      a,(hl)                  ; row
        inc     hl
        inc     hl
        ld      e,(hl)                  ; x
        srl     e
        srl     e
        cp      24
        ret     nc
        call    cell_at
        call    text_on
        call    text_over
        jp      page_back

; void plat_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour) __smallc: the cells that are all inside
        PUBLIC  _plat_fill
_plat_fill:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        call    pen
        or      WHITE_PEN << 4
        ld      c,a                     ; the colours
        inc     hl
        inc     hl
        ld      b,(hl)                  ; h
        inc     hl
        inc     hl
        ld      d,(hl)                  ; w
        inc     hl
        inc     hl
        ld      a,(hl)                  ; y
        inc     hl
        inc     hl
        ld      e,(hl)                  ; x
; the same in registers: x in e, y in a, w in d (0: 256), h in b, the colours in c
fill:
        ld      l,a
        add     a,b
        jr      nc,fl_low
        ld      a,192
fl_low: cp      193
        jr      c,fl_in
        ld      a,192
fl_in:  rrca
        rrca
        rrca
        and     31
        ld      h,a                     ; the row after the last
        ld      a,l
        add     a,7
        rrca
        rrca
        rrca
        and     31
        ld      l,a                     ; the first row
        ld      a,h
        sub     l
        ret     z
        ret     c
        ld      b,a                     ; rows
        ld      a,d
        add     a,e
        rra                             ; (the carry is 256)
        srl     a
        inc     d
        dec     d
        jr      nz,fl_wide
        set     6,a                     ; w was 0
fl_wide:
        ld      h,a                     ; the column after the last
        ld      a,e
        add     a,3
        rra
        srl     a
        ld      e,a                     ; the first column
        ld      a,h
        sub     e
        ret     z
        ret     c
        ld      d,a                     ; columns
        ld      a,l
        push    de
        call    cell_at
        pop     de
        call    text_on
        ld      e,b
        push    hl
        push    de
        ld      a,' '
        call    fl_all
        pop     de
        pop     hl
        ld      a,SHOW | $80
        out     (P_VCTRL),a
        ld      a,c
        call    fl_all
        ld      a,SHOW
        out     (P_VCTRL),a
        jp      page_back
fl_all:                                 ; d columns and e rows of a.  Keeps c
        push    hl
        ld      b,d
fl_cell:
        ld      (hl),a
        inc     hl
        djnz    fl_cell
        pop     hl
        push    de
        ld      de,80
        add     hl,de
        pop     de
        dec     e
        jr      nz,fl_all
        ret

; void plat_clear(uint8_t colour)
        PUBLIC  _plat_clear
_plat_clear:
        xor     a
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        call    pen
        or      WHITE_PEN << 4
        ld      c,a
        ld      de,0
        ld      b,192
        xor     a
        jp      fill

; void plat_bar(const char *text): up to 64 letters in the row over the picture
        PUBLIC  _plat_bar
_plat_bar:
        pop     bc
        pop     de
        push    de
        push    bc
        ld      hl,TEXT + 8
        ld      c,64
pb_next:
        ld      a,(de)                  ; (the text may be in a code bank, but not as high as TEXT: tools/aqplus.py looks)
        or      a
        jr      z,pb_space
        inc     de
        ld      b,a
        jr      pb_put
pb_space:
        ld      b,' '
pb_put: push    bc
        ld      c,WHITE_PEN << 4 | BAR_PEN
        call    text_on
        call    text_put
        call    page_back
        pop     bc
        inc     hl
        dec     c
        jr      nz,pb_next
        ret

; ---- the pictures, for now: a square is 4 x 2 cells
        PUBLIC  _view_on
_view_on:       defb    0

square_args:                            ; (one call deeper) c = the picture, hl = the square's first cell; carry when it is not on the screen
        xor     a
        ld      (_view_on),a
        ld      hl,4
        add     hl,sp
        ld      c,(hl)
        inc     hl
        inc     hl
        ld      a,(hl)
        inc     hl
        inc     hl
        ld      e,(hl)
        cp      12
        ccf
        ret     c
        add     a,a
        sla     e
        sla     e
        call    cell_at
        call    text_on
        or      a
        ret

look:                                   ; de = the four bytes of picture c in `looks`
        push    hl
        ld      l,c
        ld      h,0
        add     hl,hl
        add     hl,hl
        ld      de,looks
        add     hl,de
        ex      de,hl
        pop     hl
        ret

; void plat_tile(uint8_t tx, uint8_t ty, uint8_t pic) __smallc
        PUBLIC  _plat_tile
_plat_tile:
        call    square_args
        jr      c,tile_spare
        call    look
        ld      a,(de)
        ld      c,a
        ld      b,' '
        call    pt_row
        ld      de,80 - 4
        add     hl,de
        call    pt_row
        jp      page_back
pt_row: call    text_put
        inc     hl
        call    text_put
        inc     hl
        call    text_put
        inc     hl
        call    text_put
        inc     hl
        ret
tile_spare:                             ; the cell off the screen, for plat_shrink
        call    look
        ld      a,(de)
        ld      (spare),a
        ret
spare:  defb    0

; void plat_sprite(uint8_t tx, uint8_t ty, uint8_t pic) __smallc: its two letters in the middle of the square
        PUBLIC  _plat_sprite
_plat_sprite:
        call    square_args
        ret     c
        call    look
        inc     hl
        ld      a,(de)
        ld      c,a
        inc     de
        ld      a,(de)
        inc     de
        or      a
        ld      a,(de)
        ld      b,a
        inc     de
        ld      a,(de)
        jr      nz,sp_over
        call    sp_first
        call    text_put
        jp      page_back
sp_first:
        push    af
        call    text_put
        pop     af
        ld      b,a
        inc     hl
        ret
sp_over:
        push    af
        call    text_over
        pop     af
        ld      b,a
        inc     hl
        call    text_over
        jp      page_back

; void plat_flag(uint8_t tx, uint8_t ty, uint8_t colour) __smallc
        PUBLIC  _plat_flag
_plat_flag:
        call    square_args
        ret     c
        ld      a,c
        call    pen
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        ld      c,a
        ld      b,127
        call    text_over
        jp      page_back

; void plat_cursor(uint8_t tx, uint8_t ty, uint8_t colour) __smallc: brackets round the square
        PUBLIC  _plat_cursor
_plat_cursor:
        call    square_args
        ret     c
        ld      a,c
        call    pen
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        ld      c,a
        ld      de,80
        add     hl,de
        ld      b,'['
        call    text_over
        inc     hl
        inc     hl
        inc     hl
        ld      b,']'
        call    text_over
        jp      page_back

; void plat_line(uint8_t from_x, uint8_t from_y, uint8_t to_x, uint8_t to_y) __smallc: the picture is moved by whole squares, so every eighth line is a row
        PUBLIC  _plat_line
_plat_line:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; to_y
        and     7
        ret     nz
        ld      a,(hl)
        inc     hl
        inc     hl
        ld      e,(hl)                  ; to_x
        inc     hl
        inc     hl
        ld      c,(hl)                  ; from_y
        inc     hl
        inc     hl
        ld      b,(hl)                  ; from_x
        push    bc
        push    de
        srl     e
        srl     e
        call    line_cell
        pop     de
        pop     bc
        push    hl                      ; to
        push    de
        ld      e,b
        srl     e
        srl     e
        ld      a,c
        call    line_cell               ; hl = from
        pop     de
        ld      a,e
        add     a,b
        rrca
        rrca
        and     63
        neg
        add     a,64
        ld      c,a
        ld      b,0                     ; how many
        ld      a,e
        pop     de
        call    text_on
        or      a
        push    bc
        push    de
        push    hl
        call    pl_move
        ld      a,SHOW | $80
        out     (P_VCTRL),a
        pop     hl
        pop     de
        pop     bc
        call    pl_move
        ld      a,SHOW
        out     (P_VCTRL),a
        jp      page_back
line_cell:                              ; of line a, column e
        rrca
        rrca
        rrca
        and     31
        jp      cell_at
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

; void plat_shrink(uint8_t x, uint8_t y, uint8_t step) __smallc: that cell's colour, where a letter's corner is
        PUBLIC  _plat_shrink
_plat_shrink:
        xor     a
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      a,16
        ld      b,(hl)                  ; step
ks_size:
        srl     b
        jr      c,ks_sized
        srl     a
        jr      ks_size
ks_sized:
        cp      8
        jr      nc,ks_big
        ld      a,8
ks_big: ld      b,a                     ; how high, at least a letter
        srl     a
        cp      8
        jr      z,ks_wide
        ld      a,4
ks_wide:
        add     a,a
        ld      d,a
        ld      a,b
        cp      16
        jr      z,ks_go
        ld      d,8
ks_go:  inc     hl
        inc     hl
        ld      a,(hl)                  ; y
        inc     hl
        inc     hl
        ld      e,(hl)                  ; x
        ld      c,a
        and     7
        ret     nz
        ld      a,e
        and     3
        ret     nz
        ld      a,(spare)
        ld      l,a
        ld      a,c
        ld      c,l
        jp      fill

; void plat_blit(uint8_t x, uint8_t y, const uint8_t *desc) __smallc: only the wood, a colour
        PUBLIC  _plat_blit
_plat_blit:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        pop     bc
        pop     hl                      ; desc
        pop     de                      ; e = y
        ld      a,e
        pop     de                      ; e = x
        push    de
        push    de
        push    hl
        push    bc
        ld      b,a                     ; (the two arguments pushed back for the caller to drop need not be right)
        ld      a,(hl)
        cp      WOOD_PAGE
        ret     nz
        inc     hl
        ld      c,(hl)
        inc     hl
        push    hl
        ld      h,(hl)
        ld      l,c
        push    bc
        ld      bc,-WOOD_AT
        add     hl,bc
        jr      nc,bl_other
        ld      bc,-WOOD_LEN
        add     hl,bc
        jr      c,bl_other
        pop     bc
        pop     hl
        inc     hl
        ld      d,(hl)                  ; w
        inc     hl
        ld      a,(hl)                  ; h
        cp      8
        jr      nc,bl_high
        ld      a,8                     ; (a line at a time: the first stands for the row)
bl_high:
        ld      c,a
        ld      a,b
        ld      b,c
        ld      c,WHITE_PEN << 4 | WOOD_PEN
        ld      h,a
        and     7
        ret     nz
        ld      a,h
        jp      fill
bl_other:
        pop     bc
        pop     hl
        ret

; void plat_piece(...): not yet
        PUBLIC  _plat_piece
_plat_piece:
        ret

; uint8_t plat_screen(uint8_t n): not yet
        PUBLIC  _plat_screen
_plat_screen:
        ld      hl,0
        ret

; ---- no sound yet
        PUBLIC  _plat_tune
        PUBLIC  _plat_sound
        PUBLIC  _tune_on
_plat_tune:
_plat_sound:
        ret
_tune_on:       defb    0

; ---- no saved games yet
        PUBLIC  _plat_file_open
        PUBLIC  _plat_file_read
        PUBLIC  _plat_file_write
        PUBLIC  _plat_file_close
        PUBLIC  _file_error
_plat_file_open:
_plat_file_read:
_plat_file_write:
_plat_file_close:
        ld      hl,0
        ret
_file_error:    defb    0

; ---- the keyboard: a PC's keys in the Aquarius's matrix, 8 rows by port $FF and the upper half of the address, a bit that is 0 is held
; uint8_t plat_key(void): as in plat.h.  Ctrl and Alt do what Symbol Shift does on the Next; Esc comes as Ctrl and C
        PUBLIC  _plat_key
_plat_key:
        ld      hl,key_table
        ld      bc,$FE00 | P_KEYS
        ld      e,0
pk_row: in      a,(c)
        cpl
        push    bc
        ld      b,8
pk_bit: rrca
        jr      nc,pk_next
        ld      d,(hl)
        inc     d
        dec     d
        jr      z,pk_next
        ld      e,d
pk_next:
        inc     hl
        djnz    pk_bit
        pop     bc
        rlc     b
        jr      c,pk_row                ; (c after the last: the 0 has come round)
        ld      b,$7F
        in      a,(c)
        cpl
        ld      d,a                     ; bit 4 Shift, 5 Ctrl, 6 Alt
        ld      l,e
        ld      h,0
        ld      a,l
        or      a
        ret     z
        bit     5,d
        jr      z,pk_alt
        cp      'c'
        jr      nz,pk_symbol
        ld      l,27
        ret
pk_alt: bit     6,d
        jr      nz,pk_symbol
        bit     4,d
        ret     z
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        res     5,l                     ; a capital
        ret
pk_symbol:
        set     7,l
        ret
key_table:                              ; K_LEFT 1, K_RIGHT 2, K_UP 3, K_DOWN 4, K_BOTH 5 (the menu key); with $80, what the apostrophe, full stop and hyphen are on the Next
        defb    0, 8, $80 | '7', 13, 0, $80 | 'm', 0, 8
        defb    $80 | 'j', 0, '0', 'p', 'l', 0, 3, 2
        defb    '9', 'o', 'k', 'm', 'n', 'j', 1, 4
        defb    '8', 'i', '7', 'u', 'h', 'b', 0, 0
        defb    '6', 'y', 'g', 'v', 'c', 'f', 0, 0
        defb    '5', 't', '4', 'r', 'd', 'x', 0, 0
        defb    '3', 'e', 's', 'z', ' ', 'a', 5, 0
        defb    '2', 'w', '1', 'q', 0, 0, 0, 0

; ---- the mouse: the ESP32 says where it is on the 320 x 200 screen; the game wants counters.  They begin where its pointer does (px and py of game.c), and go at most 127 a frame
; void plat_mouse(void)
        PUBLIC  _plat_mouse
        PUBLIC  _mouse_x
        PUBLIC  _mouse_y
        PUBLIC  _mouse_b
_plat_mouse:
        ld      a,CMD_GETMOUSE
        call    __esp_send_cmd
        call    __esp_read_byte
        or      a
        ret     nz                      ; there is none
        call    __esp_read_byte
        ld      l,a
        call    __esp_read_byte
        ld      h,a
        ld      de,-32
        add     hl,de
        jr      c,pm_right              ; (carry: 32 or more)
        ld      hl,0
pm_right:
        inc     h
        dec     h
        jr      z,pm_x
        ld      l,255
pm_x:   call    __esp_read_byte
        cp      8                       ; the bar is 8 lines here, 16 for the game
        jr      nc,pm_below
        add     a,a
        jr      pm_y
pm_below:
        add     a,8
pm_y:   ld      h,a
        call    __esp_read_byte
        and     3
        ld      (_mouse_b),a
        call    __esp_read_byte         ; the wheel
        ld      a,(_mouse_x)
        ld      e,l
        call    towards
        ld      (_mouse_x),a
        ld      a,(_mouse_y)
        neg
        ld      e,h
        call    towards
        neg
        ld      (_mouse_y),a
        ret
towards:                                ; from a towards e, 127 at most
        ld      d,a
        ld      a,e
        sub     d
        jr      c,to_less
        cp      128
        jr      c,to_there
        ld      a,127
        add     a,d
        ret
to_less:
        cp      129                     ; (-127 on)
        jr      nc,to_there
        ld      a,129
        add     a,d
        ret
to_there:
        ld      a,e
        ret
_mouse_x:       defb    128
_mouse_y:       defb    -112
_mouse_b:       defb    0

; void plat_pointer_start(void) __banked: the arrow, sprites 0 and 1: patterns 504 and 505, in palette 3
        PUBLIC  _plat_pointer_start
        defc    ARROW = $B1             ; shown, palette 3, the pattern's top bit
_plat_pointer_start:
        ld      hl,arrow_pens
        ld      bc,4 * 256 | $62
ps_pen: ld      a,c
        out     (P_PALETTE),a
        ld      a,(hl)
        out     (P_PALETTE + 1),a
        inc     hl
        inc     c
        djnz    ps_pen
        in      a,(P_BANK3)
        ld      (page_was),a
        ld      a,VIDEO_PAGE
        out     (P_BANK3),a
        ld      hl,arrow
        ld      de,$C000 + 504 * 32
        ld      bc,64
        ldir
        jp      page_back

; void plat_pointer(uint8_t x, uint8_t y, uint8_t show) __smallc: y counts from the top of a bar of 16 lines
        PUBLIC  _plat_pointer
_plat_pointer:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; show
        inc     hl
        inc     hl
        ld      a,(hl)
        inc     hl
        inc     hl
        ld      e,(hl)
        cp      16
        jr      nc,pp_below
        srl     a
        jr      pp_y
pp_below:
        sub     8
pp_y:   ld      d,a
        inc     c
        dec     c
        jr      z,pp_set
        ld      c,ARROW
pp_set: xor     a
        ld      b,$F8
        call    pp_half
        ld      a,d
        add     a,8
        ld      d,a
        ld      a,1
        inc     b
pp_half:
        out     (P_SPRITE),a
        ld      a,e
        add     a,32
        out     (P_SPRITE + 1),a
        ld      a,0
        rla
        out     (P_SPRITE + 2),a
        ld      a,d
        out     (P_SPRITE + 3),a
        ld      a,b
        out     (P_SPRITE + 4),a
        ld      a,c
        out     (P_SPRITE + 5),a
        ret
arrow_pens:     defb    $00,$00, $FF,$0F        ; 1 black, 2 white
arrow:                                  ; a pixel a digit
        defb    $10,$00,$00,$00, $11,$00,$00,$00, $12,$10,$00,$00, $12,$21,$00,$00
        defb    $12,$22,$10,$00, $12,$22,$21,$00, $12,$22,$22,$10, $12,$22,$22,$21
        defb    $12,$22,$11,$11, $12,$12,$10,$00, $11,$01,$21,$00, $10,$01,$21,$00
        defb    $00,$00,$12,$10, $00,$00,$12,$10, $00,$00,$01,$00, $00,$00,$00,$00

page_was:       defb    0

        SECTION rodata_user
        INCLUDE "build/aqplus/gen/tables.inc"
chars:  BINARY  "build/aqplus/gen/chars.bin"

        SECTION bss_user
calls:  defs    3 * MOST_CALLS
