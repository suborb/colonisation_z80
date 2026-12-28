/* Colonisation prototype: a scrollable view of the New World: terrain with its forests, hills, mountains and rivers, and what stands on it
   (colonies, native villages, units).  Platform independent: see plat.h.  The pictures are the atlas of tools/terrain.py, whose numbers
   atlas.h (made by tools/mkdata.py) gives. */
#include "game.h"
#include "sight.h"
#include "combat.h"
#pragma constseg BANK_5
#include "atlas.h"
#include "rules.h"
#include "art.h"

const uint8_t *art_size(uint8_t id) { return art_tab + 5 * id + 3; }             /* a picture's width and height */

extern const char colony_names[];        /* 24 bytes each, for the scenario's colonies (tools/mkdata.py names.bin) */

uint8_t nu, nc, nv;
uint8_t nc0;                      /* how many colonies the scenario started with (the later ones are named by number) */
uint8_t ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU], uspec[MAXU];
uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC];            /* the colonies; the rest of what they are is in their records (game.h) */
uint8_t wx[MAXV], wy[MAXV];              /* the native villages */
uint8_t wpic[MAXV], wflag[MAXV];

/* ---- the game: state ---- */
#define MAX_COLONISTS 32
uint8_t turn = 1;
uint8_t sel = 255;                /* the selected unit, or 255 */
uint8_t curx = 28, cury = 13;     /* the map cursor, used when no unit is selected (starts at the middle of the first view) */
static uint8_t open_col = 255;           /* the colony whose screen is open, or 255 */
uint8_t csel;                            /* the colonist selected there */
uint8_t news;                     /* show what the last turn brought (ev_kind ...) until the next key */
uint8_t umoves[MAXU];             /* movement points left, in thirds of a point */
uint8_t uboard[MAXU];             /* 0, or 1 + the ship a land unit is aboard */
uint8_t uhx[MAXU], uhy[MAXU];      /* where a unit started: the computer's land units wander near it */
uint16_t rng = 0xACE1;                   /* 16 bit xorshift (7, 9, 8): the same generator in tools/game_ref.py, so a game can be replayed */

uint8_t is_ship(uint8_t t) { return t >= 13 && t <= 18; }

uint8_t rnd(void)
{
    rng ^= rng << 7;
    rng ^= rng >> 9;
    rng ^= rng << 8;
    return rng >> 8;
}
uint8_t bit(const uint8_t *map, uint16_t at) { return (map[at >> 3] >> (at & 7)) & 1; }

const int8_t DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };      /* N NE E SE S SW W NW */
const int8_t DY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

uint8_t is_water_sq(uint8_t v) { v &= 31; return v == 25 || v == 26; }

/* whole points to enter a square with terrain byte v: the game's table (rules.h) */
static uint8_t terr_cost(uint8_t v)
{
    uint8_t k = v & 31, f = v >> 5;

    if (k >= 24)
        return k == 24 ? COST_ARCTIC : 1;
    if (f == 5)
        return COST_MOUNTAINS;
    if (f == 1 || f == 3)
        return COST_HILLS;
    return (k & 8) ? forest_cost[k & 7] : open_cost[k & 7];
}

static uint8_t has_river(uint8_t v) { v >>= 5; return v == 2 || v == 3 || v == 6; }

uint8_t colony_at(uint8_t x, uint8_t y)
{
    uint8_t i;

    for (i = 0; (i = plat_find(cx, x, i, nc)) != 255; i++)
        if (cy[i] == y)
            return i;
    return 255;
}

/* is the square closed to a unit of this nation: a colony of another power, a native village (to anyone but the natives), a unit of another nation? */
uint8_t blocked_for(uint8_t nation, uint8_t x, uint8_t y)       /* (asked hundreds of times a turn: hence plat_find) */
{
    uint8_t i;

    for (i = 0; (i = plat_find(cx, x, i, nc)) != 255; i++)
        if (cy[i] == y && cnation[i] != nation)
            return 1;
    if (nation != NATIVE)
        for (i = 0; (i = plat_find(wx, x, i, nv)) != 255; i++)
            if (wy[i] == y)
                return 1;
    for (i = 0; (i = plat_find(ux, x, i, nu)) != 255; i++)
        if (uy[i] == y && unation[i] != nation && unation[i] != DEAD)
            return 1;
    return 0;
}

static uint8_t own_ship_at(uint8_t x, uint8_t y)               /* one of the player's ships with a hold free (only the player's land units board) */
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y && unation[i] == PLAYER && is_ship(utype[i]) && free_holds(i))
            return i;
    return 255;
}

