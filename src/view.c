/* The map view: terrain with its forests, hills, mountains and rivers, and what stands on it.  All of it, with its variables, is in code bank C (bank 23).  The pictures are the atlas of tools/terrain.py, whose numbers atlas.h (made by tools/mkdata.py) gives. */
#include "game.h"

uint8_t settled(uint8_t x, uint8_t y)            /* a town or village: in the main code, where there is more room */
{
    uint8_t i;

    if (colony_at(x, y) != 255)
        return 1;
    for (i = 0; i < nv; i++)
        if (wx[i] == x && wy[i] == y)
            return 1;
    return 0;
}

static uint8_t ground(uint8_t v)                        /* the kind of terrain without its trees */
{
    v &= 31;
    return v < 24 ? v & 7 : v;
}

static uint8_t has_trees(uint8_t v)
{
    v &= 31;
    return v >= 8 && v < 24 && (v & 7) != 1;
}

#define SPOT_W (VIEW_W + 4)
extern uint8_t anew[];

static void signs_anew(void)                            /* the squares with what signs.c writes: the towns, their names, and the villages */
{
    uint8_t i, x, y;
    uint8_t *p;

    for (i = 0; i < nc + nv; i++) {
        x = (i < nc ? cx[i] : wx[i - nc]) - vx + 3;     /* (a name may come in from the left, or from above) */
        y = (i < nc ? cy[i] : wy[i - nc]) - vy + 1;
        if (x >= VIEW_W + 3 || y >= VIEW_H + 1)
            continue;
        p = anew + (uint16_t)(y + 1) * SPOT_W + x;
        p[-1] = 1;
        if (i < nc) {
            p += SPOT_W - 1;
            p[0] = p[1] = p[2] = p[3] = 1;
        }
    }
}

#pragma codeseg BANK_23
#pragma constseg BANK_23
#pragma bssseg BANK_23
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

static uint8_t is_water(uint16_t at)
{
    uint8_t k = terrain_map[at] & 31;

    return k == 25 || k == 26;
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
   Several things on one square: the highest priority is drawn (a colony, a ship, a village, any other unit; the first at a priority wins). */
static uint8_t vis_over[VIEW_W * VIEW_H], vis_pri[VIEW_W * VIEW_H];     /* the picture of who is there (0: nobody); who he is (below), and in bits 4 to 6 his flag, 1 + the power */
enum { A_UNIT = 1, A_SHIP = 9 };          /* with A_VILLAGE and A_COLONY (the highest is drawn; to the units' and ships' is added what they have been told: orders_of()) */

#define WATCHED 0x80                    /* in vis_pri: the square is in somebody's sight now */

static const uint8_t three[8] = { 7, 14, 28, 56, 112, 224, 192, 128 }, three_on[8] = { 0, 0, 0, 0, 0, 0, 1, 3 };       /* three bits, from bit n on, and what of them is in the next byte */

static void see_near(uint8_t x, uint8_t y, uint8_t what)        /* the nine squares from (x, y) on: what most units and towns see */
{
    static uint8_t n, i, k;
    static uint16_t at;
    static uint8_t *p;

    if (hidden == 255) {
        at = (uint16_t)y * MAP_W + x;
        for (n = 3; n; n--) {
            i = at & 7;
            p = seen_bits + (at >> 3);
            p[0] |= three[i];
            if (i > 5)
                p[1] |= three_on[i];
            at += MAP_W;
        }
    }
    if (what == SEE_ALL)
        return;
    x -= vx;
    y -= vy;
    for (n = 3; n; n--, y++)
        if (y < VIEW_H) {
            p = vis_pri + (y << 4);
            for (i = 3, k = x; i; i--, k++)
                if (k < VIEW_W)
                    p[k] |= WATCHED;
        }
}

/* sight (tools/sight.py): the squares next to (x, y), and as far as r those of its own element (what: SEE_LAND, SEE_SEA), or all */
void see(uint8_t x, uint8_t y, uint8_t r, uint8_t what) __banked
{
    static uint8_t a, b, x0, x1, y1, n, near_y;
    static uint16_t at, m;
    static uint8_t *w;

    if (r == 1 && (uint8_t)(x - 1) < MAP_W - 2 && (uint8_t)(y - 1) < MAP_H - 2) {
        see_near(x - 1, y - 1, what);
        return;
    }
    x0 = x > r ? x - r : 0;
    b = y > r ? y - r : 0;
    x1 = x + r < MAP_W ? x + r : MAP_W - 1;
    y1 = y + r < MAP_H ? y + r : MAP_H - 1;
    for (; b <= y1; b++) {
        at = (uint16_t)b * MAP_W + x0;
        w = 0;                                          /* the view's first square in this row, when it is one of the view's */
        n = b - vy;
        if (n < VIEW_H && what != SEE_ALL)
            w = vis_pri + (n << 4);
        near_y = b + 1 >= y && b <= y + 1;
        for (a = x0; a <= x1; a++, at++) {
            if (what != SEE_ALL && !(near_y && a + 1 >= x && a <= x + 1) && is_water(at) != what)
                continue;
            if (hidden == 255)                          /* (while a unit slides nothing is discovered: that comes with the next picture of the map) */
                seen_bits[at >> 3] |= 1 << (at & 7);
            if (w) {
                n = a - vx;
                if (n < VIEW_W)
                    w[n] |= WATCHED;
            }
        }
    }
}

#define SCOUT 5
#define DE_SOTO 7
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
        if (is_ship(utype[i])) {
            what = SEE_SEA;
            r++;
        } else if (utype[i] == SCOUT)
            r++;
        see(ux[i], uy[i], r, what);
        if (hidden == 255 && (cuts_seen & SIGHTS) != SIGHTS)
            sights(ux[i], uy[i], is_ship(utype[i]));
    }
    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER)
            see(cx[i], cy[i], 1, SEE_LAND);
}

