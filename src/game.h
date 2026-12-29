/* The game's state and the functions its parts share: game.c (the map, units, turns, the colony screen), economy.c (the colonies), world.c (set-up, the computer's units, the
   status line), europe.c (trade, immigration, voyages, the Europe screen) and names.c. */
#ifndef GAME_H
#define GAME_H

#include "plat.h"

#define MAP_W 58
#define MAP_H 72
#define MAXU 160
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

/* The program has eleven code banks for the same addresses.  Bank A (economy.c, hands.c) is there except while the main code runs something of bank B
   (world.c, europe.c's rules and screen) in IN_CODE_B() or of bank C (congress.c, visit.c, view.c, battle.c) in IN_CODE_C() or bank D (natives.c) in IN_CODE_D() or bank E (combat.c) in IN_CODE_E(), or of bank F (colony.c, pioneer.c, disk.c) in IN_CODE_F(), or of bank G (voyages.c, merchant.c, cities.c) in IN_CODE_G(), or of bank H (envoy.c, tribes.c) in IN_CODE_H(), or of bank I (powers.c, start.c) in IN_CODE_I(), or of bank J (orders.c) in IN_CODE_J(), or of bank K (newland.c) in IN_CODE_K(), or of bank L (ui.c) in IN_CODE_L(). None may call another. */
#define IN_CODE_B(call) do { plat_code(1); call; plat_code(0); } while (0)
#define IN_CODE_C(call) do { plat_code(2); call; plat_code(0); } while (0)
#define IN_CODE_D(call) do { plat_code(3); call; plat_code(0); } while (0)
#define IN_CODE_E(call) do { plat_code(4); call; plat_code(0); } while (0)
#define IN_CODE_F(call) do { plat_code(5); call; plat_code(0); } while (0)
#define IN_CODE_G(call) do { plat_code(6); call; plat_code(0); } while (0)
#define IN_CODE_H(call) do { plat_code(7); call; plat_code(0); } while (0)
#define IN_CODE_I(call) do { plat_code(8); call; plat_code(0); } while (0)
#define IN_CODE_J(call) do { plat_code(9); call; plat_code(0); } while (0)
#define IN_CODE_L(call) do { plat_code(11); call; plat_code(0); } while (0)
#define IN_CODE_K(call) do { plat_code(10); call; plat_code(0); } while (0)

/* palette entries */
#define FLAG_COLOUR_0 32                 /* the first power's flag colour (tools/mknext.py: England, France, Spain, Netherlands in four entries) */
#define INK 8                            /* the status line: white on black */
#define PAPER 1
#define BG_HEAD 30                       /* the Amiga colony screen's light blue and field green */
#define BG_FIELD 7
#define BLACK 1
#define WHITE 2
#define GOLD 4
#define RED FLAG_COLOUR_0

#define NO_SPECIALTY 28
#define OFF_MAP 240                      /* a unit with this x or more is not on the map: */
#define TO_EUROPE 240                    /* on the ocean (its y the turns left), */
#define IN_PORT 241                      /* in Europe, */
#define TO_AMERICA 242                   /* or on the way back */

extern uint8_t turn, sel, curx, cury, news;
extern uint8_t nu, nc, nv, nc0;          /* units, colonies, native villages; nc0 the colonies the scenario started with (the later ones are named by number) */
extern uint8_t ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU], uspec[MAXU];      /* (uspec: what a person was trained as) */
extern uint8_t umoves[MAXU], uboard[MAXU], uhx[MAXU], uhy[MAXU];
extern uint8_t wpic[MAXV], wflag[MAXV], wtribe[MAXV];           /* (the tribe is worked out from the other two: name_tribes) */
extern const int8_t DX[8], DY[8];
extern uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC];    /* (cpop is a copy of the record's population, for the map) */
extern uint8_t wx[MAXV], wy[MAXV];