uint8_t coastal(uint8_t x, uint8_t y)
{
    uint8_t d, nx, ny;

    for (d = 0; d < 8; d++) {
        nx = x + DX[d];
        ny = y + DY[d];
        if (nx < MAP_W && ny < MAP_H && bit(ocean_bits, (uint16_t)ny * MAP_W + nx))
            return 1;
    }
    return 0;
}

/* Move unit i one square in direction d (0-7).  The rules of tools/movement.py: a step may be diagonal; ships sail only on the navigable ocean (or into a coastal
   colony); land units walk on land, or step onto a square of water where one of the player's ships is (boarding it); another power's or the natives' squares are
   closed; a step costs a ship one point, a land unit the terrain's cost (a third of a point along a road or river, or into a colony); a unit with any points left may
   make the step, and uses up what it has.  Returns 1 if the unit moved. */
uint8_t try_move(uint8_t i, uint8_t d)
{
    uint8_t x = ux[i] + DX[d], y = uy[i] + DY[d];
    uint8_t t = utype[i], ship = is_ship(t), v, cost, j, aboard = 255;
    uint16_t at, from;

    if (umoves[i] == 0 || x >= MAP_W || y >= MAP_H)
        return 0;
    at = (uint16_t)y * MAP_W + x;
    from = (uint16_t)uy[i] * MAP_W + ux[i];
    v = terrain_map[at];
    if (ship) {
        if (!bit(ocean_bits, at) && !(colony_at(x, y) != 255 && coastal(x, y)))
            return 0;
    } else {
        if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2)
            return 0;
        if (is_water_sq(v)) {
            aboard = unation[i] == PLAYER ? own_ship_at(x, y) : 255;
            if (aboard == 255)
                return 0;
        }
    }
    if (blocked_for(unation[i], x, y))
        return 0;
    if (ship)
        cost = 3;
    else if (colony_at(x, y) != 255)
        cost = 1;
    else if ((bit(road_bits, at) && (bit(road_bits, from) || colony_at(ux[i], uy[i]) != 255)) || (has_river(terrain_map[from]) && has_river(v)))
        cost = 1;
    else
        cost = terr_cost(v) * 3;
    if (ship && unation[i] == PLAYER && colony_at(ux[i], uy[i]) != 255)
        for (j = 0; j < nu; j++)                    /* the sentries of the town come aboard */
            if (uflag[j] & SENTRY && ux[j] == ux[i] && uy[j] == uy[i] && utype[j] < 12 && free_holds(i))
                uboard[j] = i + 1;
    umoves[i] = umoves[i] > cost ? umoves[i] - cost : 0;
    ux[i] = x;
    uy[i] = y;
    if (ship) {
        aboard = colony_at(x, y);
        for (j = 0; j < nu; j++)                    /* whoever is aboard sails with the ship */
            if (uboard[j] == i + 1) {
                ux[j] = x;
                uy[j] = y;
                if (aboard != 255) {
                    uboard[j] = 0;              /* in port everybody goes ashore */
                    uflag[j] &= ~SENTRY;
                }
            }
    } else
        uboard[i] = aboard == 255 ? 0 : aboard + 1;
    return 1;
}

uint8_t vx = 20, vy = 8;                 /* the map square at the view's top left */

static void center_on(uint8_t x, uint8_t y)
{
    vx = x < VIEW_W / 2 ? 0 : x - VIEW_W / 2;
    if (vx > MAP_W - VIEW_W)
        vx = MAP_W - VIEW_W;
    vy = y < VIEW_H / 2 ? 0 : y - VIEW_H / 2;
    if (vy > MAP_H - VIEW_H)
        vy = MAP_H - VIEW_H;
}

static void select_next(void)                      /* the next of the player's units that still has movement, after the selected one */
{
    uint8_t n, i = sel == 255 ? nu - 1 : sel;

    for (n = 0; n < nu; n++) {
        if (++i >= nu)
            i = 0;
        if (unation[i] == PLAYER && umoves[i] > 0 && !(uflag[i] & PASSED)) {
            sel = i;
            center_on(ux[i], uy[i]);
            curx = ux[i];
            cury = uy[i];
            return;
        }
    }
    sel = 255;
}

