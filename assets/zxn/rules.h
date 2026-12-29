/* made by tools/mkdata.py from the game's tables (build/rules.json): do not edit */
#define NUNIT_TYPES 23
static const uint8_t unit_moves[NUNIT_TYPES] = {1, 1, 1, 2, 4, 4, 1, 4, 4, 1, 1, 1, 2, 4, 5, 6, 8, 6, 5, 1, 1, 4, 4};      /* movement points a turn */
static const uint8_t open_cost[8] = {1, 1, 1, 1, 1, 1, 2, 2};      /* terrain move cost: tundra .. swamp */
static const uint8_t forest_cost[8] = {2, 1, 2, 2, 2, 2, 3, 3};    /* boreal .. rain forest */
#define COST_ARCTIC 2
#define COST_HILLS 2
#define COST_MOUNTAINS 3
