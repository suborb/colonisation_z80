/* The map view: terrain with its forests, hills, mountains and rivers, and what stands on it.  All of it, with its variables, is in code bank C (bank 23).  The pictures are the atlas of tools/terrain.py, whose numbers atlas.h (made by tools/mkdata.py) gives. */
#pragma codeseg BANK_23
#pragma constseg BANK_23
#pragma bssseg BANK_23
#include "game.h"
#include "atlas.h"
#include <string.h>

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
static uint8_t vis_over[VIEW_W * VIEW_H], vis_pri[VIEW_W * VIEW_H];     /* the picture of who is there (0: nobody); how important he is, and in bits 4 to 6 his flag, 1 + the power */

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
static void sights(uint8_t x, uint8_t y, uint8_t ship)  /* a unit of the player's is at (x, y): does it see land for the first time, or the Pacific, which has no land to the west of it? (tools/woodcuts.py) */
{
    static uint8_t a, b, n, west;
    static uint16_t at;

    west = x > 2 ? x - 1 : 1;
    for (b = y - 1, n = 3; n; n--, b++) {
        if (b < 1 || b > MAP_H - 2)                     /* (or 255) */
            continue;
        at = (uint16_t)b * MAP_W;
        if (ship)
            for (a = west; a <= x + 1 && a < MAP_W - 1; a++)
                if (!is_water(at + a))
                    cut(CUT_LAND);
        for (a = 1; a <= west && is_water(at + a); a++)
            ;
        if (a > west)
            cut(CUT_PACIFIC);
    }
}

#define SIGHTS (1 << CUT_LAND | 1 << CUT_PACIFIC)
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
        if ((cuts_seen & SIGHTS) != SIGHTS)
            sights(ux[i], uy[i], is_ship(utype[i]));
    }
    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER)
            see(cx[i], cy[i], 1, SEE_LAND);
}

static void put(uint8_t x, uint8_t y, uint8_t pri, uint8_t pic, uint8_t flag)
{
    uint8_t k;

    if (x < vx || y < vy || x - vx >= VIEW_W || y - vy >= VIEW_H)
        return;
    k = (y - vy) * VIEW_W + (x - vx);
    if (pri == 1 || pri == 3)                           /* others' units only while they are in sight */
        if (flag != PLAYER + 1 && !(vis_pri[k] & WATCHED))
            return;
    if ((vis_pri[k] & 7) < pri) {
        vis_pri[k] = (vis_pri[k] & WATCHED) | flag << 4 | pri;
        vis_over[k] = pic;
    }
}

static const uint8_t expert_at[6] = { 0, 21, 20, 24, 21, 22 };      /* the specialty of who is an expert at what a unit of this type does */
#define ARTILLERY 11

/* TABLE (the Amiga program's hunk 31): a unit's picture.  A colonist's is by his trade, others who are no experts and a damaged gun have their own (tools/terrain.py unit_picture()) */
uint8_t picture(uint8_t i) __banked
{
    uint8_t t = utype[i], s = uspec[i];

    if (!t)
        return PIC_TRADE + (s < 28 ? s : 19);
    if (t < 6 && s != expert_at[t])
        return PIC_ORDINARY - 1 + t;
    if (t == ARTILLERY && uflag[i] & HURT)
        return PIC_HURT;
    return PIC_UNIT(t);
}