/* the colonist in unit i founds a colony where he stands: not aboard a ship, not at sea, on mountains or arctic, nor on a colony or village */
uint8_t can_found(uint8_t i)
{
    uint8_t v;

    if (utype[i] != 0 || unation[i] != PLAYER || uboard[i] || nc >= MAXC || rebellion)
        return 0;
    v = terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]];
    if (is_water_sq(v) || (v >> 5) == 5 || (v & 31) == 24 || colony_at(ux[i], uy[i]) != 255)
        return 0;
    for (v = 0; v < nv; v++)
        if (wx[v] == ux[i] && wy[v] == uy[i])
            return 0;
    return 1;
}

/* a colonist, soldier, pioneer, missionary, dragoon or scout (unit types 0-5) in one of the player's colonies can join it */
uint8_t can_join(uint8_t i)
{
    uint8_t k;

    if (utype[i] > 5 || unation[i] != PLAYER || uboard[i])
        return 0;
    k = colony_at(ux[i], uy[i]);
    return k != 255 && cnation[k] == PLAYER && cpop[k] < MAX_COLONISTS;
}

/* a ship on a sea lane square can leave for Europe */
uint8_t can_sail(uint8_t i)
{
    return is_ship(utype[i]) && !rebellion && (terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]] & 31) == 26;
}

void remove_unit(uint8_t i)
{
    ux[i] = uy[i] = 255;
    unation[i] = DEAD;
    umoves[i] = 0;
    uboard[i] = 0;
    uflag[i] = uwork[i] = 0;
}

uint8_t raze_city(uint16_t at)
{
    uint8_t *p = resource_map + (at >> 1);

    if ((at & 1 ? *p >> 4 : *p & 15) != LOST_CITY)     /* (not a comparison in each arm: sccz80 gets that wrong) */
        return 0;
    *p &= at & 1 ? 0x0F : 0xF0;
    return 1;
}

static void add_town(uint8_t x, uint8_t y, uint8_t nation, uint8_t spec)
{
    raze_city((uint16_t)y * MAP_W + x);
    cx[nc] = x; cy[nc] = y; cnation[nc] = nation;
    nc++;
    new_colony(nc - 1, spec);
}

static void found_colony(uint8_t i)
{
    uint8_t x = ux[i], y = uy[i];

    remove_unit(i);                                 /* the colonist is now the colony */
    add_town(x, y, PLAYER, uspec[i]);
}

void found_town(uint8_t x, uint8_t y, uint8_t nation, uint8_t spec)             /* for code bank G */
{
    plat_code(0);
    add_town(x, y, nation, spec);
    plat_code(6);
}

/* the movement points a turn gives unit i: none in Europe or on the ocean */
uint8_t full_moves(uint8_t i)
{
    return unation[i] == DEAD || ux[i] >= OFF_MAP ? 0 : (unit_moves[utype[i]] + (unation[i] == PLAYER && is_ship(utype[i]) && has_father(MAGELLAN))) * 3;
}

uint8_t free_slot(void)                         /* where a new unit goes: the first slot of the dead (a brave's is kept for his village's next: raise_braves), or a new one */
{
    uint8_t i;

    for (i = 0; i < nu && !(unation[i] == DEAD && utype[i] < 19); i++)
        ;
    return i;
}

uint8_t new_unit(uint8_t type, uint8_t x, uint8_t y, uint8_t spec)              /* 0 when there is no room, else its number + 1 */
{
    uint8_t i = free_slot();

    if (i >= MAXU)
        return 0;
    ux[i] = uhx[i] = x;
    uy[i] = uhy[i] = y;
    utype[i] = type;
    unation[i] = PLAYER;
    uspec[i] = spec;
    umoves[i] = full_moves(i);
    uboard[i] = uflag[i] = uwork[i] = 0;
    if (i == nu)
        nu++;
    return i + 1;
}

void brave_meets(uint8_t i, uint8_t k)
{
    plat_code(3);
    brave_in_town(i, k);
    plat_code(1);
}

uint8_t brave_fights(uint8_t i)
{
    plat_code(4);
    i = unation[i] == NATIVE ? brave_turn(i) : rival_turn(i);
    plat_code(1);
    return i;
}

/* for combat.c: what is in bank D or A */
uint8_t d_get(const uint8_t *p)
{
    uint8_t n;

    plat_code(3);
    n = *p;
    plat_code(4);
    return n;
}

int16_t d_get16(const int16_t *p)
{
    int16_t n;

    plat_code(3);
    n = *p;
    plat_code(4);
    return n;
}

void d_put(uint8_t *p, uint8_t n)
{
    plat_code(3);
    *p = n;
    plat_code(4);
}

void d_put16(int16_t *p, int16_t n)
{
    plat_code(3);
    *p = n;
    plat_code(4);
}

