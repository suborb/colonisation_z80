/* made by tools/mkdata.py: picture numbers in the atlas (tools/terrain.py), and where it is */
#define ATLAS_PAGE 40                    /* its first 8 KB page */
#define SCRATCH_PAGE 95                  /* for unpacking */
#define PIC_MOUNTAIN 12
#define PIC_HILLS 28
#define PIC_FOREST 44
#define PIC_RIVER_MAJOR 60
#define PIC_RIVER_MINOR 76
#define PIC_UNEXPLORED 60
#define PIC_PLOWED 76
#define PIC_UNITS 92
#define PIC_LOST_CITY 120
#define PIC_BAY 121
#define PIC_TRADE 125
#define PIC_ORDINARY 153
#define PIC_HURT 158
#define PIC_STAR 159
#define PIECE_FRINGE 0
#define PIECE_COAST 48
#define PIECE_MOUTH 80
#define PIECE_ROAD 88
#define PIECE_RESOURCE 97
#define PIECE_LETTER 110
#define PIC_COLONY (PIC_UNITS + 0)
#define PIC_VILLAGE(level) (PIC_UNITS + 1 + (level))
#define PIC_UNIT(type) (PIC_UNITS + 5 + (type))
