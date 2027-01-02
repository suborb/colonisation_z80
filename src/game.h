/* The game's state and the functions its parts share: game.c (the map, units, turns, the colony screen), economy.c (the colonies), world.c (set-up, the computer's units, the
   status line), europe.c (trade, immigration, voyages, the Europe screen) and names.c. */
#ifndef GAME_H
#define GAME_H

#include "plat.h"

#define MAP_W 58
#define MAP_H 72
#define MAXU 200
#define MAXC 64
#define MAXV 64
#define PLAYER 0                         /* England */
#define NATIVE 4                         /* a unit's nation when it is not one of the four powers */
#define KING 5                           /* the King's units in the War of Independence, and the towns he takes */
#define DEAD 7                           /* the nation of a unit that no longer exists: it keeps its slot, off the map */

/* the map (tools/mkdata.py) */
extern uint8_t terrain_map[];           /* a byte a square: low 5 bits the terrain, the high 3 bits a feature */
extern uint8_t resource_map[];          /* a nibble a square (the even square in the low nibble): the prime resource, 0 none */
extern uint8_t road_bits[];              /* a bit a square: a road, */
extern uint8_t plow_bits[];              /* plowed (pioneer.c changes all four) */
extern uint8_t seen_bits[];              /* the player has seen it (view.c; the rules are in tools/sight.py) */

extern uint8_t ocean_bits[];       /* a bit a square: where a ship may sail (tools/movement.py) */
extern const char colony_names[];        /* the towns' names, one after the other (tools/mkdata.py names.bin) */

/* names.c */
extern const char *const open_name[8], *const forest_name[8], *const other_name[5], *const unit_name[], *const build_name[42], *const job_name[29], *const good_name[19], *const power_name[4], *const port_name[4];
extern const char *nation_name[6];        /* by power: the player's nation has changed places with England (name_nations) */
extern const char new_colony_name[], nothing_name[];

/* The program has thirteen code banks for the same addresses, $C000-$FFFF; each file says in its `#pragma codeseg` which is its own, and what comes before that is in the main code, which is always there.
   A function that is called from outside its bank is __banked: the compiler then calls it by way of banked_call (plat_zxn.asm), which brings its bank in and the caller's back.
   What a pointer points to must be in the main memory (or in the function's own bank): the caller's constants and variables are gone meanwhile.  tools/play_check.py's build() checks both. */

/* palette entries */
#define FLAG_COLOUR_0 32                 /* the first power's flag colour (tools/mknext.py: England, France, Spain, Netherlands in four entries) */
#define INK 8                            /* the status line: white (PAPER: on the wood below the map) */
#define PAPER 1
#define UNDER_MAP 55                     /* the Next: letters in a line on the wood below the map, beside the little one */
#define BG_HEAD 30                       /* the Amiga colony screen's light blue and field green */
#define BG_FIELD 7
#define BLACK 1
#define WHITE 2
#define TEXT_INK 20                     /* what is said on the wood; what stands out in it is in INK */
#define GOLD 4
#define RED FLAG_COLOUR_0

#define NO_SPECIALTY 28
#define OFF_MAP 240                      /* a unit with this x or more is not on the map: */
#define TO_EUROPE 240                    /* on the ocean (its y the turns left), */
#define IN_PORT 241                      /* in Europe, */
#define TO_AMERICA 242                   /* or on the way back */

extern uint16_t turn;                    /* 1 is 1492; from 109 on, which is the spring of 1600, two a year */
#define TICK ((uint8_t)turn)             /* for what comes every so many turns */
extern uint8_t sel, curx, cury, news;
extern uint8_t nu, nc, nv, nc0;          /* units, colonies, native villages; nc0 the colonies the scenario started with (the later ones are named by number) */
extern uint8_t ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU], uspec[MAXU];      /* (uspec: what a person was trained as) */
extern uint8_t umoves[MAXU], uboard[MAXU], uhx[MAXU], uhy[MAXU];
extern uint8_t wpic[MAXV], wflag[MAXV], wtribe[MAXV];           /* (the tribe is worked out from the other two: name_tribes) */
extern const int8_t DX[8], DY[8];
extern uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC];    /* (cpop is a copy of the record's population, for the map) */
extern uint8_t wx[MAXV], wy[MAXV];

uint8_t coastal(uint8_t x, uint8_t y);
uint8_t colony_at(uint8_t x, uint8_t y);
uint8_t settled(uint8_t x, uint8_t y);
uint8_t rnd(void);
uint8_t new_unit(uint8_t type, uint8_t x, uint8_t y, uint8_t spec);              /* a new unit of the player's: 0 if there is no room for one */

uint8_t is_ship(uint8_t t);
uint8_t bit(const uint8_t *map, uint16_t at);
uint8_t is_water_sq(uint8_t v);
uint8_t blocked_for(uint8_t nation, uint8_t x, uint8_t y);
uint8_t try_move(uint8_t i, uint8_t d);
uint8_t full_moves(uint8_t i);
uint8_t can_found(uint8_t i);
uint8_t can_join(uint8_t i);
uint8_t can_sail(uint8_t i);

/* text and pictures (game.c) */
uint8_t put_str(char *line, uint8_t pos, const char *s);
uint8_t put_num(char *line, uint8_t pos, uint16_t n);
uint8_t put_colony_name(char *line, uint8_t pos, uint8_t k);
void blank(char *line, uint8_t len);
void show_on(uint8_t col, uint8_t row, const char *text, uint8_t len, uint8_t ink, uint8_t paper);        /* small letters: col 0-63 */
void para(uint8_t row) __banked;                 /* a paragraph in the small letters, black on BG_HEAD: where it begins, */
void para_add(const char *text);        /* its pieces, */
uint16_t gathered(void) __banked;       /* stand.c: the crosses, as they are shown */
void para_rank(uint8_t t, uint8_t spec) __banked;       /* rank.c: whether a soldier or scout is a proven one */
void para_unit(uint8_t i) __banked;     /* colony.c: a unit by its name: a colonist by his trade */
void para_num(uint16_t n);
uint8_t para_end(void) __banked;                 /* and the row after it */
extern const char *told_s[4];           /* what the Amiga's texts (T_..., texts.h) name, */
extern uint16_t told_n[4];              /* and their numbers */
uint8_t tell(uint8_t row, uint8_t id);  /* one of them as a paragraph; the row after it */
uint8_t our_line(uint8_t row, uint8_t n) __banked;    /* one of our own lines (T_OURPOWERS) */
void tell_part(uint8_t id, uint8_t n);  /* the text (n 0) or its answer n, between para() and para_end() */
void tell_line(uint8_t row, uint8_t id, uint8_t n, uint8_t paper);      /* its answer n (from 1 on), a line to choose */
void small_line(uint8_t row, const char *text, uint8_t paper);          /* a line to choose in words of our own; then more pieces, if any, */
void small_end(void);                   /* and this */
uint8_t home_of(uint8_t n);             /* which power n is: 0 England, 1 France, 2 Spain, 3 the Netherlands */
const char *people_of(uint8_t n);       /* "Dutch" */
void para_to(uint8_t col) __banked;
void para_gold(void) __banked;           /* the player's gold, as a number; and a line that tells it: europe.c and portrait.c */
void purse_note(uint8_t row) __banked;
extern uint8_t para_ink, para_paper, para_at;
/* wood.c (code bank G) */
#define PARA_WIDTH 62
extern char para_line[PARA_WIDTH + 3];
extern uint8_t para_in, para_row, para_top;
extern uint8_t wooden;                  /* the screen is wood: paragraphs are in the Amiga's letters, white, or black on GOLD */
extern uint8_t small_letters;           /* on the wood too, until the next wood(): for tables, and texts that are too long */
void para_char(char c) __banked;
void planks(void) __banked;             /* begins a screen of its own */
void box(void) __banked;                /* begins what is asked or told in a box over the map, which draw_map() in game.c draws twice: */
void box_begin(void) __banked;          /* unseen, */
uint8_t box_again(void) __banked;       /* and again with small letters if it was too high; */
void box_done(void) __banked;           /* then in the box, when what is under it is there */
void box_face(uint8_t w, uint8_t h) __banked;   /* a portrait of that size goes in, at (box_x, box_y) */
#define A_BOX_UP 1
#define TITLE_UP 3
#define BOX_FLOOR 175                   /* the last line of the highest box is its frame */
void full_picture(uint8_t n) __banked;  /* plat_screen(), or the wood alone */
#define TOWN_UP 2                       /* a town, which a box may stand over as well */
extern uint8_t box_bare, box_up, boxed, box_x, box_y;    /* the map must be drawn first; a box is on the screen; a box is being drawn */
void wood_letter(uint8_t col, uint8_t row, char c, uint8_t ink, uint8_t paper) __banked;
uint8_t wood_put(uint8_t x, uint8_t row, char c, uint8_t ink) __banked;
void job_title(uint8_t x, uint8_t spec) __banked;        /* amount.c: over the menu of jobs, whose they are */
char expert_letter(uint8_t job, uint8_t n) __banked;     /* pedia.c: of what such experts are called */
void wood_line(uint8_t col, uint8_t row, uint8_t wide, uint8_t high, uint8_t paper) __banked;
void mark_gold(uint8_t row, uint8_t paper);
void para_town(uint8_t k) __banked;      /* a colony's name (portrait.c) */
void status(uint8_t row) __banked;       /* begins a line of the status line, white on wood; status_end() ends it */
void status_end(void) __banked;
void para_text(uint8_t row, const char *text);        /* a paragraph of one piece: headings, hints */
extern uint8_t para_width;              /* how many small letters go on a line: 62, or less beside a portrait, until the screen is drawn again */
#define MAYORS 16                       /* speaker(): a chief is 2 * tribe, + 1 when he is angry; a mayor MAYORS + home_of() */
#define TROOPER 20                      /* the messengers */
#define GENTLEMAN 21
#define SCOUT_MAN 22
#define PRIEST 23
#define SAILOR 24
#define FATHERS 25                      /* + n: a founding father, who stands at the bottom right */
void speaker(uint8_t who) __banked;     /* portrait.c (code bank L) */
const char *country_of(uint8_t n);         /* "the Netherlands" */
void art_good(uint8_t x, uint8_t y, uint8_t good);
void art_person(uint8_t x, uint8_t y, uint8_t spec);
const char *item_name(uint8_t item);