static uint8_t at_x, at_y;                              /* the square of the view for put() */

static uint8_t in_view(uint8_t x, uint8_t y)            /* (left of the view or above it: less than 0, which is more than its size) */
{
    at_x = x - vx;
    if (at_x >= VIEW_W)
        return 0;
    at_y = y - vy;
    return at_y < VIEW_H;
}

static uint16_t signs_were;                              /* signs_sum() */

static void put(uint8_t pri, uint8_t pic, uint8_t flag, uint8_t told)
{
    static uint8_t k, v;

    k = (at_y << 4) + at_x;
    v = vis_pri[k];
    if (pri != A_COLONY && pri != A_VILLAGE)            /* others' units only while they are in sight */
        if (flag != PLAYER + 1 && !(v & WATCHED))
            return;
    if ((v & 15) < pri) {
        vis_pri[k] = (v & WATCHED) | flag << 4 | pri + told;
        vis_over[k] = pic;
    }
}

static void put_unit(uint8_t i)
{
    static uint8_t t, f;

    if (!in_view(ux[i], uy[i]) || i == hidden || (uboard[i] && i != arriving))     /* (nor those aboard a ship, until she has taken them along: only one who steps ashore) */
        return;
    t = utype[i];
    f = flag_of(i);
    put(t >= 13 && t <= 18 ? A_SHIP : A_UNIT, picture(i), f & 7, f >> 3);
}

static void build_overlay(void)
{
    static uint8_t i;

    memset(vis_pri, 0, sizeof vis_pri);
    memset(vis_over, 0, sizeof vis_over);
    hidden -= box_bare;                                 /* (under a question, when that is 1, 255 becomes NO_UNIT, and nothing is discovered: that waits until it is answered) */
    look();
    hidden += box_bare;
    for (i = 0; i < nc; i++)
        if (in_view(cx[i], cy[i]))
            put(A_COLONY, PIC_COLONY, cnation[i] + 1, 0);
    for (i = 0; i < nv; i++)
        if (in_view(wx[i], wy[i]))
            put(A_VILLAGE, PIC_UNITS + wpic[i], wflag[i], 0);
    if (sel != 255)
        put_unit(sel);                                  /* (the first on a square is the one seen: the one to move) */
    for (i = 0; i < nu; i++)
        put_unit(i);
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

static void draw_square(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint16_t at, uint8_t over, uint8_t who)      /* (who: as in vis_pri) */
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
        d = who >> 4 & 7;
        if (d) {
            who &= 15;
            if (who >= A_SHIP)
                who -= A_VILLAGE;
            if (who < A_VILLAGE - 1)
                draw_flag(tx, ty, d | (who - A_UNIT) << 3);
            else
                plat_flag(tx, ty, power_of(d - 1) + FLAG_COLOUR_0);
        }
    }
}

/* Drawing a square takes long, so a square of a map that is still on the screen is drawn again only when it, or one next to it, is not as it was: roads, coasts and forests join. */
#define EDGE_W (VIEW_W + 2)             /* the view and a square round it */
#define EDGE_H (VIEW_H + 2)
#define ROW_WAS (EDGE_W + EDGE_W / 2 + 1)               /* a row of the terrain, and of the resources, two to a byte */
#define BITS_WAS (EDGE_H * MAP_W / 8 + 2)               /* a map of bits, from the first of those squares to the last */
static uint8_t rows_was[EDGE_H * ROW_WAS], bits_was[3 * BITS_WAS], over_was[VIEW_W * VIEW_H], flag_was[VIEW_W * VIEW_H];
#ifdef AQPLUS
extern uint8_t anew[SPOT_W * (VIEW_H + 4)];     /* (panel.c, where there is room) */
#else
uint8_t anew[SPOT_W * (VIEW_H + 4)];
#endif
static uint8_t was_vx, was_vy, was_nc, was_nv, frame_x, frame_y;        /* (the frame: its square in the view) */

