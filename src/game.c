/* Colonisation prototype: a scrollable view of the New World: terrain with its forests, hills, mountains and rivers, and what stands on it
   (colonies, native villages, units).  Platform independent: see plat.h.  The pictures are the atlas of tools/terrain.py, whose numbers
   atlas.h (made by tools/mkdata.py) gives. */
#include "game.h"
#pragma constseg BANK_5
#include "atlas.h"
#include "rules.h"
#include "art.h"

/* the palette entry of the first power's flag colour (tools/mknext.py: England, France, Spain, Netherlands in four entries) */
#define FLAG_COLOUR_0 32

/* the starting state (tools/mkdata.py make_scenario): nc, nv, nu, then nc colonies (x, y, nation, population), nv villages (x, y, picture, flag), nu units (x, y, type, nation) */
extern const uint8_t scenario[];
extern const uint8_t ocean_bits[];       /* a bit a square: where a ship may sail (tools/movement.py) */
extern const char colony_names[];        /* 24 bytes each, for the scenario's colonies (tools/mkdata.py names.bin) */

uint8_t nu, nc, nv;
static uint8_t nc0;                      /* how many colonies the scenario started with (the later ones are named by number) */
static uint8_t ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU];
uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC];            /* the colonies; the rest of what they are is in their records (game.h) */
uint8_t wx[MAXV], wy[MAXV];              /* the native villages */
static uint8_t wpic[MAXV], wflag[MAXV];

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
#define MAX_TURNS 200                    /* the game ends after this many turns: the score is England's total population */
#define MAX_COLONISTS 32
static uint8_t turn = 1;
static uint8_t sel = 255;                /* the selected unit, or 255 */
static uint8_t curx = 28, cury = 13;     /* the map cursor, used when no unit is selected (starts at the middle of the first view) */
static uint8_t open_col = 255;           /* the colony whose screen is open, or 255 */
static uint8_t csel;                     /* the colonist selected there */
static uint8_t news;                     /* show what the last turn brought (ev_kind ...) until the next key */
static uint8_t umoves[MAXU];             /* movement points left, in thirds of a point */
static uint8_t uboard[MAXU];             /* 0, or 1 + the ship a land unit is aboard */
static uint8_t uhx[MAXU], uhy[MAXU];      /* where a unit started: the computer's land units wander near it */
static uint16_t rng = 0xACE1;            /* 16 bit xorshift (7, 9, 8): the same generator in tools/game_ref.py, so a game can be replayed */

static uint8_t is_ship(uint8_t t) { return t >= 13 && t <= 18; }

uint8_t rnd(void)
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

uint8_t colony_at(uint8_t x, uint8_t y)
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

/* a colonist, soldier, pioneer, missionary, dragoon or scout (unit types 0-5) in one of the player's colonies can join it */
static uint8_t can_join(uint8_t i)
{
    uint8_t k;

    if (utype[i] > 5 || unation[i] != PLAYER || uboard[i])
        return 0;
    k = colony_at(ux[i], uy[i]);
    return k != 255 && cnation[k] == PLAYER && cpop[k] < MAX_COLONISTS;
}

static void remove_unit(uint8_t i)
{
    ux[i] = uy[i] = 255;
    unation[i] = DEAD;
    umoves[i] = 0;
    uboard[i] = 0;
}

static void found_colony(uint8_t i)
{
    cx[nc] = ux[i]; cy[nc] = uy[i]; cnation[nc] = PLAYER;
    nc++;
    remove_unit(i);                                 /* the colonist is now the colony */
    new_colony(nc - 1);
}