/* ---- world.c (code bank B) ---- */
void start_game(void) __banked;
void ai_turn(void) __banked;
#ifndef AQPLUS
void show_panel(void) __banked;         /* target/zxn/strip.c: the chosen unit and its holds, below the map */
void little_map(uint8_t on) __banked;   /* target/zxn/little.c: the world, at its right end; */
uint8_t little_click(void) __banked;    /* a click on it, */
uint8_t mouse_below(uint8_t dy) __banked;     /* and the pointer there */
#endif
#ifdef AQPLUS                           /* panel.c: */
#define IN_PANEL 63                     /* para_in, when a paragraph is there */
void show_panel(void);
void all_wood(void);
void wood_again(uint8_t x, uint8_t row, uint8_t end, uint8_t w);        /* these rows are like the three above them */
void panel_text(uint8_t row, uint8_t end);
void panel_line(uint8_t n);
void panel_next(const char *words);
void panel_text_end(void);
uint8_t panel_square(uint8_t *x, uint8_t *y);
#define THEN(words) panel_next(words)
#else
#define THEN(words) para_add("  " words)
#endif
void draw_status(void) __banked;

/* ---- europe.c.  The rules, with their sources, are in tools/europe.py: the C is tested against it. ---- */
#define MAX_HOLDS 64
extern uint32_t gold;
extern int16_t crosses, need;            /* towards the next emigrant */
extern uint8_t tax, rebels, in_europe, pick;
extern uint16_t boycott;                 /* a bit a good: Europe does not trade it */
extern uint8_t tax_rise, party_good, party_col;                  /* the King has raised the tax by tax_rise: does the player pay, or throw this good of this colony into the sea?  0: no question */
extern uint8_t nhold, hold_ship[MAX_HOLDS], hold_good[MAX_HOLDS], hold_tons[MAX_HOLDS];           /* the holds with goods in them, in the order they were filled */
extern uint8_t cur_ship, cur_good;       /* chosen on the colony or Europe screen: a ship or wagon there (255 none), and a good */

extern uint8_t recruit[3];               /* who waits to emigrate (specialties) */

uint8_t free_holds(uint8_t ship);        /* in the main code */
uint8_t hold_room(uint8_t ship, uint8_t good);                   /* tons, up to 200 */
void stow(uint8_t ship, uint8_t good, uint8_t tons);
void drop_hold(uint8_t i);              /* hold i of them all is empty */
extern uint8_t most;                    /* no more tons than this are loaded or unloaded at a time */
uint8_t take_from(uint8_t i);           /* so many tons out of hold i of them all */
uint8_t ask_amount(uint8_t off, uint8_t n) __banked;
                                        /* amount.c: how much of the chosen good goes aboard, or (off) how much of hold n (255: the ship's first) comes out?  0: there is none */
uint8_t amount_key(uint8_t key) __banked;               /* as name_key() */
uint8_t take_hold(uint8_t ship, uint16_t but, uint8_t *good);    /* empty its first hold, passing over the goods in the bit mask `but`: how many tons, 0 when it has none */
void next_ship(uint8_t x, uint8_t y);
uint8_t bid(uint8_t good);               /* what Europe pays */
void earn(uint8_t good, uint16_t tons);  /* sold in Europe: the money, less the tax, and the market's reaction */
void note(uint8_t kind, uint8_t arg);    /* something happened (EV_*), not in a colony */
void europe_start(void);                 /* in code bank B */
void emigrate(uint8_t n) __banked;
void europe_turn(void) __banked;
void taxes(void) __banked;
uint8_t tax_turn(void) __banked;
void raise_tax(uint8_t by) __banked;
void hold_party(void) __banked;
void open_europe(void) __banked;
void europe_key(uint16_t keys) __banked;
void sail_to_europe(uint8_t ship) __banked;
uint8_t put_gold(char *line, uint8_t pos);

void new_docks(void) __banked;
int16_t market(uint16_t n, uint8_t g);

/* ---- congress.c.  The rules, with their sources, are in tools/congress.py. ---- */
#define SMITH 0                          /* the founding fathers who do something here */
#define FUGGER 1
#define STUYVESANT 3
#define MAGELLAN 5
#define HUDSON 8
#define LA_SALLE 9
#define JONES 14
#define JEFFERSON 15
#define PAINE 17
#define BOLIVAR 18
#define BREWSTER 20
#define PENN 21
#define LAS_CASAS 24
#define NO_FATHER 255
extern int16_t liberty;                  /* bells towards the next father, */
#define MOST_BELLS 32000                 /* `freedom` once help has come: no more bells are counted */
extern uint16_t freedom;                 /* and how many he costs (freedom_level) */
extern uint8_t next_father, joined;      /* chosen; and elected in this colony_turn() */
extern uint8_t choosing, in_congress;    /* a question to the player on the Congress screen (both bits: the father first); or he is looking at it */
#define CHOOSE_FATHER 1
#define CHOOSE_EMIGRANT 2

uint8_t has_father(uint8_t f);           /* in the main code */
uint8_t put_father(char *line, uint8_t pos, uint8_t f) __banked;
void congress_start(void) __banked;               /* in code bank C */
void freedom_level(void) __banked;
void congress_turn(void) __banked;
void draw_congress(void) __banked;
uint16_t bells_a_turn(void) __banked;     /* economy.c: what the player's towns ring */
uint8_t congress_key(uint16_t keys) __banked;

/* ---- natives.c (code bank D), visit.c (H).  The rules, with their sources, are in tools/natives.py. ---- */
#define CORONADO 6                       /* more fathers */
#define POCAHONTAS 16
#define BREBEUF 22
extern uint8_t visit;                    /* a unit of the player's is in a village: which screen of the visit, 0 none */
extern uint16_t rng;