void anger_tribe(uint8_t tribe, int16_t delta)
{
    plat_code(3);
    offend(tribe, delta);
    plat_code(4);
}

void enrage(uint8_t tribe, int16_t delta)                       /* the same from code bank G (cities.c) */
{
    plat_code(3);
    offend(tribe, delta);
    plat_code(6);
}

void anger_owners(uint8_t tribe, int16_t delta)                 /* the same from code bank F (pioneer.c) */
{
    plat_code(3);
    offend(tribe, delta);
    plat_code(5);
}

uint8_t claim, c_say, c_dir;                                    /* (here, as the main code reads them: a variable of a bank is only there with its bank) */
uint16_t c_price;
uint8_t o_met, o_capital;
int16_t o_anger;
extern uint8_t t_met[], v_flags[];                                         /* natives.c, in bank D */
extern int16_t t_anger[];

void tribe_facts(uint8_t tribe, uint8_t village)                                 /* from code bank F, as the next */
{
    plat_code(3);
    o_met = t_met[tribe];
    o_anger = t_anger[tribe];
    o_capital = v_flags[village] & 4;
    plat_code(5);
}

void land_sold(uint8_t tribe)
{
    plat_code(3);
    if (t_met[tribe] < 254)
        t_met[tribe] += 2;
    plat_code(5);
}

uint8_t native_land(uint8_t x, uint8_t y)                       /* from code bank A, as the next */
{
    plat_code(5);
    x = claimed(x, y);
    plat_code(0);
    return x;
}

uint8_t field_objection(uint8_t x, uint8_t y, uint8_t d)
{
    plat_code(5);
    x = object(CLAIM_FIELD, x, y, d);
    plat_code(0);
    return x;
}

uint8_t under_fire(uint8_t i, uint8_t bank)
{
    plat_code(4);
    i = fort_fire(i);
    plat_code(bank);
    return i;
}

void sink(uint8_t i)                            /* lose_unit() for bank G */
{
    plat_code(4);
    lose_unit(i);
    plat_code(6);
}

void tell_tales(uint8_t x, uint8_t y)
{
    plat_code(2);
    see(x, y, TALES, SEE_ALL);
    plat_code(3);
}

void kill_colonist(uint8_t i)
{
    plat_code(0);
    remove_colonist(i);
    plat_code(4);
}

static void end_turn(void)
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        umoves[i] = full_moves(i);
    ev_kind = EV_NONE;
    ev_count = 0;
    IN_CODE_B(europe_turn());
    IN_CODE_C(freedom_level());
    colony_turn();
    IN_CODE_B(taxes());
    i = joined;
    IN_CODE_C(congress_turn());
    IN_CODE_D(natives_father(i));                   /* (255: nobody joined) */
    IN_CODE_E(raise_braves());
    IN_CODE_D(natives_turn());
    if (!rebellion) {                               /* (the other powers stay out of the war of independence) */
        rivals_turn();
        IN_CODE_G(voyages_turn());
        IN_CODE_H(rival_missions());
        if (p_delta)
            IN_CODE_D(temper());
        IN_CODE_H(smite());
        if (p_lost != 255)
            IN_CODE_E(lose_village(p_lost, 0));
    }
    IN_CODE_G(revolution_turn());
    IN_CODE_B(ai_turn());
    IN_CODE_H(natives_ask());
    IN_CODE_G(tide());
    if (!rebellion)
        IN_CODE_I(powers_turn());                       /* (after the raids: what they ask for is still there, and war is declared before it comes) */
    IN_CODE_F(pioneers_turn());
    turn++;
    news = ev_kind != EV_NONE;
    sel = 255;
    select_next();
    at_order = 0;
    end_order = 255;
}

/* ---- the status line: the bottom two rows of characters ---- */

uint8_t put_str(char *line, uint8_t pos, const char *s)
{
    while (*s && pos < 32)
        line[pos++] = *s++;
    return pos;
}

