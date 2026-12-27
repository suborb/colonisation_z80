/* The game's state and the functions its parts share: game.c (the map, units, turns, the screens) and economy.c (the colonies). */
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
#define DEAD 7                           /* the nation of a unit that no longer exists: it keeps its slot, off the map */

/* the map (tools/mkdata.py) */
extern const uint8_t terrain_map[];      /* a byte a square: low 5 bits the terrain, the high 3 bits a feature */
extern const uint8_t resource_map[];     /* a nibble a square (the even square in the low nibble): the prime resource, 0 none */
extern const uint8_t road_bits[];        /* a bit a square: a road */

extern uint8_t nu, nc, nv;               /* units, colonies, native villages */
extern uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC];    /* (cpop is a copy of the record's population, for the map) */
extern uint8_t wx[MAXV], wy[MAXV];

uint8_t coastal(uint8_t x, uint8_t y);
uint8_t colony_at(uint8_t x, uint8_t y);
uint8_t rnd(void);
uint8_t new_unit(uint8_t type, uint8_t x, uint8_t y);            /* a new unit of the player's: 0 if there is no room for one */

/* ---- economy.c.  The rules, with their sources, are in tools/economy.py: the C is tested against it. ---- */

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

extern uint8_t rec[REC_SIZE];            /* the record of the colony being looked at: load_colony() reads it, save_colony() writes it back */
extern uint8_t rec_col;                  /* and which it is */

void load_colony(uint8_t k);
void save_colony(void);
void new_colony(uint8_t k);              /* colony k (its cx, cy, cnation are set and nc counts it) has just been founded by one colonist */
void join_colony(uint8_t k, uint8_t type);   /* a unit of type 0-5 settles in it, handing in what he carries */
void compute_colony(void);               /* work out what rec makes in a turn, for the functions below */
int16_t colony_net(uint8_t good);        /* the change in a good (or the hammers, crosses, bells made) */
uint8_t worker_yield(uint8_t i, uint8_t *good);                  /* what colonist i makes, and of what */
uint8_t short_of(uint8_t good);          /* the raw material missing for this good, or 255 */
uint8_t sons(void);                      /* Sons of Liberty, percent */
uint8_t has_building(uint8_t b);
uint16_t stock(uint8_t good);
uint16_t get16(uint8_t at);
uint16_t item_cost(uint8_t item, uint16_t *tools);               /* hammers */
void order_field(uint8_t i, uint8_t d);  /* the player's orders on the colony screen */
void order_indoors(uint8_t i);
void order_build(void);
void colony_turn(void);                  /* a turn for all the player's colonies */

/* the most important thing that happened in the last colony_turn() */
#define EV_NONE 0
#define EV_TOOLS 1                       /* the building or unit ev_arg waits for tools */
#define EV_COLONIST 2                    /* a new colonist */
#define EV_BUILT 3                       /* ev_arg is finished */
#define EV_STARVED 4
extern uint8_t ev_kind, ev_col, ev_arg, ev_count;                /* (ev_count: how many things happened in all) */

#endif
