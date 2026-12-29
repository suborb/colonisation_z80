/* Making a new world, and what is worked out from any world's terrain: its regions and where ships may sail.  The rules, with their sources, are in tools/newland.py: tools/play_check.py compares
   this with it.  In code bank K (bank 39) with its buffers. */
#include <string.h>
#include "game.h"

uint8_t wtribe[MAXV];

#pragma codeseg BANK_39
#pragma constseg BANK_39
#pragma bssseg BANK_39
#include "newland_tab.h"
#include "natives0.h"

#define SQUARES (MAP_W * MAP_H)
#define ARCTIC 24
#define OCEAN 25
#define SEA_LANE 26
#define HILLS 1
#define RIVER 2
#define MOUNTAINS 5
#define MAJOR 6
#define BRAVE 19
#define NOWHERE 255
#define CAPITAL 4                       /* v_flags */

extern uint8_t v_flags[], v_size[], v_mission[], v_growth[], v_refused[], v_sold[], v_bought[], t_met[], t_count[];       /* natives.c */
extern int16_t v_anger[], t_anger[];

static uint8_t region[SQUARES];
static uint16_t queue[QUEUE];
static uint8_t moved_x, moved_y;                        /* where the pattern of the prime resources begins */
static uint8_t lx[8], ly[8], hx[CITIES], hy[CITIES];    /* the capitals; the lost cities */
static uint8_t a_x, a_y;                                /* any_land() */
static uint16_t a_at;

static uint8_t up_to(uint8_t n) { return rnd() % n; }

static uint16_t square(uint8_t x, uint8_t y) { return (uint16_t)y * MAP_W + x; }

void name_tribes(void)                                  /* the tribe of each village, by its picture and its flag */
{
    static uint8_t i, t;

    for (i = 0; i < nv; i++) {
        for (t = 0; t < 7 && (tribe_pic[t] != wpic[i] || tribe_flag[t] != wflag[i]); t++)
            ;
        wtribe[i] = t;
    }
}

static uint8_t count[8];

static void begin_village(uint8_t i, uint8_t flags, uint8_t size, uint8_t growth, uint8_t anger)
{
    d_put(v_flags + i, flags);
    d_put(v_size + i, size);
    d_put(v_growth + i, growth);
    d_put((uint8_t *)(v_anger + i), anger);                          /* (their high bytes are 0) */
    d_put(v_mission + i, NOWHERE);
    d_put(v_refused + i, NOWHERE);
    d_put(v_sold + i, NOWHERE);
    d_put(v_bought + i, NOWHERE);
    count[wtribe[i]]++;
}

static void begin_tribes(uint8_t fresh)
{
    uint8_t i;

    for (i = 0; i < 8; i++) {
        d_put(t_count + i, count[i]);
        d_put((uint8_t *)(t_anger + i), fresh ? 0 : t_anger0[i]);
        d_put(t_met + i, fresh ? 0 : t_met0[i]);
        count[i] = 0;
    }
}

void natives_start(void) __banked                                /* America, as the scenario has it */
{
    uint8_t i, n = 0;

    name_tribes();
    for (i = 0; i < nv; i++)
        begin_village(i, v_flags0[i], v_size0[i], v_growth0[i], v_anger0[i]);
    begin_tribes(0);
    for (i = 0; i < nu; i++)                            /* a brave's uspec is the village he is from */
        if (unation[i] == NATIVE)
            uspec[i] = brave_home[n++];
}

static void new_tribes(void)
{
    static uint8_t i, level;

    for (i = 0; i < nv; i++) {
        level = level_of[wtribe[i]];
        if (count[wtribe[i]])
            begin_village(i, 0, 2 * level + 3, 0, 0);
        else
            begin_village(i, CAPITAL, 3 * level + 4, 0, 0);
    }
    begin_tribes(1);
}

