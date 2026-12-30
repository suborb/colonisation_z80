; The data on the Aquarius+: assets/zxn's, in the pages that tools/aqplus.py gives the banks (build/aqplus/gen/banks.inc).
; Bank 5, what the program reads and writes without paging, is at $8000-$BFFF here.
        INCLUDE "build/aqplus/gen/banks.inc"

        SECTION BANK_26
        BINARY "build/aqplus/gen/art_0.bin"     ; the town's art (tools/aqplus.py pack_art())
        SECTION BANK_27
        BINARY "build/aqplus/gen/art_1.bin"
        SECTION BANK_30
        BINARY "build/aqplus/gen/records.bin"  ; the towns' records; the palettes (tiles.asm set_palettes)
        SECTION BANK_0                          ; the sound that plays, after the tables to unpack it (sound.asm)
        INCLUDE "assets/zxn/sounds.inc"
        DEFS    0x4000 - 512
        SECTION BANK_20
        BINARY "assets/zxn/atlas_0.bin"
        SECTION BANK_21
        BINARY "assets/zxn/atlas_1.bin"
        SECTION BANK_22
        BINARY "assets/zxn/atlas_2.bin"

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
_terrain_map:   BINARY "assets/zxn/terrain.bin"
_resource_map:  BINARY "assets/zxn/resource_map.bin"
_road_bits:     BINARY "assets/zxn/road.bin"
_colony_names:  BINARY "assets/zxn/names.bin"
_ocean_bits:    BINARY "assets/zxn/ocean.bin"
_plow_bits:     BINARY "assets/zxn/plow.bin"
_seen_bits:     BINARY "assets/zxn/seen.bin"
_income:        DEFS    64

        SECTION BANK_32
        BINARY "assets/zxn/regions.bin"
        DEFS    0x2000 - $
        BINARY "build/aqplus/gen/tiles.bin"     ; tiles.asm
        SECTION BANK_42
        BINARY "assets/zxn/texts_0.bin"
        SECTION BANK_43
        BINARY "assets/zxn/texts_1.bin"
        BINARY "assets/zxn/portraits_43.bin"    ; (the other pictures are read when needed)
        SECTION BANK_47                         ; its lower half is for a page from pages.dat, in the upper things are unpacked
        DEFS    0x4000
        SECTION BANK_24
_scenario:      BINARY "assets/zxn/scenario.bin"