uint8_t put_num(char *line, uint8_t pos, uint16_t n)
{
    char tmp[5];
    uint8_t k = 0;

    do {
        tmp[k++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (k && pos < 32)
        line[pos++] = tmp[--k];
    return pos;
}

void blank(char *line, uint8_t len)
{
    uint8_t c;

    for (c = 0; c < len; c++)
        line[c] = ' ';
}

void show_on(uint8_t col, uint8_t row, const char *text, uint8_t len, uint8_t ink, uint8_t paper)
{
    uint8_t c;

    for (c = 0; c < len; c++)
        plat_char(col + c, row, text[c], ink, paper);
}

void art(uint8_t x, uint8_t y, uint8_t id)
{
    plat_blit(x, y, art_tab + 5 * id);
}

#define NSPEC 28                         /* specialties 0-27; 28 is none, drawn as the ordinary colonist (portrait 19) */
uint8_t portrait(uint8_t spec)
{
    return ART_PORTRAIT + (spec < NSPEC ? spec : 19);
}

void art_good(uint8_t x, uint8_t y, uint8_t good) { art(x, y, ART_GOODS + good); }

void art_person(uint8_t x, uint8_t y, uint8_t spec) { art(x, y, portrait(spec)); }

/* what a construction item is called: 42-48 are unit types 11-17, artillery to frigate */
const char *item_name(uint8_t item)
{
    return item < UNIT_ITEM ? build_name[item] : item < NITEMS ? unit_name[item - UNIT_ITEM + 11] : nothing_name;
}

/* a ship in the view cell at the right edge of its row (y is about pixel line 128), and what is in its holds from pixel (x, y) on, `step` apart */
void draw_ship(uint8_t ship, uint8_t x, uint8_t y, uint8_t step)
{
    uint8_t i;

    if (ship == 255)
        return;
    plat_sprite(15, 8, PIC_UNIT(utype[ship]));
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == ship) {
            art_good(x, y, hold_good[i]);
            x += step;
        }
}

/* a colony's name: the scenario's, or "New colony n" for one the player founded */
uint8_t put_colony_name(char *line, uint8_t pos, uint8_t k)
{
    const char *p;

    if (k < nc0) {
        p = colony_names + k * 24;
        while (*p && pos < 32)
            line[pos++] = *p++;
        return pos;
    }
    pos = put_str(line, pos, new_colony_name);
    return put_num(line, pos, k - nc0 + 1);
}

void show_land(uint8_t k)                 /* for the colony screen, which is in another bank */
{
    plat_code(2);
    draw_land(k);
    plat_code(5);
}

static void show_colony(void)                    /* the open colony, whose record is loaded */
{
    colony_facts(csel);
    plat_code(5);
    draw_colony(open_col);
    plat_code(0);
}

/* an order on the colony screen: Space the next colonist, a direction sends him to that square (again: the next crop), T the next indoor job, B the next thing to build; S the next ship in port, G the next good,
   L loads it, U unloads a hold */
static uint8_t colony_key(uint16_t keys)
{
    uint8_t d;
    uint16_t n;

    if (keys & KEY_SELECT) {
        if (++csel >= rec[R_POP])
            csel = 0;
    } else if (keys & KEY_ENDTURN)
        order_indoors(csel);
    else if (keys & KEY_BUILD)
        order_build();
    else if (keys & KEY_SHIPS)
        next_ship(cx[open_col], cy[open_col]);
    else if (keys & KEY_GOOD)
        cur_good = (cur_good + 1) & 15;
    else if (keys & KEY_LOAD) {                         /* up to 100 tons aboard the chosen ship */
        if (cur_ship == 255)
            return 0;
        n = hold_room(cur_ship, cur_good);
        if (n > 100)
            n = 100;
        if (n > stock(cur_good))
            n = stock(cur_good);
        stow(cur_ship, cur_good, n);
        add_stock(cur_good, -(int16_t)n);
    } else if (keys & KEY_UNLOAD) {
        n = cur_ship == 255 ? 0 : take_hold(cur_ship, 0, &d);
        if (n)
            add_stock(d, n);
        else if (has_building(B_CUSTOM_HOUSE))          /* nothing to unload: does the custom house sell the good? */
            put16(R_CUSTOM, get16(R_CUSTOM) ^ (uint16_t)1 << cur_good);
    } else {
        for (d = 0; d < 8; d++)
            if (keys & (1 << d)) {
                order_field(csel, d, 0);
                return 1;
            }
        return 0;
    }
    return 1;
}

/* move the map cursor one square in direction d, keeping it on the map and in view (the view scrolls when it gets within a square of the edge) */
static void move_cursor(uint8_t d)
{
    uint8_t x = curx + DX[d], y = cury + DY[d];

    if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2)
        return;
    curx = x;
    cury = y;
    if (curx < vx + 1 && vx > 0)
        vx--;
    if (curx + 2 > vx + VIEW_W && vx < MAP_W - VIEW_W)
        vx++;
    if (cury < vy + 1 && vy > 0)
        vy--;
    if (cury + 2 > vy + VIEW_H && vy < MAP_H - VIEW_H)
        vy++;
}

