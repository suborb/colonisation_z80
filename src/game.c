/* Colonisation prototype: a scrollable view of the New World: terrain with its forests, hills, mountains and rivers, and what stands on it
   (colonies, native villages, units).  Platform independent: see plat.h.  The pictures are the atlas of tools/terrain.py, whose numbers
   atlas.h (made by tools/mkdata.py) gives. */
#include "plat.h"
#pragma constseg BANK_5
#include "atlas.h"
#include "rules.h"

#define MAP_W 58
#define MAP_H 72

/* the palette entry of the first power's flag colour (tools/mknext.py: England, France, Spain, Netherlands in four entries) */
#define FLAG_COLOUR_0 32

/* the terrain layer of a save (tools/mkdata.py): low 5 bits the terrain, the high 3 bits a feature */
extern const uint8_t terrain_map[MAP_W * MAP_H];
/* the prime resource of each square, a nibble a square (the even square in the low nibble): 0 none, else resource n is picture PIC_RESOURCE + n - 1 */
extern const uint8_t resource_map[MAP_W * MAP_H / 2];
/* the starting state (tools/mkdata.py make_scenario): nc, nv, nu, then nc colonies (x, y, nation, population), nv villages (x, y, picture, flag), nu units (x, y, type, nation) */
extern const uint8_t scenario[];
extern const uint8_t ocean_bits[];       /* a bit a square: where a ship may sail (tools/movement.py) */
extern const uint8_t road_bits[];        /* a bit a square: a road */
extern const char colony_names[];        /* 24 bytes each, for the scenario's colonies (tools/mkdata.py names.bin) */

#define MAXU 160
#define MAXC 64
#define MAXV 64
#define NATIVE 4                         /* a unit's nation when it is not one of the four powers */

static uint8_t nu, nc, nv;
static uint8_t nc0;                      /* how many colonies the scenario started with (the later ones are named by number) */
static uint8_t ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU];
static uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC];
static int16_t cfood[MAXC];              /* a colony's food store */
static uint8_t wx[MAXV], wy[MAXV], wpic[MAXV], wflag[MAXV];       /* the native villages */

static void load_scenario(void)
{
    const uint8_t *p = scenario;
    uint8_t i;

    nc = p[0]; nv = p[1]; nu = p[2];
    nc0 = nc;
    p += 3;
    for (i = 0; i < nc; i++) { cx[i] = p[0]; cy[i] = p[1]; cnation[i] = p[2]; cpop[i] = p[3]; p += 4; }
    for (i = 0; i < nv; i++) { wx[i] = p[0]; wy[i] = p[1]; wpic[i] = p[2]; wflag[i] = p[3]; p += 4; }
    for (i = 0; i < nu; i++) { ux[i] = p[0]; uy[i] = p[1]; utype[i] = p[2]; unation[i] = p[3]; p += 4; }
}

/* ---- the game: state ---- */
#define PLAYER 0                         /* England */
#define DEAD 7                           /* the nation of a unit that no longer exists: it keeps its slot, off the map */
#define MAX_TURNS 60                     /* the game ends after this many turns: the score is England's total population */
#define GROWTH_FOOD 40                   /* GAME BALANCE (tools/game_ref.py): food a colony stores to gain a colonist */
#define FOOD_BONUS 2                     /* GAME BALANCE: extra food per working colonist, standing in for plowing, prime resources and experts */
#define MAX_COLONISTS 32
static uint8_t turn = 1;
static uint8_t sel = 255;                /* the selected unit, or 255 */
static uint8_t curx = 28, cury = 13;     /* the map cursor, used when no unit is selected (starts at the middle of the first view) */
static uint8_t open_col = 255;           /* the colony whose screen is open, or 255 */
static uint8_t umoves[MAXU];             /* movement points left, in thirds of a point */
static uint8_t uboard[MAXU];             /* 0, or 1 + the ship a land unit is aboard */
static uint8_t uhx[MAXU], uhy[MAXU];      /* where a unit started: the computer's land units wander near it */
static uint16_t rng = 0xACE1;            /* 16 bit xorshift (7, 9, 8): the same generator in tools/game_ref.py, so a game can be replayed */

static uint8_t is_ship(uint8_t t) { return t >= 13 && t <= 18; }

static uint8_t rnd(void)
{
    rng ^= rng << 7;
    rng ^= rng >> 9;
    rng ^= rng << 8;
    return rng >> 8;
}
static uint8_t bit(const uint8_t *map, uint16_t at) { return (map[at >> 3] >> (at & 7)) & 1; }

/* terrain (low 5 bits) -> base tile: 0-7 the land types, 8-15 the forested ones (the land type under the trees), 24 arctic, 25 ocean, 26 sea lane */
static const uint8_t base_tile[32] = {
    0, 1, 2, 3, 4, 5, 6, 7,
    0, 1, 2, 3, 4, 5, 6, 7,
    2, 2, 2, 2, 2, 2, 2, 2,
    9, 10, 11, 10, 10, 10, 10, 10,
};