uint8_t coastal(uint8_t x, uint8_t y);
uint8_t colony_at(uint8_t x, uint8_t y);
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
void show_on(uint8_t col, uint8_t row, const char *text, uint8_t len, uint8_t ink, uint8_t paper);
void art_good(uint8_t x, uint8_t y, uint8_t good);
void art_person(uint8_t x, uint8_t y, uint8_t spec);
void draw_ship(uint8_t ship, uint8_t x, uint8_t y, uint8_t step);
const char *item_name(uint8_t item);

/* ---- world.c (code bank B) ---- */
void start_game(void);
void ai_turn(void);
void draw_status(void);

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
uint8_t take_hold(uint8_t ship, uint16_t but, uint8_t *good);    /* empty its first hold, passing over the goods in the bit mask `but`: how many tons, 0 when it has none */
void next_ship(uint8_t x, uint8_t y);
uint8_t bid(uint8_t good);               /* what Europe pays */
void earn(uint8_t good, uint16_t tons);  /* sold in Europe: the money, less the tax, and the market's reaction */
void note(uint8_t kind, uint8_t arg);    /* something happened (EV_*), not in a colony */
void europe_start(void);                 /* in code bank B */
void emigrate(uint8_t n);
void europe_turn(void);
void taxes(void);
void hold_party(void);
void open_europe(void);
void europe_key(uint16_t keys);
void sail_to_europe(uint8_t ship);
uint8_t put_gold(char *line, uint8_t pos);

void new_docks(void);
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
uint8_t put_father(char *line, uint8_t pos, uint8_t f);          /* only from code bank B */
void congress_start(void);               /* in code bank C */
void freedom_level(void);
void congress_turn(void);
void draw_congress(void);
uint8_t congress_key(uint16_t keys);

/* ---- natives.c (code bank D), visit.c (C).  The rules, with their sources, are in tools/natives.py. ---- */
#define CORONADO 6                       /* more fathers */
#define POCAHONTAS 16
#define BREBEUF 22
extern uint8_t visit;                    /* a unit of the player's is in a village: which screen of the visit, 0 none */
extern uint16_t rng;

void line_of(uint8_t row, const char *text, uint8_t at, uint8_t paper);          /* congress.c */
void natives_start(void);                /* newland.c, in bank K */
void natives_turn(void);
void natives_father(uint8_t f);
void enter_village(uint8_t i, uint8_t v);
void native_key(uint16_t keys);
void draw_village(void);
void look(void);                                     /* the player's units and towns see what is round them */
enum { SEE_LAND, SEE_SEA, SEE_ALL };
void see(uint8_t x, uint8_t y, uint8_t r, uint8_t what);
void tell_tales(uint8_t x, uint8_t y);               /* game.c: a chief's, from bank D */
void draw_view(void);                                /* the map: view.c, bank C */
void draw_land(uint8_t k);
void draw_where(void);                               /* the status line's second row */
extern uint8_t vx, vy;                               /* the map square at the view's top left */
void brave_in_town(uint8_t i, uint8_t k);
void brave_meets(uint8_t i, uint8_t k);  /* the same, from code bank B */
void remove_unit(uint8_t i);
uint8_t free_slot(void);

