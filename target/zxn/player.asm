; The music player, in bank 1 with the tune it plays (unpacked).  One AY-3-8912: only the two ports below are the Next's own.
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
        defc    C_SIZE = 7

; In: a = the page, de = the offset of the packed tune (in slots 0 and 1, the ROM's: interrupts must be off)
tune_start:
        nextreg $50,a
        inc     a
        nextreg $51,a
        ex      de,hl
        ld      de,tune
        call    asm_dzx0_standard
        nextreg $50,$FF
        nextreg $51,$FF
        ld      hl,channels             ; all three from nothing
        ld      de,channels + 1
        ld      bc,3 * C_SIZE - 1
        ld      (hl),0
        ldir
        ld      hl,tune + 4
        ld      (channels + C_AT),hl
        ld      hl,(tune)
        ld      de,tune
        add     hl,de
        ld      (channels + C_SIZE + C_AT),hl
        ld      hl,(tune + 2)
        add     hl,de
        ld      (channels + 2 * C_SIZE + C_AT),hl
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
        ld      b,3
tt_channel:
        ld      a,(ix + C_WAIT)
        or      a
        jr      z,tt_read
        dec     (ix + C_WAIT)
        jr      tt_next
tt_read:
        ld      l,(ix + C_AT)
        ld      h,(ix + C_AT + 1)
        ld      a,(hl)
        inc     hl
        ld      c,a
        rla
        jr      nc,tt_change
        inc     c
        jp      z,tt_stop               ; $FF: all three end in the same frame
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
        ld      (ix + C_AT),l
        ld      (ix + C_AT + 1),h
tt_next:
        ld      de,C_SIZE
        add     ix,de
        djnz    tt_channel

; to the chip: all of it, every frame
        ld      ix,channels
        ld      de,$3800                ; d = the mixer: three tones, no noise; e = the channel
        ld      l,$F7                   ; what makes its noise heard
tt_out:
        ld      a,e
        add     a,a
        ld      h,(ix + C_PERIOD)
        call    ay_write
        inc     a
        ld      h,(ix + C_PERIOD + 1)
        call    ay_write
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
        ld      a,d
        and     l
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
        ld      bc,AY_REGISTER
        out     (c),a
        ld      b,AY_VALUE / 256
        out     (c),h
        ret

tt_stop:
        xor     a
        ld      (_tune_on),a
        ld      h,a
        ld      a,8
        call    ay_write
        inc     a
        call    ay_write
        inc     a
        jr      ay_write

channels:
        defs    3 * C_SIZE
tune:                                   ; up to BUFFER bytes (tools/music.py)
        defs    15000

        INCLUDE "build/zxn/data/music.inc"