/* signs.c (code bank G): what the map writes over its squares: the towns' names and how many live there, and which power troubles a village */
extern uint8_t v_mark[MAXV];            /* data.asm: by village, 0 or: for the player's trouble, how many marks (1 to 4), MARK_FAINT, the anger (0 to 3) << 4; for another's, MARK_OTHERS and the power << 3 (5 is the King) */
#define MARK_FAINT 8                    /* the last one is dark */
#define MARK_OTHERS 64
#define MARK_CAPITAL 128                /* the tribe's capital */
void mark_village(uint8_t v, uint8_t by);                /* anger_by() has just answered */
void mark_villages(void) __banked;
uint16_t signs_sum(void) __banked;       /* another number when what signs() writes in the view may have changed */
void signs(uint8_t tx, uint8_t ty, uint8_t over, uint8_t who) __banked;       /* (as draw_square() in view.c) */
#define A_VILLAGE 8                     /* in `who` */
#define A_COLONY 15

void natives_start(void) __banked;                /* newland.c, in bank K */
void natives_turn(void) __banked;
void natives_father(uint8_t f) __banked;
void enter_village(uint8_t i, uint8_t v) __banked;
void native_key(uint16_t keys) __banked;
void draw_village(void) __banked;
void look(void) __banked;                                     /* the player's units and towns see what is round them */
enum { SEE_LAND, SEE_SEA, SEE_ALL };
void see(uint8_t x, uint8_t y, uint8_t r, uint8_t what) __banked;
void draw_view(void) __banked;                                /* the map: view.c, bank C */
void draw_land(uint8_t k, uint8_t d) __banked;
void totem(uint8_t x, uint8_t y) __banked;
void made_here(uint8_t x, uint8_t y, uint8_t wide, uint8_t n, uint8_t good, uint8_t ink) __banked;
void show_colony(void);                 /* these five in game.c */
void draw_all(void);
void draw_map(void);
void show_town(uint8_t k);
void new_game(void);
uint8_t answer_key(uint16_t keys) __banked;
void unit_step(uint8_t d) __banked;
void orders_on_map(uint16_t keys) __banked;
void end_turn(void) __banked;
uint8_t draw_question(void) __banked;
uint8_t in_sight(uint8_t x, uint8_t y) __banked;             /* a square of the view: does somebody of the player's see it now? */
void draw_where(void) __banked;                               /* the status line's second row */
extern uint8_t vx, vy;                               /* the map square at the view's top left */
void remove_unit(uint8_t i);
uint8_t free_slot(void);
uint8_t no_room(void);
extern uint8_t units_full;                    /* there was no room for a unit: he is to be told */

/* ---- combat.c (code bank E), battle.c (C).  The rules, with their sources, are in tools/combat.py. ---- */
#define CORTES 10                        /* more fathers */
#define WASHINGTON 11
#define REVERE 12
#define DRAKE 13
#define SEPULVEDA 23
#define FORT 1                           /* uflag: dug in; */
#define HURT 2                           /* a damaged gun, or a ship under repair (uwork: for how long) */
extern uint8_t uflag[MAXU];
extern uint8_t fight;                    /* the screen of a fight: 0 none */
void draw_fight(void) __banked;
uint8_t can_attack(uint8_t i, uint8_t d) __banked;
void ask_fight(uint8_t i, uint8_t d) __banked;
void fight_key(uint16_t keys) __banked;
uint8_t treasure_home(uint8_t i) __banked;      /* (1: it is sold, or the King offers) */
uint8_t takes(uint8_t ship, uint8_t i) __banked;
void rival_finds(uint8_t i) __banked;
void rival_loots(uint8_t n, uint8_t v, uint8_t level) __banked;
void rival_cash(uint8_t i) __banked;
void take_cargo(uint8_t i, uint8_t by) __banked;                 /* cargo.c */
uint8_t prize_left(void) __banked;
void prize_key(uint16_t keys) __banked;
void draw_prize(void) __banked;
void rival_hoard(uint8_t n, uint8_t x, uint8_t y, uint8_t much) __banked;
void dig_in(void) __banked;

uint8_t rebels_in(uint8_t k) __banked;
uint16_t rebels_of(uint8_t n) __banked;                 /* king.c */
void king_turn(void) __banked;                   /* king.c */
void king_key(void);
uint8_t missions_to(uint8_t who) __banked;       /* natives.c, for king.c */
void draw_king(void);
#define TAX_PAY_ROW 13                  /* where the two answers are, for the mouse */
#define TAX_PARTY_ROW 15
void draw_tax(void) __banked;
extern uint8_t crown[5];                /* bits: the powers that are free (1 << power); the rebels power 1 was last said to have; the succession is over (bit 0), HIS_FOE, WEDDINGS; the rebels of powers 2 and 3 */
#define FREED crown[0]
#define HIS_FOE (crown[2] >> 1 & 7)      /* the country the King was last at war with */
#define WEDDINGS (crown[2] >> 4)
void cede(uint8_t weak, uint8_t strong) __banked;
#define NEW_WAR 11                      /* talk: the King's matters, after those of the powers */
#define NAVY 12
#define CEDED 13
#define MIGHT 14
#define LESS 15
#define GRANTED 16
void rally(void) __banked;                       /* rally.c */
#define HUNT 6                          /* how far a warship sees */
#define LIES_OFF 255                    /* look_out: nobody, but she is beside an enemy's port */
extern uint8_t p_x, p_y;
uint8_t hunts(uint8_t i, uint8_t j);    /* warship.c */
uint8_t look_out(uint8_t i) __banked;
void gear(void) __banked;
void raise_braves(void) __banked;
uint8_t brave_turn(uint8_t i) __banked;
uint8_t rival_turn(uint8_t i) __banked;           /* a unit of another power */
uint8_t brave_fights(uint8_t i);         /* either, from code bank B; and for bank E: */
int16_t range(int16_t a, int16_t b);     /* combat.c, in the main code, as the next three: a to b, both included */
void news_of(uint8_t kind, uint8_t k, uint8_t arg);
uint8_t count_forts(void);
void d_add(int16_t *p, int16_t n);
void send_home(uint8_t i, uint8_t by) __banked;                 /* a damaged ship */
void plunder(uint8_t k, uint8_t winner) __banked;               /* raid.c */
int8_t sack(uint8_t k, uint8_t t, uint8_t forced) __banked;
uint8_t d_get(const uint8_t *p) __banked;         /* a variable of natives.c (bank D) */
int16_t d_get16(const int16_t *p) __banked;
void d_put(uint8_t *p, uint8_t n) __banked;
void d_put16(int16_t *p, int16_t n) __banked;
void d_copy(uint8_t *to, const uint8_t *from, uint8_t n) __banked;
void j_copy(uint8_t *to, const uint8_t *from, uint8_t n) __banked;      /* the same for orders.c */
void offend(uint8_t tribe, int16_t delta) __banked;                       /* natives.c */
int16_t eased(int16_t much) __banked;   /* hints.c: a tribe's anger at the player, when he is French or has Pocahontas */
void remove_colonist(uint8_t i) __banked;
void clear_trade(uint8_t i) __banked;              /* he forgets his trade */
extern uint8_t sure;                     /* 1: P has been pressed once; 2: O, for the last colonist */

/* ---- powers.c (code bank I).  The rules, with their sources, are in tools/powers.py. ---- */
#define FRANKLIN 19                      /* a father */
#define STRANGERS 0                      /* pact: how two powers stand */
#define PEACE 1
#define WAR 2
#define TRUCE 16
#define CLOSE 2
#define OFFER 1                          /* talk: the screens */
#define DEMAND 2
#define DECLARED 3
#define PIRATES 4
#define SIEGE 5
#define HEATHENS 6
#define APOSTATES 7
#define STUFF 8
#define RANSOM 9
#define MERCS 10
extern uint8_t pact[6], talk, t_them, t_say;                     /* by pair of powers; the screen where one talks to the player: 0 none; who, and the answer */
extern uint16_t pact_until[6], t_gold;
uint8_t pact_of(uint8_t a, uint8_t b);   /* these three are in the main code */
uint8_t embattled(uint8_t n);            /* is power n at war with anybody? */
void set_pact(uint8_t a, uint8_t b, uint8_t what);
void powers_turn(void) __banked;
void talk_key(uint16_t keys) __banked;
void draw_talk(void) __banked;
#define EV_TAKEN 24                      /* another power has taken the town */

