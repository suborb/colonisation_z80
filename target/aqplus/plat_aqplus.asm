; Aquarius+ platform.  Implements src/plat.h, with tiles.asm, which has the picture: the start, the calls between banks, what is in other pages or on the disc, the text, the
; keyboard, the mouse and saved games; and sound.asm.
;
; Memory: $0000 the bootstrap (z88dk's), $0200 the stack, $1000-$7FFF the program and its variables, $8000 bank 5 (data.asm), $C000 a code bank or what is read.
; What the routines here read from slot 3 has gone while another page is there; slot 2 is also taken by plat_unpack.
;
; The text: 80 x 25 characters of 8 x 8 (half as wide as high).  The game's 256 x 192 pixels are columns 8 to 71 and rows 1 to 24; the bar is row 0.
; It is over the picture, and its paper is always colour 0, which lets the picture through: a letter's paper is drawn there (so the pointer, a sprite, is under the letters; panel.asm cuts its shape out of them).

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
        defc    LETTERS = $F800         ; in slot 3, in the page of the tune, which does not fill it
        defc    SHOW = $7B              ; text, 80 columns, over the tiles, sprites, the border the last character's; bit 7: the colours are at TEXT and not the letters
        defc    CMD_GETMOUSE = $0C
        defc    CMD_OPEN = $10
        defc    CMD_CLOSE = $11
        defc    CMD_READ = $12
        defc    CMD_SEEK = $14
        defc    CMD_WRITE = $13
        defc    CMD_DELETE = $19
        defc    CMD_RENAME = $1A
        defc    CMD_CLOSEALL = $1F
        defc    NEW_FILE = $19          ; to open one: write, create, as long as nothing

        EXTERN  __esp_send_cmd
        EXTERN  __esp_send_byte
        EXTERN  __esp_send_bytes
        EXTERN  __esp_read_byte
        EXTERN  __esp_read_bytes
        EXTERN  _quiet
        EXTERN  _view_on
        EXTERN  fill
        EXTERN  tiles_start
        EXTERN  sound_start
        EXTERN  sound_stop
        EXTERN  tiles_show
        EXTERN  at_left
        EXTERN  _panel_on
        EXTERN  r_x
        EXTERN  r_y
        EXTERN  r_w
        EXTERN  r_h
        INCLUDE "build/aqplus/gen/pages.inc"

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
        ld      bc,1024
        ldir
        ld      h,d                     ; the other half is empty
        ld      l,e
        inc     de
        ld      (hl),0
        ld      bc,1023
        ldir
        ld      hl,palettes
        ld      bc,128 * 256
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
        call    tiles_start
        ld      hl,dat_name
        ld      bc,dat_name_end - dat_name
        call    file_open
        jp      m,pi_failed
        ld      (file),a
        ld      hl,dat_pages
pi_page:
        ld      a,(hl)
        or      a
        jr      z,pi_loaded
        inc     hl
        push    hl
        ld      b,a
        ld      a,(file)
        call    read_page
        pop     hl
        jr      nc,pi_page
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
        call    __esp_read_byte
        jp      sound_start

text_all:
        ld      hl,TEXT
        ld      de,TEXT + 1
        ld      (hl),c
        ld      bc,2047
        ldir
        ret

        PUBLIC  file_open
        PUBLIC  file_seek
        PUBLIC  read_file
        PUBLIC  close_file
        PUBLIC  file
file_open:                              ; the name at hl, bc bytes with its 0, to read: a = its number, or minus why not
        ld      a,CMD_OPEN
        call    __esp_send_cmd
        xor     a
        call    __esp_send_byte
        call    __esp_send_bytes
        call    __esp_read_byte
        or      a
        ret

file_seek:                              ; in the open file, to a * 65536 + de
        push    af
        ld      a,CMD_SEEK
        call    __esp_send_cmd
        ld      a,(file)
        call    __esp_send_byte
        ld      a,e
        call    __esp_send_byte
        ld      a,d
        call    __esp_send_byte
        pop     af
        call    __esp_send_byte
        xor     a
        call    __esp_send_byte
        jp      __esp_read_byte

read_page:                              ; 16 KB of file a into page b; carry when there are not as many
        ld      c,a
        ld      a,b
        out     (P_BANK3),a
        ld      a,c
        ld      hl,$C000
        ld      bc,$4000
; bc bytes of file a to hl; carry when there are not as many
read_file:
        push    bc
        push    af
        ld      a,CMD_READ
        call    __esp_send_cmd
        pop     af
        call    __esp_send_byte
        ld      a,c
        call    __esp_send_byte
        ld      a,b
        call    __esp_send_byte
        call    __esp_read_byte
        or      a
        jp      m,rf_failed
        call    __esp_read_byte
        ld      c,a
        call    __esp_read_byte
        ld      b,a
        push    bc
        call    __esp_read_bytes
        pop     bc
        pop     hl
        or      a
        sbc     hl,bc
        ret     z
        scf
        ret
rf_failed:
        pop     bc
        scf
        ret

close_file:                             ; keeps af
        push    af
        ld      a,CMD_CLOSE
        call    __esp_send_cmd
        ld      a,(file)
        call    __esp_send_byte
        call    __esp_read_byte
        pop     af
        ret

; the file named at hl (bc bytes with its 0), e times 16 KB, into the pages from d on.  Carry: it went wrong
        PUBLIC  read_whole
read_whole:
        push    de
        call    file_open
        pop     de
        scf
        ret     m
        ld      (file),a
rw_page:
        push    de
        ld      b,d
        ld      a,(file)
        call    read_page
        pop     de
        jr      c,close_file
        inc     d
        dec     e
        jr      nz,rw_page
        jr      close_file              ; (no carry)

dat_name:       defm    "colony.dat"
                defb    0
dat_name_end:
failed:         defm    "colony.dat could not be read"
failed_end:
file:           defb    0

; void plat_restart(void): the bootstrap once more, which reads the program again
        PUBLIC  _plat_restart
_plat_restart:
        call    sound_stop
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
; In: a = such a page, de = an offset.  Out: a = the page here, de = the address in slot 3; carry when it is nowhere.  One that is on the disc is read into the lower half of CACHE, unless it is there still
        PUBLIC  find_page
find_page:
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
        ret     c
        bit     6,a
        jr      nz,fp_disc
        bit     7,a
        ret     z
        set     5,d
        and     $7F
        ret
fp_disc:
        ld      hl,cached
        cp      (hl)
        jr      z,fp_there
        push    de
        push    bc
        ld      (hl),a
        ld      hl,pages_name
        ld      bc,pages_name_end - pages_name
        call    file_open
        jp      m,fp_failed
        ld      (file),a
        ld      a,(cached)              ; 8192 * its number
        and     63
        ld      e,0
        srl     a
        rr      e
        srl     a
        rr      e
        srl     a
        rr      e
        ld      d,e
        ld      e,0
        call    file_seek
        ld      a,CACHE
        out     (P_BANK3),a
        ld      a,(file)
        ld      hl,$C000
        ld      bc,$2000
        call    read_file
        call    close_file
        jr      nc,fp_read
fp_failed:
        xor     a
        ld      (cached),a
        pop     bc
        pop     de
        scf
        ret
fp_read:
        pop     bc
        pop     de
fp_there:
        ld      a,CACHE
        or      a
        ret
pages_name:     defm    "pages.dat"
                defb    0
pages_name_end:
cached:         defb    0

; void plat_peek(uint8_t page, uint16_t off, uint8_t *dest, uint16_t len) __smallc
        PUBLIC  _plat_peek
_plat_peek:
        call    page_args
        jr      c,page_back
        ldir
        jr      page_back

; void plat_poke(uint8_t page, uint16_t off, const uint8_t *src, uint16_t len) __smallc
        PUBLIC  _plat_poke
_plat_poke:
        call    page_args
        jr      c,page_back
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
        jr      c,page_back
        push    de
        ld      b,a
        dec     hl
        dec     hl
        ld      a,(hl)
        ld      de,0
        call    find_page
        pop     hl                      ; the packed bytes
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
        call    tiles_show
pf_leave:
        in      a,(P_LINE)
        cp      216
        jr      z,pf_leave
pf_wait:
        in      a,(P_LINE)
        cp      216
        jr      nz,pf_wait
        ret

; ---- the text.  It is written in the memory, and shown together with the tiles (text_show, panel.asm): the letters at LETTERS in the page of the tune, their colours in bank 5.
; Between text_on and page_back the letters are in slot 3
        EXTERN  text_put
        EXTERN  cut_move
        PUBLIC  chars
        EXTERN  text_moves
        PUBLIC  text_lo
text_lo:        defb    255             ; the rows of the screen that have changed: the first (255: none) and the last
text_hi:        defb    0
text_on:
        in      a,(P_BANK3)
        ld      (page_was),a
        ld      a,TUNE_PAGE
        out     (P_BANK3),a
        ret

; hl = the address of the game's row a (0 to 23), column e (0 to 63).  Uses d
cell_at:
        inc     a
        ld      hl,text_lo
        cp      (hl)
        jr      nc,ca_first
        ld      (hl),a
ca_first:
        inc     hl
        cp      (hl)
        jr      c,ca_last
        ld      (hl),a
ca_last:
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
        ld      a,(at_left)
        rrca
        rrca
        add     a,e
        ld      e,a
        ld      d,LETTERS / 256
        add     hl,de
        ret

        PUBLIC  pen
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
        ld      c,(hl)                  ; paper
        ld      de,6
        add     hl,de
        ld      a,(hl)                  ; row
        cp      24
        ret     nc
        add     a,a
        add     a,a
        add     a,a
        ld      (r_y),a
        inc     hl
        inc     hl
        ld      a,(hl)                  ; col
        add     a,a
        add     a,a
        ld      (r_x),a
        ld      a,4
        ld      (r_w),a
        add     a,a
        ld      (r_h),a
        call    fill                    ; the paper, in the picture
        ld      hl,8
        add     hl,sp
        ld      a,(hl)                  ; row
        inc     hl
        inc     hl
        ld      e,(hl)                  ; col
        ld      bc,-4
        add     hl,bc
        ld      b,(hl)                  ; ch
        dec     hl
        dec     hl
        ld      c,(hl)                  ; ink
letter:                                 ; b in the Next's colour c, in row a and column e
        call    cell_at
        ld      a,c
        call    pen
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        ld      c,a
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
        ld      c,(hl)                  ; ink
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
        jr      letter

; void plat_sign(uint8_t col, uint8_t row, uint8_t ch, uint8_t ink) __smallc: the same by columns
        PUBLIC  _plat_sign
_plat_sign:
        ld      a,(_quiet)
        or      a
        ret     nz
        ld      (_view_on),a
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; ink
        inc     hl
        inc     hl
        ld      b,(hl)                  ; ch
        inc     hl
        inc     hl
        ld      a,(hl)                  ; row
        inc     hl
        inc     hl
        ld      e,(hl)                  ; col
        jr      letter

; the letters that are in the rectangle r_x, r_y, r_w, r_h go
        PUBLIC  text_blank
text_blank:
        ld      a,(r_h)
        ld      b,a
        ld      a,(r_y)
        ld      l,a
        add     a,b
        jr      nc,tb_low
        ld      a,192
tb_low: cp      193
        jr      c,tb_in
        ld      a,192
tb_in:  rrca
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
        ld      a,(r_x)
        ld      e,a
        ld      a,(r_w)
        ld      d,a
        scf
        adc     a,e                     ; (a column goes if 3 of its 4 pixels are covered: the town's left side is 63 pixels and a line)
        rra                             ; (the carry is 256)
        srl     a
        inc     d
        dec     d
        jr      nz,tb_wide
        set     6,a                     ; w was 0
tb_wide:
        ld      h,a                     ; the column after the last
        ld      a,e
        add     a,2
        rra
        srl     a
        ld      e,a                     ; the first column
        ld      a,h
        sub     e
        ret     z
        ret     c
        ld      d,a                     ; columns
        ld      a,(text_hi)
        ld      h,a
        ld      a,l
        add     a,b
        cp      h
        jr      c,tb_noted
        ld      (text_hi),a
tb_noted:
        ld      a,l
        push    de
        call    cell_at
        pop     de
        in      a,(P_BANK3)             ; (page_was may be somebody's: this is called while things are drawn)
        push    af
        ld      a,TUNE_PAGE
        out     (P_BANK3),a
        ld      c,b                     ; rows
tb_row: push    hl
        ld      b,d
tb_cell:
        ld      (hl),' '
        inc     hl
        djnz    tb_cell
        pop     hl
        push    de
        ld      de,80
        add     hl,de
        pop     de
        dec     c
        jr      nz,tb_row
        pop     af
        out     (P_BANK3),a
        ret

; void plat_bar(const char *text): up to 64 letters in the row over the picture, whose tiles tiles_start has put there
        PUBLIC  _plat_bar
_plat_bar:
        pop     bc
        pop     de
        push    de
        push    bc
        ld      a,(at_left)
        rrca
        rrca
        ld      l,a
        ld      h,LETTERS / 256
        xor     a
        ld      (text_lo),a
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
        ld      c,WHITE_PEN << 4
        call    text_on
        call    text_put
        call    page_back
        pop     bc
        inc     hl
        dec     c
        jr      nz,pb_next
        ret

; the letters of line h from pixel l on go to line d from e on: 256 - l - e pixels (tiles.asm: plat_line)
        PUBLIC  text_move
text_move:
        push    hl
        push    de
        ld      a,d
        call    line_cell
        ld      (tm_to),hl
        pop     de
        pop     hl
        ld      a,l
        add     a,e
        push    af
        ld      a,h
        ld      e,l
        call    line_cell               ; hl = from
        pop     af
        rrca
        rrca
        and     63
        neg
        add     a,64
        ld      c,a
        ld      b,0                     ; how many
        ld      de,(tm_to)
        in      a,(P_BANK2)
        push    af
        ld      a,MAIN2
        out     (P_BANK2),a
        call    text_moves
        pop     af
        out     (P_BANK2),a
        ret
tm_to:  defw    0
line_cell:                              ; of line a, pixel e
        srl     e
        srl     e
        rrca
        rrca
        rrca
        and     31
        jp      cell_at
; ---- saved games.  A new one is written to colony.new, which takes the old one's place when all of it is there
save_name:      defm    "colony1.sav"
                defb    0
save_new:       defm    "colony.new"
                defb    0
save_end:
save_file:      defb    0
save_writing:   defb    0
        PUBLIC  _file_error
_file_error:    defb    0

; uint8_t plat_file_open(uint8_t slot, uint8_t write)
        PUBLIC  _plat_file_open
_plat_file_open:
        ld      hl,2
        add     hl,sp
        ld      c,(hl)                  ; write
        inc     hl
        inc     hl
        ld      a,(hl)                  ; slot
        add     a,'1'
        ld      (save_name + 6),a
        ld      a,CMD_OPEN
        call    __esp_send_cmd
        ld      a,c
        ld      (save_writing),a
        or      a
        ld      hl,save_name
        ld      bc,save_new - save_name
        jr      z,so_go
        ld      a,NEW_FILE
        ld      hl,save_new
        ld      bc,save_end - save_new
so_go:  call    __esp_send_byte
        call    __esp_send_bytes
        call    __esp_read_byte
        ld      (save_file),a
save_result:                            ; a: 0 or more when it went well
        ld      hl,1
        or      a
        ret     p
save_failed:
        neg
        ld      (_file_error),a
        ld      hl,0
        ret

; uint8_t plat_file_read(uint8_t *to, uint8_t len): all of it, or 0
        PUBLIC  _plat_file_read
_plat_file_read:
        call    save_args
        ld      a,(save_file)
        call    read_file
        ld      hl,1
        ret     nc
        ld      a,-2                    ; (the file is too short)
        jr      save_failed

; uint8_t plat_file_write(const uint8_t *from, uint8_t len)
        PUBLIC  _plat_file_write
_plat_file_write:
        call    save_args
        ld      a,CMD_WRITE
        call    __esp_send_cmd
        ld      a,(save_file)
        call    __esp_send_byte
        ld      a,c
        call    __esp_send_byte
        xor     a
        call    __esp_send_byte
        push    bc
        call    __esp_send_bytes
        call    __esp_read_byte
        pop     bc
        or      a
        jp      m,save_failed
        call    __esp_read_byte
        ld      e,a
        call    __esp_read_byte
        ld      a,e
        cp      c
        ld      hl,1
        ret     z
        ld      a,-3                    ; (the card is full)
        jr      save_failed

save_args:                              ; hl = the memory, bc = the length (one call deeper)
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
        push    bc
        ld      a,CMD_CLOSE
        call    __esp_send_cmd
        ld      a,(save_file)
        call    __esp_send_byte
        call    __esp_read_byte
        pop     bc
        or      a
        jp      m,save_failed
        ld      a,(save_writing)
        and     c
        ld      hl,1
        ret     z
        ld      a,CMD_DELETE
        call    __esp_send_cmd
        ld      hl,save_name
        ld      bc,save_new - save_name
        call    __esp_send_bytes
        call    __esp_read_byte         ; (it may not exist)
        ld      a,CMD_RENAME
        call    __esp_send_cmd
        ld      hl,save_new
        ld      bc,save_end - save_new
        call    __esp_send_bytes
        ld      hl,save_name
        ld      bc,save_new - save_name
        call    __esp_send_bytes
        call    __esp_read_byte
        jp      save_result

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

; uint8_t plat_shift(void): Shift
        PUBLIC  _plat_shift
_plat_shift:
        ld      bc,$7F00 | P_KEYS
        in      a,(c)
        cpl
        and     16
        ld      l,a
        ld      h,0
        ret

; uint8_t plat_arrows(void): the arrows held, as in plat.h
        PUBLIC  _plat_arrows
_plat_arrows:
        ld      hl,0
        ld      bc,$FD00 | P_KEYS       ; bit 6 up, bit 7 right; 0 is held
        in      a,(c)
        rla
        jr      c,pa_up
        set     1,l
pa_up:  rla
        jr      c,pa_down
        set     2,l
pa_down:
        ld      b,$FB                   ; bit 6 left, bit 7 down
        in      a,(c)
        rla
        jr      c,pa_left
        set     3,l
pa_left:
        rla
        ret     c
        set     0,l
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

        SECTION BANK_5                  ; (what does not touch slot 2 may be there)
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
        ld      a,(at_left)
        ld      e,a
        ld      d,0
        or      a
        sbc     hl,de
        jr      nc,pm_right
        ld      hl,0
pm_right:
        ld      a,h                     ; right of the picture?
        or      a
        jr      z,pm_out
        ld      a,l
        inc     a
        ld      l,255
pm_out: ld      (_mouse_out),a
        call    __esp_read_byte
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
        PUBLIC  _mouse_out
_mouse_out:     defb    0               ; right of the picture: how many pixels, from 1 on

        defc    ARROW = $81             ; shown, palette 0, the pattern's top bit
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
pp_set: ld      a,(at_left)
        add     a,e
        ld      l,a
        ld      a,0
        rla
        ld      h,a
        ld      a,(_panel_on)           ; on the panel?
        or      a
        jr      z,pp_in
        ld      a,(_mouse_out)
        add     a,l
        ld      l,a
        jr      nc,pp_in
        inc     h
pp_in:  push    bc
        push    de
        push    hl
        ld      e,c
        call    cut_move
        pop     hl
        pop     de
        pop     bc
        xor     a
        ld      b,$F8
        call    pp_half
        ld      a,d
        add     a,8
        ld      d,a
        ld      a,1
        inc     b
pp_half:
        out     (P_SPRITE),a
        ld      a,l
        out     (P_SPRITE + 1),a
        ld      a,h
        out     (P_SPRITE + 2),a
        ld      a,d
        out     (P_SPRITE + 3),a
        ld      a,b
        out     (P_SPRITE + 4),a
        ld      a,c
        out     (P_SPRITE + 5),a
        ret
        SECTION BANK_43
; void plat_pointer_start(void) __banked: the arrow, sprites 0 and 1: patterns 504 and 505, in the text's colours
        PUBLIC  _plat_pointer_start
_plat_pointer_start:
        ld      a,VIDEO_PAGE            ; (in slot 2: this is in slot 3)
        out     (P_BANK2),a
        ld      hl,arrow
        ld      de,$8000 + 504 * 32
        ld      bc,64
        ldir
        ld      hl,corner               ; (tiles.asm: view_frame)
        ld      de,$8000 + 510 * 32
        ld      bc,32
        ldir
        ld      a,MAIN2
        out     (P_BANK2),a
        ret
corner:         defb    $22,$22,$22,$22, $20,$00,$00,$00, $20,$00,$00,$00, $20,$00,$00,$00, $20,$00,$00,$00, $20,$00,$00,$00, $20,$00,$00,$00, $20,$00,$00,$00
arrow:                                  ; a pixel a digit: 1 black, 2 white
        defb    $10,$00,$00,$00, $11,$00,$00,$00, $12,$10,$00,$00, $12,$21,$00,$00
        defb    $12,$22,$10,$00, $12,$22,$21,$00, $12,$22,$22,$10, $12,$22,$22,$21
        defb    $12,$22,$11,$11, $12,$12,$10,$00, $11,$01,$21,$00, $10,$01,$21,$00
        defb    $00,$00,$12,$10, $00,$00,$12,$10, $00,$00,$01,$00, $00,$00,$00,$00

        SECTION code_user
        PUBLIC  page_was
page_was:       defb    0

        SECTION rodata_user
        INCLUDE "build/aqplus/gen/tables.inc"
chars:  BINARY  "build/aqplus/gen/chars.bin"

        SECTION bss_user
calls:  defs    3 * MOST_CALLS
