/* The map view: terrain with its forests, hills, mountains and rivers, and what stands on it.  All of it, with its variables, is in code bank C (bank 23).  The pictures are the atlas of tools/terrain.py, whose numbers atlas.h (made by tools/mkdata.py) gives. */
#pragma codeseg BANK_23
#pragma constseg BANK_23
#pragma bssseg BANK_23
#include "game.h"
#include "atlas.h"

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
#define OCEAN_TILE 10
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
            if (!bit(seen_bits, at + (q < 2 ? -MAP_W : MAP_W) + ((q & 1) ? 1 : -1)))
                continue;                       /* (land nobody has seen yet) */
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

/* What is drawn on each square of the view: (picture + 1) | flag << 5, or 0 (picture numbers: tools/mkdata.py; flag 0 none, else 1 + the nation, 5-7 a tribe's).
   Several things on one square: the highest priority is drawn (colony 4, ship 3, village 2, any other unit 1; the first at a priority wins). */
#define PIC_COLONY_ID 0
#define PIC_UNIT_ID   5
static uint8_t vis_over[VIEW_W * VIEW_H], vis_pri[VIEW_W * VIEW_H];

#define WATCHED 0x80                    /* in vis_pri: the square is in somebody's sight now */

/* sight (tools/sight.py): the squares next to (x, y), and as far as r those of its own element (what: SEE_LAND, SEE_SEA), or all */
void see(uint8_t x, uint8_t y, uint8_t r, uint8_t what) __banked
{
    static uint8_t a, b, x0, x1, y1, near_y;
    static uint16_t at;

    x0 = x > r ? x - r : 0;
    b = y > r ? y - r : 0;
    x1 = x + r < MAP_W ? x + r : MAP_W - 1;
    y1 = y + r < MAP_H ? y + r : MAP_H - 1;
    for (; b <= y1; b++) {
        at = (uint16_t)b * MAP_W + x0;
        near_y = b + 1 >= y && b <= y + 1;
        for (a = x0; a <= x1; a++, at++) {
            if (what != SEE_ALL && !(near_y && a + 1 >= x && a <= x + 1) && is_water(at) != what)
                continue;
            seen_bits[at >> 3] |= 1 << (at & 7);
            if (what != SEE_ALL && a >= vx && b >= vy && a - vx < VIEW_W && b - vy < VIEW_H)
                vis_pri[(b - vy) * VIEW_W + (a - vx)] |= WATCHED;
        }
    }
}

#define SCOUT 5
#define DE_SOTO 7
void look(void) __banked
{
    static uint8_t i, r, what, more;

    more = has_father(DE_SOTO) ? 1 : 0;
    for (i = 0; i < nu; i++) {
        if (unation[i] != PLAYER || ux[i] >= MAP_W)
            continue;
        r = 1 + more;
        what = is_water((uint16_t)uy[i] * MAP_W + ux[i]);
        if (is_ship(utype[i]))
            what = SEE_SEA;
        if (is_ship(utype[i]) || utype[i] == SCOUT)
            r++;
        see(ux[i], uy[i], r, what);
    }
    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER)
            see(cx[i], cy[i], 1, SEE_LAND);
}

static void put(uint8_t x, uint8_t y, uint8_t pri, uint8_t val)
{
    uint8_t k;

    if (x < vx || y < vy || x - vx >= VIEW_W || y - vy >= VIEW_H)
        return;
    k = (y - vy) * VIEW_W + (x - vx);
    if (pri == 1 || pri == 3)                           /* others' units only while they are in sight */
        if ((val >> 5) != PLAYER + 1 && !(vis_pri[k] & WATCHED))
            return;
    if ((vis_pri[k] & 15) < pri) {
        vis_pri[k] = (vis_pri[k] & WATCHED) | pri;
        vis_over[k] = val;
    }
}

static void build_overlay(void)
{
    uint8_t i, t;

    for (i = 0; i < VIEW_W * VIEW_H; i++)
        vis_pri[i] = vis_over[i] = 0;
    look();
    for (i = 0; i < nc; i++)
        put(cx[i], cy[i], 4, (PIC_COLONY_ID + 1) | ((cnation[i] + 1) << 5));
    for (i = 0; i < nv; i++)
        put(wx[i], wy[i], 2, (wpic[i] + 1) | (wflag[i] << 5));
    for (i = 0; i < nu; i++) {
        t = utype[i];
        put(ux[i], uy[i], t >= 13 && t <= 18 ? 3 : 1, (PIC_UNIT_ID + t + 1) | (unation[i] != NATIVE ? (unation[i] + 1) << 5 : 0));
    }
}

static uint8_t settled(uint8_t x, uint8_t y)            /* a town or village */
{
    uint8_t i;

    if (colony_at(x, y) != 255)
        return 1;
    for (i = 0; i < nv; i++)
        if (wx[i] == x && wy[i] == y)
            return 1;
    return 0;
}

/* a road runs to each neighbour with a road or a town; a town has one to each neighbour with a road */
static void draw_roads(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint16_t at)
{
    uint8_t d, road = bit(road_bits, at), ways = 0;
    uint16_t to;

    if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2)
        return;
    for (d = 0; d < 8; d++) {
        to = at + DY[d] * MAP_W + DX[d];
        if (bit(road_bits, to))
            ways |= 1 << d;
    }
    if (!road && !ways)
        return;
    if (road) {
        for (d = 0; d < 8; d++)
            if (!(ways & (1 << d)) && settled(x + DX[d], y + DY[d]))
                ways |= 1 << d;
    } else if (!settled(x, y))
        return;
    for (d = 0; d < 8; d++)
        if (ways & (1 << d))
            plat_sprite(tx, ty, PIC_ROAD + 1 + d);
    if (!ways)
        plat_sprite(tx, ty, PIC_ROAD);
}

