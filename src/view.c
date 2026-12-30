/* The map view: terrain with its forests, hills, mountains and rivers, and what stands on it.  All of it, with its variables, is in code bank C (bank 23).  The pictures are the atlas of tools/terrain.py, whose numbers atlas.h (made by tools/mkdata.py) gives. */
#pragma codeseg BANK_23
#pragma constseg BANK_23
#pragma bssseg BANK_23
#include "game.h"
#include "atlas.h"
#include <string.h>

/* TABLE (the Amiga program's hunk 73): how a square is drawn.  tools/terrain.py square() is the same, and tools/map_check.py compares them. */
/* terrain (low 5 bits) -> base tile: 0-7 the land types, 8-15 the forested ones (the land type under the trees, but a desert's are scrub), 24 arctic, 25 ocean, 26 sea lane */
static const uint8_t base_tile[27] = {
    0, 1, 2, 3, 4, 5, 6, 7,
    0, 8, 2, 3, 4, 5, 6, 7,
    0, 8, 2, 3, 4, 5, 6, 7,
    9, 10, 11,
};

static uint8_t ground(uint8_t v)                        /* the kind of terrain without its trees */
{
    v &= 31;
    return v < 24 ? v & 7 : v;
}

static uint8_t is_water(uint16_t at)
{
    uint8_t k = terrain_map[at] & 31;

    return k == 25 || k == 26;
}

static uint8_t has_trees(uint8_t v)
{
    v &= 31;
    return v >= 8 && v < 24 && (v & 7) != 1;
}

static uint16_t next_to(uint16_t at, uint8_t d)         /* the neighbour in direction d (of a square that has one) */
{
    return at + DY[d] * MAP_W + DX[d];
}

/* which neighbours of map square (x, y) at terrain_map[at] are like it: E 1, W 2, S 4, N 8 (squares off the map are not); mask: the bits that must be the same as in `want`, or 0: has it trees? */
static const uint8_t side_bit[4] = { 8, 1, 4, 2 };
static uint8_t join_mask(uint8_t x, uint8_t y, uint16_t at, uint8_t mask, uint8_t want)
{
    static uint8_t m, d, v;

    m = 0;
    for (d = 0; d < 8; d += 2) {
        if ((uint8_t)(x + DX[d]) >= MAP_W || (uint8_t)(y + DY[d]) >= MAP_H)
            continue;
        v = terrain_map[next_to(at, d)];
        if (mask) {
            if ((v & mask) != want)
                continue;
        } else if (!has_trees(v))
            continue;
        m |= side_bit[d >> 1];
    }
    return m;
}

#define inside(x, y) ((uint8_t)((x) - 1) < MAP_W - 2 && (uint8_t)((y) - 1) < MAP_H - 2)
#define HIDDEN 1                        /* how: the square itself has not been seen */
#define SEA 2
#define OPEN_SEA 4                      /* no land beside it */
static void fringes(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint8_t own, uint8_t how)      /* the neighbours' ground over the square's edges */
{
    static uint8_t d, e, a, b, p, q, n, m, unseen;
    static uint16_t at;

    for (d = 0; d < 8; d += 2) {
        a = x + DX[d];
        b = y + DY[d];
        if (a >= MAP_W || b >= MAP_H)
            continue;
        at = (uint16_t)b * MAP_W + a;
        n = ground(terrain_map[at]);
        unseen = !inside(a, b) || !bit(seen_bits, at);
        if (unseen && how & HIDDEN)
            continue;
        if (n > 24 && !(how & SEA)) {                   /* the shore: land by that sea */
            for (e = 8; e && n > 24; ) {
                e -= 2;
                p = a + DX[e];
                q = b + DY[e];
                if (p < MAP_W && q < MAP_H)
                    n = ground(terrain_map[(uint16_t)q * MAP_W + p]);
            }
            if (n > 24)
                continue;
        }
        m = n == own || (n > 24 && !(how & OPEN_SEA));
        if (m && !unseen && !(how & HIDDEN))
            continue;
        plat_piece(tx, ty, PIECE_FRINGE + (base_tile[n] << 2) + (d >> 1));
    }
}