/* ---- combat.c (code bank E), battle.c (C).  The rules, with their sources, are in tools/combat.py. ---- */
#define CORTES 10                        /* more fathers */
#define WASHINGTON 11
#define REVERE 12
#define DRAKE 13
#define SEPULVEDA 23
#define FORT 1                           /* uflag: dug in; */
#define HURT 2                           /* a damaged gun */
extern uint8_t uflag[MAXU];
extern uint8_t fight;                    /* the screen of a fight: 0 none */
void draw_fight(void);
uint8_t can_attack(uint8_t i, uint8_t d);
void ask_fight(uint8_t i, uint8_t d);
void fight_key(uint16_t keys);
uint8_t treasure_home(uint8_t i);
void dig_in(void);
uint8_t call_in(uint8_t bank, uint8_t (*f)(uint8_t), uint8_t i, uint8_t back);
uint8_t rebels_in(uint8_t k);
void king_turn(void);                   /* king.c */
void king_key(void);
uint8_t missions_to(uint8_t who);       /* natives.c, for king.c: by way of call_in */
void draw_king(void);
extern uint8_t crown[5];                /* bits: the powers that are free (1 << power); that are said to be nearly so; is the succession over; the frigate he gave, + 1; the turn he may offer one again */
#define FREED crown[0]
#define NEARLY crown[1]
#define NEW_WAR 11                      /* talk: the King's matters, after those of the powers */
#define NAVY 12
#define MERCY 13
#define CEDED 14
#define MIGHT 15
#define LESS 16
#define GRANTED 17
void rally(void);                       /* rally.c */
#define HUNT 6                          /* how far a warship sees */
#define LIES_OFF 255                    /* look_out: nobody, but she is beside an enemy's port */
extern uint8_t p_x, p_y;
uint8_t hunts(uint8_t i, uint8_t j);    /* warship.c */
uint8_t look_out(uint8_t i);
void gear(void);
void raise_braves(void);
uint8_t brave_turn(uint8_t i);
uint8_t rival_turn(uint8_t i);           /* a unit of another power */
uint8_t brave_fights(uint8_t i);         /* either, from code bank B; and for bank E: */
uint8_t d_get(const uint8_t *p);         /* a variable of natives.c (bank D) */
int16_t d_get16(const int16_t *p);
void d_put(uint8_t *p, uint8_t n);
void d_put16(int16_t *p, int16_t n);
void anger_tribe(uint8_t tribe, int16_t delta);
void anger_owners(uint8_t tribe, int16_t delta);                 /* for bank F */
void offend(uint8_t tribe, int16_t delta);                       /* natives.c */
void kill_colonist(uint8_t i);           /* of the loaded colony */
void remove_colonist(uint8_t i);
void clear_trade(uint8_t i);              /* he forgets his trade */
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
void powers_turn(void);
void talk_key(uint16_t keys);
void draw_talk(void);
#define EV_TAKEN 24                      /* another power has taken the town */

/* ---- merchant.c (code bank G).  The rules are in tools/merchants.py. ---- */
/* ---- tribes.c (code bank H): what the natives ask for, missionaries, the tribes' quarrels with the other powers ---- */
extern uint8_t plea, p_unit, p_town, p_village, p_say, p_first, tribe_foe[9];         /* the screen (tribes.h), 0 when there is none; the missionary, the town, the village it is about */
extern int8_t p_delta;
uint8_t plea_key(uint16_t keys);
void draw_plea(void);
void rival_missions(void);
void natives_ask(void);
void smite(void);
extern uint8_t p_lost;                  /* smite(): a village burns, */
void lose_village(uint8_t n, uint8_t ours);              /* combat.c: and is gone; `ours`: the player did it */
void temper(void);                      /* natives.c: p_delta */
void found_mission(void);

/* ---- envoy.c (code bank H): scouts at foreign towns, and the Foreign Affairs report. ---- */
extern uint8_t envoy, e_unit, e_town, e_dir;            /* the screen, 0 when there is none; the scout, the town and the way to it */
enum { GATES = 1, CAUGHT, MAYOR, WHOM, PRICE, COST, REPLY, REPORT, TRIBE };
enum { WITHDRAWN, NOT_WITHDRAWN, NOTHING_THERE, LAUGHED, GIFT, ALREADY, NO_CONTACT, TOO_POOR, PROVOKED, SMITTEN, BE_GONE, NO_TRIBES };        /* what a mayor replies */
#define GO_MEET 1                                       /* envoy_key(): what the main code must do */
#define GO_LOOK 2
#define GO_FIGHT 3
uint8_t at_gates(uint8_t i, uint8_t d);
uint8_t envoy_key(uint16_t keys);
void received(void);
void draw_envoy(void);
void parley(uint8_t b);                                 /* powers.c */