static void draw_all(void)                       /* the map and the status line */
{
    IN_CODE_C(draw_view());
    IN_CODE_C(draw_where());
    IN_CODE_B(draw_status());
}

/* the map, or the question that has come up (the King's is on the status line) */
static void draw_map(void)
{
    if (scoring || (turn > last_turn && !rebellion))
        IN_CODE_G(draw_score());
    else if (turn > last_turn)
        IN_CODE_G(draw_end());
    else if (choosing && !tax_rise && turn <= last_turn)
        IN_CODE_C(draw_congress());
    else if (declaring)
        IN_CODE_G(draw_declare());
    else if (plea)
        IN_CODE_H(draw_plea());
    else if (visit)
        IN_CODE_C(draw_village());
    else if (fight)
        IN_CODE_C(draw_fight());
    else if (talk)
        IN_CODE_I(draw_talk());
    else if (envoy)
        IN_CODE_H(draw_envoy());
    else if (claim)
        IN_CODE_F(draw_claim());
    else if (barter)
        IN_CODE_G(draw_barter());
    else if (rumor)
        IN_CODE_G(draw_rumor());
    else if (orders)
        IN_CODE_J(draw_orders());
    else
        draw_all();
}

static void show_town(uint8_t k)
{
    open_col = k;
    csel = 0;
    cur_ship = 255;
    next_ship(cx[k], cy[k]);
    load_colony(k);
    show_colony();
}