/* what a neighbour must be to join the square being drawn */
#define JOIN_FOREST   0
#define JOIN_MOUNTAIN 1
#define JOIN_HILLS    2
#define JOIN_RIVER    3

/* feature (the terrain byte's top 3 bits) */
#define F_HILLS    1
#define F_MINOR    2
#define F_HILLS_RIVER 3
#define F_MOUNTAIN 5
#define F_MAJOR    6

static uint8_t joins(uint8_t kind, uint8_t v)
{
    uint8_t f = v >> 5, k = v & 31;

    switch (kind) {
    case JOIN_FOREST:   return k >= 8 && k <= 15;
    case JOIN_MOUNTAIN: return f == F_MOUNTAIN;
    case JOIN_HILLS:    return f == F_HILLS || f == F_HILLS_RIVER || f == F_MOUNTAIN;
    default:            return f == F_MINOR || f == F_MAJOR || f == F_HILLS_RIVER || k == 25 || k == 26;   /* rivers join rivers and water */
    }
}

/* which neighbours of map square (x, y) at terrain_map[at] join it: E 1, W 2, S 4, N 8 (squares off the map do not) */
static uint8_t join_mask(uint8_t x, uint8_t y, uint16_t at, uint8_t kind)
{
    uint8_t m = 0;

    if (x + 1 < MAP_W && joins(kind, terrain_map[at + 1]))
        m |= 1;
    if (x > 0 && joins(kind, terrain_map[at - 1]))
        m |= 2;
    if (y + 1 < MAP_H && joins(kind, terrain_map[at + MAP_W]))
        m |= 4;
    if (y > 0 && joins(kind, terrain_map[at - MAP_W]))
        m |= 8;
    return m;
}

/* The coast (tools/terrain.py coast_pieces): a land square lets the sea into the quadrants (TL TR BL BR) that face it, and a sea square next to a
   land corner gets a land corner piece.  Pieces are numbered 0-27; each side has four variants, chosen by position. */
static const uint8_t coast_east[4]  = { 0, 8, 15, 23 };
static const uint8_t coast_south[4] = { 1, 9, 12, 20 };
static const uint8_t coast_west[4]  = { 2, 10, 13, 21 };
static const uint8_t coast_north[4] = { 3, 11, 14, 22 };
static const uint8_t coast_outer[4] = { 4, 5, 7, 6 };       /* a sea square, land at the quadrant's corner */
static const uint8_t coast_inner[4] = { 18, 19, 17, 16 };   /* a land square, water on both sides of the quadrant */
static const uint8_t coast_diag[4]  = { 26, 27, 25, 24 };   /* a land square, water only at the quadrant's corner */

static uint8_t is_water(uint16_t at)
{
    uint8_t k = terrain_map[at] & 31;

    return k == 25 || k == 26;
}

static void draw_coast(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint16_t at, uint8_t sea)
{
    uint8_t n = 0, s = 0, w = 0, e = 0, nw = 0, ne = 0, sw = 0, se = 0;
    uint8_t q, vert, horiz, diag, variant, piece;

    if (y > 0) {
        n = is_water(at - MAP_W);
        if (x > 0)
            nw = is_water(at - MAP_W - 1);
        if (x + 1 < MAP_W)
            ne = is_water(at - MAP_W + 1);
    }
    if (y + 1 < MAP_H) {
        s = is_water(at + MAP_W);
        if (x > 0)
            sw = is_water(at + MAP_W - 1);
        if (x + 1 < MAP_W)
            se = is_water(at + MAP_W + 1);
    }
    if (x > 0)
        w = is_water(at - 1);
    if (x + 1 < MAP_W)
        e = is_water(at + 1);
    if (!(n | s | w | e | nw | ne | sw | se))
        return;
    for (q = 0; q < 4; q++) {
        vert = q < 2 ? n : s;
        horiz = (q & 1) ? e : w;
        diag = q == 0 ? nw : q == 1 ? ne : q == 2 ? sw : se;
        variant = (x * 7 + y * 13 + q) & 3;
        if (sea) {
            if (!(vert && horiz && !diag))
                continue;
            piece = coast_outer[q];
        } else if (vert && horiz)
            piece = coast_inner[q];
        else if (horiz)
            piece = (q & 1) ? coast_east[variant] : coast_west[variant];
        else if (vert)
            piece = q < 2 ? coast_north[variant] : coast_south[variant];
        else if (diag)
            piece = coast_diag[q];
        else
            continue;
        plat_quad(tx, ty, piece | (q << 5));
    }
}

static uint8_t vx = 20, vy = 8;          /* the map square at the view's top left */

/* What is drawn on each square of the view: (picture + 1) | flag << 5, or 0 (picture numbers: tools/mkdata.py; flag 0 none, else 1 + the nation, 5-7 a tribe's).
   Several things on one square: the highest priority is drawn (colony 4, ship 3, village 2, any other unit 1; the first at a priority wins). */
#define PIC_COLONY_ID 0
#define PIC_UNIT_ID   5
static uint8_t vis_over[VIEW_W * VIEW_H], vis_pri[VIEW_W * VIEW_H];

