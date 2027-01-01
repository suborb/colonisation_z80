/* What the natives ask for, and missionaries: what tribes.c (code bank Q), demand.c (H), braves.c (P), worth.c (G), heresy.c (K), natives.c (D) and combat.c (E) share.  The rules are in tools/tribes.py and tools/braves.py */
enum { MISSIONS = 1, WHOM_TO, FOR_GOLD, ANSWER, WANT_GOODS, BEG_FOOD, COMPLAIN, VENGEANCE, SPIES, HERESY, COUNCIL, SMOTE, WANT_WAGON, WELCOME, PIPE, SHUNNED };         /* plea: the screens */
enum { CALM = 1, GRUMBLING, DEMANDING };                         /* braves.c: how the brave is who has come to a town */
enum { LAUGHS, SEES_THROUGH, TREMBLES, BOWS };                   /* threat() */
uint8_t town_near(uint8_t power, uint8_t v) __banked;            /* tribes.c, for envoy.c in the same bank */
uint16_t muster(uint8_t n) __banked;             /* and the other way round */
#define DEFIED 127                       /* p_delta: they do not get what they wanted */
extern uint8_t p_good, p_brave, p_worth, stop_x, stop_y;         /* what they want, who has come for it, how much it soothes them; where a wagon train is that they have stopped */
extern uint16_t p_sum;
extern uint8_t might_there;              /* might_of(): in that region (255 at most) */
uint16_t might_of(uint8_t side, uint8_t land) __banked;          /* combat.c: the strength of all the player's units on land, or (NATIVE + t) of tribe t's: 255 at most */
int16_t brave_odds(uint8_t i, uint8_t x, uint8_t y) __banked;    /* how an attack would go */
void brave_march(uint8_t i, uint8_t x, uint8_t y) __banked;
void raid(uint8_t i, uint8_t x, uint8_t y) __banked;
uint8_t meet(uint8_t v) __banked;                                /* natives.c */
void smoke(uint8_t no) __banked;                                 /* pipe.c: the answer to WELCOME */
uint8_t greeted(uint8_t v, uint8_t k) __banked;                  /* natives.c: the first meeting? */
int16_t food_lacks(uint8_t v) __banked;
void brave_gives(uint8_t v, uint8_t k, uint8_t fed) __banked;    /* a convert, food (not when they have just been fed) or a present */
uint8_t threat(uint8_t v) __banked;                              /* worth.c */
uint8_t nearest_town(uint8_t x, uint8_t y) __banked;             /* of the player's, on the same land; or 255 */
#define NOT_WORTH (-999)
int16_t worth(uint8_t i, uint8_t x, uint8_t y, uint8_t cross) __banked;         /* worth.c: points for an attack on the player there */
void brave_in_town(uint8_t i, uint8_t k) __banked;               /* demand.c */
void brave_at(uint8_t i, uint8_t x, uint8_t y) __banked;
void calm_down(uint8_t t, uint8_t much) __banked;                /* natives.c */
uint8_t arms_himself(uint8_t i, uint8_t t) __banked;
uint8_t level_of(uint8_t t) __banked;
uint8_t anger_at(uint8_t t, uint8_t power) __banked;             /* tribes.c */
uint8_t denounce(uint8_t power, uint8_t sly) __banked;           /* heresy.c: the mission of p_village; does he win? */
void begged(uint8_t given) __banked;
uint8_t wagon_at(void) __banked;                                 /* tribes.c: the first hold of the wagon train at stop_x, stop_y, or 255 */
void incite(uint8_t power, uint8_t t) __banked;                  /* tribe t is at war with this power */
#define HAVOC 0                         /* p_say, for SPIES */
#define RAZED 1
#define MAD 8                           /* tribe_foe[]: whom each tribe is at war with, the power + 4 for each turn left; and here a bit for each that has declared war on the player */
