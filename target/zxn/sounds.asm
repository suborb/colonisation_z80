; The sound effects, in bank 0 with the packed sound that plays (tools/sounds.py says how it is packed, and unpack() there does what is done here).  plat_zxn.asm puts the bank in slots 6 and 7 and calls
; snd_start for a sound and snd_tick once a frame, from the interrupt.  The Next's DMA plays by itself, round and round, the 256 bytes at `ring`, which are always in slot 3; each frame what it has played is
; replaced by what comes next.  The sounds are read from the end of the .nex itself (tools/sounds.py puts them there): its loader leaves it open and
; writes the handle at _nex_file.  If it does not, there are no sounds.
        SECTION BANK_0
        PUBLIC  snd_start
        PUBLIC  snd_tick
        EXTERN  music_go
        EXTERN  _nex_file

        defc    DMA = $6B
        defc    DAC = $DF
        defc    ring = $7000            ; between the data in bank 5 and the variables: tools/mem_check.py keeps it free
        defc    F_READ = $9D
        defc    F_SEEK = $9F

; two tables of 256 bytes, each at a page's start
        INCLUDE "build/zxn/data/sounds.inc"
        INCLUDE "build/zxn/data/sound_tab.inc"

snd_base:       defm    "BASE"          ; where in the .nex the sounds begin: tools/sounds.py writes it here when it has put them there
snd_on:         defb    0
snd_left:       defw    0               ; samples to come
snd_at:         defw    0               ; the packed byte that is next
snd_put:        defb    0               ; where in the ring the next one goes
snd_low:        defb    0               ; bit 0: its low half is next
snd_row:        defb    0
snd_now:        defb    0
snd_quiet:      defb    0               ; how much silence has followed it

; In: a = the sound (SND_... of sounds.h).  Interrupts must be off; they are on when it returns
snd_start:
        push    ix
        push    iy
        ld      c,a
        ld      a,$83
        out     (DMA),a                 ; what plays stops
        xor     a
        ld      (snd_on),a
        ld      a,$80
        out     (DAC),a
        im      1                       ; for NextZXOS, as in plat_file_open; the music holds its notes for a moment
        nextreg $C0,0
        ld      b,0                     ; six bytes each
        ld      h,b
        ld      l,c
        add     hl,hl
        add     hl,bc
        add     hl,hl
        ld      bc,snd_tab
        add     hl,bc
        push    hl
        pop     iy
        ld      a,(_nex_file)
        inc     a
        jp      z,ss_back
        ld      e,(iy + 0)
        ld      d,(iy + 1)
        ld      c,(iy + 2)
        ld      a,(iy + 3)
        ld      (snd_wait),a
        ld      l,(iy + 4)
        ld      h,(iy + 5)
        push    hl
        add     hl,hl
        ld      (snd_left),hl
        ld      hl,(snd_base)           ; (three bytes are enough)
        add     hl,de
        ex      de,hl
        ld      a,(snd_base + 2)
        adc     a,c
        ld      c,a
        ld      b,0
        ld      ix,0
        ld      iy,$5C3A
        ld      a,(_nex_file)
        rst     8
        defb    F_SEEK
        pop     bc
        jr      c,ss_back
        ld      ix,snd_room
        ld      a,(_nex_file)
        push    bc
        rst     8
        defb    F_READ
        pop     hl
        jr      c,ss_back
        or      a                       ; all of it?
        sbc     hl,bc
        jr      nz,ss_back
        di
        ld      hl,snd_room
        ld      (snd_at),hl
        xor     a
        ld      (snd_put),a
        ld      (snd_low),a
        ld      (snd_row),a
        ld      (snd_quiet),a
        ld      a,$80
        ld      (snd_now),a
        ld      b,0                     ; the whole ring
        call    snd_unpack
        ld      hl,(snd_left)
        dec     h
        ld      (snd_left),hl
        ld      a,$08                   ; the DACs are on
        ld      bc,$243B
        out     (c),a
        inc     b
        in      a,(c)
        or      %00001000
        out     (c),a
        ld      hl,snd_dma
        ld      bc,(snd_dma_end - snd_dma) * 256 + DMA
        otir
        ld      a,1
        ld      (snd_on),a
ss_back:
        pop     iy
        pop     ix
        jp      music_go

; the DMA's orders: 256 bytes from the ring to the DAC, one each snd_wait * 1/875000 s, in bursts, and from the start again
snd_dma:
        defb    $C3                     ; reset
        defb    $7D                     ; WR0: from A to B; the start and the length follow
        defw    ring, 256
        defb    $54, $02                ; WR1: A is memory and goes up; two cycles
        defb    $68, $22                ; WR2: B is a port and stays; two cycles, and the wait follows:
snd_wait:
        defb    0
        defb    $CD                     ; WR4: bursts; the port follows
        defw    DAC
        defb    $A2                     ; WR5: begin again at the end
        defb    $BB, $08                ; what can be read: where in A it is, the low byte
        defb    $CF, $87                ; load, go
snd_dma_end:

; from the interrupt: AF, BC, DE and HL are saved there
snd_tick:
        ld      a,(snd_on)
        or      a
        ret     z
        ld      a,$A7                   ; begin reading
        out     (DMA),a
        in      a,(DMA)
        ld      hl,snd_put
        sub     (hl)                    ; as many have been played since
        ret     z
        ld      b,a
        ld      hl,(snd_left)
        ld      a,h
        or      a
        jr      nz,st_all
        ld      a,l
        or      a
        jr      z,st_silence
        cp      b
        jr      nc,st_all
        ld      c,a                     ; the last ones, and then silence
        ld      a,b
        sub     c
        push    af
        ld      b,c
        call    st_all
        pop     bc
        jr      st_silence
st_all:
        ld      e,b
        ld      d,0
        or      a
        sbc     hl,de
        ld      (snd_left),hl
        jr      snd_unpack
st_silence:                             ; b of it
        ld      a,(snd_put)
        ld      l,a
        ld      h,ring / 256
        ld      c,b
st_byte:
        ld      (hl),$80
        inc     l
        djnz    st_byte
        ld      a,l
        ld      (snd_put),a
        ld      hl,snd_quiet
        ld      a,c
        add     a,(hl)
        ld      (hl),a
        ret     nc                      ; (once the ring has nothing else, stop)
        ld      a,$83
        out     (DMA),a
        xor     a
        ld      (snd_on),a
        ret

; b samples (0: 256) into the ring
snd_unpack:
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
        ld      hl,(snd_at)
        ld      a,(snd_put)
        ld      e,a
        ld      d,ring / 256
        ld      a,(snd_low)
        ld      c,a
su_next:
        ld      a,(hl)
        inc     c
        bit     0,c
        jr      z,su_low
        rrca                            ; the high half: the byte is wanted once more
        rrca
        rrca
        rrca
        dec     hl
su_low: inc     hl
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
        jr      nz,su_down
        add     a,e
        jr      nc,su_put
        ld      a,255
        jr      su_put
su_down:
        sub     e
        jr      nc,su_put
        xor     a
su_put: ld      d,a
        exx
        ld      (de),a
        inc     e
        djnz    su_next
        ld      a,c
        ld      (snd_low),a
        ld      a,e
        ld      (snd_put),a
        ld      (snd_at),hl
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

        PUBLIC  snd_room
snd_room:                               ; to the bank's end: SND_ROOM bytes (tools/sounds.py; tools/mem_check.py)