static void put(uint8_t x, uint8_t y, uint8_t pri, uint8_t val)
{
    uint8_t k;

    if (x < vx || y < vy || x - vx >= VIEW_W || y - vy >= VIEW_H)
        return;
    k = (y - vy) * VIEW_W + (x - vx);
    if (vis_pri[k] < pri) {
        vis_pri[k] = pri;
        vis_over[k] = val;
    }
}

static void build_overlay(void)
{
    uint8_t i, t;

    for (i = 0; i < VIEW_W * VIEW_H; i++)
        vis_pri[i] = vis_over[i] = 0;
    for (i = 0; i < nc; i++)
        put(cx[i], cy[i], 4, (PIC_COLONY_ID + 1) | ((cnation[i] + 1) << 5));
    for (i = 0; i < nv; i++)
        put(wx[i], wy[i], 2, (wpic[i] + 1) | (wflag[i] << 5));
    for (i = 0; i < nu; i++) {
        t = utype[i];
        put(ux[i], uy[i], t >= 13 && t <= 18 ? 3 : 1, (PIC_UNIT_ID + t + 1) | (unation[i] < 4 ? (unation[i] + 1) << 5 : 0));
    }
}

/* draw view cell (tx, ty), which is map square (x, y) */
static void draw_square(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint16_t at, uint8_t over)
{
    uint8_t v = terrain_map[at], f = v >> 5, k = v & 31, m, res;

    plat_tile(tx, ty, base_tile[k]);
    if (f == F_MOUNTAIN)
        plat_sprite(tx, ty, PIC_MOUNTAIN + join_mask(x, y, at, JOIN_MOUNTAIN));
    else if (f == F_HILLS || f == F_HILLS_RIVER)
        plat_sprite(tx, ty, PIC_HILLS + join_mask(x, y, at, JOIN_HILLS));
    else if (k >= 8 && k <= 15) {
        m = join_mask(x, y, at, JOIN_FOREST);
        /* a forest all round has eight lighter pictures, by position (tools/terrain.py forest_interior) */
        plat_sprite(tx, ty, m == 15 ? PIC_FOREST_INTERIOR + ((x * 3 + y * 5 + x * y) & 7) : PIC_FOREST + m);
    }
    if (f == F_MINOR || f == F_MAJOR || f == F_HILLS_RIVER) {
        m = join_mask(x, y, at, JOIN_RIVER);
        if (m)
            plat_sprite(tx, ty, (f == F_MAJOR ? PIC_RIVER_MAJOR : PIC_RIVER_MINOR) + m);
    }
    draw_coast(tx, ty, x, y, at, k == 25 || k == 26);
    res = resource_map[at >> 1];
    if (at & 1)
        res >>= 4;
    res &= 15;
    if (res)
        plat_sprite(tx, ty, PIC_RESOURCE + res - 1);
    if (over) {
        plat_sprite(tx, ty, PIC_UNITS + (over & 31) - 1);
        if (over >> 5)
            plat_flag(tx, ty, (over >> 5) + FLAG_COLOUR_0 - 1);
    }
}

static const int8_t DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };      /* N NE E SE S SW W NW */
static const int8_t DY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

static uint8_t is_water_sq(uint8_t v) { v &= 31; return v == 25 || v == 26; }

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

static uint8_t colony_at(uint8_t x, uint8_t y)
{
    uint8_t i;

    for (i = 0; i < nc; i++)
        if (cx[i] == x && cy[i] == y)
            return i;
    return 255;
}

/* is the square closed to a unit of this nation: a colony of another power, a native village (to anyone but the natives), a unit of another nation? */
static uint8_t blocked_for(uint8_t nation, uint8_t x, uint8_t y)
{
    uint8_t i;

    for (i = 0; i < nc; i++)
        if (cx[i] == x && cy[i] == y && cnation[i] != nation)
            return 1;
    if (nation != NATIVE)
        for (i = 0; i < nv; i++)
            if (wx[i] == x && wy[i] == y)
                return 1;
    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y && unation[i] != nation && unation[i] != DEAD)
            return 1;
    return 0;
}

static uint8_t own_ship_at(uint8_t x, uint8_t y)               /* one of the player's ships (only the player's land units board) */
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y && unation[i] == PLAYER && is_ship(utype[i]))
            return i;
    return 255;
}

static uint8_t coastal(uint8_t x, uint8_t y)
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
static uint8_t try_move(uint8_t i, uint8_t d)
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
    else if ((bit(road_bits, from) && bit(road_bits, at)) || (has_river(terrain_map[from]) && has_river(v)))
        cost = 1;
    else
        cost = terr_cost(v) * 3;
    umoves[i] = umoves[i] > cost ? umoves[i] - cost : 0;
    ux[i] = x;
    uy[i] = y;
    if (ship) {
        for (j = 0; j < nu; j++)                    /* whoever is aboard sails with the ship */
            if (uboard[j] == i + 1) {
                ux[j] = x;
                uy[j] = y;
            }
    } else
        uboard[i] = aboard == 255 ? 0 : aboard + 1;
    return 1;
}

