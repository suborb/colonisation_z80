; The prototype's data, made by tools/mkdata.py (paths are relative to the project root, where the Makefile runs the compiler).
; The picture atlas is in three 16 KB banks (20 to 22: 8 KB pages 40 to 45, ZXN_ATLAS_PAGE in plat_zxn.asm) that appmake puts in the NEX; the
; program maps a picture's page into slot 6 ($C000) while it draws.
; The map data (terrain, resources) is in bank 5, which the NEX loader puts at $4000-$7FFF, where the program can read them without paging: that
; leaves the whole of $8000-$BFFF for the program's code, variables and stack.
        SECTION BANK_20
        BINARY "assets/zxn/atlas_0.bin"

        SECTION BANK_21
        BINARY "assets/zxn/atlas_1.bin"

        SECTION BANK_22
        BINARY "assets/zxn/atlas_2.bin"

        INCLUDE "assets/zxn/pedia.inc"    ; what is before the code in bank 36 (tools/pedia.py)
        INCLUDE "assets/zxn/art.inc"      ; the colony screen's sprites and the colonies' details, banks 26 on (tools/mkdata.py)

        SECTION BANK_5
        PUBLIC  _terrain_map
        PUBLIC  _resource_map
        PUBLIC  _scenario
        PUBLIC  _colony_names
        PUBLIC  _ocean_bits
        PUBLIC  _road_bits
        PUBLIC  _plow_bits
        PUBLIC  _seen_bits
        PUBLIC  _palette

_terrain_map:   BINARY "assets/zxn/terrain.bin"
_resource_map:  BINARY "assets/zxn/resource_map.bin"
_road_bits:     BINARY "assets/zxn/road.bin"
; $5B00-$5CFF holds the ROM's system variables (BORDCR at $5C48 and others are rewritten after loading), so no data may live there: skip to $5D00.
; ($ counts from the start of this file's part of the bank, so this file must come first: see the Makefile.  tools/mem_check.py checks it.)
        DEFS    0x1D00 - $
_colony_names:  BINARY "assets/zxn/names.bin"
_ocean_bits:    BINARY "assets/zxn/ocean.bin"
_plow_bits:     BINARY "assets/zxn/plow.bin"
_seen_bits:     BINARY "assets/zxn/seen.bin"
        PUBLIC  _income                 ; (src/europe.c: a variable, here because there is room)
_income:        DEFS    64
; the vector of the frame's interrupt, the 12th of a table that has no others (plat_zxn.asm)
        ALIGN   32
        DEFS    22
        PUBLIC  frame_vector
        EXTERN  frame_interrupt
frame_vector:   DEFW    frame_interrupt
; which continent or ocean each square belongs to (page 64: src/natives.c), what is under its forest and whether it was bought (src/pioneer.c)
        SECTION BANK_32
        BINARY "assets/zxn/regions.bin"
        DEFS    0x2000 - $
; page 65: the small letters, z88dk's font_4x8_default (libsrc/font/font_4x8): 8 bytes a character from 32 on, the pixels in the high four bits (and again in the low four)
        BINARY "target/zxn/font_4x8.bin"

; the Amiga game's texts (tools/texts.py), for tell() in src/game.c
        SECTION BANK_42
        BINARY "assets/zxn/texts_0.bin"
        SECTION BANK_43
        BINARY "assets/zxn/texts_1.bin"

        INCLUDE "assets/zxn/portraits.inc"

; what is only read once is in the second code bank
        SECTION BANK_24
_scenario:      BINARY "assets/zxn/scenario.bin"
_palette:       BINARY "assets/zxn/palette.pal"