/* a sea square with land beside it: bit d of `land` is the neighbour in direction d.  The square has the land's ground, and over it the sea */
static void draw_shore(uint8_t tx, uint8_t ty, uint16_t at, uint8_t land)
{
    static uint8_t q, v, w;
    static uint16_t round;

    q = land & 0xDD;
    v = land & 0x77;
    if (q == 0xC1)
        plat_sprite(tx, ty, PIC_BAY);
    else if (q == 0x1C)
        plat_sprite(tx, ty, PIC_BAY + 3);
    else if (v == 0x70)
        plat_sprite(tx, ty, PIC_BAY + 2);
    else if (v == 0x07)
        plat_sprite(tx, ty, PIC_BAY + 1);
    else {
        round = (uint16_t)land << 2 | land >> 6;        /* three bits for each quarter: the side before its corner, the corner, the side after it */
        for (q = 0; q < 4; q++) {
            plat_piece(tx, ty, PIECE_COAST + (((uint8_t)round & 7) << 2) + q);
            round >>= 2;
        }
    }
    v = terrain_map[at];
    if (!(v & 0x40))
        return;
    v = v & 0x80 ? PIECE_MOUTH : PIECE_MOUTH + 4;
    for (q = 0; q < 4; q++) {                           /* a river ends here */
        round = next_to(at, q << 1);
        w = terrain_map[round];
        if (w & 0x40 && !is_water(round))
            plat_piece(tx, ty, v + q);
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
            if (hidden == 255)                          /* (while a unit slides nothing is discovered: that comes with the next picture of the map) */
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
        if (hidden == 255 && (cuts_seen & SIGHTS) != SIGHTS)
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
        if (i == hidden || uboard[i] == hidden + 1)     /* (and those aboard her) */
            continue;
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
        to = next_to(at, d);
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
            plat_piece(tx, ty, PIECE_ROAD + 1 + d);
    if (!ways)
        plat_piece(tx, ty, PIECE_ROAD);
}

/* draw view cell (tx, ty), which is map square (x, y) */
static uint8_t bare, coarse;                               /* "Show Hidden Terrain": what is under the forests, and nobody there; coarse: no coasts, roads and resources, which are too small to see */

static void draw_square(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint16_t at, uint8_t over, uint8_t flag)
{
    static uint8_t v, k, g, res, d, land, sea;
    static uint16_t to;
    static const uint8_t *p;

    v = terrain_map[at];
    k = v & 31;
    sea = k > 24;
    if (!bit(seen_bits, at)) {                          /* unexplored: "one large ocean" */
        plat_tile(tx, ty, PIC_UNEXPLORED);
        if (coarse || !inside(x, y))
            return;
        p = seen_bits + (at >> 3);                      /* (most often there is nothing near it that has been seen, which is soon found) */
        if (p[-1] | p[0] | p[1] | seen_bits[(at - MAP_W) >> 3] | seen_bits[(at + MAP_W) >> 3])
            fringes(tx, ty, x, y, 255, sea ? SEA | HIDDEN : HIDDEN);
        return;
    }
    g = ground(v);
    if (bare)
        k = g;
    land = 0;
    if (sea && !coarse && inside(x, y))
        for (d = 0; d < 8; d++) {
            to = next_to(at, d);
            if (!is_water(to)) {
                land |= 1 << d;
                if (!(d & 1))
                    g = k = ground(terrain_map[to]);
            }
        }
    plat_tile(tx, ty, base_tile[k]);
    if (!coarse)
        fringes(tx, ty, x, y, g, !sea ? 0 : land ? SEA : SEA | OPEN_SEA);
    if (!sea) {
        if (has_trees(k))
            plat_sprite(tx, ty, PIC_FOREST + join_mask(x, y, at, 0, 0));
        if (bit(plow_bits, at))
            plat_sprite(tx, ty, PIC_PLOWED);
        if (v & 0x20)
            plat_sprite(tx, ty, (v & 0x80 ? PIC_MOUNTAIN : PIC_HILLS) + join_mask(x, y, at, 0xA0, v & 0xA0));
        if (v & 0x40) {
            d = join_mask(x, y, at, 0x40, 0x40);
            plat_sprite(tx, ty, (v & 0x80 ? PIC_RIVER_MAJOR : PIC_RIVER_MINOR) + (d ? d : 15));
        }
    } else if (land)
        draw_shore(tx, ty, at, land);
    if (coarse)
        return;
    res = resource_map[at >> 1];
    if (at & 1)
        res >>= 4;
    res &= 15;
    if (res == LOST_CITY)
        plat_sprite(tx, ty, PIC_LOST_CITY);
    else if (res)
        plat_piece(tx, ty, PIECE_RESOURCE + res - 1);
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

/* The view has moved: what is on the screen is moved along, and what is remembered of it, and only the squares that come into view are new */
static uint8_t left_by, right_by, up_by, down_by;       /* how far the picture goes, in squares: one of each two is 0 */

static void move_table(uint8_t *p, uint8_t w, uint8_t h)
{
    static uint8_t n;
    static uint8_t *from, *to;

    n = h - up_by - down_by;
    from = p + (uint16_t)up_by * w + left_by;
    to = p + (uint16_t)down_by * w + right_by;
    if (down_by) {                                      /* (the last line first) */
        from += (uint16_t)(n - 1) * w;
        to += (uint16_t)(n - 1) * w;
    }
    while (n--) {
        memmove(to, from, w - left_by - right_by);
        if (down_by) {
            from -= w;
            to -= w;
        } else {
            from += w;
            to += w;
        }
    }
}

static void scroll(void)
{
    static uint8_t x, y, n, from, to;
    static uint8_t *p;

    left_by = right_by = up_by = down_by = 0;
    if (vx > was_vx)
        left_by = vx - was_vx;
    else
        right_by = was_vx - vx;
    if (vy > was_vy)
        up_by = vy - was_vy;
    else
        down_by = was_vy - vy;
    if (left_by + right_by >= VIEW_W / 2 || up_by + down_by >= VIEW_H / 2) {
        memset(anew, 1, sizeof anew);
        return;
    }
    from = up_by << 4;
    to = down_by << 4;
    n = VIEW_H * 16 - from - to;
    x = left_by << 4;
    y = right_by << 4;
    if (to)
        while (n--)
            plat_line(x, n, y, to + n);
    else
        for (to = 0; to < n; to++)
            plat_line(x, from + to, y, to);
    move_table(land_was, EDGE_W, EDGE_H);
    move_table(more_was, EDGE_W, EDGE_H);
    move_table(over_was, VIEW_W, VIEW_H);
    move_table(flag_was, VIEW_W, VIEW_H);
    p = anew + 2 * SPOT_W + 2;
    for (y = 0; y < VIEW_H; y++) {
        for (x = 0; x < VIEW_W; x++, p++)
            if (x < right_by || x >= VIEW_W - left_by || y < down_by || y >= VIEW_H - up_by)
                *p = 1;
        p += SPOT_W - VIEW_W;
    }
    if (frame_x != 255) {                               /* (off the screen: below 0 is above the greatest) */
        frame_x += right_by - left_by;
        frame_y += down_by - up_by;
        if (frame_x >= VIEW_W || frame_y >= VIEW_H)
            frame_x = 255;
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
    k = !view_on || nc != was_nc || nv != was_nv;
    memset(anew, k, sizeof anew);
    if (!k && (vx != was_vx || vy != was_vy))
        scroll();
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
    if (hidden != 255)
        return;
    if (sel != 255) {
        frame(ux[sel], uy[sel], 4);                                 /* the selected unit: a gold frame, */
        if (frame_x != 255 && colony_at(ux[sel], uy[sel]) != 255)
            plat_sprite(frame_x, frame_y, picture(sel));            /* and in a town, which would hide him, he stands before it */
    } else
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
            plat_tile(0, SPARE_ROW, PIC_UNEXPLORED);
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

uint8_t in_sight(uint8_t x, uint8_t y) __banked           /* (the map cursor is always in the view) */
{
    return vis_pri[(y - vy) * VIEW_W + (x - vx)] & WATCHED;
}

/* a unit's picture at any pixel, over what is there */
void unit_at(uint8_t x, uint8_t y, uint8_t unit) __banked
{
    static uint8_t what[5];                             /* (as plat_blit() wants it; 32 pictures on a page) */

    unit = picture(unit);
    what[0] = ATLAS_PAGE + (unit >> 5);
    what[1] = 0;
    what[2] = unit & 31;
    what[3] = what[4] = 16;
    plat_blit(x, y, what);
}
