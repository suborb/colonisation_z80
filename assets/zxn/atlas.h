/* made by tools/mkdata.py: picture numbers in the atlas (tools/terrain.py) */
#define PIC_MOUNTAIN 12
#define PIC_HILLS 28
#define PIC_FOREST 44
#define PIC_RIVER_MAJOR 59
#define PIC_RIVER_MINOR 75
#define PIC_UNITS 91
#define PIC_RESOURCE 119
#define PIC_FOREST_INTERIOR 132
#define PIC_COAST 140
#define PIC_ROAD 147
#define PIC_PLOWED 156
#define PIC_LOST_CITY 157
#define PIC_TRADE 158
#define PIC_ORDINARY 186
#define PIC_HURT 191
#define PIC_COLONY (PIC_UNITS + 0)
#define PIC_VILLAGE(level) (PIC_UNITS + 1 + (level))
#define PIC_UNIT(type) (PIC_UNITS + 5 + (type))