/* ---- orders.c (code bank J): go to, sentry, trade routes.  The rules are in tools/orders.py. ---- */
#define SENTRY 16                        /* uflag: on sentry, */
#define ROUTED 32                        /* or on the way (orders.c knows where to) */
#define PASSED (FORT | SENTRY | ROUTED)  /* whoever is not asked for orders */
extern uint8_t orders, aim, at_order, end_order;                 /* the screen; who waits for a place from the cursor; whose orders are to be carried out: NONE nobody's */
extern uint16_t r_out, r_load;           /* for port_call(): the goods to sell and to buy */
void open_orders(void);
void go_to(void);
uint8_t orders_key(uint16_t keys);                       /* 1: the chosen unit founds a town */
void draw_orders(void);
void aim_here(void);
uint8_t carry_on(void);
void no_orders(void);
void port_call(uint8_t ship);            /* europe.c: a ship on a trade route is in Europe */
#define BOOK 412                         /* what is saved of it */
extern uint8_t book[BOOK];               /* (in its bank) */

extern uint8_t barter;                   /* the screen, 0 when there is none */
uint8_t enter_market(uint8_t i, uint8_t d);
void barter_key(uint16_t keys);
void draw_barter(void);

/* ---- cities.c (code bank G).  The rules are in tools/cities.py. ---- */
#define LOST_CITY 14                     /* in resource_map */
extern uint8_t rumor;                    /* the screen of what was found, 0 when there is none */
extern uint8_t fountain;                 /* so many more are to be chosen on the docks */
void explore(uint8_t i);
void rumor_key(uint16_t keys);
void draw_rumor(void);
uint8_t raze_city(uint16_t at);          /* a lost city there?  It is gone: 1.  (main code) */
void enrage(uint8_t tribe, int16_t delta);       /* offend(), from bank G */

/* ---- voyages.c (code bank G).  The rules are in tools/voyages.py. ---- */
void voyages_turn(void);
uint8_t armed(uint8_t i);               /* combat.c: can it attack?  (for call_in) */
void lose_unit(uint8_t i);               /* combat.c */
void sink(uint8_t i);                    /* the same, from bank G */
void found_town(uint8_t x, uint8_t y, uint8_t nation, uint8_t spec);             /* from bank G */
#define EV_LANDED 25                     /* enemies have come ashore near the town */

/* ---- revolution.c (code bank G).  The rules are in tools/revolution.py. ---- */
#define CAUSE 7
extern uint8_t cause[CAUSE];             /* saved as it is: */
#define rebellion cause[0]               /* one of these: */
#define NOT_YET 0
#define AT_WAR 1
#define VICTORY 2
#define DEFEAT 3
#define last_turn cause[1]               /* the game ends after it; the score is England's total population */
#define PEACE_ENDS 200
#define WAR_ENDS 250
#define levy cause[2]                    /* the King's ground forces when the war began */
#define force (cause + 3)                /* what he can still send: regulars, cavalry, artillery, men-o-war */
#define FORCE_0 31
#define FORCE_1 15
#define FORCE_2 14
#define FORCE_3 8
#define HELP 100                         /* next_father, while France considers helping us; joined, when she does */
#define HELP_BELLS 6
#define MAJORITY 50
#define GRUDGE 50
#define WAR_ROOM 152
#define EV_FRIENDS 26                    /* help has come to the town */
#define EV_INVASION 27                   /* the King's men have landed near it */
extern uint8_t declaring;                /* the question is on the screen */
void cause_start(void);                  /* (main code) */
uint8_t ready(void);                     /* may we declare our independence? */
void ask_liberty(void);
uint8_t declare_key(uint16_t keys);
void grudges(void);                      /* natives.c, in bank D */
void revolution_turn(void);
void tide(void);
void draw_cause(void);
void draw_war(void);
void draw_declare(void);
void draw_end(void);

/* ---- score.c (code bank G).  The rules are in tools/score.py. ---- */
void demand_of(uint8_t i, uint8_t x, uint8_t y);         /* natives.c: unit i asks the village there for tribute */
extern uint8_t burned;                   /* the villages the player has destroyed */
extern uint8_t scoring;                  /* the score is on the screen */
void draw_score(void);