void chart(void) __banked
{
    static uint16_t s, a, b, from, to;
    static uint8_t n, d, x, y, nx, ny, water, lane;

    name_tribes();
    memset(region, NOWHERE, SQUARES);
    memset(ocean_bits, 0, BITS);
    n = 0;
    for (s = 0; s < SQUARES; s++) {
        if (region[s] != NOWHERE)
            continue;
        region[s] = n;
        water = is_water_sq(terrain_map[s]);
        lane = 0;
        queue[0] = s;
        from = 0;
        to = 1;
        while (from != to) {
            a = queue[from];
            from = (from + 1) & (QUEUE - 1);
            if ((terrain_map[a] & 31) == SEA_LANE)
                lane = 1;
            y = a / MAP_W;
            x = a - square(0, y);
            for (d = 0; d < 8; d++) {
                nx = x + DX[d];
                ny = y + DY[d];
                if (nx >= MAP_W || ny >= MAP_H)
                    continue;
                b = square(nx, ny);
                if (region[b] == NOWHERE && is_water_sq(terrain_map[b]) == water) {
                    region[b] = n;
                    queue[to] = b;
                    to = (to + 1) & (QUEUE - 1);
                }
            }
        }
        if (lane)
            for (a = 0; a < SQUARES; a++)
                if (region[a] == n)
                    ocean_bits[a >> 3] |= 1 << (a & 7);
        n++;
    }
    for (a = 0; a < SQUARES; a += d) {                  /* (into its page by way of the main memory) */
        d = SQUARES - a > REC_SIZE ? REC_SIZE : SQUARES - a;
        memcpy(rec, region + a, d);
        plat_poke(REGION_PAGE, a, rec, d);
    }
}

static void any_land(void)
{
    do {
        a_x = 2 + up_to(MAP_W - 4);
        a_y = 2 + up_to(MAP_H - 4);
        a_at = square(a_x, a_y);
    } while (is_water_sq(terrain_map[a_at]));
}

static uint8_t spare(uint8_t x, uint8_t y, const uint8_t *xs, const uint8_t *ys, uint8_t n, uint8_t least)      /* are all n places at least so away away? */
{
    static uint8_t a, b;

    while (n--) {
        a = xs[n] > x ? xs[n] - x : x - xs[n];
        b = ys[n] > y ? ys[n] - y : y - ys[n];
        if (a < least && b < least)
            return 0;
    }
    return 1;
}

static void raise_land(void)
{
    static uint16_t left, at;
    static uint8_t x, y, n, i, d, form, last;

    memset(terrain_map, OCEAN, SQUARES);
    form = world_kind[1 + FORM];
    left = land_of[world_kind[1 + MASS]];
    while (left) {
        x = WEST + up_to(EAST - WEST);
        y = NORTH + up_to(SOUTH - NORTH);
        n = steps_of[form] + (rnd() & more_of[form]);
        while (n && left) {
            n--;
            at = square(x, y);
            for (i = 0; i < 3; i++) {
                if (left && terrain_map[at] == OCEAN) {
                    terrain_map[at] = 0;
                    left--;
                }
                at += i ? MAP_W - 1 : 1;
            }
            d = rnd() & 7;
            if (d < 3)
                x++;
            else if (d < 6)
                x--;
            else if (d == 6)
                y++;
            else
                y--;
            if (x < WEST || x > EAST || y < NORTH || y > SOUTH)
                break;
        }
    }
    memset(terrain_map, ARCTIC, MAP_W);
    memset(terrain_map + SQUARES - MAP_W, ARCTIC, MAP_W);
    for (y = 1; y < MAP_H - 1; y++) {
        last = 25;
        for (i = y > 3 ? y - 2 : 1; i <= y + 2 && i <= MAP_H - 2; i++) {
            at = square(MAP_W - 1, i);
            for (x = MAP_W - 1; x > last; x--) {
                if (!terrain_map[at]) {
                    last = x;
                    break;
                }
                at--;
            }
        }
        at = square(0, y);
        for (x = 0; x < MAP_W; x++) {
            if (x < 2 || x >= last + 5)
                terrain_map[at] = SEA_LANE;
            at++;
        }
    }
}

static uint8_t draw_kind(uint8_t belt)
{
    static uint8_t r;
    static const uint8_t *p;

    r = rnd();
    if (r == 255)
        r = 254;
    p = kind_bound + ((uint16_t)belt << 4);
    for (belt = 0; r >= p[belt]; belt++)
        ;
    return belt;
}