static void changed(uint8_t *p)         /* the square and the eight round it; p: the first of them in anew[] */
{
    p[0] = p[1] = p[2] = 1;
    p += SPOT_W;
    p[0] = p[1] = p[2] = 1;
    p += SPOT_W;
    p[0] = p[1] = p[2] = 1;
}

static uint8_t any_differs;

static void differs(uint8_t x, uint8_t y)  /* this square of the map is not as it was */
{
    any_differs = 1;
    x -= vx - 1;
    y -= vy - 1;
    if (x < EDGE_W && y < EDGE_H)
        changed(anew + (uint16_t)y * SPOT_W + x);
}

/* The maps, as they were when the view was drawn, there (was_vx, was_vy): KEEP them, or which squares have CHANGED since?  Whole rows are compared, and looked at more closely only when they differ */
#define KEEP 1
#define CHANGED 0
static const uint8_t *const bit_map[3] = { seen_bits, plow_bits, road_bits };

static void maps(uint8_t keep)
{
    static uint8_t x, x0, y, y1, n, k, i, d;
    static uint16_t at, first;
    static uint8_t *p;
    static const uint8_t *q;

    x0 = was_vx ? was_vx - 1 : 0;
    n = was_vx + VIEW_W < MAP_W ? was_vx + VIEW_W + 1 - x0 : MAP_W - x0;
    y = was_vy ? was_vy - 1 : 0;
    y1 = was_vy + VIEW_H < MAP_H ? was_vy + VIEW_H + 1 : MAP_H;
    first = at = (uint16_t)y * MAP_W + x0;
    p = rows_was;
    for (; y < y1; y++) {
        q = terrain_map + at;
        if (keep)
            memcpy(p, q, n);
        else if (memcmp(p, q, n))
            for (x = 0; x < n; x++)
                if (p[x] != q[x])
                    differs(x0 + x, y);
        p += EDGE_W;
        q = resource_map + (at >> 1);
        k = ((at + n - 1) >> 1) - (at >> 1) + 1;
        if (keep)
            memcpy(p, q, k);
        else if (memcmp(p, q, k))
            for (x = 0; x < k; x++)
                if (p[x] != q[x]) {
                    d = x0 + (x << 1) - (at & 1);
                    differs(d, y);
                    differs(d + 1, y);
                }
        p += ROW_WAS - EDGE_W;
        at += MAP_W;
    }
    k = ((at - MAP_W + n - 1) >> 3) - (first >> 3) + 1;
    p = bits_was;
    for (i = 0; i < 3; i++) {
        q = bit_map[i] + (first >> 3);
        if (keep)
            memcpy(p, q, k);
        else if (memcmp(p, q, k))
            for (x = 0; x < k; x++) {
                d = p[x] ^ q[x];
                for (at = ((first >> 3) + x) << 3; d; d >>= 1, at++)
                    if (d & 1)
                        differs(at % MAP_W, at / MAP_W);
            }
        p += BITS_WAS;
    }
}