uint8_t new_unit(uint8_t type, uint8_t x, uint8_t y)
{
    if (nu >= MAXU)
        return 0;
    ux[nu] = uhx[nu] = x;
    uy[nu] = uhy[nu] = y;
    utype[nu] = type;
    unation[nu] = PLAYER;
    umoves[nu] = unit_moves[type] * 3;
    uboard[nu] = 0;
    nu++;
    return 1;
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
    news = ev_kind != EV_NONE;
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

static const char *item_name(uint8_t item);           /* with the colony screen, in the code bank */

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
    } else if (news) {                                  /* what happened in the colonies: the most important thing, and how many more */
        p = put_colony_name(line, 0, ev_col);
        p = put_str(line, p, ": ");
        if (ev_kind == EV_STARVED)
            p = put_str(line, p, "famine!");
        else if (ev_kind == EV_COLONIST)
            p = put_str(line, p, "colonist");
        else {
            if (ev_kind == EV_TOOLS)
                p = put_str(line, p, "no tools for ");
            p = put_str(line, p, item_name(ev_arg));
            if (ev_kind == EV_BUILT)
                p = put_str(line, p, " built");
        }
        if (ev_count > 1) {
            if (p > 28)
                p = 28;
            p = put_str(line, p, " +");
            put_num(line, p, ev_count - 1);
        }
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
        else if (can_join(sel))
            put_str(line, p + 1, "B: join");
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

/* an order on the colony screen: Space the next colonist, a direction sends him to that square (again: the next crop), T the next indoor job, B the next thing to build */
static uint8_t colony_key(uint16_t keys)
{
    uint8_t d;

    if (keys & KEY_SELECT) {
        if (++csel >= rec[R_POP])
            csel = 0;
    } else if (keys & KEY_ENDTURN)
        order_indoors(csel);
    else if (keys & KEY_BUILD)
        order_build();
    else {
        for (d = 0; d < 8; d++)
            if (keys & (1 << d)) {
                order_field(csel, d);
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
        if (open_col != 255) {                      /* a colony screen is open: Enter closes it, the rest are orders */
            if (keys & KEY_OPEN) {
                open_col = 255;
                draw_view();
            } else if (cnation[open_col] == PLAYER && colony_key(keys)) {
                save_colony();
                draw_colony(open_col);
            }
            continue;
        }
        news = 0;
        if (keys & KEY_BUILD) {
            if (sel != 255 && can_found(sel)) {
                found_colony(sel);
                select_next();
            } else if (sel != 255 && can_join(sel)) {
                join_colony(colony_at(ux[sel], uy[sel]), utype[sel]);
                remove_unit(sel);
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
                    csel = 0;
                    load_colony(k);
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

#define BG_HEAD 30                                  /* the Amiga colony screen's light blue and field green */
#define BG_FIELD 7
#define BLACK 1
#define WHITE 2
#define GOLD 4
#define RED FLAG_COLOUR_0
#define NSPEC 28                                    /* specialties 0-27; 28 is none, drawn as the ordinary colonist (portrait 19) */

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

/* what a construction item is called: 42-48 are unit types 11-17, artillery to frigate */
static const char *item_name(uint8_t item)
{
    return item < UNIT_ITEM ? build_name[item] : item < NITEMS ? unit_name[item - UNIT_ITEM + 11] : "nothing";
}

/* The screen is the Amiga's: a light blue frame (the header, the left panel, the warehouse along the bottom) round a green field with the buildings on it, thin black rules
   between them.  Header 0-15, left panel x 0-63, field x 64-255 y 16-143, warehouse y 144-191. */
static void draw_colony(uint8_t k)
{
    char line[32];
    uint8_t d, i, j, tx, ty, p, st, hy, w, h, spr, job, mine = cnation[k] == PLAYER;
    const uint8_t *c;
    const char *nm;
    int16_t net;
    uint16_t n, tools = 0;

    compute_colony();                                               /* (rec is loaded: it is the open colony) */
    plat_fill(0, 0, 0, 192, BG_HEAD);
    plat_fill(64, 16, 192, 128, BG_FIELD);
    art(64, 16, ART_SKY);                                           /* the sky, hills and grass of the Amiga screen's land panels, ending in the field's green */
    plat_fill(0, 15, 0, 1, BLACK);                                  /* the rules: under the header, round the field, over the warehouse */
    plat_fill(63, 16, 1, 128, BLACK);
    plat_fill(0, 143, 0, 1, BLACK);

    /* the header: the colony, and the selected colonist, his job and what he makes */
    blank(line, 32);
    put_colony_name(line, 1, k);
    p = put_str(line, 26, "pop ");
    put_num(line, p, rec[R_POP]);
    show_on(0, 0, line, 32, BLACK, BG_HEAD);
    blank(line, 32);
    if (mine) {
        p = put_num(line, 1, csel + 1);
        job = rec[R_FOLK + 2 * csel];
        p = put_str(line, p + 1, job_name[job < JOB_IDLE ? job : JOB_IDLE]);
        i = worker_yield(csel, &st);
        if (job < JOB_IDLE) {
            p = put_str(line, p, ": ");
            hy = short_of(st);
            if (hy != 255) {                                        /* (a workshop with too little raw material) */
                p = put_str(line, p, "short of ");
                put_str(line, p, good_name[hy]);
            } else {
                p = put_num(line, p, i);
                put_str(line, p + 1, good_name[st]);
            }
        }
    } else
        put_str(line, 1, nation_name[cnation[k]]);
    show_on(0, 1, line, 32, BLACK, BG_HEAD);

    /* the land: the eight squares round the colony, on each one worked the colonist and what he makes there */
    for (d = 0; d < 8; d++) {
        tx = 1 + DX[d];
        ty = 2 + DY[d];
        draw_square(tx, ty, cx[k] + DX[d], cy[k] + DY[d], (uint16_t)(cy[k] + DY[d]) * MAP_W + cx[k] + DX[d], 0);
        i = rec[R_FIELD + d];
        if (i == 255)
            continue;
        art(tx * 16 + 1, ty * 16, portrait(rec[R_FOLK + 1 + 2 * i]));
        p = put_num(line, 0, worker_yield(i, &st));
        show_on(tx * 2 + 2 - p, ty * 2 + 1, line, p, WHITE, BLACK);
        plat_cursor(tx, ty, mine && i == csel ? GOLD : WHITE);
    }
    draw_square(1, 2, cx[k], cy[k], (uint16_t)cy[k] * MAP_W + cx[k], (PIC_COLONY_ID + 1) | ((cnation[k] + 1) << 5));

    /* the buildings, the highest of each chain standing on its row's baseline, with the colonists who work in them in front */
    for (i = 0; i < NCHAIN; i++) {
        c = chain + 5 * i;
        spr = 255;
        for (j = 0; j < c[1]; j++)
            if (has_building(c[0] + j))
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
        for (j = 0; j < rec[R_POP]; j++)
            if (rec[R_FOLK + 2 * j] == c[4]) {
                tx = 64 + c[2] + 3 + p * (w > 40 ? 15 : 4);
                art(tx, ty + h - 16, portrait(rec[R_FOLK + 1 + 2 * j]));
                if (mine && j == csel)
                    plat_fill(tx, ty + h - 1, 10, 2, GOLD);         /* the selected one stands on a gold line */
                p++;
            }
    }

    /* what the colony makes and what it is building */
    net = colony_net(G_FOOD);
    stat(8, "Food", net, 1);
    blank(line, 8);
    if (net > 0) {
        n = stock(G_FOOD);
        p = put_str(line, 0, "Grow ");
        p = put_num(line, p, n >= GROWTH_FOOD ? 1 : (GROWTH_FOOD - n + net - 1) / net);
        put_str(line, p, "t");
    } else
        put_str(line, 0, net < 0 ? "Hungry" : "No grow");
    show_on(0, 9, line, 8, BLACK, BG_HEAD);
    stat(10, "Hamrs", colony_net(G_HAMMERS), 1);
    stat(11, "Bells", colony_net(G_BELLS), 1);
    stat(12, "Rebel%", sons(), 0);

    show_on(0, 13, "Making: ", 8, BLACK, BG_HEAD);
    st = rec[R_ITEM];
    nm = item_name(st);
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
    show_on(0, 14, line, 8, BLACK, BG_HEAD);
    blank(line, 8);
    if (nm[p] == ' ')
        p++;
    for (i = 0; i < 8 && nm[p + i]; i++)
        line[i] = nm[p + i];
    show_on(0, 15, line, 8, BLACK, BG_HEAD);
    blank(line, 32);
    if (st < NITEMS) {
        n = item_cost(st, &tools);
        p = put_num(line, 0, get16(R_HAMMERS));
        line[p++] = '/';
        put_num(line, p, n);
        if (tools) {
            p = put_str(line, 8, "Tools");
            put_num(line, 16 - (tools > 99 ? 3 : 2), tools);
        }
    }
    show_on(0, 16, line, 8, BLACK, BG_HEAD);
    show_on(0, 17, line + 8, 8, stock(G_TOOLS) < tools ? RED : BLACK, BG_HEAD);

    /* the warehouse: the 16 goods, eight to a line, an icon over its amount (right-aligned in three columns; white when it is growing, red when it is shrinking) */
    for (i = 0; i < 16; i++) {
        tx = (i & 7) * 4;                                           /* its column, and the line of its icon */
        ty = 145 + (i >> 3) * 23;
        art(tx * 8 + 4, ty, ART_GOODS + i);
        n = stock(i);
        if (n > 999)
            n = 999;
        blank(line, 3);
        p = n > 99 ? 0 : n > 9 ? 1 : 2;
        put_num(line, p, n);
        net = colony_net(i);
        show_on(tx, 20 + (i >> 3) * 3, line, 3, net > 0 ? WHITE : net < 0 ? RED : BLACK, BG_HEAD);
    }
}
