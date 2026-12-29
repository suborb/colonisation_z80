/* A fight: what its rules (combat.c, code bank E) and its screen (battle.c, code bank C) share, with the variables in the main memory (battle.c).  Names as in tools/combat.py */
#define ASK 1                           /* fight: the screens */
#define RESULT 2
#define TRIBUTE 3                       /* (at once: he has chosen to demand it, natives.c) */
enum { LOST, WON, EVADED, CASHED };     /* f_end */
enum { GONE, CAPTURED, DEMOTED, DAMAGED };              /* f_fate: what became of the loser */
enum { NO_TOWN, SMALLER, BURNT, TAKEN };                /* f_town */
#define JOINED 1                        /* f_extra */
#define PROMOTED 2
#define BOWED 4
#define VILLAGERS 254                   /* f_who: who defended, when it was not a unit (then its type) */
#define TOWNSMEN 255

extern uint8_t f_lines;                 /* the lines to choose from */
extern uint8_t f_unit, f_x, f_y, f_pick, f_who, f_end, f_fate, f_town, f_extra;
extern uint8_t f_breaks;                /* the player is at peace with them */
extern uint8_t f_foe;                   /* whom he fights: a power, 5 the King, or 8 + the tribe */
extern uint8_t f_now;                   /* DEMOTED: what the loser is now; CAPTURED: the hundreds of gold of a treasure */
extern uint8_t f_kind;                  /* what the attacker was before the fight */
extern int16_t f_att, f_def;
extern uint16_t f_sum;                  /* treasure: hundreds of gold; CASHED: gold */
