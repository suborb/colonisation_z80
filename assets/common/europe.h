/* made by tools/mkdata.py from tools/europe.py: do not edit */
static const uint8_t price_min[16] = {1, 3, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 2};
static const uint8_t price_max[16] = {6, 7, 5, 5, 6, 2, 6, 20, 11, 20, 20, 20, 20, 12, 9, 20};
static const uint8_t spread[16] = {7, 1, 1, 1, 1, 4, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t up[16] = {3, 4, 4, 4, 4, 3, 2, 8, 3, 4, 4, 4, 4, 2, 2, 2};
static const uint8_t down[16] = {2, 6, 8, 6, 20, 2, 4, 1, 2, 4, 4, 4, 4, 3, 2, 2};
static const uint8_t price0[16] = {1, 7, 5, 4, 6, 2, 3, 20, 3, 14, 10, 13, 10, 3, 2, 3};
static const int8_t drift_turn[16] = {-1, -8, -10, -11, -13, 0, -7, -8, -3, -12, -11, -13, -11, 4, 5, 6};
static const int16_t drift0[16] = {-1, -13, -16, -16, -25, 0, -7, -8, -3, -12, -11, -13, -11, 4, 5, 6};
static const int16_t base0[16] = {860, 638, 744, 828, 628, 688, 679, 749, 926, 664, 918, 715, 971, 684, 869, 653};
static const int16_t sold0[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const int32_t income0[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t recruit0[3] = {25, 24, 22};
#define GOLD0 0
#define TAX0 0
#define RECRUITS0 0
#define ARTILLERY0 0
#define CROSSES0 2
#define NEED0 9
#define UNREST0 0
#define BOYCOTT0 0
#define PORT_X0 56
#define PORT_Y0 42
#define NBUY 6
#define NTRAIN 17
static const uint8_t buy_type[NBUY] = {11, 13, 14, 15, 16, 17};
static const uint16_t buy_price[NBUY] = {500, 1000, 2000, 3000, 2000, 5000};
static const uint8_t train_job[NTRAIN] = {0, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 20, 21, 24};
static const uint16_t train_price[NTRAIN] = {1100, 700, 600, 900, 1000, 1100, 1200, 1300, 950, 1000, 1050, 850, 1500, 1900, 1200, 2000, 1400};
static const uint8_t remap[25] = {0, 8, 5, 0, 6, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 13, 22, 20, 21, 22, 13, 24};      /* who emigrates in whose place */