/* act on the keys that have just gone down */
static void act(uint16_t keys)
{
    uint8_t d, k;

    if (turn > last_turn || scoring) {              /* the game is over, or the player looks at the score */
        if (keys & (KEY_BUILD | KEY_OPEN) && (rebellion || scoring)) {
            scoring = !scoring;
            draw_map();
        }
        return;
    }
    if (tax_rise) {                                 /* the King waits for an answer */
        if (keys & KEY_BUILD)
            IN_CODE_B(hold_party());
        else if (!(keys & KEY_OPEN))
            return;
        tax_rise = 0;
        draw_map();
        return;
    }
    if (choosing) {                                 /* who shall join the Congress, or emigrate? */
        IN_CODE_C(d = congress_key(keys));
        if (d != 255) {
            IN_CODE_B(emigrate(d));
            if (fountain && --fountain) {               /* the Fountain of Youth: the next, while there is room */
                if (free_slot() < MAXU)
                    choosing = CHOOSE_EMIGRANT;
                else
                    fountain = 0;
            }
        }
        draw_map();
        return;
    }
    if (declaring) {
        IN_CODE_G(d = declare_key(keys));
        if (d) {
            IN_CODE_D(grudges());
            end_turn();
        }
        draw_map();
        return;
    }
    if (plea) {                                     /* the natives ask for something, or a missionary speaks to them */
        IN_CODE_H(d = plea_key(keys));
        if (d)
            IN_CODE_D(found_mission());
        else if (p_delta)
            IN_CODE_D(temper());
        if (!plea && !visit && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return;
    }
    if (visit) {
        IN_CODE_D(native_key(keys));
        if (!visit)
            select_next();
        draw_map();
        return;
    }
    if (fight) {
        IN_CODE_E(fight_key(keys));
        if (fight == TRIBUTE) {
            fight = 0;
            IN_CODE_D(demand_of(f_unit, f_x, f_y));
        } else if (!fight && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return;
    }
    if (talk) {
        IN_CODE_I(talk_key(keys));
        if (p_delta)
            IN_CODE_D(temper());
        if (sel != 255 && ux[sel] >= OFF_MAP)           /* (withdrawn to Europe) */
            select_next();
        if (!talk && envoy && pact_of(PLAYER, cnation[e_town]) != PEACE) {      /* (it was a mayor's word) */
            envoy = 0;
            select_next();
        }
        draw_map();
        return;
    }
    if (envoy) {                                    /* a scout at a foreign town, or the Foreign Affairs report */
        IN_CODE_H(d = envoy_key(keys));
        if (d == GO_MEET) {
            IN_CODE_I(parley(cnation[e_town]));
            IN_CODE_H(received());
        } else if (d == GO_LOOK) {
            select_next();
            show_town(e_town);
            return;
        } else if (d == GO_FIGHT) {
            IN_CODE_E(d = can_attack(e_unit, e_dir));
            if (d)
                IN_CODE_E(ask_fight(e_unit, e_dir));
        }
        if (!envoy && !fight && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return;
    }
    if (barter || rumor) {                          /* in a foreign town, or a lost city */
        if (barter)
            IN_CODE_G(barter_key(keys));
        else
            IN_CODE_G(rumor_key(keys));
        if (!barter && !rumor && !umoves[sel])
            select_next();
        draw_map();
        return;
    }
    if (claim) {                                    /* the natives and their land */
        IN_CODE_F(claim_key(keys));
        if (!claim && open_col != 255) {
            load_colony(open_col);
            if (c_say != C_LEAVE) {
                order_field(csel, c_dir, 1);
                save_colony();
            }
            show_colony();
            return;
        }
        if (!claim)
            select_next();
        draw_map();
        return;
    }
    if (disk) {
        IN_CODE_F(disk_key(keys));
        if (disk)
            IN_CODE_F(draw_disk());
        else
            draw_all();
        return;
    }
    if (in_congress) {
        if (keys & KEY_BUILD) {
            in_congress = 0;
            scoring = 1;
            draw_map();
            return;
        }
        if (keys & KEY_GOOD && !rebellion) {            /* G: Foreign Affairs */
            in_congress = 0;
            envoy = REPORT;
            draw_map();
            return;
        }
        if (keys & KEY_ENDTURN) {                       /* T: independence */
            IN_CODE_G(d = ready());
            if (d) {
                in_congress = 0;
                IN_CODE_G(ask_liberty());
                draw_map();
                return;
            }
        }
        if (keys & (KEY_OPEN | KEY_LOAD | KEY_SHIPS)) {
            in_congress = 0;
            if (keys & KEY_SHIPS) {                     /* S: save and load */
                IN_CODE_F(open_disk());
                IN_CODE_F(draw_disk());
            } else
                draw_all();
        }
        return;
    }
    if (open_col != 255) {                          /* a colony screen is open: Enter closes it, the rest are orders */
        sure = 0;
        if (keys & KEY_OPEN) {
            open_col = 255;
            draw_all();
        } else if (cnation[open_col] == PLAYER && colony_key(keys)) {
            save_colony();
            if (claim)
                IN_CODE_F(draw_claim());
            else
                show_colony();
        }
        return;
    }
    if (orders) {
        IN_CODE_J(orders_key(keys));
        if (!orders && sel != 255 && uflag[sel] & PASSED)
            select_next();
        draw_map();
        return;
    }
    if (aim != 255) {                               /* choosing a place to go to, with the cursor */
        if (keys & KEY_BUILD) {
            IN_CODE_J(aim_here());
            select_next();
        } else if (keys & KEY_OPEN) {
            sel = aim;
            aim = 255;
        }
        for (d = 0; d < 8; d++)
            if (keys & (1 << d)) {
                move_cursor(d);
                break;
            }
        draw_map();
        return;
    }
    if (in_europe) {
        IN_CODE_B(europe_key(keys));
        if (!in_europe)
            draw_all();
        return;
    }
    news = 0;
    if (keys & KEY_SHIPS) {
        if (!rebellion)
            IN_CODE_B(open_europe());
        else
            draw_all();
        return;
    }
    if (keys & KEY_LOAD) {                          /* L: liberty */
        in_congress = 1;
        if (rebellion)
            IN_CODE_G(draw_war());
        else {
            IN_CODE_C(draw_congress());
            IN_CODE_G(draw_cause());
        }
        IN_CODE_F(disk_hint());
        return;
    }
    if (keys & KEY_BUILD) {
        if (sel != 255 && can_found(sel)) {
            found_colony(sel);
            select_next();
        } else if (sel != 255 && can_join(sel)) {
            join_colony(colony_at(ux[sel], uy[sel]), utype[sel], uspec[sel]);
            add_stock(G_TOOLS, -20 * (int16_t)(uwork[sel] >> 4));       /* (what a pioneer has used) */
            save_colony();
            remove_unit(sel);
            select_next();
        } else if (sel != 255 && can_sail(sel)) {
            IN_CODE_B(sail_to_europe(sel));
            select_next();
        } else {                                    /* a pioneer: a road */
            IN_CODE_F(k = order_work(sel, ROADWORK));
            if (k && !claim)
                select_next();
        }
    } else if (keys & KEY_SELECT)
        select_next();
    else if (keys & KEY_UNLOAD) {                   /* U: dig in */
        IN_CODE_E(dig_in());
        if (sel != 255 && uflag[sel] & FORT)
            select_next();
    } else if (keys & KEY_GOOD) {                   /* G: a pioneer's ground, or gear */
        IN_CODE_F(k = order_work(sel, PLOWING));
        if (!k)
            IN_CODE_E(gear());
        else if (!claim)
            select_next();
    }
    else if (keys & KEY_ENDTURN)
        end_turn();
    else if (keys & KEY_OPEN) {
        if (sel != 255) {                           /* with a unit selected, Enter lets go of it and returns to the map cursor */
            curx = ux[sel];
            cury = uy[sel];
            sel = 255;
        } else {
            k = colony_at(curx, cury);
            if (k != 255 && cnation[k] == PLAYER) {     /* (a foreign one opens only to a scout: envoy.c) */
                show_town(k);
                return;
            }
        }
    } else {
        for (d = 0; d < 8; d++)
            if (keys & (1 << d))
                break;
        if (d == 8)
            return;
        if (sel != 255) {
            IN_CODE_H(k = at_gates(sel, d));
            if (k) {
                draw_map();
                return;
            }
            IN_CODE_E(k = can_attack(sel, d));
            if (k) {
                IN_CODE_E(ask_fight(sel, d));
                draw_map();
                return;
            }
            for (k = 0; k < nv; k++)
                if (umoves[sel] && wx[k] == (uint8_t)(ux[sel] + DX[d]) && wy[k] == (uint8_t)(uy[sel] + DY[d])) {
                    IN_CODE_D(enter_village(sel, k));
                    draw_map();
                    return;
                }
            IN_CODE_G(k = enter_market(sel, d));
            if (k) {
                draw_map();
                return;
            }
            if (try_move(sel, d)) {
                if (ux[sel] <= vx || ux[sel] >= vx + VIEW_W - 1 || uy[sel] <= vy || uy[sel] >= vy + VIEW_H - 1)
                    center_on(ux[sel], uy[sel]);
                if (is_ship(utype[sel]) && under_fire(sel, 0)) {
                    select_next();
                    draw_map();
                    return;
                }
                IN_CODE_E(k = treasure_home(sel));
                IN_CODE_G(explore(sel));
                if (!k && !rumor && umoves[sel] == 0)
                    select_next();
            } else if (is_ship(utype[sel]))             /* against the shore: whoever sleeps aboard wakes */
                for (k = 0; k < nu; k++)
                    if (uboard[k] == sel + 1)
                        uflag[k] &= ~SENTRY;
        } else
            move_cursor(d);
    }
    draw_map();
}

static uint8_t busy(void)                               /* is there a question or a screen? */
{
    return turn > last_turn || (scoring | tax_rise | choosing | declaring | plea | visit | fight | talk | envoy | claim | barter | rumor | disk | in_congress | in_europe | orders) || open_col != 255;
}

void game_key(uint16_t keys)
{
    uint8_t d;

    act(keys);
    if (at_order != 255 && !busy()) {
        IN_CODE_J(d = carry_on());
        if (d) {
            if (!busy() && (sel == 255 || !umoves[sel] || uflag[sel] & PASSED))
                select_next();
            draw_map();
        }
    }
    IN_CODE_C(look());
}

uint8_t more_keys;

void more_key(uint8_t keys)                             /* on the colony screen: O sends the chosen colonist out of the town, P twice makes him forget his trade */
{
    if (keys & KEY_OUT && aim == 255 && !busy()) {      /* on the map: orders */
        IN_CODE_J(open_orders());
        draw_map();
        return;
    }
    if (open_col == 255 || claim || cnation[open_col] != PLAYER || turn > last_turn)
        return;
    if (keys & KEY_OUT) {
        sure = 0;
        if (rec[R_POP] > (has_building(0) ? 3 : 1) && new_unit(0, cx[open_col], cy[open_col], rec[R_FOLK + 1 + 2 * csel])) {
            remove_colonist(csel);
            if (csel >= rec[R_POP])
                csel = 0;
        }
    } else if (sure) {
        clear_trade(csel);
        sure = 0;
    } else
        sure = rec[R_FOLK + 1 + 2 * csel] < 25 && rec[R_FOLK + 1 + 2 * csel] != 19;
    save_colony();
    show_colony();
    IN_CODE_C(look());
}

void main(void)
{
    uint16_t keys, last = 0;
    uint8_t last_more = 0;

    plat_init();
    IN_CODE_C(congress_start());
    IN_CODE_B(start_game());
    IN_CODE_D(natives_start());
    draw_all();
    for (;;) {
        plat_frame();
        keys = plat_keys();
        if (keys != last && keys)                   /* act once when a key goes down */
            game_key(keys);
        last = keys;
        if (more_keys != last_more && more_keys)
            more_key(more_keys);
        last_more = more_keys;
    }
}