static void init_game(void)
{
    uint8_t i, j;

    for (i = 0; i < nu; i++) {
        umoves[i] = unit_moves[utype[i]] * 3;
        uboard[i] = 0;
        uhx[i] = ux[i];
        uhy[i] = uy[i];
    }
    for (i = 0; i < nu; i++)                        /* a land unit on the sea in the scenario is aboard the ship there */
        if (!is_ship(utype[i]) && is_water_sq(terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]]))
            for (j = 0; j < nu; j++)
                if (is_ship(utype[j]) && ux[j] == ux[i] && uy[j] == uy[i]) {
                    uboard[i] = j + 1;
                    break;
                }
}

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
        if (unation[i] == PLAYER && umoves[i] > 0) {
            sel = i;
            center_on(ux[i], uy[i]);
            curx = ux[i];
            cury = uy[i];
            return;
        }
    }
    sel = 255;
}

/* food one colonist makes on a square: farming or fishing, the better (the game's tables, rules.h) */
static uint8_t square_food(uint8_t v)
{
    uint8_t k = v & 31, f = v >> 5;

    if (k >= 24)
        return k == 24 ? FOOD_ARCTIC : k == 25 ? FOOD_OCEAN : FOOD_LANE;
    if (f == 5)
        return FOOD_MOUNTAINS;
    if (f == 1 || f == 3)
        return FOOD_HILLS;
    return (k & 8) ? food_forest[k & 7] : food_open[k & 7];
}

/* the colonist in unit i founds a colony where he stands: not aboard a ship, not at sea, on mountains or arctic, nor on a colony or village */
static uint8_t can_found(uint8_t i)
{
    uint8_t v;

    if (utype[i] != 0 || unation[i] != PLAYER || uboard[i] || nc >= MAXC)
        return 0;
    v = terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]];
    if (is_water_sq(v) || (v >> 5) == 5 || (v & 31) == 24 || colony_at(ux[i], uy[i]) != 255)
        return 0;
    for (v = 0; v < nv; v++)
        if (wx[v] == ux[i] && wy[v] == uy[i])
            return 0;
    return 1;
}

static void found_colony(uint8_t i)
{
    cx[nc] = ux[i]; cy[nc] = uy[i]; cnation[nc] = PLAYER; cpop[nc] = 1; cfood[nc] = 0;
    nc++;
    ux[i] = uy[i] = 255;                            /* the colonist is now the colony */
    unation[i] = DEAD;
    umoves[i] = 0;
    uboard[i] = 0;
}

/* What a colony's colonists make: each works one of the eight squares round it, the best first, and makes that square's food (+ the balance bonus).  Leaves the squares
   best first in ev_val (food) and ev_idx (direction 0-7), ev_n of them; *made is the total, and the result is the surplus after each colonist eats 2. */
static uint8_t ev_val[8], ev_idx[8], ev_n;

static int16_t colony_eval(uint8_t k, int16_t *made)
{
    uint8_t n = 0, d, a, b, t, ti, nx, ny, pop = cpop[k];
    int16_t m = 0;

    for (d = 0; d < 8; d++) {
        nx = cx[k] + DX[d];
        ny = cy[k] + DY[d];
        if (nx < MAP_W && ny < MAP_H) {
            ev_val[n] = square_food(terrain_map[(uint16_t)ny * MAP_W + nx]);
            ev_idx[n++] = d;
        }
    }
    for (a = 1; a < n; a++) {                        /* sort best first */
        t = ev_val[a];
        ti = ev_idx[a];
        for (b = a; b > 0 && ev_val[b - 1] < t; b--) {
            ev_val[b] = ev_val[b - 1];
            ev_idx[b] = ev_idx[b - 1];
        }
        ev_val[b] = t;
        ev_idx[b] = ti;
    }
    ev_n = n;
    for (a = 0; a < pop && a < n; a++)
        m += ev_val[a] + FOOD_BONUS;
    *made = m;
    return m - 2 * (int16_t)pop;
}

/* The surplus is stored; a full store brings a colonist (and a new colonist unit to send out), an empty one starves one. */
static void colony_turn(void)
{
    uint8_t k;
    int16_t made;

    for (k = 0; k < nc; k++) {
        if (cnation[k] != PLAYER)
            continue;
        cfood[k] += colony_eval(k, &made);
        if (cfood[k] >= GROWTH_FOOD) {
            cfood[k] -= GROWTH_FOOD;
            if (cpop[k] < MAX_COLONISTS)
                cpop[k]++;
            if (nu < MAXU) {
                ux[nu] = cx[k]; uy[nu] = cy[k]; utype[nu] = 0; unation[nu] = PLAYER;
                umoves[nu] = unit_moves[0] * 3;
                uboard[nu] = 0;
                uhx[nu] = cx[k];
                uhy[nu] = cy[k];
                nu++;
            }
        } else if (cfood[k] < 0) {
            cfood[k] = 0;
            if (cpop[k] > 1)
                cpop[k]--;
        }
    }
}

