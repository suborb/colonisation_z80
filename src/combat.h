/* A fight: what its rules (combat.c, code bank E) and its screen (battle.c, code bank C) share, with the variables in the main memory (battle.c).  Names as in tools/combat.py */
#define ASK 1                           /* fight: the screens */
#define RESULT 2
#define PRIZE 4                         /* which cargo of a beaten ship (cargo.c) */
#define TRIBUTE 3                       /* (at once: he has chosen to demand it, natives.c) */
#define KINGS_OFFER 5                         /* not fights, but treasure: the King's galleon would take it home (treasure.c); */
#define CASHED 6                        /* and what it has brought */
enum { LOST, WON, EVADED };             /* f_end */
enum { GONE, CAPTURED, DEMOTED, DAMAGED };              /* f_fate: what became of the loser */
enum { NO_TOWN, SMALLER, BURNT, TAKEN };                /* f_town (SMALLER in an attack on a town of his: somebody was killed, by trade f_breaks) */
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
/* how they come about, for the table of the fight (battle.c): f_facts lines in the order in which they count, each what it is, whose (THEIRS) and by how much (percent; LOWER: less that; POINTS: not percent) */
#define FACTS 16
extern uint8_t f_facts, f_fact[FACTS], f_much[FACTS], f_base[2];
enum { F_VETERAN, F_DRAKE, F_CARGO, F_TERRAIN, F_COLONY, F_VILLAGE, F_FORTIFIED, F_ATTACK, F_AMBUSH, F_SPAIN, F_LEVEL, F_FATIGUE, F_UNARMED, F_OPEN, F_NATIVES, F_LAST_HOPE, F_REBELS, F_TORIES };
#define F_WHAT 31
#define POINTS 32
#define LOWER 64
#define THEIRS 128
extern uint16_t f_sum;                  /* treasure: hundreds of gold */
/* somebody attacks the player: the same variables, seen from his side (f_kind is his unit, or TOWNSMEN; f_who theirs; f_unit the town, or 255; f_end what he did), kept to be told (battle.c) */
void set_upon(uint8_t i, uint8_t kind, uint8_t x, uint8_t y) __banked;       /* before: unit i attacks his `kind` */
void fought(uint8_t end, uint8_t fate, uint8_t loser) __banked;              /* after; f_town, f_sum, f_now and f_extra may have been set in between */
/* treasure.c */
void treasure_sold(uint8_t i) __banked;
extern uint8_t h_unit, h_pick;
void treasure_key(uint16_t keys) __banked;
void draw_treasure(void) __banked;
/* raid.c */
uint8_t improve(uint8_t i, int16_t base, int16_t bonus) __banked;           /* the winner may be promoted */
uint8_t loot(uint8_t level, uint8_t capital) __banked;                       /* in hundreds of gold */
#define RIVALS 128                      /* with the level: it is not the player who burns the village */