/* ---- merchant.c (code bank G).  The rules are in tools/merchants.py. ---- */
/* ---- tribes.c (code bank H): what the natives ask for, missionaries, the tribes' quarrels with the other powers ---- */
extern uint8_t plea, p_unit, p_town, p_village, p_say, p_first, tribe_foe[9];         /* the screen (tribes.h), 0 when there is none; the missionary, the town, the village it is about */
extern int8_t p_delta;
uint8_t plea_key(uint16_t keys) __banked;
void draw_plea(void) __banked;
void rival_missions(void) __banked;
void natives_ask(void) __banked;
void smite(void) __banked;
extern uint8_t p_lost;                  /* smite(): a village burns, */
void lose_village(uint8_t n, uint8_t ours) __banked;              /* combat.c: and is gone; `ours`: the player did it */
void temper(void) __banked;                      /* natives.c: p_delta */
void found_mission(void) __banked;

/* ---- envoy.c (code bank H): scouts at foreign towns, and the Foreign Affairs report. ---- */
extern uint8_t envoy, e_unit, e_town, e_dir;            /* the screen, 0 when there is none; the scout, the town and the way to it */
enum { GATES = 1, CAUGHT, MAYOR, WHOM, PRICE, COST, REPLY, REPORT, TRIBE };
enum { WITHDRAWN, NOT_WITHDRAWN, NOTHING_THERE, LAUGHED, GIFT, ALREADY, NO_CONTACT, TOO_POOR, PROVOKED, SMITTEN, BE_GONE, NO_TRIBES };        /* what a mayor replies */
#define GO_MEET 1                                       /* envoy_key(): what the main code must do */
#define GO_LOOK 2
#define GO_FIGHT 3
uint8_t at_gates(uint8_t i, uint8_t d) __banked;
uint8_t envoy_key(uint16_t keys) __banked;
void received(void) __banked;
void draw_envoy(void) __banked;
void parley(uint8_t b) __banked;                                 /* powers.c */

/* ---- orders.c (code bank J): go to, sentry, trade routes.  The rules are in tools/orders.py. ---- */
#define SENTRY 16                        /* uflag: on sentry, */
#define ROUTED 32                        /* or on the way (orders.c knows where to) */
#define PASSED (FORT | SENTRY | ROUTED)  /* whoever is not asked for orders */
extern uint8_t orders, aim, at_order, end_order;                 /* the screen; who waits for a place from the cursor; whose orders are to be carried out: NONE nobody's */
extern uint16_t r_out, r_load;           /* for port_call(): the goods to sell and to buy */
void open_orders(void) __banked;
void go_to(void) __banked;
uint8_t orders_key(uint16_t keys) __banked;                       /* 1: the chosen unit founds a town */
void draw_orders(void) __banked;
void aim_here(void) __banked;
uint8_t carry_on(void) __banked;
void port_call(uint8_t ship) __banked;            /* europe.c: a ship on a trade route is in Europe */
#define BOOK (MAXU + 252)                         /* what is saved of it */
extern uint8_t book[BOOK];               /* (in its bank) */

extern uint8_t barter;                   /* the screen, 0 when there is none */
uint8_t enter_market(uint8_t i, uint8_t d) __banked;
void barter_key(uint16_t keys) __banked;
void draw_barter(void) __banked;

/* ---- cities.c (code bank Q).  The rules are in tools/cities.py. ---- */
#define LOST_CITY 14                     /* in resource_map */
extern uint8_t rumor;                    /* the screen of what was found, 0 when there is none */
extern uint8_t rumours;                  /* how many were explored, at most 4; times 8, how many were of Cibola; 64: somebody would have vanished in one; saved */
#define NO_TABLE 128                     /* in `rumours`, as `options` is full: no combat analysis */
void meet_near(uint8_t i) __banked;      /* natives.c: the player's unit i has just moved: next to a tribe that we have not met? */
void all_aboard(uint8_t ship) __banked;  /* aboard.c */
void braves_near(void) __banked;         /* and the braves: next to one of ours? */
void settle_at(uint8_t x, uint8_t y) __banked;                   /* pioneer.c: no tribe says any more that this is its land */
void toggle_option(void) __banked;       /* menu.c */
extern uint8_t fountain;                 /* so many more are to be chosen on the docks */
void explore(uint8_t i) __banked;
void rumor_key(uint16_t keys) __banked;
void draw_rumor(void) __banked;
uint8_t raze_city(uint16_t at);          /* a lost city there?  It is gone: 1.  (main code) */

/* ---- voyages.c (code bank G).  The rules are in tools/voyages.py. ---- */
void voyages_turn(void) __banked;
uint8_t armed(uint8_t i) __banked;               /* combat.c: can it attack?  */
void lose_unit(uint8_t i) __banked;               /* combat.c */
#define EV_LANDED 25                     /* enemies have come ashore near the town */

/* ---- revolution.c (code bank G).  The rules are in tools/revolution.py. ---- */
#define AID 7
extern uint8_t aid[AID];                 /* saved as it is: */
#define ALLY aid[0]                      /* the power that may join us in the war, */
#define HIRER aid[1]                     /* and the one that hires out soldiers; */
#define AID_FOOT aid[2]                  /* what the ally can still send */
#define AID_HORSE aid[3]
#define AID_GUNS aid[4]
#define AID_SHIPS aid[5]
#define PLOTS aid[6]                     /* bit n: power n bears us a grudge */
#define SECRET 1                         /* pact_until: at war with us, and we do not know it yet */
void find_allies(void) __banked;
uint8_t out_armed(uint8_t n) __banked;          /* by how much its soldiers outside its towns are stronger than ours */
void help_lands(void) __banked;
void warn(void) __banked;
extern uint8_t the_guard;                /* of target(): how many of the King's men the port is worth (revolution.c) */
uint8_t target(void) __banked;           /* target.c */
uint8_t beach(uint8_t x, uint8_t y) __banked;   /* shore.c, as the next two */
uint8_t lands_on(uint8_t k, uint8_t x, uint8_t y) __banked;
uint8_t occupants(uint8_t x, uint8_t y) __banked;
uint8_t sea_side(uint8_t k) __banked;    /* haven.c */
uint8_t landings(uint8_t k, uint8_t x, uint8_t y) __banked;
void seize(uint8_t x, uint8_t y) __banked;      /* seize.c */
void seized(uint8_t i) __banked;        /* world.c */
void not_at_war(uint8_t i) __banked;    /* levy.c */
int16_t tories(uint8_t k) __banked;      /* tories.c */
void uprising(void) __banked;            /* rise.c */
uint8_t secret(uint8_t n) __banked;
void piracy(uint8_t n) __banked;
void betrayed(uint8_t i, uint8_t kind) __banked;
uint8_t treaty(uint8_t n) __banked;
uint8_t open_war(uint8_t a, uint8_t b) __banked;
uint8_t sneak_due(void) __banked;
#define CAUSE 7
extern uint8_t cause[CAUSE];             /* saved as it is: */
#define rebellion cause[0]               /* one of these: */
#define NOT_YET 0
#define AT_WAR 1
#define VICTORY 2
#define DEFEAT 3
#define going cause[1]                   /* 0: the game is over */
#define PEACE_ENDS 508                   /* the last turn, the fall of 1799 (the Amiga's texts: he retires in 1800); */
#define WAR_ENDS 608                     /* at war that of 1849 */
#define NEVER 65535                      /* pact_until */
uint8_t ended(void);                     /* is the game over? */
void para_date(uint16_t t);              /* the year of turn t, with the season from 1600 on */
void tidings(void) __banked;             /* tales.c: as a turn ends, what the calendar brings */
#define levy cause[2]                    /* 1 the war has begun, more: the King has held a town of ours */
#define force (cause + 3)                /* what he can still send: regulars, cavalry, artillery, men-o-war */
#define FORCE_0 31
#define FORCE_1 15
#define FORCE_2 14
#define FORCE_3 8
#define HELP 100                         /* next_father, while another power considers helping us; joined, when it does */
#define MAJORITY 50
#define GRUDGE 50
#define WAR_ROOM (MAXU - 8)
extern uint8_t declaring;                /* the question is on the screen */
extern uint8_t war_waits;                /* war has been declared, and the turn ends when he has read about it (src/ui.c) */
void cause_start(void);                  /* (main code) */
uint8_t ready(void) __banked;                     /* may we declare our independence? */
void ask_liberty(void) __banked;
uint8_t declare_key(uint16_t keys) __banked;
void revolution_turn(void) __banked;
void tide(void) __banked;
void draw_cause(void) __banked;
void draw_war(void) __banked;
void draw_declare(void) __banked;
void draw_end(void) __banked;