/* The computer's units: a random walk.  Each unit with movement makes up to 3 tries (a ship 4) at a random direction; land units do not wander further than LEASH_*
   squares (the natives 2, the European powers 4) from where they started; ships sail anywhere on the ocean; units aboard a ship stay there (the ship carries them). */
#define LEASH_NATIVE 2
#define LEASH_EURO 4

static void ai_turn(void)
{
    uint8_t i, n, d, ship, leash, nx, ny, dx, dy;

    for (i = 0; i < nu; i++) {
        if (unation[i] == PLAYER || unation[i] == DEAD || uboard[i])
            continue;
        ship = is_ship(utype[i]);
        leash = unation[i] == NATIVE ? LEASH_NATIVE : LEASH_EURO;
        for (n = 0; n < (ship ? 4 : 3) && umoves[i]; n++) {
            d = rnd() & 7;
            if (!ship) {
                nx = ux[i] + DX[d];
                ny = uy[i] + DY[d];
                dx = nx > uhx[i] ? nx - uhx[i] : uhx[i] - nx;
                dy = ny > uhy[i] ? ny - uhy[i] : uhy[i] - ny;
                if (dx > leash || dy > leash)
                    continue;
            }
            try_move(i, d);
        }
    }
}

static void end_turn(void)
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        umoves[i] = unation[i] == DEAD ? 0 : unit_moves[utype[i]] * 3;
    colony_turn();
    ai_turn();
    turn++;
    sel = 255;
    select_next();
}

/* ---- the status line: the bottom two rows of characters ---- */
#define INK 8                                       /* palette entries: white, black */
#define PAPER 1

static uint8_t put_str(char *line, uint8_t pos, const char *s)
{
    while (*s && pos < 32)
        line[pos++] = *s++;
    return pos;
}

static uint8_t put_num(char *line, uint8_t pos, uint16_t n)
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

static void show_text(uint8_t col, uint8_t row, const char *text, uint8_t len, uint8_t ink)
{
    uint8_t c;

    for (c = 0; c < len; c++)
        plat_char(col + c, row, text[c], ink, PAPER);
}

static void blank(char *line, uint8_t len)
{
    uint8_t c;

    for (c = 0; c < len; c++)
        line[c] = ' ';
}

static const char *const nation_name[5] = { "England", "France", "Spain", "Netherlands", "Natives" };

/* a colony's name: the scenario's, or "New colony n" for one the player founded */
static uint8_t put_colony_name(char *line, uint8_t pos, uint8_t k)
{
    const char *p;

    if (k < nc0) {
        p = colony_names + k * 24;
        while (*p && pos < 32)
            line[pos++] = *p++;
        return pos;
    }
    pos = put_str(line, pos, "New colony ");
    return put_num(line, pos, k - nc0 + 1);
}

static const char *terrain_name(uint8_t v)
{
    uint8_t k = v & 31, f = v >> 5;

    if (k >= 24)
        return other_name[k - 24];
    if (f == 5)
        return other_name[3];
    if (f == 1 || f == 3)
        return other_name[4];
    return (k & 8) ? forest_name[k & 7] : open_name[k & 7];
}

static void draw_status(void)
{
    char line[32];
    uint8_t c, p, n = 0, i;
    uint16_t pop = 0;

    for (c = 0; c < nc; c++)
        if (cnation[c] == PLAYER) {
            n++;
            pop += cpop[c];
        }
    blank(line, 32);
    if (turn > MAX_TURNS) {
        p = put_str(line, 0, "Game over  population ");
        put_num(line, p, pop);
    } else {
        p = put_str(line, 0, "Turn ");
        p = put_num(line, p, turn);
        p = put_str(line, p, "  Colonies ");
        p = put_num(line, p, n);
        p = put_str(line, p, "  Pop ");
        put_num(line, p, pop);
    }
    show_text(0, 22, line, 32, INK);
    blank(line, 32);
    if (sel != 255) {
        p = put_str(line, 0, unit_name[utype[sel]]);
        p = put_str(line, p + 1, "moves ");
        p = put_num(line, p, (umoves[sel] + 2) / 3);
        if (uboard[sel])
            p = put_str(line, p + 1, "aboard");
        if (can_found(sel))
            put_str(line, p + 1, "B: colony");
    } else if (turn <= MAX_TURNS) {                     /* nothing selected: say what is under the cursor */
        c = colony_at(curx, cury);
        if (c != 255) {
            p = put_colony_name(line, 0, c);
            p = put_str(line, p, " (");
            p = put_str(line, p, nation_name[cnation[c]]);
            p = put_str(line, p, ") pop ");
            p = put_num(line, p, cpop[c]);
            put_str(line, p + 1, "Enter");
        } else {
            for (i = 0; i < nv && !(wx[i] == curx && wy[i] == cury); i++)
                ;
            if (i < nv)
                put_str(line, 0, "Native village");
            else {
                for (i = 0; i < nu && !(ux[i] == curx && uy[i] == cury && unation[i] != DEAD); i++)
                    ;
                if (i < nu) {
                    p = put_str(line, 0, unit_name[utype[i]]);
                    p = put_str(line, p, " (");
                    p = put_str(line, p, nation_name[unation[i]]);
                    put_str(line, p, ")");
                } else
                    put_str(line, 0, terrain_name(terrain_map[(uint16_t)cury * MAP_W + curx]));
            }
        }
    }
    show_text(0, 23, line, 32, INK);
}

