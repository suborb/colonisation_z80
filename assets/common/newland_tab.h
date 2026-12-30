/* made by tools/mkdata.py from tools/newland.py */
#define WEST 3
#define EAST 45
#define NORTH 2
#define SOUTH 68
#define EQUATOR 36
#define QUEUE 1024
#define CITIES 36
#define REGION_PAGE 64
#define BITS 522
#define DRY_KINDS 526u
#define WET_KINDS 57536u
#define RES_FISH 1
#define RES_SILVER 10
#define RES_ORE 11
static const uint16_t land_of[3] = { 800, 1200, 1700 };
static const uint8_t steps_of[3] = { 6, 24, 110 };
static const uint8_t more_of[3] = { 15, 63, 127 };
static const uint8_t kind_bound[128] = { 0, 6, 6, 7, 7, 35, 35, 54, 54, 59, 59, 59, 59, 96, 96, 255, 0, 7, 13, 26, 28, 69, 72, 97, 97, 106, 109, 110, 110, 194, 195, 255, 0, 14, 17, 55, 72, 108, 108, 114, 114, 125, 131, 138, 167, 221, 221, 255, 7, 25, 30, 59, 59, 94, 94, 94, 101, 129, 129, 141, 141, 245, 252, 255, 8, 53, 53, 83, 100, 113, 113, 113, 118, 162, 166, 193, 244, 247, 255, 255, 0, 19, 60, 128, 138, 138, 138, 138, 138, 144, 212, 241, 255, 255, 255, 255, 4, 4, 19, 26, 47, 47, 47, 47, 161, 161, 238, 238, 255, 255, 255, 255, 66, 66, 66, 71, 82, 82, 82, 82, 245, 245, 252, 252, 255, 255, 255, 255 };
static const uint8_t site_bits[64] = { 0, 9, 0, 0, 0, 4, 0, 0, 1, 2, 0, 8, 0, 0, 0, 2, 4, 0, 9, 0, 0, 0, 6, 0, 8, 1, 0, 0, 0, 4, 0, 1, 2, 0, 0, 8, 0, 0, 0, 6, 0, 8, 1, 0, 0, 0, 4, 0, 9, 2, 0, 0, 0, 0, 0, 1, 6, 0, 8, 0, 0, 0, 2, 4 };
static const uint8_t villages_of[8] = { 5, 3, 5, 11, 4, 7, 7, 14 };
static const uint8_t share_of[3] = { 6, 8, 9 };
static const uint8_t level_of[8] = { 3, 2, 1, 1, 1, 0, 0, 0 };
static const uint8_t tribe_pic[8] = { 4, 3, 2, 2, 2, 1, 1, 1 };
static const uint8_t tribe_flag[8] = { 0, 0, 5, 6, 7, 5, 6, 7 };
static const uint8_t forest_prime[8] = { 13, 2, 8, 13, 9, 9, 7, 7 };
static const uint8_t open_prime[8] = { 7, 2, 3, 4, 5, 6, 7, 7 };