static void draw_kinds(void)
{
    static uint8_t x, y, r, k, belt, climate;
    static int8_t away;
    static uint16_t at;

    climate = world_kind[1 + CLIMATE];
    for (y = 1; y < MAP_H - 1; y++) {
        away = y > EQUATOR ? y - EQUATOR : EQUATOR - y;
        away -= 6 * ((int8_t)world_kind[1 + TEMPERATURE] - 1);
        belt = away < 0 ? 0 : (uint8_t)away / 5;
        if (belt > 7)
            belt = 7;
        at = square(2, y);
        for (x = 2; x < MAP_W - 2; x++, at++) {
            if (is_water_sq(terrain_map[at]))
                continue;
            r = rnd();
            k = NOWHERE;
            if (r < 96) {
                if (!is_water_sq(terrain_map[at - 1]))
                    k = terrain_map[at - 1];
            } else if (r < 176 && terrain_map[at - MAP_W] < ARCTIC)
                k = terrain_map[at - MAP_W];
            if (k == NOWHERE) {
                k = draw_kind(belt);
                if (climate != 1 && ((climate ? DRY_KINDS : WET_KINDS) >> k) & 1)
                    k = draw_kind(belt);
            }
            terrain_map[at] = k;
        }
    }
}

static void draw_mountains(uint8_t ridges)
{
    static uint8_t d, n, r, v;
    static uint16_t at, b;

    while (ridges--) {
        any_land();
        at = a_at;
        d = rnd() & 7;
        for (n = 6 + (rnd() & 15); n; n--) {
            v = terrain_map[at];
            if (is_water_sq(v) || v == ARCTIC)
                break;
            r = rnd();
            terrain_map[at] = (v & 31) | (r < 200 ? MOUNTAINS << 5 : HILLS << 5);
            if (!(r & 3)) {
                r = rnd() & 7;
                b = at + DY[r] * MAP_W + DX[r];
                if (terrain_map[b] < ARCTIC)
                    terrain_map[b] |= HILLS << 5;
            }
            r = rnd() & 7;
            if (r == 0)
                d = (d + 1) & 7;
            else if (r == 1)
                d = (d - 1) & 7;
            at += DY[d] * MAP_W + DX[d];
        }
    }
}

static void draw_rivers(uint8_t rivers)
{
    static uint8_t d, n, r, v, best, way, x, y;
    static uint16_t at;

    while (rivers--) {
        any_land();
        best = 13;
        way = NOWHERE;
        for (d = 0; d < 8; d += 2) {
            x = a_x;
            y = a_y;
            for (n = 1; n < best; n++) {
                x += DX[d];
                y += DY[d];
                if (x >= MAP_W || y >= MAP_H)
                    break;
                v = terrain_map[square(x, y)];
                if (v == ARCTIC)
                    break;
                if (is_water_sq(v)) {
                    best = n;
                    way = d;
                    break;
                }
            }
        }
        if (way == NOWHERE || best < 3)
            continue;
        at = a_at;
        for (n = 1; n <= 16; n++) {
            v = terrain_map[at];
            if (is_water_sq(v) && n > 1)
                terrain_map[at] = v | r & 0xC0;         /* (its mouth) */
            if (is_water_sq(v) || v == ARCTIC || (v >> 5 && v >> 5 != HILLS))
                break;
            terrain_map[at] = v | (v >> 5 || n < 6 ? RIVER << 5 : MAJOR << 5);
            r = rnd() & 7;
            d = r == 0 ? (way + 2) & 7 : r == 1 ? (way - 2) & 7 : way;
            r = terrain_map[at];
            at += DY[d] * MAP_W + DX[d];
        }
    }
}

static uint8_t prime_at(uint8_t x, uint8_t y, uint8_t v)
{
    static uint8_t a, b, k, rough, nx, ny;

    k = v & 31;
    if (k == ARCTIC || k == SEA_LANE || !x || x >= MAP_W - 1 || !y || y >= MAP_H - 1)
        return 0;
    rough = (v >> 5) & 1;
    a = x + moved_x;
    if (k < 16 && k & 8 && !rough)
        a -= 4;
    b = y + moved_y;
    if (!((site_bits[(a + 3 * b) & 63] >> (b & 3)) & 1))
        return 0;
    if (rough)
        return v >> 5 == MOUNTAINS ? RES_SILVER : RES_ORE;
    if (k == OCEAN) {
        for (b = 0; b < 5; b++)
            for (a = 0; a < 5; a++) {
                nx = x + a - 2;
                ny = y + b - 2;
                if (nx < MAP_W && ny < MAP_H && !is_water_sq(terrain_map[square(nx, ny)]))
                    return RES_FISH;
            }
        return 0;
    }
    return k & 8 ? forest_prime[k & 7] : open_prime[k & 7];
}