#define EV_SLOWED 29                     /* a warship of type ev_arg has slowed the player's ship */
#define EV_EVADED 30                     /* the player's ship of type ev_arg slipped away from a warship */
#define EV_TORIES 31                     /* loyalists take up arms near the town */
#define EV_MUSTERED 32                   /* ev_arg of the town's men have joined the Continental Army */
#define EV_REINFORCED 33                 /* the King's army has one more unit of type ev_arg */
#define EV_DEPLETED 34                   /* a mine near the town is worked out */
#define EV_FAITH 35                      /* a convert has gone back to his tribe */
#define EV_RIVAL_WAR 36                  /* the powers ev_arg >> 2 and ev_arg & 3 are at war, */
#define EV_RIVAL_PEACE 37                /* have made peace */
void minor_news(uint8_t kind, uint8_t k, uint8_t arg);
#define EV_FORT 28                       /* a fort has fired on the player's ship: */
enum { FORT_MISSED, FORT_HIT, FORT_SUNK };
#define OUR_GUNS 255                     /* EV_SHIP_HIT: an enemy's, by the guns of the town */
uint8_t fort_fire(uint8_t i);            /* combat.c */
uint8_t under_fire(uint8_t i, uint8_t bank);     /* the same, from the main code or any bank but E, whose number is given */

/* ---- disk.c (code bank F): saving and loading. ---- */
#define SAVE_VERSION 9                   /* raise it when the list in disk.c, or the size of anything in it, changes */
#define SLOTS 3
#define DISK_HEAD 8
#define MENU 1                           /* disk: the screens */
#define MESSAGE 2
enum { NOT_SAID, SAVED, FAILED, NO_GAME, DAMAGED_GAME, BROKEN };         /* disk_said */
extern uint8_t disk, disk_pick, disk_said, slot_turn[SLOTS];     /* the turn each saved game is at, 0: none */
void open_disk(void);
void disk_key(uint16_t keys);
void draw_disk(void);
void disk_hint(void);
extern uint8_t nc0, vx, vy, news, father_bits[4], price[16], recruits, artillery, unrest, port_x, port_y, entry;
extern int16_t need, crosses, drift[16], base[16];
extern int32_t sold[16];

/* ---- pioneer.c (code bank F).  The rules, with their sources, are in tools/pioneers.py. ---- */
#define PIONEER 2                        /* a unit type */
#define PLOWING 4                        /* uflag: at work */
#define ROADWORK 8
#define EV_LAND 23                       /* pioneers finished ev_arg: */
#define LAND_CLEARED 0
#define LAND_PLOWED 1
#define LAND_ROAD 2
extern uint8_t uwork[MAXU];              /* a pioneer: turns at the job in the low 4 bits, jobs done with his tools in the high ones */
uint8_t order_work(uint8_t i, uint8_t job);
void pioneers_turn(void);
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
void tribe_facts(uint8_t tribe, uint8_t village);
void land_sold(uint8_t tribe);
uint8_t claimed(uint8_t x, uint8_t y);
uint8_t object(uint8_t kind, uint8_t x, uint8_t y, uint8_t d);
void claim_key(uint16_t keys);
void draw_claim(void);
uint8_t native_land(uint8_t x, uint8_t y);                       /* claimed() and object() for a field, from bank A */
uint8_t field_objection(uint8_t x, uint8_t y, uint8_t d);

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
extern int16_t cs_net[19];
extern uint16_t cs_hammers, cs_tools;    /* the cost of what is being built */
extern uint8_t csel;                     /* the selected colonist */
void colony_facts(uint8_t who);
void draw_colony(uint8_t k);
void show_land(uint8_t k);               /* only from code bank F */
uint8_t portrait(uint8_t spec);
void art(uint8_t x, uint8_t y, uint8_t id);
const uint8_t *art_size(uint8_t id);     /* width, height */

extern uint8_t rec[REC_SIZE];            /* the record of the colony being looked at: load_colony() reads it, save_colony() writes it back */
extern uint8_t rec_col;                  /* and which it is */