/* ---- score.c (code bank G).  The rules are in tools/score.py. ---- */
void demand_of(uint8_t i, uint8_t x, uint8_t y) __banked;         /* natives.c: unit i asks the village there for tribute */
extern uint8_t burned;                   /* the villages the player has destroyed */
extern uint8_t scoring;                  /* the score is on the screen */
void draw_score(void) __banked;

#define EV_SLOWED 29                     /* a warship of type ev_arg has slowed the player's ship */
#define EV_EVADED 30                     /* the player's ship of type ev_arg slipped away from a warship */
#define EV_MUSTERED 32                   /* ev_arg of the town's men have joined the Continental Army */
#define EV_DEPLETED 34                   /* a mine near the town is worked out */
#define EV_FAITH 35                      /* a convert has gone back to his tribe */
#define EV_RIVAL_WAR 36                  /* the powers ev_arg >> 2 and ev_arg & 3 are at war, */
#define EV_RIVAL_PEACE 37                /* have made peace */
void minor_news(uint8_t kind, uint8_t k, uint8_t arg);
#define EV_FORT 28                       /* a fort has fired on the player's ship: */
enum { FORT_MISSED, FORT_HIT, FORT_SUNK };
#define OUR_GUNS 255                     /* EV_SHIP_HIT: an enemy's, by the guns of the town */
uint8_t fort_fire(uint8_t i) __banked;            /* combat.c */

/* ---- woodcut.c (code bank L): a picture the first time ... ---- */
enum { CUT_LAND, CUT_TOWN, CUT_NATIVES, CUT_AZTEC, CUT_INCA, CUT_PACIFIC, CUT_VILLAGE, CUT_FOUNTAIN, CUT_CARGO, CUT_POWERS, CUT_RAID, CUT_FIRE, CUT_FREEDOM };
#define TOLD_TO_WIN 0x2000              /* in cuts_seen: how the war is won has been told */
extern uint16_t cuts_seen, cuts_due;    /* bits; ui.c shows those that are due */
void sights(uint8_t x, uint8_t y, uint8_t ship) __banked;          /* woodcut.c */
void cut(uint8_t n) __banked;
void next_cut(void) __banked;
void draw_face(uint8_t who, uint8_t x, uint8_t y) __banked;      /* portrait.c */

/* ---- pedia.c and reports.c (code bank N): the Colonizopedia and the advisers' reports, which only ui.c knows of ---- */
enum { LEAF_TERRAIN = 1, LEAF_RELIGION, LEAF_LABOR, LEAF_TRADE, LEAF_COLONY, LEAF_NAVY, LEAF_INDIAN, LEAF_PEDIA };        /* and six more of the Colonizopedia */
extern uint8_t leaf;                    /* which is up, 0 none */
uint8_t open_leaf(uint8_t what) __banked;
uint8_t leaf_chooses(void) __banked;    /* it is a list to choose from */
void leaf_key(uint8_t key, uint8_t click) __banked;

/* ---- lane.c (code bank C): "Shall we sail for Europe?" ---- */
enum { SAIL_HOME = 1, NO_WAY_HOME, LANDFALL, UP_RIVER };        /* sailing: a question, only told, or two more questions */
#define SAILS 8
#define STAYS 9
extern uint8_t sailing;
uint8_t ask_sail(uint8_t i, uint8_t d) __banked;
uint8_t sail_key(uint16_t keys) __banked;
void draw_sail(void) __banked;

/* ---- music.c (code bank M): which tune plays ---- */
#define BACKGROUND_MUSIC 1
#define EVENT_MUSIC 2
#define SOUND_EFFECTS 4
extern uint8_t noise;                   /* a sound that is wanted (SND_... of sounds.h), or 255: what is told and shown makes its own (music.c) */
extern uint8_t music_on;                /* these bits */
/* ---- slide.c (code bank D): units slide from square to square ---- */
extern uint8_t options;                 /* these bits, in the order of the menu; saved */
#define SHOW_INDIANS 1
#define SHOW_FOREIGN 2
#define SHOW_OWN 4
#define FAST_SLIDE 8
#define NO_REPORTS 16                   /* (in the menu these two are the other way round, so that older games have them on) */
#define NO_HINTS 32
#define LAND_TOLD 64                    /* these hints have been given */
#define PLACE_TOLD 128
/* ---- hints.c (code bank J): what the player is told on the map between his moves ---- */
extern uint8_t hint;                    /* a box is up: which */
uint8_t hint_due(void) __banked;        /* is there something to tell now?  Asked once a frame while the map waits for the player */
void hint_forget(void) __banked;        /* another game: its prices are not news */
uint8_t hint_does(uint8_t key, uint8_t row) __banked;     /* the key, or the row that was clicked, or 255: what is to be done */
enum { HINT_STAYS, HINT_MOVED, HINT_CLOSES, HINT_TOWN, HINT_EUROPE, HINT_FOUND };        /* (HINT_TOWN: `spot`) */
void draw_hint(void) __banked;
uint8_t good_place(uint8_t x, uint8_t y) __banked;       /* pioneer.c */
/* news.c (code bank B): the list of what the turn brought */
#define NEWS 4                          /* hint */
#define TALE 5                          /* hint: converts have come, or gone */
void draw_converts(uint8_t k, uint8_t tribe) __banked;   /* visit.c: to town k; 255: they have lost their faith */
void news_forget(void) __banked;
uint8_t news_due(void) __banked;        /* NEWS, TALE or 0 */
void draw_news(void) __banked;
uint8_t still(uint8_t kind, uint8_t k, uint8_t arg) __banked;        /* economy.c; kind 0: all is forgotten */
uint8_t no_town(void) __banked;
/* battle.c: attacks on the player, each told in a box when the map waits for him again */
#define BATTLE 7                        /* hint */
/* tutor.c (code bank P): the Amiga's other hints for beginners */
#define TUTOR 9                         /* hint */
extern uint16_t tutored;                /* which have been given; saved */
extern uint8_t cut_short;               /* the good + 1 of which there was not gold for 100 tons (europe.c) */
void tutor_note(uint8_t kind, uint8_t k, uint8_t arg) __banked;
uint8_t tutor_news(void) __banked;      /* 1: there is one to tell, after what the turn brought; */
uint8_t tutor_map(void) __banked;       /* for the chosen unit; */
uint8_t here_due(uint8_t europe) __banked;      /* notice.c: the same, or that there is no room for more units */
uint8_t tutor_here(uint8_t europe) __banked;    /* in the open town, or in Europe: TUTOR or 0 */
void draw_tutor(void) __banked;
/* tales.c: what is told in a box of its own, in the Amiga's words */
#define TALE_BOX 8                      /* hint */
void tell_gift(uint8_t good, uint8_t tons, uint8_t town, uint8_t tribe) __banked;
uint8_t enough_wagons(void) __banked;
enum { TALE_SEASONED, TALE_NO_TOOLS, TALE_REFIT, TALE_EXTINCT, TALE_KING, TALE_REBELS, TALE_TORIES, TALE_FLEET, TALE_CARGO, TALE_FOOD, TALE_GIFT, TALE_WAGONS, TALE_ARMY, TALE_SURPRISE,      /* reports; */
       TALE_INVASION, TALE_UPRISING, TALE_LANDS, TALE_SNEAK, TALE_CONSIDER, TALE_JOINS, TALE_GRUDGE, TALE_PORTS, TALE_TOWNS, TALE_PEOPLE, TALE_WAR,    /* war (TALE_SURPRISE to TALE_SNEAK are told first); */
       TALE_SEA, TALE_NEAR, TALE_MOUNTAIN, TALE_ARCTIC,         /* why there can be no town here; */
       TALE_NO_PORT, TALE_NO_SPACES, TALE_NO_WOOD };            /* and is he sure? */