/* draw view cell (tx, ty), which is map square (x, y) */
static void draw_square(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint16_t at, uint8_t over)
{
    uint8_t v = terrain_map[at], f = v >> 5, k = v & 31, m, res;

    if (!bit(seen_bits, at)) {                          /* unexplored: "one large ocean" */
        plat_tile(tx, ty, OCEAN_TILE);
        return;
    }
    plat_tile(tx, ty, base_tile[k]);
    if (bit(plow_bits, at))
        plat_sprite(tx, ty, PIC_PLOWED);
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
        plat_sprite(tx, ty, res == LOST_CITY ? PIC_LOST_CITY : PIC_RESOURCE + res - 1);
    draw_roads(tx, ty, x, y, at);
    if (over) {
        plat_sprite(tx, ty, PIC_UNITS + (over & 31) - 1);
        if (over >> 5)
            plat_flag(tx, ty, power_of((over >> 5) - 1) + FLAG_COLOUR_0);
    }
}

void draw_view(void) __banked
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
}

/* the land round colony k, on the colony screen: its square is view cell (1, 2) */
void draw_land(uint8_t k) __banked
{
    uint8_t d, x, y;

    for (d = 0; d < 8; d++) {
        x = cx[k] + DX[d];
        y = cy[k] + DY[d];
        draw_square(1 + DX[d], 2 + DY[d], x, y, (uint16_t)y * MAP_W + x, 0);
    }
    draw_square(1, 2, cx[k], cy[k], (uint16_t)cy[k] * MAP_W + cx[k], (PIC_COLONY_ID + 1) | ((cnation[k] + 1) << 5));
}

/* ---- the status line's second row: the selected unit, or what is under the map cursor (the first row, and the King's question over both, is draw_status) ---- */
static uint8_t terr_open(uint8_t v) { v >>= 5; return v == 0 || v == 2 || v == 6; }      /* no hills or mountains */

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

static uint8_t in_sight(uint8_t x, uint8_t y)           /* (the map cursor is always in the view) */
{
    return vis_pri[(y - vy) * VIEW_W + (x - vx)] & WATCHED;
}

void draw_where(void) __banked
{
    char line[32];
    uint8_t c, p, i;
    uint16_t at;

    if (tax_rise && turn <= last_turn)
        return;
    blank(line, 32);
    if (sel != 255) {
        p = put_str(line, 0, unit_name[utype[sel]]);
        p = put_str(line, p + 1, "moves ");
        p = put_num(line, p, (umoves[sel] + 2) / 3);
        if (uboard[sel])
            p = put_str(line, p + 1, "aboard");
        if (utype[sel] != PIONEER && can_found(sel))
            put_str(line, p + 1, "B: colony");
        else if (can_join(sel))
            put_str(line, p + 1, "B: join");
        else if (utype[sel] == PIONEER && !uboard[sel]) {
            blank(line, 32);
            p = put_str(line, 0, "Pioneer tools ");
            p = put_num(line, p, 100 - 20 * (uwork[sel] >> 4));
            i = terrain_map[at = (uint16_t)uy[sel] * MAP_W + ux[sel]];
            if ((i & 31) >= 8 && (i & 31) < 16 && terr_open(i))
                p = put_str(line, p, " P:clear");
            else if (!bit(plow_bits, at))
                p = put_str(line, p, " P:plow");
            if (!bit(road_bits, at))
                put_str(line, p, " R:road");
        }
        else if (is_ship(utype[sel])) {
            p = put_num(line, p + 1, free_holds(sel));
            p = put_str(line, p, " free");
            if (can_sail(sel))
                put_str(line, p + 1, "R: Europe");
        }
    } else if (!viewing)
        put_str(line, 0, "End of turn. Space: the next");
    else if (turn <= last_turn) {                       /* nothing selected: say what is under the cursor */
        c = colony_at(curx, cury);
        if (!bit(seen_bits, (uint16_t)cury * MAP_W + curx))
            put_str(line, 0, "Unexplored");
        else if (c != 255) {
            p = put_colony_name(line, 0, c);
            p = put_str(line, p, " (");
            p = put_str(line, p, nation_name[cnation[c]]);
            p = put_str(line, p, ") pop ");
            p = put_num(line, p, cpop[c]);
            if (cnation[c] == PLAYER)
                put_str(line, p + 1, "Enter");
        } else {
            for (i = 0; i < nv && !(wx[i] == curx && wy[i] == cury); i++)
                ;
            if (i < nv)
                put_str(line, 0, "Native village");
            else {
                for (i = 0; i < nu && !(ux[i] == curx && uy[i] == cury && (unation[i] == PLAYER || in_sight(curx, cury))); i++)
                    ;
                if (i < nu) {
                    p = put_str(line, 0, unit_name[utype[i]]);
                    p = put_str(line, p, " (");
                    p = put_str(line, p, nation_name[unation[i]]);
                    p = put_str(line, p, ")");
                    if (uflag[i] & (PLOWING | ROADWORK | SENTRY | ROUTED))
                        put_str(line, p, " A: wake");
                } else {
                    at = (uint16_t)cury * MAP_W + curx;
                    p = put_str(line, 0, terrain_name(terrain_map[at]));
                    if (bit(plow_bits, at))
                        p = put_str(line, p, ", plowed");
                    if (bit(road_bits, at))
                        put_str(line, p, ", road");
                }
            }
        }
    }
    show_on(0, 23, line, 32, INK, PAPER);
}
