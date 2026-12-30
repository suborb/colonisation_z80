/* made by tools/mkdata.py from tools/cities.py */
#define NOTHING 1
#define VANISHED 2
#define SHRINES 3
#define MOUNDS 4
#define SURVIVORS 5
#define GIFT 6
#define RUINS 7
#define CIBOLA 8
#define FOUNTAIN 9
#define SACRED 10
#define EMPTY 11
#define TRINKETS 12
#define HOARD 13
#define NEAR 5
#define YOUTH 5
#define SHRINE_ANGER 15
#define GRAVE_ANGER 100
#define DIG_BAD 55
static const uint8_t city_chance[] = { 30, 15, 8, 12, 10, 13, 8, 2, 2, 24, 8, 6, 14, 12, 18, 12, 3, 3, 20, 3, 4, 16, 14, 21, 14, 4, 4 }, city_bad[] = { 53, 38, 27 }, dig_chance[] = { 20, 35, 30, 15 };
static const uint8_t sum_least[] = { 0, 0, 0, 0, 0, 0, 3, 10, 20, 0, 0, 0, 5, 10 };
static const uint8_t sum_most[] = { 0, 0, 0, 0, 0, 0, 10, 40, 60, 0, 0, 0, 20, 25 };
