/* What the natives ask for, and missionaries: what tribes.c (code bank H), natives.c (D) and combat.c (E) share.  The rules are in tools/tribes.py */
enum { MISSIONS = 1, WHOM_TO, FOR_GOLD, ANSWER, WANT_GOODS, WANT_GOLD, BEG_FOOD, COMPLAIN, VENGEANCE, SPIES, HERESY, COUNCIL, ASKS, BEGS, SMOTE, WANT_WAGON };         /* plea: the screens; ASKS and BEGS are decided when the turn ends */
uint8_t town_near(uint8_t power, uint8_t v) __banked;            /* tribes.c, for envoy.c in the same bank */
uint16_t muster(uint8_t n) __banked;             /* and the other way round */
#define DEFIED 127                       /* p_delta: a wagon train has got away with its goods */
#define LASTS 20                        /* turns that a tribe is at war with another power */
#define HAVOC 0                         /* p_say, for SPIES */
#define RAZED 1
#define MAD 8                           /* tribe_foe[]: whom each tribe is at war with, the power + 4 for each turn left; and here a bit for each that has declared war on the player */
