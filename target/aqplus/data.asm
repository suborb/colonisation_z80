; The data on the Aquarius+: assets/common's, in the pages that tools/aqplus.py gives the banks (build/aqplus/gen/banks.inc).
; Bank 5, what the program reads and writes without paging, is at $8000-$BFFF here.
        INCLUDE "build/aqplus/gen/banks.inc"

        SECTION BANK_26
        BINARY "build/aqplus/gen/art_0.bin"     ; the town's art (tools/aqplus.py pack_art())
        SECTION BANK_27
        BINARY "build/aqplus/gen/art_1.bin"
        SECTION BANK_30
        BINARY "build/aqplus/gen/records.bin"  ; the towns' records; the palettes (tiles.asm set_palettes)
        SECTION BANK_0                          ; the sound that plays, after the tables to unpack it (sound.asm)
        INCLUDE "assets/common/sounds.inc"
        DEFS    0x4000 - 512
        SECTION BANK_20
        BINARY "assets/common/atlas_0.bin"
        SECTION BANK_21
        BINARY "assets/common/atlas_1.bin"
        SECTION BANK_22
        BINARY "assets/common/atlas_2.bin"

        SECTION BANK_5
        PUBLIC  _terrain_map
        PUBLIC  _resource_map
        PUBLIC  _scenario
        PUBLIC  _colony_names
        PUBLIC  _ocean_bits
        PUBLIC  _road_bits
        PUBLIC  _plow_bits
        PUBLIC  _seen_bits
        PUBLIC  _income
_terrain_map:   BINARY "assets/common/terrain.bin"
_resource_map:  BINARY "assets/common/resource_map.bin"
_road_bits:     BINARY "assets/common/road.bin"
_colony_names:  BINARY "assets/common/names.bin"
_ocean_bits:    BINARY "assets/common/ocean.bin"
_plow_bits:     BINARY "assets/common/plow.bin"
_seen_bits:     BINARY "assets/common/seen.bin"
_income:        DEFS    64
        PUBLIC  _v_mark                 ; (src/game.c)
_v_mark:        DEFS    64

        SECTION BANK_32
        BINARY "assets/common/regions.bin"
        DEFS    0x2000 - $
        BINARY "build/aqplus/gen/tiles.bin"     ; tiles.asm
        SECTION BANK_42
        BINARY "assets/common/texts_0.bin"
        SECTION BANK_43
        BINARY "assets/common/letters.bin"
        BINARY "assets/common/portraits_43.bin"    ; (the other pictures are read when needed)
        SECTION BANK_47                         ; its lower half is for a page from pages.dat, in the upper things are unpacked
        DEFS    0x4000
        SECTION BANK_24
_scenario:      BINARY "assets/common/scenario.bin"