static void build_overlay(void)
{
    uint8_t i, t;

    for (i = 0; i < VIEW_W * VIEW_H; i++)
        vis_pri[i] = vis_over[i] = 0;
    if (!box_bare)                                      /* (under a question: what there is to see is seen when it is answered) */
        look();
    for (i = 0; i < nc; i++)
        put(cx[i], cy[i], 4, PIC_COLONY, cnation[i] + 1);
    for (i = 0; i < nv; i++)
        put(wx[i], wy[i], 2, PIC_UNITS + wpic[i], wflag[i]);
    for (i = 0; i < nu; i++) {
        t = utype[i];
        put(ux[i], uy[i], t >= 13 && t <= 18 ? 3 : 1, picture(i), unation[i] != NATIVE ? unation[i] + 1 : 0);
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
static uint8_t bare, coarse;                               /* "Show Hidden Terrain": what is under the forests, and nobody there; coarse: no coasts, roads and resources, which are too small to see */

static void draw_square(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint16_t at, uint8_t over, uint8_t flag)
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
    else if (k >= 8 && k <= 15 && !bare) {
        m = join_mask(x, y, at, JOIN_FOREST);
        /* a forest all round has eight lighter pictures, by position (tools/terrain.py forest_interior) */
        plat_sprite(tx, ty, m == 15 ? PIC_FOREST_INTERIOR + ((x * 3 + y * 5 + x * y) & 7) : PIC_FOREST + m);
    }
    if (f == F_MINOR || f == F_MAJOR || f == F_HILLS_RIVER) {
        m = join_mask(x, y, at, JOIN_RIVER);
        if (m)
            plat_sprite(tx, ty, (f == F_MAJOR ? PIC_RIVER_MAJOR : PIC_RIVER_MINOR) + m);
    }
    if (coarse)
        return;
    draw_coast(tx, ty, x, y, at, k == 25 || k == 26);
    res = resource_map[at >> 1];
    if (at & 1)
        res >>= 4;
    res &= 15;
    if (res)
        plat_sprite(tx, ty, res == LOST_CITY ? PIC_LOST_CITY : PIC_RESOURCE + res - 1);
    draw_roads(tx, ty, x, y, at);
    if (over && !bare) {
        plat_sprite(tx, ty, over);
        if (flag)
            plat_flag(tx, ty, power_of(flag - 1) + FLAG_COLOUR_0);
    }
}

/* Drawing a square takes long, so a square of a map that is still on the screen is drawn again only when it, or one next to it, is not as it was: roads, coasts and forests join. */
#define EDGE_W (VIEW_W + 2)             /* the view and a square round it */
#define EDGE_H (VIEW_H + 2)
#define SPOT_W (VIEW_W + 4)
static uint8_t land_was[EDGE_W * EDGE_H], more_was[EDGE_W * EDGE_H], over_was[VIEW_W * VIEW_H], flag_was[VIEW_W * VIEW_H], anew[SPOT_W * (VIEW_H + 4)];
static uint8_t was_vx, was_vy, was_nc, was_nv, frame_x, frame_y;        /* (the frame: its square in the view) */

static void changed(uint8_t *p)         /* the square and the eight round it; p: the first of them in anew[] */
{
    p[0] = p[1] = p[2] = 1;
    p += SPOT_W;
    p[0] = p[1] = p[2] = 1;
    p += SPOT_W;
    p[0] = p[1] = p[2] = 1;
}

static void compare(void)
{
    static uint8_t x, y, i, v, m, k;
    static uint16_t at, row;
    static uint8_t *p;

    i = k = 0;
    p = anew;
    row = (uint16_t)vy * MAP_W + vx - MAP_W - 1;
    for (y = 0; y < EDGE_H; y++) {
        at = row;
        for (x = 0; x < EDGE_W; x++, i++, p++, at++) {
            v = m = 0;
            if (at < MAP_W * MAP_H) {
                v = terrain_map[at];
                m = resource_map[at >> 1];
                if (at & 1)
                    m >>= 4;
                m &= 15;
                if (bit(seen_bits, at))
                    m |= 16;
                if (bit(plow_bits, at))
                    m |= 32;
                if (bit(road_bits, at))
                    m |= 64;
            }
            if (v != land_was[i] || m != more_was[i]) {
                land_was[i] = v;
                more_was[i] = m;
                changed(p);
            }
            if (x && y && x <= VIEW_W && y <= VIEW_H) {
                v = vis_over[k];
                m = vis_pri[k] & 0x70;
                if (v != over_was[k] || m != flag_was[k]) {
                    over_was[k] = v;
                    flag_was[k] = m;
                    changed(p);
                }
                k++;
            }
        }
        p += SPOT_W - EDGE_W;
        row += MAP_W;
    }
}

static void frame(uint8_t x, uint8_t y, uint8_t colour)
{
    if (x < vx || x - vx >= VIEW_W || y < vy || y - vy >= VIEW_H)
        return;
    frame_x = x - vx;
    frame_y = y - vy;
    plat_cursor(frame_x, frame_y, colour);
}

void draw_view(void) __banked
{
    static uint8_t tx, ty, k;
    static uint16_t at;
    static const uint8_t *p;

    box_up = 0;
    build_overlay();
    if (quiet)
        return;
    memset(anew, !view_on || vx != was_vx || vy != was_vy || nc != was_nc || nv != was_nv, sizeof anew);
    was_vx = vx;
    was_vy = vy;
    was_nc = nc;
    was_nv = nv;
    compare();
    if (frame_x != 255)
        anew[(uint16_t)(frame_y + 2) * SPOT_W + frame_x + 2] = 1;
    frame_x = 255;
    at = (uint16_t)vy * MAP_W + vx;
    p = anew + 2 * SPOT_W + 2;
    k = 0;
    for (ty = 0; ty < VIEW_H; ty++) {
        for (tx = 0; tx < VIEW_W; tx++, k++)
            if (*p++)
                draw_square(tx, ty, vx + tx, vy + ty, at + tx, vis_over[k], vis_pri[k] >> 4 & 7);
        p += SPOT_W - VIEW_W;
        at += MAP_W;
    }
    if (sel != 255)
        frame(ux[sel], uy[sel], 4);                                 /* the selected unit: a gold frame */
    else
        frame(curx, cury, INK);                                     /* the map cursor: a white frame */
}

void draw_bare(void) __banked
{
    view_on = 0;                                        /* (every square, though none has changed) */
    bare = 1;
    draw_view();
    bare = 0;
}

/* ---- the zoomed out map: every square is drawn in a cell off the screen, and copied smaller ---- */
#include "zoom.h"

static uint8_t z_size, z_left, z_top, z_x, z_y, z_w, z_h;

static void dot(uint8_t x, uint8_t y, uint8_t edge, uint8_t colour)     /* somebody is there */
{
    if (x < z_x || y < z_y || x - z_x >= z_w || y - z_y >= z_h || !bit(seen_bits, (uint16_t)y * MAP_W + x))
        return;
    plat_fill(z_left + (x - z_x) * z_size + edge, z_top + (y - z_y) * z_size + edge, z_size - 2 * edge, z_size - 2 * edge, colour);
}

void draw_zoom(uint8_t level, uint8_t x0, uint8_t y0) __banked
{
    static uint8_t x, y, i, px0, py0, step, edge, sea, k, last;             /* (last: the kind of sea that is in the cell already) */
    static uint16_t at;

    z_size = zoom_size[level];
    z_left = zoom_left[level];
    z_top = zoom_top[level];
    z_w = zoom_w[level];
    z_h = zoom_h[level];
    z_x = x0;
    z_y = y0;
    step = 16 / z_size;
    coarse = z_size < 8;
    last = 0;
    box_up = 0;
    plat_fill(0, 0, 0, 192, BLACK);
    for (sea = 2; sea--; ) {                            /* first what nobody has seen, all the same */
        if (sea)
            plat_tile(0, SPARE_ROW, OCEAN_TILE);
        for (y = 0; y < z_h; y++) {
            at = (uint16_t)(y0 + y) * MAP_W + x0;
            px0 = z_left;
            py0 = z_top + y * z_size;
            for (x = 0; x < z_w; x++, at++, px0 += z_size) {
                if (sea) {
                    if (bit(seen_bits, at))
                        continue;
                } else {
                    if (!bit(seen_bits, at))
                        continue;
                    k = terrain_map[at] & 31;
                    if (z_size == 8 || (k != 25 && k != 26)) {
                        draw_square(0, SPARE_ROW, x0 + x, y0 + y, at, 0, 0);
                        last = 0;
                    } else if (k != last)
                        plat_tile(0, SPARE_ROW, base_tile[last = k]);
                }
                plat_shrink(px0, py0, step);
            }
        }
    }
    coarse = 0;
    edge = z_size >> 2;                                 /* the player's own people (the others may have gone), under the villages and towns */
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER)
            dot(ux[i], uy[i], edge, FLAG_COLOUR_0 + power_of(0));
    for (i = 0; i < nv; i++)
        dot(wx[i], wy[i], edge, FLAG_COLOUR_0 + power_of((wflag[i] & 7) - 1));
    for (i = 0; i < nc; i++)
        dot(cx[i], cy[i], z_size == 8, FLAG_COLOUR_0 + power_of(cnation[i]));
}