static void draw_view(void)
{
    uint8_t tx, ty;
    uint16_t at = (uint16_t)vy * MAP_W + vx;

    build_overlay();
    for (ty = 0; ty < VIEW_H; ty++) {
        for (tx = 0; tx < VIEW_W; tx++)
            draw_square(tx, ty, vx + tx, vy + ty, at + tx, vis_over[ty * VIEW_W + tx]);
        at += MAP_W;
    }
    if (sel != 255) {
        if (ux[sel] >= vx && ux[sel] - vx < VIEW_W && uy[sel] >= vy && uy[sel] - vy < VIEW_H)
            plat_cursor(ux[sel] - vx, uy[sel] - vy, 4);        /* the selected unit: a gold frame */
    } else if (curx >= vx && curx - vx < VIEW_W && cury >= vy && cury - vy < VIEW_H)
        plat_cursor(curx - vx, cury - vy, INK);                /* the map cursor: a white frame */
    draw_status();
}

static void draw_colony(uint8_t k);                  /* the colony screen, in the code bank at the end of this file */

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

void main(void)
{
    uint16_t keys, last = 0;
    uint8_t d, k;

    plat_init();
    load_scenario();
    init_game();
    draw_view();
    for (;;) {
        plat_frame();
        keys = plat_keys();
        if (keys == last || !keys) {
            last = keys;
            continue;
        }
        last = keys;                                /* act once when a key goes down */
        if (turn > MAX_TURNS)
            continue;                               /* the game is over */
        if (open_col != 255) {                      /* a colony screen is open: Enter or Space closes it */
            if (keys & (KEY_OPEN | KEY_SELECT)) {
                open_col = 255;
                draw_view();
            }
            continue;
        }
        if (keys & KEY_BUILD) {
            if (sel != 255 && can_found(sel)) {
                found_colony(sel);
                select_next();
            }
        } else if (keys & KEY_SELECT)
            select_next();
        else if (keys & KEY_ENDTURN)
            end_turn();
        else if (keys & KEY_OPEN) {
            if (sel != 255) {                       /* with a unit selected, Enter lets go of it and returns to the map cursor */
                curx = ux[sel];
                cury = uy[sel];
                sel = 255;
            } else {
                k = colony_at(curx, cury);
                if (k != 255) {
                    open_col = k;
                    draw_colony(k);
                    continue;
                }
            }
        } else {
            for (d = 0; d < 8; d++)
                if (keys & (1 << d))
                    break;
            if (d == 8)
                continue;
            if (sel != 255) {
                if (try_move(sel, d)) {
                    if (ux[sel] <= vx || ux[sel] >= vx + VIEW_W - 1 || uy[sel] <= vy || uy[sel] >= vy + VIEW_H - 1)
                        center_on(ux[sel], uy[sel]);
                    if (umoves[sel] == 0)
                        select_next();
                }
            } else
                move_cursor(d);
        }
        draw_view();
    }
}

/* ---- the colony screen.  Its code and its art tables are in the code bank (bank 25, page 50, assembled at $C000 and mapped into slot 6 for good: the main window is
   full); the pictures are the Amiga game's (Building.ss, Icons.ss) in the art banks (tools/mkdata.py art.h) ---- */
#pragma codeseg BANK_25
#pragma constseg BANK_25
#include "art.h"

#define BG_HEAD 30                                  /* the Amiga colony screen's light blue and field green */
#define BG_FIELD 7
#define BLACK 1
#define WHITE 2
#define GOLD 4
#define NSPEC 28                                    /* specialties 0-27; 28 is none, drawn as the ordinary colonist (portrait 19) */
#define DETAIL_POP 108
#define DETAIL_FOLK 44

/* The buildings come in chains, each upgrade replacing the one before: first building, tiers, x, the row's baseline (both in the building area, which starts at pixel 64, 16;
   a building stands on its baseline) and the job whose workers stand in front of it (255 none).  Four rows: the big buildings, the forts, the shops, the houses.  The places
   are this port's own: the Amiga's are in its program. */
