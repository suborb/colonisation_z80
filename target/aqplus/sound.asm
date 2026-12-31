; Sound on the Aquarius+.  The music is the Next's (target/zxn/player.asm), on two AYs too.  A sound effect: there is no DMA, so an interrupt at every second line of the picture gives the DAC a sample, 7867 a
; second, from the 256 bytes at ring; at the end of each frame's picture another interrupt puts new ones where some have been played, and lets the tune go on.
; Nothing else uses interrupts, and they may come at any time: they leave everything as it was, the pages and the text's too.
        SECTION code_user
        INCLUDE "build/aqplus/gen/pages.inc"
        EXTERN  file_open
        EXTERN  file_seek
        EXTERN  read_file
        EXTERN  close_file
        EXTERN  file
        EXTERN  tune_tick
        EXTERN  tune_start
        defc    snd_size = $C000        ; (data.asm)
        defc    P_BANK3 = $F3
        defc    P_DAC = $EC
        defc    P_IRQ_LINE = $ED
        defc    P_IRQ_MASK = $EE        ; bit 0: the picture has ended; bit 1: the line
        defc    P_IRQ = $EF             ; the same: which it is; written: seen to
        defc    P_SYSTEM = $FB
        defc    SND_ROOM = $C200        ; the packed sound, after the two tables
        defc    TAIL = 512              ; zeros after it: they change nothing

; ---- the start, and the end
        PUBLIC  sound_start
sound_start:
        di
        ld      hl,ring_room + 255      ; a page of its own for the ring
        ld      l,0
        ld      (snd_at),hl
        ld      a,h
        ld      (snd_ring),a
        in      a,(P_SYSTEM)
        and     8
        ld      hl,32                   ; two lines, less what else is done, 26 cycles a turn: at 7 MHz
        jr      z,sd_slow
        ld      hl,137                  ; at 28
sd_slow:
        ld      (snd_two_lines),hl
        ld      a,$80
        out     (P_DAC),a
        ld      a,$C3
        ld      ($0038),a
        ld      hl,interrupt
        ld      ($0039),hl
        ld      a,3
        out     (P_IRQ),a
        ld      a,1
        out     (P_IRQ_MASK),a
        im      1
        ei
        ret

        PUBLIC  sound_stop
sound_stop:                             ; silence, and no interrupts
        di
        xor     a
        out     (P_IRQ_MASK),a
        ld      (_tune_on),a
        ld      c,$F9
        call    ay_quiet
        ld      c,$F7
ay_quiet:
        ld      b,8
aq_next:
        out     (c),b
        dec     c
        xor     a
        out     (c),a
        inc     c
        inc     b
        ld      a,b
        cp      11
        jr      nz,aq_next
        ret