void tell_tale(uint8_t kind, uint8_t arg, uint8_t town) __banked;
enum { WAR_BEGINS, WAR_AMBUSH, WAR_TO_WIN, WAR_SEIZED, WAR_NO_ATTACK = 5, WAR_NO_TOWNS, WAR_NO_MAYORS, WAR_FULL };      /* TALE_WAR's arg (and for the last whom: his type instead of the town) */
void tales_forget(void) __banked;
uint8_t prices_due(uint8_t fresh) __banked;
void draw_prices(void) __banked;
uint8_t tale_due(void) __banked;        /* is there one? */
void draw_tale(void) __banked;
uint8_t tale_does(uint8_t key, uint8_t row) __banked;           /* HINT_* */
uint8_t good_site(uint8_t from) __banked;       /* 1: the chosen unit may go on and found a town; 0: something is said first (from: a question that need not be asked again, or 0) */
uint8_t founds_at_once(void) __banked;
void wagon_words(uint8_t lost, uint8_t tribe) __banked;
void mend(void) __banked;               /* a turn for the ships under repair in a town */
uint8_t battle_due(void) __banked;      /* is there one?  It is taken off the list, for draw_battle() */
void draw_battle(void) __banked;
void battle_seen(void) __banked;
void battles_forget(void) __banked;
#define EV_FULL 200                     /* only for tell_later(): the warehouse is full of good arg, and `much` tons were thrown away */
#define EV_SONS_UP 201                   /* and these as well: Sons of Liberty, arg per cent, */
#define EV_SONS_DOWN 202
#define EV_MAJORITY 203                  /* more than half, */
#define EV_ALL_REBELS 204
#define EV_NOT_ALL 205                   /* no longer all, */
#define EV_NO_MAJORITY 206
#define EV_INEFFICIENT 207               /* arg Tories are too many */
#define EV_EFFICIENT 208
#define EV_NO_FOOD 209
#define EV_LOW_FOOD 210                  /* `much` is left */
#define EV_OUT_OF 211                    /* there is no raw material arg at all */
#define EV_WAGONS 213                    /* (only for still(): there may be no more wagon trains) */
#define EV_CARGO 212                     /* another 100 tons of good arg */
uint8_t unwanted(uint8_t kind, uint8_t k, uint8_t arg) __banked;     /* notice.c */
void town_words(uint8_t much) __banked;
void sentiment(int16_t made) __banked;   /* liberty.c */
uint8_t town_sons(void) __banked;        /* economy.c */
extern uint8_t town_off;                 /* the kinds that are not told, a bit each in the order of the menu; saved */
void tell_later(uint8_t kind, uint8_t k, uint8_t arg, uint8_t much) __banked;    /* this has happened in town k of the player's, or to him in Europe (255) */
void event_words(void) __banked;        /* world.c: ev_kind and so on, in a few words */
void picture_at(uint8_t x, uint8_t y, uint8_t pic) __banked;       /* view.c: one of the atlas's */
void blink(uint8_t on) __banked;        /* view.c: the selected unit is seen, or what is under it */
extern uint8_t hidden;
uint8_t new_key(uint8_t both);                           /* the key that has just gone down; `both`: two arrows together are a diagonal */
extern uint8_t arriving;                 /* the unit that slid last */                  /* while a unit slides: which, the map is drawn without it; or NO_UNIT.  Else 255 */
#define NO_UNIT 254
void show_step(uint8_t i, uint8_t x, uint8_t y) __banked;

extern uint8_t told_id;                 /* the last text of tell(); 255 when music.c has seen it */
void music_frame(uint8_t face, uint8_t cut) __banked;     /* once a frame; the face and the woodcut that have been drawn since, or 255 */
void music_pick(uint8_t line) __banked;

/* ---- disk.c (code bank F): saving and loading. ---- */
#define SAVE_VERSION 20                  /* raise it when the list in disk.c, or the size of anything in it, changes */
#define SLOTS 8
#define DISK_HEAD 8
#define MENU 1                           /* disk: the screens */
#define MESSAGE 2
enum { NOT_SAID, SAVED, FAILED, NO_GAME, DAMAGED_GAME, BROKEN };         /* disk_said */
extern uint8_t disk, disk_pick, disk_said;
extern uint16_t slot_turn[SLOTS];     /* the turn each saved game is at, 0: none */
void open_disk(void) __banked;
void disk_key(uint16_t keys) __banked;
void draw_disk(void) __banked;
void disk_hint(void) __banked;
extern uint8_t nc0, vx, vy, news, father_bits[4], price[16], recruits, artillery, unrest, port_x, port_y, entry;
extern int16_t need, crosses, drift[16], base[16];
extern int32_t sold[16], income[16];     /* tons sold in Europe less those bought, and the gold it brought */

/* ---- pioneer.c (code bank F).  The rules, with their sources, are in tools/pioneers.py. ---- */
#define PIONEER 2                        /* a unit type */
#define PLOWING 4                        /* uflag: at work */
#define ROADWORK 8
#define EV_LAND 23                       /* pioneers finished ev_arg: */
#define LAND_CLEARED 0
#define LAND_PLOWED 1
#define LAND_ROAD 2
extern uint8_t uwork[MAXU];              /* a pioneer: turns at the job in the low 4 bits, jobs done with his tools in the high ones */
uint8_t order_work(uint8_t i, uint8_t job) __banked;
void pioneers_turn(void) __banked;
/* the natives' land (the rules: tools/land.py) */
#define CLAIM_FIELD 1                    /* claim: what they object to */
#define CLAIM_FOREST 2
#define CLAIM_ROAD 3
#define C_LEAVE 0                        /* c_say: the answer */
#define C_PAY 1
#define C_TAKE 2
extern uint8_t claim, c_say, c_dir;      /* 0 when nobody objects to anything; for a field, the direction */
extern uint16_t c_price;
extern uint8_t o_met;                    /* (main code) of the tribe asked about: met, and from bit 1 up the squares it has sold */
extern int16_t o_anger;
extern uint8_t o_capital;
void tribe_facts(uint8_t tribe, uint8_t village) __banked;
void land_sold(uint8_t tribe) __banked;
uint8_t claimed(uint8_t x, uint8_t y) __banked;
uint8_t object(uint8_t kind, uint8_t x, uint8_t y, uint8_t d) __banked;
void claim_key(uint16_t keys) __banked;
void draw_claim(void) __banked;

/* ---- economy.c (code bank A).  The rules, with their sources, are in tools/economy.py: the C is tested against it. ---- */

/* a colony's record, kept in the bank of the colonies' details (one 8 KB page); the first ones are made from the save (tools/economy.py record_from_save) */
#define REC_SIZE 128
#define R_BLD 0                          /* 6 bytes: bit n = building n */
#define R_ITEM 6                         /* being built: 0-41 a building, 42-48 unit types 11-17, 255 nothing */
#define R_WAREHOUSES 7
#define R_HAMMERS 8                      /* u16 */
#define R_BELLS 10                       /* u16: liberty bells ... */
#define R_GOODS 12                       /* 16 u16 */
#define R_FOLK 44                        /* 32 pairs: job, specialty */
#define R_POP 108
#define R_STATUS 109                     /* 1 a rebel majority, 2 unanimous */
#define R_FIELD 110                      /* the colonist on each of the 8 squares (N NE E SE S SW W NW), 255 none */
#define R_BELLS_CAP 118                  /* u16: ... and what they are measured against */

#define R_TEACH 122                      /* the turns each of up to three teachers has taught, in the order of the colonists */
#define R_CUSTOM 120                     /* u16: a bit for each good the custom house sells */
#define B_CUSTOM_HOUSE 18

#define G_FOOD 0
#define G_LUMBER 5
#define G_ORE 6
#define G_HORSES 8
#define G_TOOLS 14
#define G_MUSKETS 15
#define G_HAMMERS 16
#define G_CROSSES 17
#define G_BELLS 18

#define JOB_FISHERMAN 8                  /* jobs 0-8 are in the fields */
#define JOB_CARPENTER 13
#define JOB_PREACHER 16
#define JOB_STATESMAN 17
#define JOB_IDLE 19
#define GROWTH_FOOD 200
#define UNIT_ITEM 42
#define NITEMS 49