/* the land round colony k, on the colony screen: its square is view cell (1, 2) */
void draw_land(uint8_t k) __banked
{
    uint8_t d, x, y;

    for (d = 0; d < 8; d++) {
        x = cx[k] + DX[d];
        y = cy[k] + DY[d];
        draw_square(1 + DX[d], 2 + DY[d], x, y, (uint16_t)y * MAP_W + x, 0, 0);
    }
    draw_square(1, 2, cx[k], cy[k], (uint16_t)cy[k] * MAP_W + cx[k], PIC_COLONY, cnation[k] + 1);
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
    uint8_t c, i;
    uint16_t at;

    status(23);
    if (sel != 255) {
        para_add(unit_name[utype[sel]]);
        para_add("  moves ");
        para_num((umoves[sel] + 2) / 3);
        if (uboard[sel])
            para_add("  aboard");
        if (utype[sel] != PIONEER && can_found(sel))
            para_add("  B: colony");
        else if (can_join(sel))
            para_add("  B: join");
        else if (utype[sel] == PIONEER && !uboard[sel]) {
            para_add("  tools ");
            para_num(100 - 20 * (uwork[sel] >> 4));
            i = terrain_map[at = (uint16_t)uy[sel] * MAP_W + ux[sel]];
            if ((i & 31) >= 8 && (i & 31) < 16 && terr_open(i))
                para_add("  P: clear");
            else if (!bit(plow_bits, at))
                para_add("  P: plow");
            if (!bit(road_bits, at))
                para_add("  R: road");
        }
        else if (is_ship(utype[sel])) {
            para_add("  ");
            para_num(free_holds(sel));
            para_add(" holds free");
            if (can_sail(sel))
                para_add("  R: Europe");
        }
    } else if (!viewing)
        para_add("End of turn. Space: the next");
    else if (turn <= last_turn) {                       /* nothing selected: say what is under the cursor */
        c = colony_at(curx, cury);
        if (!bit(seen_bits, (uint16_t)cury * MAP_W + curx))
            para_add("Unexplored");
        else if (c != 255) {
            para_town(c);
            para_add(" (");
            para_add(nation_name[cnation[c]]);
            para_add(")  population ");
            para_num(cpop[c]);
            if (cnation[c] == PLAYER)
                para_add("  Enter: go in");
        } else {
            for (i = 0; i < nv && !(wx[i] == curx && wy[i] == cury); i++)
                ;
            if (i < nv)
                para_add("Native village");
            else {
                for (i = 0; i < nu && !(ux[i] == curx && uy[i] == cury && (unation[i] == PLAYER || in_sight(curx, cury))); i++)
                    ;
                if (i < nu) {
                    para_add(unit_name[utype[i]]);
                    para_add(" (");
                    para_add(nation_name[unation[i]]);
                    para_add(")");
                    if (uflag[i] & (PLOWING | ROADWORK | SENTRY | ROUTED))
                        para_add("  A: wake");
                } else {
                    at = (uint16_t)cury * MAP_W + curx;
                    para_add(terrain_name(terrain_map[at]));
                    if (bit(plow_bits, at))
                        para_add(", plowed");
                    if (bit(road_bits, at))
                        para_add(", road");
                }
            }
        }
    }
    status_end();
}

/* a unit's picture at any pixel, over what is there: by way of the cell off the screen */
void unit_at(uint8_t x, uint8_t y, uint8_t unit) __banked
{
    uint8_t line[16], i, at;                            /* (on the stack, for plat_poke) */

    for (i = 0; i < 16; i++) {
        at = y + i;
        plat_peek(SCREEN_PAGE + (at >> 5), (uint16_t)(at & 31) << 8 | x, line, 16);
        plat_poke(SPARE_PAGE, (uint16_t)i << 8, line, 16);
    }
    plat_sprite(0, SPARE_ROW, picture(unit));
    plat_shrink(x, y, 1);
}
