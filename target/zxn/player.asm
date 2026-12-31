; The music player, in bank 1 with the tune it plays (unpacked).  Two AY-3-8912s: only ay_chip and the two ports below are the Next's own.
; plat_zxn.asm puts the bank in slots 6 and 7 and calls tune_tick once a frame, from the interrupt, and tune_start for another tune.
; The tunes are made by tools/music.py; encode() there describes the streams, and decode() does what is done here.
        SECTION BANK_1
        PUBLIC  tune_tick
        PUBLIC  tune_start
        EXTERN  _tune_on                ; 0 nothing plays, 1 a tune, 2 and more: it fades (plat_zxn.asm)
        EXTERN  asm_dzx0_standard

        defc    AY_REGISTER = $FFFD
        defc    AY_VALUE = $BFFD
        defc    C_WAIT = 0              ; a channel: frames until it goes on; where; the volume; its noise (0: none); the period
        defc    C_AT = 1
        defc    C_VOLUME = 3
        defc    C_NOISE = 4
        defc    C_PERIOD = 5
        defc    C_LEFT = 7              ; how many pieces more to read from somewhere else, and where to go on after them
        defc    C_BACK = 8
        defc    C_SIZE = 10
        defc    CHANNELS = 6

; In: a = the page, de = the offset of the packed tune (in slots 0 and 1, the ROM's: interrupts must be off); the Aquarius+: hl = where it is, at the end of the bank it is unpacked in
tune_start:
        IFDEF   AQPLUS
        ld      de,tune
        call    asm_dzx0_standard
        ELSE
        nextreg $50,a
        inc     a
        nextreg $51,a
        ex      de,hl
        ld      de,tune
        call    asm_dzx0_standard
        nextreg $50,$FF
        nextreg $51,$FF
        ENDIF
        ld      hl,channels             ; all of them from nothing
        ld      de,channels + 1
        ld      bc,CHANNELS * C_SIZE - 1
        ld      (hl),0
        ldir
        push    ix                      ; (the caller's: a compiled function's variables hang on it)
        ld      ix,channels
        ld      hl,tune                 ; where the streams begin: the first after the table of the others
        ld      de,2 * (CHANNELS - 1)
        ld      b,CHANNELS
ts_channel:
        push    hl
        ld      hl,tune
        add     hl,de
        ld      (ix + C_AT),l
        ld      (ix + C_AT + 1),h
        ld      de,C_SIZE
        add     ix,de
        pop     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        djnz    ts_channel
        pop     ix
        ld      a,1
        ld      (_tune_on),a
        ret

; A frame of the tune.  Changes af, bc, de, hl and ix
tune_tick:
        ld      a,(_tune_on)
        or      a
        ret     z
        dec     a
        jr      z,tt_play
        add     a,3                     ; (one more, now that it is one less)
        cp      64
        jp      nc,tt_stop
        dec     a
        ld      (_tune_on),a
        srl     a
        srl     a                       ; how much softer it is: a step every four frames
tt_play:
        ld      (tt_fade + 1),a
        ld      ix,channels
        ld      b,CHANNELS
tt_channel:
        ld      a,(ix + C_WAIT)
        or      a
        jr      z,tt_read
        dec     (ix + C_WAIT)
        jp      tt_next
tt_read:
        ld      l,(ix + C_AT)
        ld      h,(ix + C_AT + 1)
tt_piece:
        ld      a,(hl)
        inc     hl
        ld      c,a
        cp      $40                     ; pieces from somewhere else
        jr      nz,tt_here
        ld      a,(hl)
        inc     hl
        ld      (ix + C_LEFT),a
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      (ix + C_BACK),l
        ld      (ix + C_BACK + 1),h
        ld      hl,tune
        add     hl,de
        jr      tt_piece
tt_here:
        rla
        jr      nc,tt_change
        inc     c
        jp      z,tt_stop               ; $FF: all of them end in the same frame
        ld      a,c
        and     $7F
        dec     a                       ; (this frame is one of them)
        ld      (ix + C_WAIT),a
        jr      tt_read_done
tt_change:
        ld      a,c
        and     15
        ld      (ix + C_VOLUME),a
        bit     5,c
        jr      z,tt_no_noise
        ld      a,(hl)
        inc     hl
        ld      (ix + C_NOISE),a
tt_no_noise:
        bit     4,c
        jr      z,tt_read_done
        ld      a,(hl)
        inc     hl
        ld      (ix + C_PERIOD),a
        ld      a,(hl)
        inc     hl
        ld      (ix + C_PERIOD + 1),a
tt_read_done:
        ld      a,(ix + C_LEFT)
        or      a
        jr      z,tt_on
        dec     a
        ld      (ix + C_LEFT),a
        jr      nz,tt_on
        ld      l,(ix + C_BACK)
        ld      h,(ix + C_BACK + 1)
tt_on:
        ld      (ix + C_AT),l
        ld      (ix + C_AT + 1),h
tt_next:
        ld      de,C_SIZE
        add     ix,de
        dec     b
        jp      nz,tt_channel

; to the chips: all of it, every frame
        ld      ix,channels
        xor     a
        call    ay_chip
        call    tt_chip
        ld      a,1
        call    ay_chip
        call    tt_chip
        xor     a                       ; (the first is the one that is found chosen)
ay_chip:                                ; the AY that the ports mean from now on: a = 0 or 1; changes af, bc
        IFDEF   AQPLUS
        add     a,a
        add     a,$F7                   ; the ports to choose a register: $F7 and $F9; its value goes to the one before
        ld      (ay_port),a
        ret
ay_port:        defb    $F7
        ELSE
        cpl                             ; the Next: $FF the first, $FE the second, on both sides
        ld      bc,AY_REGISTER
        out     (c),a
        ret
        ENDIF

tt_chip:                                ; the three channels at ix
        ld      de,$3F00                ; d = the mixer: nothing heard; e = the channel
        ld      l,$FE                   ; what makes its tone heard, and with three more turns its noise
tt_out:
        ld      a,(ix + C_PERIOD)
        or      (ix + C_PERIOD + 1)
        jr      z,tt_no_tone
        ld      a,d
        and     l
        ld      d,a
        ld      a,e
        add     a,a
        ld      h,(ix + C_PERIOD)
        call    ay_write
        inc     a
        ld      h,(ix + C_PERIOD + 1)
        call    ay_write
tt_no_tone:
        ld      a,(ix + C_VOLUME)
tt_fade:
        sub     0
        jr      nc,tt_loud
        xor     a
tt_loud:
        ld      h,a
        ld      a,e
        add     a,8
        call    ay_write
        ld      a,(ix + C_NOISE)
        or      a
        jr      z,tt_quiet
        ld      h,a
        ld      a,6
        call    ay_write
        ld      a,l
        rlca
        rlca
        rlca
        and     d
        ld      d,a
tt_quiet:
        rlc     l
        ld      bc,C_SIZE
        add     ix,bc
        inc     e
        ld      a,e
        cp      3
        jr      nz,tt_out
        ld      h,d
        ld      a,7
ay_write:                               ; register a = h; changes bc
        IFDEF   AQPLUS
        ld      b,a
        ld      a,(ay_port)
        ld      c,a
        ld      a,b
        out     (c),a
        dec     c
        out     (c),h
        ret
        ELSE
        ld      bc,AY_REGISTER
        out     (c),a
        ld      b,AY_VALUE / 256
        out     (c),h
        ret
        ENDIF

tt_stop:
        xor     a
        ld      (_tune_on),a
        ld      a,1
        call    ay_chip
        call    ay_silent
        xor     a
        call    ay_chip
ay_silent:
        ld      h,0
        ld      a,8
        call    ay_write
        inc     a
        call    ay_write
        inc     a
        jr      ay_write

channels:
        defs    CHANNELS * C_SIZE
tune:                                   ; up to BUFFER bytes (tools/music.py)
        IFDEF   AQPLUS
        defs    $4000 - $ % $4000
        ELSE
        defs    13500

        INCLUDE "assets/common/music.inc"
        ENDIF