/* the colony screen: colony.c (code bank F), with what it shows, worked out in bank A */
extern uint8_t cs_yield[32], cs_good[32], cs_sons, cs_short;     /* each colonist's yield and of what; the raw material the selected one lacks, or 255 */
extern uint8_t cs_farm, cs_crop, cs_kind;                /* what the town's own square makes: food, and how much of which other good */
extern int16_t cs_net[19];               /* what each good grows by in a turn, */
extern uint8_t cs_used[16];              /* and how much of it is eaten, or used by the workshops: together what is made */
extern uint16_t cs_hammers, cs_tools;    /* the cost of what is being built */
extern uint8_t csel;                     /* the selected colonist */
void colony_facts(uint8_t who) __banked;
void draw_colony(uint8_t k) __banked;
void art(uint8_t x, uint8_t y, uint8_t id);
const uint8_t *art_size(uint8_t id);     /* width, height */

extern uint8_t rec[REC_SIZE];            /* the record of the colony being looked at: load_colony() reads it, save_colony() writes it back */
extern uint8_t rec_col;                  /* and which it is */

void load_colony(uint8_t k);
void save_colony(void);
void new_colony(uint8_t k, uint8_t spec) __banked;              /* colony k (its cx, cy, cnation are set and nc counts it) has just been founded by one colonist */
void hand_in(uint8_t type) __banked;
void join_colony(uint8_t k, uint8_t type, uint8_t spec) __banked;   /* a unit of type 0-5 settles in it, handing in what he carries */
void compute_colony(void);               /* work out what rec makes in a turn, for the functions below */
int16_t colony_net(uint8_t good);        /* the change in a good (or the hammers, crosses, bells made) */
uint8_t worker_yield(uint8_t i, uint8_t *good);                  /* what colonist i makes, and of what */
uint8_t short_of(uint8_t good);          /* the raw material missing for this good, or 255 */
uint8_t sons(void);                      /* Sons of Liberty, percent */
uint8_t has_building(uint8_t b);
uint16_t stock(uint8_t good);
void add_stock(uint8_t good, int16_t n);
void put16(uint8_t at, uint16_t v);
uint16_t get16(uint8_t at);
uint16_t item_cost(uint8_t item, uint16_t *tools);               /* hammers */
void order_field(uint8_t i, uint8_t d, uint8_t sure) __banked;  /* the player's orders on the colony screen */
void order_indoors(uint8_t i) __banked;
void order_build(void) __banked;
void colony_turn(void) __banked;                  /* a turn for all the player's colonies, */
void arm(void) __banked;                         /* levy.c: a garrison for the open town, one of theirs */
uint8_t pays(uint16_t cost) __banked;            /* can its power pay that? */
uint8_t need_men(uint8_t men) __banked;          /* powers.c: does the open town want more than so many soldiers? 1: for its garrison, 2: its power is at war */
uint8_t enlist(uint8_t type, uint8_t spec, uint8_t out, uint16_t cost) __banked;
void rivals_turn(void) __banked;                  /* and for the other powers' (tools/rivals.py) */
extern int16_t pilgrims[4];
extern uint16_t purse[4];                /* the rivals' gold; the first is the King's, for his army (army.c) */
void kings_army(void) __banked;
#define FULL_PURSE 60000u
#define RICH 1000                        /* a power with so much pays */
#define HIRE 600                         /* for a colonist */
void pay_in(uint8_t n, uint16_t money);  /* powers.c, in the main code */


/* the most important thing that happened in the last turn */
#define EV_NONE 0
#define EV_TOOLS 1                       /* the building or unit ev_arg waits for tools */
#define EV_COLONIST 2                    /* a new colonist */
#define EV_BUILT 3                       /* ev_arg is finished */
#define EV_GIFT 4                        /* braves brought some of good ev_arg */
#define EV_TAUGHT 5                      /* somebody has learned trade ev_arg; or is a servant, or free, now */
#define EV_NO_PUPIL 6                    /* a teacher has nobody to teach */
#define EV_PORT 7                        /* a ship of type ev_arg is in Europe */
#define EV_EMIGRANT 8                    /* ev_arg (a specialty) waits on the docks */
#define EV_TAX 9                         /* it is ev_arg percent now */
#define EV_STARVED 10
#define EV_CONVERT 11                    /* a convert came from a mission */
#define EV_FATHER 13                     /* founding father ev_arg joined the Congress */
#define EV_BEATEN 15                     /* braves were beaten off, by unit type ev_arg, or 255: the town */
#define EV_SHIP_HIT 16                   /* raiders: a ship of type ev_arg is damaged, */
#define EV_STOLEN 17                     /* good ev_arg stolen, */
#define EV_LOOTED 18                     /* gold, */
#define EV_BURNT 19                      /* building ev_arg burnt, */
#define EV_KILLED 20                     /* a colonist killed, */
#define EV_LOST 21                       /* a unit of type ev_arg lost, */
#define EV_DESTROYED 22                  /* the town destroyed */
#define EV_PARTY 14                      /* good ev_arg went into the sea */
extern uint8_t ev_kind, ev_col, ev_arg, ev_count;                /* (ev_col 255: not in a colony; ev_count: how many things happened in all) */

/* ---- hands.c (code bank A): the player's hand on the map and in a town ---- */
extern uint8_t open_col;                 /* the colony whose screen is open, or 255 */
void center_on(uint8_t x, uint8_t y) __banked;
void draw_bare(void) __banked;           /* the view, without forests and people */
void draw_zoom(uint8_t level, uint8_t x0, uint8_t y0) __banked;    /* zoom.h */
void select_next(void) __banked;
void add_town(uint8_t x, uint8_t y, uint8_t nation, uint8_t spec) __banked;
void found_colony(uint8_t i) __banked;
uint8_t colony_key(uint16_t keys) __banked;
void move_cursor(uint8_t d) __banked;
void town_key(uint8_t keys) __banked;             /* O and P on the colony screen */

/* ---- start.c (code bank I): how a game starts.  The rules are in tools/start.py. ---- */
#define SETUP (2 + MAXC)
extern uint8_t setup[SETUP];             /* saved as it is: */
#define DIFFICULTY setup[0]              /* 0 (Discoverer) to 4 (Viceroy) */
#define REALM setup[1]                   /* the player's nation: one of these */
#define ENGLAND 0
#define FRANCE 1
#define SPAIN 2
#define NETHERLANDS 3
#define town_name (setup + 2)            /* by town: which name in colony_names, or */
#define NO_NAME 255
#define CONQUISTADOR 2
extern const char *home_port;
extern uint8_t title, title_pick;        /* the screens before the game: 0 none, */
#define TITLE_MENU 1
#define TITLE_LEVEL 2
#define TITLE_NATION 3
#define TITLE_WORLD 4                    /* the first of four questions about a new world */
#define TITLE_STORY 8                    /* the first of two pages about the nation */
#define DO_NEW 1                         /* title_key(): what the main code must do */
#define DO_LOAD 2
#define DO_HALL 3

/* fame.c: what is asked for a name, and the pages at the end: bits, the lowest comes first */
#define N_LEADER 1
#define N_LAND 2
#define N_TOWN 4                        /* colony name_col */
extern uint8_t won;                     /* ... has been shown */
#define N_WON 8                         /* the picture of a won war */
#define N_RETIRES 16                    /* the score, then as N_OVER */
#define N_OVER 32                       /* he goes into the hall of fame, which is shown, and the game begins again */
#define N_HALL 64                       /* the hall alone */
#define N_AMOUNT 128                    /* how much is loaded or unloaded: amount.c */
#define N_NAMES (N_LEADER | N_LAND | N_TOWN)
#define A_CLICK 255                     /* for name_key(): a button of the mouse */
extern uint8_t naming, name_col;
uint8_t name_key(uint8_t key) __banked; /* 0: shows it; the key: 1 when that is done, 2 when the game is to begin again */
void forget_names(void) __banked;
enum { HALL_OPEN, HALL_CREATE, HALL_READ, HALL_WRITE, HALL_CLOSE, HALL_KEEP };
#define HALL_ENTRY 32
extern uint8_t town_kept;               /* the screen shows the town, or Europe, and nothing over it: draw_colony() and draw_europe() draw only what has changed */
extern uint8_t picking;                 /* wood.c: the question on the screen is drawn again only because the choice has moved */
uint8_t hall_file(uint8_t what) __banked;   /* disk.c: the file of the hall of fame, a line at a time, in rec */
#define LEADER_AT NAMES_AT              /* in REGION_PAGE; no name (a 0): the one of names.c or of the table */
#define COUNTRY_AT (NAMES_AT + 24)
#define TOWN_NAMES (NAMES_AT + 48)
#define TOWN_LONG 16
#define NAMES_LEN (48 + TOWN_LONG * MAXC)
uint8_t power_of(uint8_t n);             /* which nation power n is, and which power nation n */
void name_nations(void);