static const uint8_t chain[] = {
     9, 1,   0,  48,  17,       /* Town Hall (Statesman) */
    37, 2,  56,  48,  16,       /* Church, Cathedral (Preacher) */
     6, 3, 117,  48, 255,       /* Docks, Drydock, Shipyard */
     0, 3,   0,  72, 255,       /* Stockade, Fort, Fortress */
     3, 3,  78,  72,  15,       /* Armory, Magazine, Arsenal (Gunsmith) */
    15, 2, 128,  72, 255,       /* Warehouse, Expansion */
    12, 3,   0, 100,  18,       /* Schoolhouse, College, University (Teacher) */
    35, 2,  48, 100,  13,       /* Carpenter's Shop, Lumber Mill (Carpenter) */
    17, 1,  96, 100, 255,       /* Stable */
    19, 2, 144, 100, 255,       /* Printing Press, Newspaper */
    18, 1, 168, 100, 255,       /* Custom House */
    21, 3,   0, 127,  11,       /* Weaver's House, Shop, Textile Mill (Weaver) */
    24, 3,  24, 127,  10,       /* Tobacconist's House, Shop, Cigar Factory (Tobacconist) */
    27, 3,  48, 127,   9,       /* Rum Distiller's House, Distillery, Rum Factory (Distiller) */
    32, 3,  72, 127,  12,       /* Fur Trader's House, Trading Post, Fur Factory (Fur Trader) */
    39, 3,  96, 127,  14        /* Blacksmith's House, Shop, Iron Works (Blacksmith) */
};
#define NCHAIN 16
/* every colony has these seven buildings (Town Hall, the five first-level houses and the Carpenter's Shop): a colony the player founds starts with them */
static const uint8_t start_bld[6] = { 0, 0x02, 0x20, 0x09, 0x89, 0 };

static uint8_t cd[ART_DETAIL_SIZE];                 /* the colony's detail record (tools/mkdata.py DETAIL) */

static void show_on(uint8_t col, uint8_t row, const char *text, uint8_t len, uint8_t ink, uint8_t paper)
{
    uint8_t c;

    for (c = 0; c < len; c++)
        plat_char(col + c, row, text[c], ink, paper);
}

/* a line of the left panel: a label at the left and a number (signed if `sign`) ending at the right edge of its eight columns */
static void stat(uint8_t row, const char *label, int16_t n, uint8_t sign)
{
    char line[8], digits[8];
    uint8_t p, k, m = 0;

    blank(line, 8);
    put_str(line, 0, label);
    if (sign)
        digits[m++] = n < 0 ? '-' : '+';
    m = put_num(digits, m, n < 0 ? -n : n);
    for (k = 0; k < m; k++)
        line[8 - m + k] = digits[k];
    show_on(0, row, line, 8, BLACK, BG_HEAD);
}

static void art(uint8_t x, uint8_t y, uint8_t id)
{
    plat_blit(x, y, art_tab + 5 * id);
}

static uint8_t portrait(uint8_t spec)
{
    return ART_PORTRAIT + (spec < NSPEC ? spec : 19);
}

/* A colony the scenario has is read from the save's record; one the player founded has the seven starting buildings, no goods and no building. */
static void load_detail(uint8_t k)
{
    uint8_t i;

    if (k < nc0) {
        plat_peek(ART_DETAIL_PAGE, k * ART_DETAIL_SIZE, cd, ART_DETAIL_SIZE);
        return;
    }
    for (i = 0; i < ART_DETAIL_SIZE; i++)
        cd[i] = 0;
    for (i = 0; i < 6; i++)
        cd[i] = start_bld[i];
    cd[6] = 255;
}

/* The screen is the Amiga's: a light blue frame (the header, the left panel, the warehouse along the bottom) round a green field with the buildings on it, thin black rules
   between them.  Header 0-15, left panel x 0-63, field x 64-255 y 16-143, warehouse y 144-191. */
