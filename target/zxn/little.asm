; The machine's part of the little map (target/zxn/little.c), and the mouse, in the bank of the music player: there is room after the longest tune
        SECTION BANK_1
        EXTERN  _terrain_map
        EXTERN  _seen_bits
        EXTERN  _mouse_x
        EXTERN  _mouse_y
        EXTERN  _mouse_b
        EXTERN  _mouse_out
        INCLUDE "target/world.inc"
        defc    CLEAR = $E3
        defc    SPRITES = 34            ; 34 to 37 the map, two across; 38 the frame
        defc    FRAME = SPRITES + 4

; void little_page(uint8_t page) __z88dk_fastcall: the page at $0000 (255: the ROM)
        PUBLIC  _little_page
_little_page:
        ld      a,l
        nextreg $50,a
        ret

; void little_pair(uint8_t *to) __z88dk_fastcall: 29 pixels from two rows of 58 squares (at $0200): land when half of what is known there is land
        PUBLIC  _little_pair
_little_pair:
        push    hl
        ld      hl,$0200
        ld      d,29
lp_pixel:
        ld      bc,0                    ; b = the land's colour, c = how many
        ld      e,b                     ; e = how many are known
        call    lp_take
        call    lp_take
        add     hl,56
        call    lp_take
        call    lp_take
        add     hl,-58
        ld      a,e
        or      a
        ld      a,1                     ; (black)
        jr      z,lp_put
        sla     c
        ld      a,c
        cp      e
        ld      a,11                    ; (the sea)
        jr      c,lp_put
        ld      a,b
lp_put: ex      (sp),hl
        ld      (hl),a
        inc     hl
        ex      (sp),hl
        dec     d
        jr      nz,lp_pixel
        pop     hl
        ret
lp_take:
        ld      a,(hl)
        inc     hl
        cp      1
        ret     z
        inc     e
        cp      11
        ret     z
        inc     c
        ld      b,a
        ret

; void little_send(uint8_t n) __z88dk_fastcall: the eight lines of 32 pixels at $0000 are lines 8 * n on of the map
        PUBLIC  _little_send
_little_send:
        ld      a,l
        srl     a
        ld      e,a
        ld      a,0
        rra                             ; (the lower half of the patterns)
        sla     e
        add     a,e
        add     a,SPRITES
        ld      hl,0
        call    ls_half
        inc     a
        ld      hl,16
ls_half:
        ld      bc,$303B
        out     (c),a
        ld      c,$5B
        ld      d,8
ls_line:
        ld      b,16
ls_pixel:
        outi                            ; (it counts b down)
        jr      nz,ls_pixel
        add     hl,16
        dec     d
        jr      nz,ls_line
        ret

; void little_frame(void): the view's frame, 8 x 6 pixels: the last pattern
        PUBLIC  _little_frame
_little_frame:
        ld      bc,$303B
        ld      a,FRAME
        out     (c),a
        ld      e,0                     ; line and column
lf_pixel:
        ld      a,e
        and     15
        ld      d,a
        ld      a,e
        cp      6 * 16
        jr      nc,lf_clear
        ld      a,d
        cp      8
        jr      nc,lf_clear
        or      a
        jr      z,lf_white
        cp      7
        jr      z,lf_white
        ld      a,e
        cp      16
        jr      c,lf_white
        cp      5 * 16
        jr      nc,lf_white
lf_clear:
        ld      a,CLEAR
        jr      lf_put
lf_white:
        ld      a,8
lf_put: out     ($5B),a
        inc     e
        jr      nz,lf_pixel
        ret

; void little_show(uint8_t on, uint8_t x, uint8_t y) __smallc: all of it, the frame at pixel (x, y) of the map; or (0) none
        PUBLIC  _little_show
_little_show:
        ld      hl,2
        add     hl,sp
        ld      d,(hl)                  ; y
        inc     hl
        inc     hl
        ld      e,(hl)                  ; x
        inc     hl
        inc     hl
        ld      a,(hl)
        rrca
        and     $80
        ld      h,a                     ; shown
        ld      bc,$303B
        ld      a,SPRITES
        out     (c),a
        add     a,h
        ld      h,a
        ld      c,$57
        ld      l,208
lh_row: xor     a
        call    lh_one
        ld      a,16
        call    lh_one
        ld      a,l
        add     a,16
        ld      l,a
        cp      240
        jr      nz,lh_row
        ld      a,d
        add     a,208
        ld      l,a
        ld      a,e
        add     a,2
lh_one: out     (c),a                   ; x, less 256
        out     (c),l
        ld      b,1
        out     (c),b
        ld      b,0
        out     (c),h
        inc     h
        ret

; void plat_mouse(void) __banked: the Kempston mouse's counters, as they are; and its buttons, 1 the left and 2 the right
        PUBLIC  _plat_mouse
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

; void plat_pointer(uint8_t x, uint8_t y, uint8_t show) __smallc __banked: the arrow's tip (sprite 64, over everything) at x, y - 16 of the picture, or in the border below it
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
        ld      a,(_mouse_out)
        add     a,(hl)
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