void load_colony(uint8_t k);
void save_colony(void);
void new_colony(uint8_t k, uint8_t spec);              /* colony k (its cx, cy, cnation are set and nc counts it) has just been founded by one colonist */
void hand_in(uint8_t type);
void join_colony(uint8_t k, uint8_t type, uint8_t spec);   /* a unit of type 0-5 settles in it, handing in what he carries */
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
void order_field(uint8_t i, uint8_t d, uint8_t sure);  /* the player's orders on the colony screen */
void order_indoors(uint8_t i);
void order_build(void);
void colony_turn(void);                  /* a turn for all the player's colonies, */
void rivals_turn(void);                  /* and for the other powers' (tools/rivals.py) */
extern int16_t pilgrims[4];
extern uint16_t purse[4];                /* the rivals' gold */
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
#define EV_MET 12                        /* braves of a tribe we had not met */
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
void center_on(uint8_t x, uint8_t y);
void select_next(void);
void add_town(uint8_t x, uint8_t y, uint8_t nation, uint8_t spec);
void found_colony(uint8_t i);
uint8_t colony_key(uint16_t keys);
void move_cursor(uint8_t d);
void town_key(uint8_t keys);             /* O and P on the colony screen */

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
#define DO_NEW 1                         /* title_key(): what the main code must do */
#define DO_LOAD 2
uint8_t power_of(uint8_t n);             /* which nation power n is, and which power nation n */
void name_nations(void);

/* ---- newland.c (code bank K): new worlds, and what is worked out from the terrain of any.  The rules are in tools/newland.py. ---- */
extern uint8_t world_kind[5];            /* 1: a new world, and the answers: */
enum { MASS, FORM, TEMPERATURE, CLIMATE };
extern uint8_t uncharted;                /* a game has been loaded: chart() must run */
void make_world(void);
void chart(void);
void name_tribes(void);
void no_setup(void);                     /* what a saved game from before there was a choice does not say */
uint8_t title_key(uint16_t keys);
void draw_title(void);
void discover(void);

/* ---- ui.c (code bank L): the keys and the mouse, turned into what game_key() and more_key() take ---- */
extern uint8_t px, py;                   /* the pointer: py - BAR is the picture's line */
extern uint8_t gold_top, gold_end;       /* the rows that were last written on GOLD (the choice in a list): the first, 255 none, and the last */
extern uint8_t viewing;                  /* nobody is selected because the player looks round the map, and not because the turn is done */
void ui_frame(void);
extern const char choose_hint[], go_hint[];                      /* the last line of a screen with a list, and without */
/* these are for ui.c only: they bring its bank back in */
void press(uint16_t keys);
void press_more(uint8_t keys);
void redraw(void);
void redraw_town(void);
uint8_t order_now(uint8_t what);         /* orders.c, by way of call_in: the menu of orders with this chosen; 0 when it is not on it */
uint8_t order_row(uint8_t row);          /* the line of the list that stands there; 0 when it is not a plain list, 2 when there is nothing */
enum { DO_TOWN, DO_PLACE, DO_EUROPE, DO_SENTRY, DO_ROUTE, DO_EDIT, DO_FOUND, DO_PILLAGE, DO_DUMP, DO_DISBAND };
uint8_t can_do(uint8_t job);             /* economy.c: may the chosen colonist work there? */
uint8_t next_item(uint8_t i);            /* what order_build() goes on to */
uint8_t wait_next(uint8_t i);            /* hands.c: select_next() */
uint8_t look_at(uint8_t i);              /* the view on unit i, or 255: on the cursor */
uint8_t town_spot(uint8_t i);            /* colony.c: what is under the pointer on a town's screen: */
enum { NO_SPOT, A_PERSON, A_FIELD, A_SHOP, A_GOOD, THE_SHIP, THE_ITEM, THE_TOWN };
extern uint8_t shop_top;                 /* the first line shown of the docks' list */
#define LIST_ROWS 9                      /* the docks' list: how much of it is shown, */
#define BUY_LINES 6                      /* and its guns and ships, after the three who wait, */
#define SHOP_LINES 26                    /* and all of it */
uint8_t buy_item(uint8_t pay);           /* colony.c: `buy_cost` gold to finish what the open town is building (0: nothing to buy, or not enough gold to pay) */
extern uint16_t buy_cost;
extern uint8_t spot;                     /* which colonist, direction, job or good */

#endif