/* ---- newland.c (code bank K): new worlds, and what is worked out from the terrain of any.  The rules are in tools/newland.py. ---- */
extern uint8_t world_kind[5];            /* 1: a new world, and the answers: */
enum { MASS, FORM, TEMPERATURE, CLIMATE };
extern uint8_t uncharted;                /* a game has been loaded: chart() must run */
void make_world(void) __banked;
void chart(void) __banked;
void name_tribes(void);
uint8_t title_key(uint16_t keys) __banked;
void draw_title(void) __banked;
void discover(void) __banked;

/* ---- ui.c (code bank L): the keys and the mouse, turned into what game_key() and more_key() take ---- */
extern uint8_t slide_pic;                /* slide.c, drag.c: the unit whose picture the sliding one is; 255 something else */
#define NOT_HELD 255
uint8_t carry(uint8_t what, uint8_t which) __banked;    /* drag.c, once a frame: what is dragged is seen instead of the arrow (0; else 1) (what, which: as town_spot() and port_spot() have them; NOT_HELD: the button is up) */
extern uint8_t px, py;                   /* the pointer: py - BAR is the picture's line */
extern uint8_t gold_top, gold_end;       /* the rows that were last written on GOLD (the choice in a list): the first, 255 none, and the last */
extern uint8_t viewing;                  /* nobody is selected because the player looks round the map, and not because the turn is done */
void ui_frame(void) __banked;
extern const char choose_hint[], go_hint[];                      /* the last line of a screen with a list, and without */
/* these are for ui.c only: they bring its bank back in */
void press(uint16_t keys);
void press_more(uint8_t keys);
void redraw(void);
void redraw_town(void);
void go_out_as(uint8_t what) __banked;                              /* the chosen colonist, or the one outside, takes up another trade out there */
uint8_t orders_of(uint8_t f);
void town_letter(uint8_t x, uint8_t row, uint8_t i);
void show_letter(uint8_t x, uint8_t row, uint8_t k);
uint8_t flag_of(uint8_t i);             /* unit i's flag: 1 + the power, or its tribe's number; + 8 * orders_of() */
void draw_flag(uint8_t tx, uint8_t ty, uint8_t f);      /* that, in a square of the view */
void board_next(uint8_t i, uint8_t on);
void send_out(uint8_t aboard);
extern uint8_t refused;
void says_refused(void) __banked;
uint8_t must_stay(uint8_t armed) __banked;   /* may the chosen colonist leave the open town? */
uint8_t held_back(uint8_t armed) __banked;
uint8_t besieged(void) __banked;
uint8_t holder(uint8_t x, uint8_t y, uint8_t nation) __banked;  /* who keeps that nation's towns from working the square: his number + 1, or 0 */
uint8_t blockade(uint8_t i) __banked;
uint8_t taken(uint8_t x, uint8_t y) __banked;
void hold_land(void) __banked;
void clear_square(uint8_t x, uint8_t y) __banked;
int16_t force_of(uint8_t i, uint8_t guard) __banked;
void says_boarding(void) __banked;
uint8_t left_town(void);
uint8_t order_now(uint8_t what) __banked;         /* orders.c,: the menu of orders with this chosen; 0 when it is not on it */
uint8_t order_row(uint8_t row) __banked;          /* the line of the list that stands there; 0 when it is not a plain list, 2 when there is nothing */
enum { DO_TOWN, DO_PLACE, DO_EUROPE, DO_SENTRY, DO_ROUTE, DO_EDIT, DO_FOUND, DO_PILLAGE, DO_DUMP, DO_DISBAND };
uint8_t can_do(uint8_t job) __banked;             /* economy.c: may the chosen colonist work there? */
uint8_t next_item(uint8_t i) __banked;            /* what order_build() goes on to */
uint8_t wait_next(uint8_t i) __banked;            /* wood.c: select_next() */
uint8_t look_at(uint8_t i) __banked;              /* the view on unit i, or 255: on the cursor */
uint8_t town_spot(uint8_t i) __banked;            /* colony.c: what is under the pointer on a town's screen: */
enum { NO_SPOT, A_PERSON, A_FIELD, A_SHOP, A_GOOD, THE_SHIP, THE_ITEM, THE_TOWN, AN_OUTSIDER, THE_GATE, THE_LINE, A_HOLD, A_PASSENGER, THE_SEA };       /* (`spot`: which; the last ones are outside the gate, nobody there, nobody
                                                                                                                                          among those in the town, and a hold: of all the holds, or 255) */
extern uint8_t outsider;                 /* the one chosen outside the open town's gate, or 255; A_GOODS_LINE: the header tells of the chosen good */
#define A_GOODS_LINE 254
uint8_t take_gear(uint8_t i, uint8_t good) __banked;                /* pioneer.c: what is carried by hand on a town's screen: muskets, horses or tools to unit i outside, */
uint8_t equip(uint8_t i, uint8_t good) __banked;                    /* or to colonist i, who leaves the town with them; */
void hand_back(uint8_t i) __banked;                                 /* unit i gives all he has back; */
void empty_hold(uint8_t n) __banked;                                /* hold n into the warehouse */
uint8_t bless(uint8_t i) __banked;                                  /* he goes out as a missionary; */
uint8_t go_inside(uint8_t i) __banked;                                 /* he joins the town: 0, or how many live there now; */
/* on the docks in Europe (europe.c): */
enum { DOCK_BOARD, DOCK_STAY, DOCK_FRONT, DOCK_ARM, DOCK_SELL_ARMS, DOCK_TOOLS, DOCK_SELL_TOOLS, DOCK_HORSES, DOCK_SELL_HORSES, DOCK_BLESS, DOCK_UNBLESS, DOCK_NOTHING };
uint8_t dock_can(uint8_t i, uint8_t what) __banked;
uint16_t dock_price(uint8_t what) __banked;
void dock_do(uint8_t i, uint8_t what) __banked;
void go_aboard(uint8_t i) __banked;
void sell_one(uint8_t n) __banked;
void sell_all(void) __banked;
uint16_t shop_price(uint8_t n) __banked;
uint8_t asking_price(uint8_t g) __banked;
void good_box(uint8_t i, uint8_t gold) __banked;         /* stand.c: good i in the row along the bottom */
void box_number(uint8_t i, uint8_t row, uint16_t n, uint8_t sign, uint8_t ink, uint8_t paper) __banked;       /* in the middle of its box; sign: '+', '-' or 0 */
#define STORE_TOP 161                    /* that row's first line */
#define PLUS 95                          /* dark green: what it grows by */
void draw_europe(void) __banked;         /* port.c: the screen, */
uint8_t port_spot(void) __banked;        /* what is under the pointer there, */
uint8_t dock_lines(void) __banked;       /* and what can be done with `outsider`: how many lines, rec[] has them */
#define DOCK_COL 40                      /* (small letters: where it is) */
uint16_t port_sum(void) __banked;       /* dock.c */
void para_good(void) __banked;          /* price.c */
void harbour(void) __banked;             /* portrait.c: its picture */
uint8_t picture(uint8_t i) __banked;                                /* view.c: which picture of the atlas unit i has, */
void unit_at(uint8_t x, uint8_t y, uint8_t unit) __banked;          /* and that at pixel (x, y), over what is there */
/* the docks' list: */
#define BUY_LINES 6                      /* and its guns and ships, after the three who wait, */
#define SHOP_LINES 26                    /* and all of it */
uint8_t buy_item(uint8_t pay) __banked;           /* raid.c: `buy_cost` gold to finish what the open town is building (0: nothing to buy, or not enough gold to pay) */
extern uint16_t buy_cost;
extern uint8_t spot;                     /* which colonist, direction, job or good */

#endif