; ---- the interrupts
interrupt:
        push    af
        push    hl
        in      a,(P_IRQ_MASK)          ; (the line's bit in P_IRQ is also set when nobody waits for it)
        ld      l,a
        in      a,(P_IRQ)
        and     l
        and     2
        jr      z,in_line_done
        out     (P_IRQ),a
        ld      hl,(snd_at)
        ld      a,(hl)
        out     (P_DAC),a
        inc     l
        ld      (snd_at),hl
        in      a,(P_IRQ_LINE)
        add     a,2
        out     (P_IRQ_LINE),a
        jr      c,in_below
in_line_done:
        pop     hl
        in      a,(P_IRQ)
        and     1
        jr      nz,in_frame
        pop     af
        ei
        ret
in_below:                               ; the line to wait for is a byte, but there are 262: three samples after the 255th have to be timed
        push    bc
        ld      c,3
in_three:
        ld      hl,(snd_two_lines)
        ld      b,0
in_wait:
        dec     hl
        ld      a,h
        or      l
        jr      nz,in_wait
        ld      hl,(snd_at)
        ld      a,(hl)
        out     (P_DAC),a
        inc     l
        ld      (snd_at),hl
        dec     c
        jr      nz,in_three
        pop     bc
        jr      in_line_done

in_frame:                               ; the picture has ended
        in      a,(P_IRQ)
        and     1
        jr      z,in_done
        out     (P_IRQ),a
        ld      a,(busy)
        or      a
        jr      nz,in_done              ; (still at the last one's)
        inc     a
        ld      (busy),a
        ei                              ; the lines go on
        push    bc
        push    de
        push    hl
        push    ix
        in      a,(P_BANK3)
        push    af
        ld      hl,sixth                ; the tunes are for 50 frames a second, and there are 60
        dec     (hl)
        jr      nz,if_tune
        ld      (hl),6
        jr      if_sound
if_tune:
        ld      a,TUNE_PAGE
        out     (P_BANK3),a
        call    tune_tick
if_sound:
        ld      a,(snd_on)
        or      a
        call    nz,sound_tick
        pop     af
        out     (P_BANK3),a
        pop     ix
        pop     hl
        pop     de
        pop     bc
        xor     a
        ld      (busy),a
in_done:
        pop     af
        ei
        ret

; ---- the tunes.  void plat_tune(uint8_t page, uint16_t off) __smallc: from music.dat, which has the Next's pages 6 to 9
        PUBLIC  _plat_tune
_plat_tune:
        pop     bc
        pop     de                      ; off
        pop     hl                      ; page
        push    hl
        push    de
        push    bc
        ld      a,l
        sub     6
        rrca
        rrca
        rrca
        or      d
        ld      d,a                     ; de = where in the file
        ld      hl,tune_tab
        ld      b,TUNES
pt_find:
        ld      a,(hl)
        inc     hl
        cp      e
        jr      nz,pt_other
        ld      a,(hl)
        cp      d
        jr      z,pt_found
pt_other:
        inc     hl
        inc     hl
        inc     hl
        djnz    pt_find
        ret
pt_found:
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      b,(hl)                  ; bc = its length
        xor     a
        ld      (_tune_on),a            ; (the last notes are held meanwhile)
        push    bc
        push    de
        ld      hl,music_name
        ld      bc,music_name_end - music_name
        call    file_open
        pop     de
        pop     bc
        ret     m
        ld      (file),a
        push    bc
        ld      a,0
        call    file_seek
        pop     bc
        in      a,(P_BANK3)
        push    af
        ld      a,TUNE_PAGE
        out     (P_BANK3),a
        ld      hl,$F800                ; to the end of what is free in the page (the letters are after it: plat_aqplus.asm), so that it can be unpacked from there to the front
        or      a
        sbc     hl,bc
        push    hl
        ld      a,(file)
        call    read_file
        call    close_file
        pop     hl
        call    nc,tune_start           ; (which sets tune_on)
        pop     af
        out     (P_BANK3),a
        ret
music_name:     defm    "music.dat"
                defb    0
music_name_end:

; ---- the sound effects.  void plat_sound(uint8_t n)
        PUBLIC  _plat_sound
_plat_sound:
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      a,1                     ; what plays stops
        out     (P_IRQ_MASK),a
        xor     a
        ld      (snd_on),a
        ld      a,$80
        out     (P_DAC),a
        ld      h,0                     ; seven bytes each
        ld      c,l
        ld      b,h
        add     hl,hl
        add     hl,hl
        add     hl,hl
        or      a
        sbc     hl,bc
        ld      bc,snd_tab
        add     hl,bc
        push    hl
        ld      hl,snd_name
        ld      bc,snd_name_end - snd_name
        call    file_open
        pop     hl
        ret     m
        ld      (file),a
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      a,(hl)
        inc     hl
        push    hl
        call    file_seek
        pop     hl
        ld      a,(hl)
        ld      (snd_step),a
        inc     hl
        ld      a,(hl)
        ld      (st_whole+1),a
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        in      a,(P_BANK3)
        push    af
        ld      a,SOUND_PAGE
        out     (P_BANK3),a
        ld      hl,SND_ROOM
        push    hl
        add     hl,bc
        ld      (snd_end),hl
        pop     hl
        ld      a,(file)
        call    read_file
        call    close_file
        jr      c,ps_back
        ld      hl,(snd_end)
        ld      d,h
        ld      e,l
        inc     de
        ld      (hl),0
        ld      bc,TAIL - 1
        ldir
        ld      hl,SND_ROOM
        ld      (snd_next),hl
        xor     a
        ld      (snd_put),a
        ld      (snd_low),a
        ld      (snd_row),a
        ld      (snd_part),a
        ld      (snd_at),a
        ld      a,$80
        ld      (snd_now),a
        push    ix
        ld      b,0                     ; the whole ring
        call    unpack
        pop     ix
        ld      a,3                     ; it plays for as many frames more when all of it has been unpacked
        ld      (snd_on),a
        ld      a,1                     ; the odd lines (in the emulator line 0 does not count)
        out     (P_IRQ_LINE),a
        inc     a
        out     (P_IRQ),a
        ld      a,3
        out     (P_IRQ_MASK),a
ps_back:
        pop     af
        out     (P_BANK3),a
        ret
snd_name:       defm    "colony.snd"
                defb    0
snd_name_end:

sound_tick:                             ; new samples for those that have been played
        ld      a,SOUND_PAGE
        out     (P_BANK3),a
        ld      hl,(snd_next)
        ld      de,(snd_end)
        or      a
        sbc     hl,de
        jr      c,st_more
        ld      hl,snd_on
        dec     (hl)
        jr      nz,st_more
        ld      a,1
        out     (P_IRQ_MASK),a
        ld      a,$80
        out     (P_DAC),a
        ret
st_more:
        ld      a,(snd_at)
        ld      hl,snd_put
        sub     (hl)
        ret     z
        ld      b,a
; b samples (0: 256) into the ring.  hl: the packed bytes, de: the ring, c: bit 0 the low half is next; the others: hl the tables, d the value now, c its row; ixl: parts of a sample
unpack:
        exx
        push    bc
        push    de
        push    hl
        ld      a,(snd_row)
        ld      c,a
        ld      a,(snd_now)
        ld      d,a
        ld      h,snd_size / 256
        exx
        ld      hl,(snd_next)
        ld      a,(snd_put)
        ld      e,a
        ld      a,(snd_ring)
        ld      d,a
        ld      a,(snd_low)
        ld      c,a
        ld      a,(snd_part)
        ld      ixl,a
        ld      a,(snd_step)
        ld      ixh,a
un_next:
        ld      a,ixl
        add     a,ixh
        ld      ixl,a
st_whole:
        ld      a,0
        adc     a,0
        jr      z,un_same               ; how many more of the sound's own samples
        dec     a
        call    nz,un_one
        call    un_one
un_same:
        exx
        ld      a,d                     ; twice as far from the middle: beside a sample an AY is twice as loud here as on the Next
        sub     64
        jr      nc,un_not_low
        xor     a
un_not_low:
        add     a,a
        jr      nc,un_not_high
        ld      a,255
un_not_high:
        exx
        ld      (de),a
        inc     e
        djnz    un_next
        ld      a,c
        ld      (snd_low),a
        ld      a,e
        ld      (snd_put),a
        ld      a,ixl
        ld      (snd_part),a
        ld      (snd_next),hl
        exx
        ld      a,c
        ld      (snd_row),a
        ld      a,d
        ld      (snd_now),a
        pop     hl
        pop     de
        pop     bc
        exx
        ret
un_one:
        ld      a,(hl)
        inc     c
        bit     0,c
        jr      z,un_low
        rrca                            ; the high half: the byte is wanted once more
        rrca
        rrca
        rrca
        dec     hl
un_low: inc     hl
        exx
        ld      b,a
        and     7
        or      c
        ld      l,a
        ld      e,(hl)                  ; snd_size
        inc     h
        ld      c,(hl)                  ; snd_after
        dec     h
        ld      a,d
        bit     3,b
        jr      nz,un_down
        add     a,e
        jr      nc,un_put
        ld      a,255
        jr      un_put
un_down:
        sub     e
        jr      nc,un_put
        xor     a
un_put: ld      d,a
        exx
        ret

        SECTION rodata_user
        INCLUDE "build/aqplus/gen/sound.inc"
        defc    TUNES = 23

        SECTION data_user
        PUBLIC  _tune_on
_tune_on:       defb    0
sixth:          defb    6

        SECTION bss_user
busy:           defb    0
snd_on:         defb    0
snd_two_lines:  defw    0
snd_ring:       defb    0
snd_at:         defw    0               ; the sample that is next to go out
snd_next:       defw    0               ; the packed byte that is next
snd_end:        defw    0
snd_put:        defb    0               ; where in the ring the next one goes
snd_low:        defb    0
snd_row:        defb    0
snd_now:        defb    0
snd_step:       defb    0
snd_part:       defb    0
ring_room:      defs    511