void draw_colony(uint8_t k)
{
    char line[32];
    uint8_t d, i, j, tx, ty, p, st, hy, pop = cpop[k], saved, w, h, spr;
    const uint8_t *c;
    const char *nm;
    int16_t made, net, left;
    uint16_t n;

    load_detail(k);
    saved = cd[DETAIL_POP];
    plat_fill(0, 0, 0, 192, BG_HEAD);
    plat_fill(64, 16, 192, 128, BG_FIELD);
    art(64, 16, ART_SKY);                                           /* the sky, hills and grass of the Amiga screen's land panels, ending in the field's green */
    plat_fill(0, 15, 0, 1, BLACK);                                  /* the rules: under the header, round the field, over the warehouse */
    plat_fill(63, 16, 1, 128, BLACK);
    plat_fill(0, 143, 0, 1, BLACK);

    blank(line, 32);
    put_colony_name(line, 1, k);
    show_on(0, 0, line, 32, BLACK, BG_HEAD);
    blank(line, 32);
    p = put_str(line, 1, nation_name[cnation[k]]);
    p = put_str(line, p, "  pop ");
    put_num(line, p, pop);
    put_str(line, 20, "Enter: close");
    show_on(0, 1, line, 32, BLACK, BG_HEAD);

    /* the land: the eight squares round the colony, a colonist on each one worked (what he is, from the save: an expert farmer, a fisherman ...) */
    net = colony_eval(k, &made);
    for (d = 0; d < 8; d++)
        draw_square(1 + DX[d], 2 + DY[d], cx[k] + DX[d], cy[k] + DY[d], (uint16_t)(cy[k] + DY[d]) * MAP_W + cx[k] + DX[d], 0);
    draw_square(1, 2, cx[k], cy[k], (uint16_t)cy[k] * MAP_W + cx[k], (PIC_COLONY_ID + 1) | ((cnation[k] + 1) << 5));
    st = 0;
    for (i = 0; i < pop && i < ev_n; i++) {
        while (st < saved && cd[DETAIL_FOLK + 2 * st] >= 9)         /* (jobs 9 and up are in buildings) */
            st++;
        tx = 1 + DX[ev_idx[i]];
        ty = 2 + DY[ev_idx[i]];
        art(tx * 16 + 1, ty * 16, portrait(st < saved ? cd[DETAIL_FOLK + 1 + 2 * st++] : NSPEC));
        plat_cursor(tx, ty, GOLD);
    }

    /* the buildings, the highest of each chain standing on its row's baseline, with the colonists who work in them in front */
    for (i = 0; i < NCHAIN; i++) {
        c = chain + 5 * i;
        spr = 255;
        for (j = 0; j < c[1]; j++)
            if (cd[(c[0] + j) >> 3] & (1 << ((c[0] + j) & 7)))
                spr = c[0] + j;
        if (spr == 255)
            continue;
        if (spr == 16)
            spr = 47;                                               /* (the Stable's and the Warehouse Expansion's pictures are out of order in Building.ss) */
        else if (spr == 17)
            spr = 46;
        w = art_tab[5 * spr + 3];
        h = art_tab[5 * spr + 4];
        ty = 16 + c[3] - h;
        art(64 + c[2], ty, spr);
        if (c[4] == 255)
            continue;
        p = 0;
        for (j = 0; j < saved; j++)
            if (cd[DETAIL_FOLK + 2 * j] == c[4]) {
                art(64 + c[2] + 3 + p * (w > 40 ? 15 : 4), ty + h - 16, portrait(cd[DETAIL_FOLK + 1 + 2 * j]));
                p++;
            }
    }

    /* what the colony makes and what it is building */
    stat(8, "Made", made, 0);
    stat(9, "Eat", 2 * (int16_t)pop, 0);
    stat(10, "Net", net, 1);
    stat(11, "Store", cfood[k], 0);
    blank(line, 8);
    if (cnation[k] != PLAYER)
        put_str(line, 0, "(theirs)");
    else if (net > 0) {
        left = (GROWTH_FOOD - cfood[k] + net - 1) / net;
        p = put_str(line, 0, "Grow ");
        p = put_num(line, p, left);
        put_str(line, p, "t");
    } else
        put_str(line, 0, net < 0 ? "Starving" : "No grow");
    show_on(0, 12, line, 8, BLACK, BG_HEAD);

    blank(line, 8);
    put_str(line, 0, "Making:");
    show_on(0, 14, line, 8, BLACK, BG_HEAD);
    st = cd[6];
    nm = st < 42 ? build_name[st] : st < 49 ? unit_name[st - 31] : "nothing";             /* 42-48 are units 11-17: Artillery to Frigate (OpenCol get_production_class) */
    for (j = 0; nm[j]; j++)
        ;
    p = j > 8 ? 8 : j;                                              /* split a long name at its last space in the first nine letters, or with a hyphen */
    hy = 0;
    if (j > 8) {
        for (i = 8; i > 0 && nm[i] != ' '; i--)
            ;
        if (i)
            p = i;
        else {
            p = 7;
            hy = 1;
        }
    }
    blank(line, 8);
    for (i = 0; i < p; i++)
        line[i] = nm[i];
    if (hy)
        line[7] = '-';
    show_on(0, 15, line, 8, BLACK, BG_HEAD);
    blank(line, 8);
    if (nm[p] == ' ')
        p++;
    for (i = 0; i < 8 && nm[p + i]; i++)
        line[i] = nm[p + i];
    show_on(0, 16, line, 8, BLACK, BG_HEAD);
    blank(line, 8);
    if (st < 49) {
        n = cd[8] | (uint16_t)cd[9] << 8;
        p = put_num(line, 0, n);
        if (st < 42) {
            line[p++] = '/';
            put_num(line, p, build_cost[st]);
        } else
            put_str(line, p, " ham");                              /* (a unit's cost is not decoded yet) */
    }
    show_on(0, 17, line, 8, BLACK, BG_HEAD);

    /* the warehouse: the 16 goods, eight to a line, an icon over its amount (right-aligned in three columns) */
    for (i = 0; i < 16; i++) {
        tx = (i & 7) * 4;                                           /* its column, and the line of its icon */
        ty = 145 + (i >> 3) * 23;
        art(tx * 8 + 4, ty, ART_GOODS + i);
        n = cd[12 + 2 * i] | (uint16_t)cd[13 + 2 * i] << 8;
        if (n > 999)
            n = 999;
        blank(line, 3);
        p = n > 99 ? 0 : n > 9 ? 1 : 2;
        put_num(line, p, n);
        show_on(tx, 20 + (i >> 3) * 3, line, 3, BLACK, BG_HEAD);
    }
}
