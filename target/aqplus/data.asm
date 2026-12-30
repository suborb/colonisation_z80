; The data on the Aquarius+: assets/zxn's, in the pages that tools/aqplus.py gives the banks (build/aqplus/gen/banks.inc).
; Bank 5, what the program reads and writes without paging, is at $8000-$BFFF here.
        INCLUDE "build/aqplus/gen/banks.inc"

        INCLUDE "assets/zxn/art.inc"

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
        SECTION BANK_42
        BINARY "assets/zxn/texts_0.bin"
        SECTION BANK_43
        BINARY "assets/zxn/texts_1.bin"
        BINARY "assets/zxn/portraits_43.bin"    ; (the other pictures are not in the memory; every half page that is must have what the tables say)
        SECTION BANK_47
        BINARY "assets/zxn/portraits_47.bin"    ; and in its other half things are unpacked
        SECTION BANK_24
_scenario:      BINARY "assets/zxn/scenario.bin"
