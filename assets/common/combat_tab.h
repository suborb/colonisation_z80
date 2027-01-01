/* made by tools/mkdata.py from tools/combat.py: do not edit */
#define COVER_MOUNTAINS 6
#define COVER_HILLS 4
#if !defined(SOME) || defined(USES_TRIBE_LEVEL)             /* (an unused table takes room) */
static const uint8_t tribe_level[8] = {3, 2, 1, 1, 1, 0, 0, 0};
#endif
#if !defined(SOME) || defined(USES_COVER_TAB)             /* (an unused table takes room) */
static const uint8_t cover_tab[24] = {0, 0, 0, 0, 0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 2, 3, 0, 0, 0, 0, 0, 0, 1, 1};
#endif
#if !defined(SOME) || defined(USES_ATTACK_OF)             /* (an unused table takes room) */
static const uint8_t attack_of[23] = {0, 2, 0, 0, 3, 1, 5, 5, 6, 4, 0, 7, 0, 0, 0, 0, 8, 16, 24, 1, 2, 2, 3};
#endif
#if !defined(SOME) || defined(USES_DEFENCE_OF)             /* (an unused table takes room) */
static const uint8_t defence_of[23] = {1, 2, 1, 1, 3, 1, 5, 5, 6, 4, 0, 5, 1, 2, 6, 10, 8, 16, 24, 1, 2, 2, 3};
#endif
#if !defined(SOME) || defined(USES_GUNS_OF)             /* (an unused table takes room) */
static const uint8_t guns_of[23] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 4, 4, 12, 32, 0, 0, 0, 0};
#endif
#if !defined(SOME) || defined(USES_HULL_OF)             /* (an unused table takes room) */
static const uint8_t hull_of[23] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 20, 12, 32, 64, 0, 0, 0, 0};
#endif
#if !defined(SOME) || defined(USES_HOLD_COUNT)             /* (an unused table takes room) */
static const uint8_t hold_count[23] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 4, 6, 2, 4, 6, 0, 0, 0, 0};
#endif
