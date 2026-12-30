/* made by tools/mkdata.py from tools/pioneers.py: do not edit */
/* this page: a byte a square, its continent or ocean; then a nibble a square, its prime resource once it is cleared; then a bit, bought from the natives */
#define REGION_PAGE 64
#define CLEARED_AT 4176
#define BOUGHT_AT 6264
static const uint8_t work_turns[21] = {4, 3, 3, 3, 3, 3, 5, 7, 4, 4, 4, 4, 4, 6, 6, 7, 4, 2, 2, 7, 4};
static const uint8_t wood[8] = {60, 40, 80, 60, 80, 60, 60, 60};
static const uint8_t reach_of[4] = {1, 1, 2, 3};
static const uint8_t tribe_rank[8] = {3, 2, 1, 1, 1, 0, 0, 0};
#define TRIBE_WORDS "Inca", "Aztec", "Arawak", "Iroquois", "Cherokee", "Apache", "Sioux", "Tupi"
