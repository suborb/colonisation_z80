/* A visit to a native village: what its rules (natives.c, code bank D) and its screen (visit.c, code bank C) share */
#define NONE 255
#define EXPERT 16
#define GREET 1                         /* visit: the screens */
#define HOLD 2
#define SELL 3
#define BUY_WHICH 4
#define BUY 5
#define SAID 6
#define LIVE 1                          /* what a unit can do in a village */
#define CHIEF 2
#define FOUND 3
#define TRADE 4
#define SERVANT 25
#define CRIMINAL 26
#define CONVERT 27
enum { NOT_MET, MAD_AT_SHIPS, NO_TRADE, NO_NEED, NO_MORE, HAGGLED, EMPTY, POOR, DONE, LEARN_MAD, LEARN_CRIMINAL, LEARN_CONVERT, LEARN_MASTER, LEARN_ALREADY, LEARN_SLOW, LEARNED,
       CHIEF_BORED, CHIEF_KILL, CHIEF_GUIDES, CHIEF_TALES, CHIEF_GIFT, MISSION_SAID,
       TRIBUTE_PAID = MISSION_SAID + 4, TRIBUTE_POOR, TRIBUTE_LAUGH, TRIBUTE_NO, WAGON_LOST, GRUDGED };


extern uint8_t n_unit, n_pick, n_lines;                 /* who visits; the line chosen, of how many */
extern uint8_t n_can, n_tribe, n_mission, n_feel;       /* what he can do there (LIVE ...); the tribe; is there a mission; the mood of the village, 0-3 */
extern uint8_t n_good, n_tons, n_kind, n_round;         /* a trade: the load, how good they find it, have they raised the offer */
extern uint8_t n_said, n_arg;
extern int16_t n_price, n_limit;                        /* what is offered, and what the player can ask for or offer instead */
extern int16_t n_strength;               /* anger_by() */
void colony_worths(void) __banked;      /* anger.c */
uint8_t anger_by(uint8_t v) __banked;
extern uint8_t n_offer[3], n_wants[3];

uint8_t hold_of(uint8_t unit, uint8_t n);               /* its hold number n, 255 when it has not so many: in the main code */
