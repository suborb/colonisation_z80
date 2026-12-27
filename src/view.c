/* The map view: terrain with its forests, hills, mountains and rivers, and what stands on it.  All of it, with its variables, is in code bank C (bank 23): call it
   through IN_CODE_C.  The pictures are the atlas of tools/terrain.py, whose numbers atlas.h (made by tools/mkdata.py) gives. */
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

void draw_view(void)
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
void draw_land(uint8_t k)
{
    uint8_t d, x, y;

    for (d = 0; d < 8; d++) {
        x = cx[k] + DX[d];
        y = cy[k] + DY[d];
        draw_square(1 + DX[d], 2 + DY[d], x, y, (uint16_t)y * MAP_W + x, 0);
    }
    draw_square(1, 2, cx[k], cy[k], (uint16_t)cy[k] * MAP_W + cx[k], (PIC_COLONY_ID + 1) | ((cnation[k] + 1) << 5));
}