static void draw_resources(void)
{
    static uint8_t x, y, v, n, c, i;
    static uint16_t at;

    at = 0;
    i = 0;
    for (y = 0; y < MAP_H; y++)
        for (x = 0; x < MAP_W; x++) {
            v = terrain_map[at];
            n = c = prime_at(x, y, v);
            if ((v & 31) < 16 && v & 8)
                c = prime_at(x, y, v - 8);
            if (at & 1) {
                resource_map[at >> 1] |= n << 4;
                rec[i++] |= c << 4;
                if (i == 116) {                         /* (two pieces of a map of 2088) */
                    plat_poke(REGION_PAGE, SQUARES + (at >> 1) - 115, rec, 116);
                    i = 0;
                }
            } else {
                resource_map[at >> 1] = n;
                rec[i] = c;
            }
            at++;
        }
}

static uint8_t good(uint8_t x, uint8_t y)
{
    static uint8_t v;

    v = terrain_map[square(x, y)];
    return (v & 31) < ARCTIC && v >> 5 != MOUNTAINS;
}

static void settle_tribes(void)
{
    static uint8_t t, n, x, y, d, reach, gap, home, share;

    nv = 0;
    share = share_of[world_kind[1 + MASS]];
    for (t = 0; t < 8; t++) {
        gap = 16;
        for (;;) {
            any_land();
            if (good(a_x, a_y) && spare(a_x, a_y, lx, ly, t, gap) && spare(a_x, a_y, wx, wy, nv, 2))
                break;
            if (!(rnd() & 7) && gap)
                gap--;
        }
        lx[t] = x = a_x;
        ly[t] = y = a_y;
        home = region[a_at];
        d = villages_of[t] * share >> 3;
        for (n = 0; n < d; n++) {
            if (n) {
                for (reach = 3; reach < 16; ) {
                    x = lx[t] + up_to(2 * reach + 1) - reach;
                    y = ly[t] + up_to(2 * reach + 1) - reach;
                    if (x >= 2 && x < MAP_W - 2 && y >= 2 && y < MAP_H - 2 && good(x, y) && region[square(x, y)] == home && spare(x, y, wx, wy, nv, 2))
                        break;
                    if (!(rnd() & 7))
                        reach++;
                }
                if (reach == 16)
                    break;
            }
            wx[nv] = x;
            wy[nv] = y;
            wpic[nv] = tribe_pic[t];
            wflag[nv] = tribe_flag[t];
            wtribe[nv] = t;
            nv++;
        }
    }
}

static void hide_cities(void)
{
    static uint16_t tries;
    static uint8_t n;
    static uint8_t *p;

    n = 0;
    for (tries = 900; tries; tries--) {
        any_land();
        p = resource_map + (a_at >> 1);
        if (good(a_x, a_y) && !(*p & (a_at & 1 ? 0xF0 : 0x0F)) && spare(a_x, a_y, wx, wy, nv, 2) && spare(a_x, a_y, hx, hy, n, 3)) {
            hx[n] = a_x;
            hy[n] = a_y;
            *p |= a_at & 1 ? LOST_CITY << 4 : LOST_CITY;
            if (++n == CITIES)
                break;
        }
    }
}

void make_world(void) __banked
{
    static uint8_t i;
    static uint16_t land;

    for (i = 0; i < nu; i++) {
        remove_unit(i);
        utype[i] = 0;                                   /* (no place is kept for the braves of the other world) */
    }
    land = land_of[world_kind[1 + MASS]];
    raise_land();
    draw_kinds();
    draw_mountains(land / 32);
    draw_rivers(land / 10);
    chart();
    moved_x = rnd() & 63;
    moved_y = rnd() & 3;
    draw_resources();
    settle_tribes();
    hide_cities();
    new_tribes();
    for (i = 0; i < nv; i++)
        unation[new_unit(BRAVE, wx[i], wy[i], i) - 1] = NATIVE;
}