static void compare(void)               /* who stands there */
{
    static uint8_t x, y, v, m;
    static uint8_t *p, *over, *flag;
    static const uint8_t *q, *r;

    p = anew + SPOT_W + 1;
    over = over_was;
    flag = flag_was;
    q = vis_over;
    r = vis_pri;
    for (y = VIEW_H; y; y--) {
        if (memcmp(over, q, VIEW_W) || memcmp(flag, r, VIEW_W))
            for (x = 0; x < VIEW_W; x++) {
                v = q[x];
                m = r[x];
                if (v != over[x] || (m ^ flag[x]) & 0x7F)
                    changed(p + x);
                over[x] = v;
                flag[x] = m;
            }
        over += VIEW_W;
        flag += VIEW_W;
        q += VIEW_W;
        r += VIEW_W;
        p += SPOT_W;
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
#ifdef PLAT_MOVE
    plat_move(x, from, y, to, n);
#else
    if (to)
        while (n--)
            plat_line(x, n, y, to + n);
    else
        for (to = 0; to < n; to++)
            plat_line(x, from + to, y, to);
#endif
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

static void selected(uint8_t on)        /* his square: with him, or without: the ground, the town he stands in, or the ship he is aboard */
{
    static uint8_t x, y, k, over;

    x = ux[sel];
    y = uy[sel];
    k = (frame_y << 4) + frame_x;
    over = vis_over[k];
    if (uboard[sel]) {
        if (on)
            over = picture(sel);
    } else if (colony_at(x, y) != 255)
        on |= 2;
    else if (!on)
        over = 0;
    draw_square(frame_x, frame_y, x, y, (uint16_t)y * MAP_W + x, over, vis_pri[k]);
    signs(frame_x, frame_y, over, vis_pri[k]);
    if (on == 3)
        plat_sprite(frame_x, frame_y, picture(sel));
    plat_cursor(frame_x, frame_y, 4);
}

#ifdef AQPLUS
extern uint8_t panel_new;
static uint8_t view_kept, some_hidden;  /* the last thing drawn here was this view */
#define MAP_BEGUN plat_mark = 1
#define MAP_DONE plat_mark = 0x81
#else
#define MAP_BEGUN
#define MAP_DONE
#endif

void draw_view(void) __banked
{
    static uint8_t tx, ty, k;
    static uint16_t at;
    static const uint8_t *p;

    box_up = 0;
    if (quiet) {
        build_overlay();
        return;
    }
    k = !view_on || nc != was_nc || nv != was_nv;
#ifdef AQPLUS
    if (k && view_kept && panel_on && !panel_new && !bare && nc == was_nc && nv == was_nv && vx == was_vx && vy == was_vy)
        k = 0;                                          /* (it is there still, but for the squares that a box was over) */
    view_kept = panel_on && !bare;
    plat_mark = 1;
#endif
    memset(anew, k, sizeof anew);
    any_differs = k;
#ifdef AQPLUS
    some_hidden = 0;
    if (!k && !view_on)
        some_hidden = plat_hidden(anew + 2 * SPOT_W + 2);
#endif
    if (!k && (vx != was_vx || vy != was_vy)) {
        any_differs = 1;
        scroll();                                       /* (first: where the video chip does it, the rest goes on meanwhile) */
    }
    build_overlay();
    if (!k)
        maps(CHANGED);                                  /* (where the view was) */
    was_vx = vx;
    was_vy = vy;
    was_nc = nc;
    was_nv = nv;
    if (any_differs)
        maps(KEEP);
    compare();
    at = signs_sum();
#ifdef AQPLUS
    if (some_hidden || at != signs_were)                 /* (a name may have been under the box in part) */
#else
    if (at != signs_were)
#endif
        signs_anew();
    signs_were = at;
    if (frame_x != 255)
        anew[(uint16_t)(frame_y + 2) * SPOT_W + frame_x + 2] = 1;
    frame_x = 255;
    at = (uint16_t)vy * MAP_W + vx;
    p = anew + 2 * SPOT_W + 2;
    k = 0;
    for (ty = 0; ty < VIEW_H; ty++) {
        for (tx = 0; tx < VIEW_W; tx++, k++)
            if (*p++) {
                draw_square(tx, ty, vx + tx, vy + ty, at + tx, vis_over[k], vis_pri[k]);
                if (!bare)
                    signs(tx, ty, vis_over[k], vis_pri[k]);
            }
        p += SPOT_W - VIEW_W;
        at += MAP_W;
    }
    if (hidden != 255) {
        MAP_DONE;
        return;
    }
    if (sel != 255) {
        frame(ux[sel], uy[sel], 4);                                 /* the selected unit: a gold frame, */
        if (frame_x != 255 && colony_at(ux[sel], uy[sel]) != 255)
            plat_sprite(frame_x, frame_y, picture(sel));            /* and in a town, which would hide him, he stands before it */
        if (frame_x != 255 && uboard[sel])
            selected(1);                                            /* (aboard: he is seen, not the ship) */
    } else
        frame(curx, cury, INK);                                     /* the map cursor: a white frame */
    MAP_DONE;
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
    plat_panel(1);
    plat_fill(0, 0, 0, 192, BLACK);
#ifndef AQPLUS
    wood_line(0, 2 * VIEW_H, 64, 2, PAPER);
#endif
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
void draw_land(uint8_t k, uint8_t d) __banked           /* the town's screen: a square round it, or (8) its own, half as large again, as on the Amiga */
{
    uint8_t x = cx[k], y = cy[k], to_x = 24, to_y = 40;

    if (d < 8) {
        x += DX[d];
        y += DY[d];
        to_x += 24 * DX[d];
        to_y += 24 * DY[d];
    }
    draw_square(0, SPARE_ROW, x, y, (uint16_t)y * MAP_W + x, d < 8 ? 0 : PIC_COLONY, 0);
#ifdef AQPLUS
    plat_fill(to_x, to_y, 24, 24, BLACK);               /* (the letters that were there) */
#endif
    plat_grow(to_x, to_y);
}

void blink(uint8_t on) __banked         /* only his square is drawn, and the map stays as it is */
{
    if (!view_on || frame_x == 255 || sel == 255)
        return;
    MAP_BEGUN;
    selected(on);
    MAP_DONE;
    view_on = 1;
}

uint8_t in_sight(uint8_t x, uint8_t y) __banked           /* (the map cursor is always in the view) */
{
    return vis_pri[(y - vy) * VIEW_W + (x - vx)] & WATCHED;
}
