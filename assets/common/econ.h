/* made by tools/mkdata.py from tools/economy.py: do not edit */
#define REC_PAGE 60
#define MAX_IN_BUILDING 3
#define CUSTOM_GOODS 7902
/* the rivals' towns: tools/rivals.py */
#define TOWN_LIMIT 12
#define SPARE_FOOD 4
#define LOW_LUMBER 20
#define RAW_ENOUGH 20
#define UNITS_LEFT 20
#define BELL_VALUE 4
#define NBUILD 17
static const uint8_t build_order[NBUILD] = {6, 0, 36, 15, 3, 1, 37, 19, 40, 16, 12, 7, 20, 2, 4, 13, 17};
static const uint8_t ton_value[16] = {0, 4, 3, 2, 4, 0, 3, 15, 0, 10, 10, 10, 10, 0, 4, 8};
#define RES_OASIS 2
#define RES_WHEAT 3
#define RES_GAME 13
#define RES_MINERALS 7
#define RES_SILVER 10
#define RES_ORE 11
#define RES_DEPLETED 12
/* by terrain row (8 open, 8 forested, arctic, ocean, sea lane, mountains, hills), then field job */
static const uint8_t yield_tab[21 * 9] = {
    2, 0, 0, 0, 0, 0, 2, 0, 0,
    1, 0, 0, 1, 0, 0, 2, 0, 0,
    4, 0, 0, 2, 0, 0, 1, 0, 0,
    2, 0, 0, 3, 0, 0, 0, 0, 0,
    2, 0, 3, 0, 0, 0, 0, 0, 0,
    3, 3, 0, 0, 0, 0, 0, 0, 0,
    2, 0, 2, 0, 0, 0, 2, 0, 0,
    2, 2, 0, 0, 0, 0, 2, 0, 0,
    1, 0, 0, 0, 3, 2, 1, 0, 0,
    1, 0, 0, 1, 2, 1, 1, 0, 0,
    2, 0, 0, 1, 3, 3, 0, 0, 0,
    1, 0, 0, 1, 2, 2, 0, 0, 0,
    1, 0, 1, 0, 2, 3, 0, 0, 0,
    2, 1, 0, 0, 2, 2, 0, 0, 0,
    1, 0, 1, 0, 2, 2, 1, 0, 0,
    1, 1, 0, 0, 1, 2, 1, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 3,
    0, 0, 0, 0, 0, 0, 0, 0, 3,
    0, 0, 0, 0, 0, 0, 4, 1, 0,
    1, 0, 0, 0, 0, 0, 4, 0, 0,
};
/* by prime resource, then field job: what it adds, -1 = doubles */
static const int8_t res_bonus[15 * 9] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 3,
    2, 0, 0, 0, 0, 0, 0, 0, 0,
    2, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -1, 0, 0, 0, 0, 0,
    0, 0, -1, 0, 0, 0, 0, 0, 0,
    0, -1, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 3, 1, 0,
    0, 0, 0, 0, 3, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 2, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 2, 0,
    0, 0, 0, 0, 0, 0, 2, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0,
    2, 0, 0, 0, 2, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const uint16_t item_hammers[49] = {64, 120, 320, 52, 120, 240, 52, 80, 240, 64, 64, 120, 64, 160, 200, 80, 80, 64, 160, 52, 120, 64, 64, 160, 64, 64, 160, 64, 64, 160, 400, 400, 56, 56, 160, 39, 52, 64, 176, 64, 64, 240, 192, 39, 128, 192, 320, 256, 512};
static const uint8_t item_tools[49] = {0, 10, 20, 0, 5, 10, 0, 5, 10, 0, 5, 10, 0, 5, 10, 0, 2, 0, 5, 2, 5, 0, 2, 10, 0, 2, 10, 0, 2, 10, 10, 10, 0, 2, 10, 0, 0, 0, 10, 0, 2, 10, 4, 0, 4, 8, 10, 12, 20};      /* tens */
static const uint8_t build_pop[42] = {3, 3, 8, 1, 8, 8, 1, 4, 8, 1, 255, 255, 4, 8, 10, 1, 1, 1, 1, 1, 4, 1, 1, 8, 1, 1, 8, 1, 1, 8, 255, 255, 1, 1, 6, 1, 3, 3, 16, 1, 1, 8};      /* colonists needed, 255 = cannot be built */
static const uint8_t build_prev[42] = {255, 0, 1, 255, 3, 4, 255, 6, 7, 255, 9, 10, 255, 12, 13, 255, 15, 255, 255, 255, 19, 255, 21, 22, 255, 24, 25, 255, 27, 28, 11, 30, 255, 32, 33, 255, 35, 255, 37, 255, 39, 40};      /* the building it replaces, 255 none */
#define NJOIN 6
static const uint8_t kit[NJOIN * 3] = {0, 0, 0, 50, 0, 0, 0, 0, 100, 0, 0, 0, 50, 50, 0, 0, 50, 0};      /* muskets, horses, tools handed in by unit types 0-5 */
static const uint8_t teach_level[29] = {1, 2, 2, 2, 1, 1, 1, 1, 1, 2, 2, 2, 2, 1, 2, 2, 3, 3, 4, 4, 1, 2, 1, 2, 3, 4, 4, 4, 4};      /* the school each trade needs, 4 none */
static const uint8_t start_bld[6] = {0, 2, 32, 9, 137, 0};
