/* The natives: visits to their villages, how angry a tribe is, what braves bring to the player's towns.  The rules and where they come from are in tools/natives.py:
   tools/play_check.py compares this with it.  All of it, with its variables, is in code bank D (bank 31).
   (A file's variables all go to its last bssseg: what others use of them is in visit.c, which draws the visits; combat.c gets at the villages and tribes with d_get() ...)
   Many variables are static because that makes much smaller code on the Z80. */
#pragma codeseg BANK_31
#pragma constseg BANK_31
#pragma bssseg BANK_31
#include "game.h"
#include "atlas.h"
#include "art_ids.h"
#include "visit.h"
#include "tribes.h"
#include "natives.h"
#include "sight.h"

#define PAID 16                         /* v_flags: it has paid tribute */
#define TAUGHT 2                        /* v_flags */
#define CAPITAL 4
#define SPOKE 8
#define TORIES 32                        /* its tribe is with the King */
#define BRAVE 19                         /* and armed, mounted, both */

uint8_t v_flags[MAXV], v_size[MAXV], v_mission[MAXV], v_growth[MAXV], v_refused[MAXV], v_sold[MAXV], v_bought[MAXV];
int16_t v_anger[MAXV];
int16_t t_muskets[8], t_herds[8], t_horses[8], t_drift[128], t_calm[8], t_anger[8];
uint8_t brave_mood[8];                 /* what a tribe has done this turn: 1 demanded, 2 been friendly */
uint8_t t_met[8], t_count[8];                          /* (t_met: bit 0 met; the rest the squares of land it has sold us, pioneer.c) */
static int16_t n_sell[16], n_buy[16];                   /* supply(): what the village has and needs of each good */
static uint8_t n_order[16];                             /* sort_goods() */
static uint8_t used[25];
static uint8_t n_vil, n_hold, n_disc;                   /* the visit: the rest of it is in visit.h */
static int16_t n_mood;

static uint8_t factor(uint8_t tribe) { return t_anger[tribe] >= 75 ? 3 : t_anger[tribe] / 25; }

static int16_t at_least(int16_t n, int16_t low) { return n < low ? low : n; }

static uint8_t gap(uint8_t a, uint8_t b) { return a > b ? a - b : b - a; }

/* ---- what a village has and needs ---- */
static void supply(uint8_t v)
{
    static uint8_t x, y, r, d, i, k, tribe, level, sea, s1, mountains, hills, cold_forest, deep, cold, warm, food, sugar, cotton, tobacco, ore, s0, b0;
    static int16_t a, b, drift;
    static int8_t dx, dy;

    tribe = wtribe[v];
    level = tribe_level[tribe];
    s1 = v_size[v] + 1;
    sea = mountains = hills = cold_forest = deep = cold = warm = food = sugar = cotton = tobacco = ore = 0;

    for (i = 0; i < 25; i++)
        used[i] = 0;
    for (k = 0; k < nc; k++)                            /* the squares colonies use are not theirs */
        if (gap(cx[k], wx[v]) <= 3 && gap(cy[k], wy[v]) <= 3) {
            load_colony(k);
            for (d = 0; d < 9; d++) {
                dx = cx[k] - wx[v];
                dy = cy[k] - wy[v];
                if (d < 8) {
                    if (rec[R_FIELD + d] == NONE)
                        continue;
                    dx += DX[d];
                    dy += DY[d];
                }
                if (dx >= -2 && dx <= 2 && dy >= -2 && dy <= 2)
                    used[(dy + 2) * 5 + dx + 2] = 1;
            }
        }
    for (i = 0; i < 25; i++) {
        x = wx[v] + i % 5 - 2;
        y = wy[v] + i / 5 - 2;
        if (used[i] || x < 1 || x >= MAP_W || y < 1 || y >= MAP_H)
            continue;
        r = terrain_map[(uint16_t)y * MAP_W + x];
        d = r >> 5;
        r &= 31;
        if (r == 24)
            cold += 4;
        else if (r > 24) {
            for (sea += level + 1; sea >= 3; sea -= 3)
                food += 2;
        } else if (d == 5)
            mountains++;
        else if (d == 1 || d == 3)
            hills++;
        else {
            r &= 15;
            if (r >= 8) {
                food++;
                if (r >= 11) {
                    deep++;
                    warm++;
                    if (r == 13)
                        sugar += 2;
                    else if (r == 12)
                        tobacco += 2;
                    else if (r == 11)
                        cotton += 2;
                } else {
                    cold_forest++;
                    cold += 2;
                }
            } else {
                r *= 7;
                sugar += open_land[r];
                tobacco += open_land[r + 1];
                cotton += open_land[r + 2];
                ore += open_land[r + 3];
                food += open_land[r + 4];
                cold += open_land[r + 5];
                warm += open_land[r + 6];
            }
        }
    }
    for (i = 0; i < 16; i++)
        n_sell[i] = n_buy[i] = 0;
    n_sell[0] = (level + s1) * food / (7 - level);
    n_buy[0] = level > 1 ? s1 * s1 * 2 : s1 * s1 * 4;
    if (level >= 2)
        n_sell[7] = t_silver[tribe] / t_count[tribe] + mountains * (level > 2 ? 8 : 4);
    if (level >= 1)
        n_sell[6] = hills * 2 + mountains + ore;
    n_sell[4] = (cold_forest * 2 + deep / 2) / (level + 1);
    n_sell[12] = (level + n_sell[4]) * 2 / 4 * 2;
    n_sell[3] = cotton;
    n_sell[2] = tobacco;
    n_sell[1] = sugar;
    n_sell[11] = (level + cotton) * 2 / 4 * 2;
    n_buy[11] = (level + s1) * s1 + warm / 2 + cold;
    n_buy[3] = n_sell[11] + warm;
    n_buy[2] = (6 - level) * s1 + cold * 2 + 5;
    n_buy[10] = s1 * 4 + (5 - level) * 2 + 4;
    n_buy[12] = cold * 8 + n_sell[4];
    n_buy[9] = s1 * 4 + level * 8 + warm * 2;
    n_buy[13] = (level + 2) * (s1 + 3) + 8;
    a = level * s1;
    for (b = cold / 2 + 1; b > 0 && a && a < 50; b--)
        a += a;
    n_buy[14] = a;
    n_buy[15] = (7 - level - t_muskets[tribe]) * 4;
    n_sell[8] = t_horses[tribe] / (t_count[tribe] / 2 + 1);
    n_buy[8] = (9 - level - t_herds[tribe]) * 4;
    for (i = 0; i < 16; i++) {
        a = n_buy[i] > 50 ? 50 : at_least(n_buy[i], 0);
        b = n_sell[i];
        if (v_flags[v] & CAPITAL) {
            if (i < 8)
                a += a;
            else if (i >= 13)
                a += a / 2;
            if (i >= 7)
                b += b;
        }
        s0 = b > 0;
        b0 = a > 0;
        drift = t_drift[tribe * 16 + i];
        if (drift > 0)
            a -= (drift + 50) / 100 * 2;
        else if (drift < 0)
            b += (drift + 50) / 100 * 2;
        n_sell[i] = at_least(b - (a >> 1), s0);
        n_buy[i] = at_least(a - (b >> 1), b0);
    }
}

static void sort_goods(int16_t *by)                     /* n_order: the goods from the least; equal ones keep their order */
{
    uint8_t i, j;

    for (i = 0; i < 16; i++) {
        for (j = i; j && by[n_order[j - 1]] > by[i]; j--)
            n_order[j] = n_order[j - 1];
        n_order[j] = i;
    }
}

static void trade_lists(uint8_t v)                      /* they do not buy what they have most of */
{
    supply(v);
    if (n_sell[0] > 0)
        n_buy[0] = 0;
    n_sell[0] = 0;
    sort_goods(n_sell);
    n_buy[n_order[15]] = n_buy[n_order[14]] = n_buy[n_order[13]] = 0;
}

static void find_wants(uint8_t v)                       /* what they need most, for what they say; it uses up n_buy and n_order */
{
    if (v_sold[v] != NONE)
        n_buy[v_sold[v]] = 0;
    if (v_bought[v] != NONE)
        n_buy[v_bought[v]] = 0;
    sort_goods(n_buy);
    n_wants[0] = n_order[15];
    n_wants[1] = n_order[14];
    n_wants[2] = n_order[13];
}

static uint8_t skill(uint8_t v)                         /* what the village teaches: always the same draw */
{
    uint8_t s, i, x, y, level = tribe_level[wtribe[v]], water = 0;
    uint16_t was = rng;
    int16_t roll = 0;

    supply(v);
    n_sell[8] = 0;
    if (level < 1) {
        n_sell[12] = n_sell[6] = 0;
        n_sell[0] >>= 1;
    }
    if (level < 2) {
        n_sell[11] = n_sell[10] = n_sell[7] = 0;
        n_sell[0] -= n_sell[0] >> 2;
    }
    if (level < 3)
        n_sell[9] = 0;
    else
        n_sell[7] += n_sell[7] >> 1;
    for (i = 0; i < 16; i++)
        roll += n_sell[i];
    rng = ((uint16_t)wy[v] << 8 | wx[v]) ^ 0x5A5A;
    rnd();
    roll = range(1, at_least(roll, 1));
    for (s = 0; s < 15 && roll > n_sell[s]; s++)
        roll -= n_sell[s];
    if (s == 4 && (wx[v] + wy[v]) % 3 == 0)
        s = 22;                                         /* a scout */
    if (s == 0) {
        for (i = 0; i < 25; i++) {
            x = wx[v] + i % 5 - 2;
            y = wy[v] + i / 5 - 2;
            if (i != 0 && i != 4 && i != 20 && i != 24 && x < MAP_W && y < MAP_H && is_water_sq(terrain_map[(uint16_t)y * MAP_W + x]))
                water++;
        }
        if (range(1, 20) < water)
            s = 8;                                      /* a fisherman */
    }
    rng = was;
    return s;
}

/* ---- anger ---- */
static uint8_t ours(uint8_t v) { return !(v_mission[v] & 15); }         /* has the player a mission there?  (NONE is 255) */

void offend(uint8_t tribe, int16_t delta) __banked        /* the tribe is angrier (or, below 0, less) */
{
    uint8_t v;
    int16_t was = t_anger[tribe], now, top;

    if (delta > 0)
        delta = eased(delta);
    now = at_least(was + delta, 0);
    if (now > 100)
        now = 100;
    t_anger[tribe] = now;
    if (now == 100 && t_met[tribe]) {
        if (range(0, 10) <= DIFFICULTY + 1)             /* they burn the missions */
            for (v = 0; v < nv; v++)
                if (wtribe[v] == tribe && ours(v))
                    v_mission[v] = NONE;
    } else if (delta < 0 && was / 5 != (now > 99 ? 99 : now) / 5) {
        top = now < 50 ? 32 : 96;
        for (v = 0; v < nv; v++)
            if (wtribe[v] == tribe && v_anger[v] > top)
                v_anger[v] = top;
    }
}

static void village_turn(uint8_t v, uint8_t t)
{
    uint8_t i, q, by, capital = (v_flags[v] & CAPITAL) != 0, level = tribe_level[t];
    int16_t c;

    if (!(v_flags[v] & 1) && v_size[v] < level * 2 + 3 + (capital ? level + 1 : 0)) {          /* (1: it brings up a brave instead, combat.c) */
        v_growth[v] += v_size[v];
        if (v_growth[v] >= 20) {
            v_growth[v] = 0;
            v_size[v]++;
        }
    }
    if (t_met[t]) {
        q = factor(t);
        q *= q;
        for (i = 0; i <= q; i++)
            if (range(0, 12 - q) == 0)
                t_calm[t]++;
    }
    by = anger_by(v);
    if (ours(v)) {
        c = v_mission[v] & EXPERT ? 4 : 1;
        c <<= capital;
        if (has_father(LAS_CASAS))
            c += c;
        if (has_father(SEPULVEDA))
            c >>= 1;
        t_calm[t] += c;
        v_anger[v] = at_least(v_anger[v] - 3 * c, 0);
    }
    if (by == PLAYER) {
        c = n_strength << capital;
        t_calm[t] -= c;
        if (ours(v))
            c >>= 1;
        v_anger[v] += c + t_anger[t] / 5;
    }
    mark_village(v, by);
    while (t_calm[t] >= 8) {
        t_calm[t] -= 8;
        offend(t, -1);
    }
    while (t_calm[t] <= -8) {
        t_calm[t] += 8;
        offend(t, 1);
    }
}

/* ---- a tribe and its braves (braves.c, demand.c) ---- */
void new_moods(void)                                    /* of the turn that begins; and in the War of Independence tribes may side with the King, who arms them */
{
    static uint8_t t, v, n, was;
    static int16_t a;

    for (t = 0; t < 8; t++)
        brave_mood[t] = 0;
    if (rebellion != 1)
        return;
    for (t = 0; t < 8; t++) {
        a = t_anger[t];
        n = t_count[t];
        if (!n || !(t_met[t] & 1) || a < 25)
            continue;
        for (v = 0; wtribe[v] != t || wx[v] == 255; v++)
            ;
        if (v_flags[v] & TORIES || range(1, 400) > a || range(0, 10 - 2 * DIFFICULTY))
            continue;
        offend(t, 100);
        for (; v < nv; v++)
            if (wtribe[v] == t && wx[v] != 255) {
                v_flags[v] |= TORIES;
                was = v_mission[v];
                if (was != NONE && !(was & 15))
                    v_mission[v] = NONE;
            }
        a = t_muskets[t];
        t_muskets[t] = 4 * (a > n ? a : n);
        a = t_herds[t];
        if (a > n)
            a = n;
        if (a < 1)
            a = 1;
        t_herds[t] = a;
        t_horses[t] = 25 * a;
        tell_tale(TALE_GRUDGE, t, NONE);
    }
}

void calm_down(uint8_t t, uint8_t much) __banked /* an offer soothes them, and down to 70 at least */
{
    while (t_anger[t] - much > 70)
        much += 5;
    offend(t, -(int16_t)much);
}

uint8_t arms_himself(uint8_t i, uint8_t t) __banked      /* in his own village */
{
    static uint8_t done;

    done = 0;
    if ((utype[i] - BRAVE) % 2 == 0 && t_muskets[t] > 0) {
        utype[i]++;
        if (!range(0, DIFFICULTY))
            t_muskets[t] -= 1;
        done = 1;
    }
    if (utype[i] < BRAVE + 2 && t_horses[t] >= 25) {
        utype[i] += 2;
        t_horses[t] -= 25;
        done = 1;
    }
    return done;
}

void natives_turn(void) __banked
{
    uint8_t t, v, i, step;
    int16_t pop, *d;

    new_moods();
    colony_worths();
    for (t = 0; t < 8; t++) {
        if (t_muskets[t] < 0)
            t_muskets[t] = 0;
        pop = 0;
        for (v = 0; v < nv; v++)
            if (wtribe[v] == t && wx[v] != 255) {      /* (255: burnt) */
                village_turn(v, t);
                pop += v_size[v];
            }
        step = tribe_level[t] + 1;
        d = t_drift + t * 16;
        for (i = 0; i < 16; i++, d++)
            if (*d > 0)
                *d = at_least(*d - step, 0);
            else if (*d < 0)
                *d = *d + step > 0 ? 0 : *d + step;
        if (t_herds[t]) {
            t_horses[t] += t_herds[t];
            if (t_horses[t] > 2 * pop + 50)
                t_horses[t] = 2 * pop + 50;
        }
    }
}

uint8_t meet(uint8_t v) __banked                        /* village v's tribe meets us, at p_unit, p_first: is it the first time?  They ask for peace (pipe.c) */
{
    static uint8_t t;

    t = wtribe[v];
    if (t_met[t])
        return 0;
    cut(t ? t == 1 ? CUT_AZTEC : CUT_NATIVES : CUT_INCA);
    t_met[t] = 1;
    if (t_anger[t] > 20)
        t_anger[t] = 20;
    brave_mood[t] = 2;
    plea = WELCOME;
    p_village = v;
    p_sum = t_count[t];
    return 1;
}

/* ---- a brave comes to one of the player's towns ---- */
static void town_news(uint8_t kind, uint8_t k, uint8_t arg)
{
    ev_count++;
    if (kind > ev_kind) {
        ev_kind = kind;
        ev_col = k;
        ev_arg = arg;
    }
}

void temper(void) __banked                                       /* how a tribe takes what tribes.c says has happened: p_delta */
{
    if (p_delta == DEFIED) {
        v_anger[p_village] += 128;
        return;
    }
    offend(wtribe[p_village], p_delta);
    v_anger[p_village] = p_delta < 0 ? 0 : v_anger[p_village] + 32;
}

uint8_t level_of(uint8_t t) __banked { return tribe_level[t]; }

uint8_t greeted(uint8_t v, uint8_t k) __banked
{
    p_unit = cx[k];
    p_first = cy[k];
    return meet(v);
}

int16_t food_lacks(uint8_t v) __banked
{
    supply(v);
    return n_buy[0] - n_sell[0];
}

void brave_gives(uint8_t v, uint8_t k, uint8_t fed) __banked
{
    static uint8_t t, level, at, g;
    static int16_t cap, n;

    t = wtribe[v];
    level = tribe_level[t];
    v_anger[v] = 0;
    if (ours(v) && range(0, 15) < (level + 2) * (v_mission[v] & EXPERT ? 2 : 1)) {
        if (new_unit(0, cx[k], cy[k], CONVERT)) {
            town_news(EV_CONVERT, k, 0);
            tell_later(EV_CONVERT, k, t, 0);
        }
        return;
    }
    supply(v);
    load_colony(k);
    if (!fed && n_sell[0] > n_buy[0] && stock(0) <= 25) {
        tell_gift(0, 75 - stock(0), k, t);
        put16(R_GOODS, 75);
        save_colony();
        town_news(EV_GIFT, k, 0);
        return;
    }
    cap = 100 + 100 * rec[R_WAREHOUSES];
    n_sell[0] = 0;
    for (g = 1; g < 16; g++)
        if ((int16_t)stock(g) > cap - 10)
            n_sell[g] = 1;
    sort_goods(n_sell);
    at = 16 - range(1, 3);
    while (n_order[at] == 0 || (n_order[at] == 7 && level < 2))
        at--;
    g = n_order[at];
    n = n_sell[g] + 5;
    if (n > 100 / (bid(g) + 1))
        n = 100 / (bid(g) + 1);
    n = at_least(n, 5);
    if (n > cap - (int16_t)stock(g))
        n = cap - stock(g);
    n = at_least(n, 2);
    add_stock(g, n);
    save_colony();
    town_news(EV_GIFT, k, g);
    tell_gift(g, n, k, t);
}

/* ---- the player's unit in a village ---- */
static void screen(uint8_t what, uint8_t lines)
{
    uint8_t t = wtribe[n_vil];

    visit = what;
    n_pick = 0;
    n_tribe = t;
    n_mission = v_mission[n_vil] == NONE ? 0 : (v_mission[n_vil] & 15) + 1;
    n_feel = factor(t);
    if (!n_feel && v_anger[n_vil] >= 128)
        n_feel = 1;
    n_lines = lines;
}

static void say(uint8_t what, uint8_t arg)
{
    n_said = what;
    n_arg = arg;
    screen(SAID, 1);
}

static uint8_t what_can(uint8_t type)
{
    return type == 0 || type == 2 ? LIVE : type == 5 ? CHIEF : type == 3 ? FOUND : type == 12 || is_ship(type) ? TRADE : 0;
}

void enter_village(uint8_t i, uint8_t v) __banked
{
    uint8_t t = wtribe[v];

    p_unit = ux[i];
    p_first = uy[i];
    if (!is_ship(utype[i]) && meet(v))
        return;
    umoves[i] = 0;
    n_unit = i;
    n_vil = v;
    cut(CUT_VILLAGE);
    if (is_ship(utype[i])) {
        if (!t_met[t]) {
            say(NOT_MET, 0);
            return;
        }
        if (t_anger[t] >= 75 || v_anger[v] >= 64) {
            say(MAD_AT_SHIPS, 0);
            return;
        }
    }
    n_can = what_can(utype[i]);
    if (n_can == FOUND) {                               /* a missionary: tribes.c */
        plea = MISSIONS;
        p_unit = i;
        p_village = v;
        return;
    }
    screen(GREET, n_can == CHIEF ? 3 : n_can ? 2 : 1);  /* (a scout may also demand tribute) */
}

static uint8_t hold_at(uint8_t n) { return hold_of(n_unit, n); }

static int16_t part(int16_t price, uint8_t tons) { return (int32_t)price * tons / 100; }

static void offer_hold(void)                            /* what they pay for a hold */
{
    uint8_t t = wtribe[n_vil], h = hold_at(n_hold), g = hold_good[h], roll;
    int16_t bonus, b, price;

    trade_lists(n_vil);
    n_good = g;
    n_tons = hold_tons[h];
    b = n_buy[g];
    if (g == v_sold[n_vil] || g == v_bought[n_vil] || !b) {
        find_wants(n_vil);
        say(NO_NEED, 0);
        return;
    }
    if (g == v_refused[n_vil]) {
        say(NO_MORE, 0);
        return;
    }
    roll = range(1, 5);
    bonus = g > 8 ? 7 : 6;
    n_disc = factor(t) * 2;
    if (g == 13)
        bonus -= range(0, 7);
    else if (g == 14)
        bonus++;
    else if (g == 15) {
        bonus += 12 - t_muskets[t];
        n_disc = 0;
    } else if (g == 8) {
        bonus += 10 - t_herds[t];
        n_disc = 0;
    }
    if (b >= 20)
        n_disc >>= 1;
    price = at_least(b * (4 - DIFFICULTY + bonus + roll - n_disc) * 2, 0) + roll * 5;
    n_price = at_least(part(price, n_tons) / 2, 1);
    n_arg = b;
    b += 4 - n_disc;
    n_kind = at_least(b, 0) / 10;
    if (n_kind > 3)
        n_kind = 3;
    n_mood = (b >> 2) + range(0, 1) - 4;
    n_limit = (n_arg + 1) * 4 + n_price;
    n_round = 0;
    b = n_arg;
    screen(SELL, 4);
    n_arg = b;
}

static void trade(void)
{
    n_hold = 0;
    if (hold_at(0) == 255) {
        trade_lists(n_vil);
        find_wants(n_vil);
        say(EMPTY, 0);
    } else if (hold_at(1) != 255) {
        for (n_lines = 2; hold_at(n_lines) != 255; n_lines++)
            ;
        screen(HOLD, n_lines + 1);
    } else
        offer_hold();
}

static void drive_in(void)                              /* a wagon train comes to a tribe that is very angry: TABLE (hunk 89 +$39FA) */
{
    int16_t anger = t_anger[wtribe[n_vil]], roll;

    if (anger < 75) {
        trade();
        return;
    }
    roll = range(0, 500);
    if (roll <= anger) {
        lose_unit(n_unit);
        say(WAGON_LOST, 0);
    } else
        say(roll <= 2 * anger ? NO_TRADE : GRUDGED, 0);
}

static void soothe(uint16_t much)
{
    v_anger[n_vil] = n_tons == 100 ? 0 : at_least(v_anger[n_vil] - much, 0);
}

static void sell_key(uint8_t choice)                    /* 0 accept, 1 ask for more, 2 give it, 3 leave */
{
    uint8_t t = wtribe[n_vil], g = n_good, i, k;
    int16_t n;

    if (choice == 3) {
        visit = 0;
        return;
    }
    if (choice == 1) {
        if (n_mood > 0 && range(1, n_mood * 8) > DIFFICULTY) {
            n_mood--;
            n = range((n_arg >> 1) + 1, n_arg * 2 + 1);
            n_price += at_least(part(n, n_tons), 1);
            if (n_price >= n_limit)
                n_limit = n_price + 10;
            n_round = 1;
            screen(SELL, 3);
        } else {
            v_refused[n_vil] = g;
            offend(t, (n_disc >> 1) + 1);
            say(HAGGLED, 0);
        }
        return;
    }
    nhold--;
    for (i = hold_at(n_hold); i < nhold; i++) {
        hold_ship[i] = hold_ship[i + 1];
        hold_good[i] = hold_good[i + 1];
        hold_tons[i] = hold_tons[i + 1];
    }
    v_refused[n_vil] = NONE;
    v_sold[n_vil] = g;
    n = (n_tons >= 25) + (n_tons >= 50);                /* how much better armed or mounted they are */
    if (choice == 0) {
        gold += n_price;
        t_drift[t * 16 + g] += n_tons;
        if (n_mood > 0) {
            offend(t, -2 * n_mood);
            soothe(n_tons);
        }
    } else {
        n = 1;
        if (n_mood >= 0) {
            offend(t, -4 * (n_mood + 1));
            soothe(n_tons * 2);
        }
    }
    if (g == 15)
        t_muskets[t] += n;
    if (g == 8) {
        t_horses[t] += n_tons >> 2;
        t_herds[t] += n;
    }
    if (!free_holds(n_unit)) {
        say(DONE, 0);
        return;
    }
    trade_lists(n_vil);
    for (i = 16, k = 0; k < 3; ) {                      /* three of the goods they have most of, but no food, muskets, tools or trade goods */
        g = n_order[--i];
        if (g == 0 && i >= 13)
            g = 12;
        if (g && g < 13)
            n_offer[k++] = g;
    }
    screen(BUY_WHICH, 4);
}

static void price_of(uint8_t g)                         /* what they ask: for as many tons as you brought, a ship a quarter of that */
{
    uint8_t t = wtribe[n_vil];
    int16_t have, price = 200;

    if (is_ship(utype[n_unit])) {
        n_tons >>= 2;
        if (!n_tons)
            n_tons = 1;
    }
    trade_lists(n_vil);
    have = n_sell[g];
    if (g >= 8)
        price += (4 - tribe_level[t]) * 50;
    if (g >= 7)
        price += bid(g) * (DIFFICULTY * 2 + 15);
    price += range(0, price);
    price += t_anger[t] * 4 - have * 4;
    price = part(price, n_tons);
    n_price = at_least(price + (DIFFICULTY + range(0, 2)) * 10, 50);
    n_limit = at_least(n_price >> 1, 10);
    n_good = g;
    n_arg = have > 255 ? 255 : have;
    n_round = 0;
    screen(BUY, 3);
}

static void buy_key(uint8_t choice)                     /* 0 pay, 1 offer less */
{
    uint8_t t = wtribe[n_vil];

    if (choice == 0) {
        if (gold < (uint16_t)n_price) {
            offend(t, 1);
            say(POOR, 0);
            return;
        }
        gold -= n_price;
        v_bought[n_vil] = n_good == 9 ? NONE : n_good;
        t_drift[t * 16 + n_good] -= n_tons;
        stow(n_unit, n_good, n_tons);
        offend(t, -range(0, n_price / 25 + 1));
        say(DONE, 0);
    } else if (range(0, n_arg / 25 + 8) > DIFFICULTY + 1 && n_price > 10) {
        n_price = at_least(n_price - at_least(n_price >> 2, 1), 10);
        n_limit = at_least(n_price >> 1, 10);
        if (range(1, 8 - DIFFICULTY) == 1)
            offend(t, 1);
        n_round = 1;
        screen(BUY, 3);
    } else {
        offend(t, 2);
        say(HAGGLED, 1);                                /* (1: they sell no more) */
    }
}

static void live(void)
{
    uint8_t t = wtribe[n_vil], s = skill(n_vil), who = uspec[n_unit];

    if (t_anger[t] >= 50) {
        offend(t, 3);
        say(LEARN_MAD, 0);
    } else if (who == CRIMINAL)
        say(LEARN_CRIMINAL, 0);
    else if (who == CONVERT)
        say(LEARN_CONVERT, 0);
    else if (who != NO_SPECIALTY && who != SERVANT)
        say(LEARN_MASTER, who);
    else if ((v_flags[n_vil] & TAUGHT) && !(v_flags[n_vil] & CAPITAL))
        say(LEARN_ALREADY, 0);
    else if (t_anger[t] >= 25 && range(1, 1000) < DIFFICULTY * 200 + 100)
        say(LEARN_SLOW, 0);
    else {
        uspec[n_unit] = s;
        v_flags[n_vil] |= TAUGHT;
        say(LEARNED, s);
    }
}

static void see_chief(void)
{
    uint8_t t = wtribe[n_vil], scout = uspec[n_unit] == 22, kill, k, n;
    int16_t roll = range(0, scout ? 140 : 100), anger = t_anger[t];

    kill = anger >= 75 || (anger >= 25 && anger >> 2 >= roll) || (t == 2 && range(0, (8 - DIFFICULTY) << scout) == 0);
    trade_lists(n_vil);
    find_wants(n_vil);
    if (kill && !has_father(CORONADO)) {
        remove_unit(n_unit);
        say(CHIEF_KILL, 0);
        return;
    }
    n = skill(n_vil);
    if (kill || roll <= anger || (v_flags[n_vil] & SPOKE)) {
        say(CHIEF_BORED, n);
        return;
    }
    v_flags[n_vil] |= SPOKE;
    k = range(1, 3);
    if (k == 1 && !scout) {
        uspec[n_unit] = 22;
        tell_tale(TALE_SEASONED, 0, 0);
        say(CHIEF_GUIDES, n);
    } else if (k < 3) {
        say(CHIEF_TALES, n);
        see(wx[n_vil], wy[n_vil], TALES, SEE_ALL);
    } else {
        n_price = range(1, 10 - DIFFICULTY);
        n_price += range(1, 10 - DIFFICULTY);
        n_price += range(1, 10 - DIFFICULTY);
        n_price *= range(1, 6) * 4;
        n_price *= tribe_level[t] + 1;
        gold += n_price;
        say(CHIEF_GIFT, n);
    }
}


static void extort(void)                                /* tribute: goods, to the nearest town */
{
    static uint8_t v, k, g, what;
    static int16_t n, room;

    v = n_vil;
    what = threat(v);
    if (what != BOWS) {
        say(what == LAUGHS ? TRIBUTE_LAUGH : what == SEES_THROUGH ? TRIBUTE_NO : TRIBUTE_POOR, 0);
        return;
    }
    v_flags[v] |= PAID;
    trade_lists(v);
    g = n_order[15];
    k = nearest_town(wx[v], wy[v]);
    load_colony(k);
    n = 3 * n_sell[g] + 10;
    if (n > 100)
        n = 100;
    room = 100 + 100 * rec[R_WAREHOUSES] - stock(g);
    if (n > room)
        n = room;
    n = at_least(n, 10);
    add_stock(g, n);
    save_colony();
    n_good = g;
    n_tons = n;
    say(TRIBUTE_PAID, k);
}

void demand_of(uint8_t i, uint8_t x, uint8_t y) __banked         /* a soldier asks for tribute instead of attacking */
{
    static uint8_t v;

    for (v = 0; wx[v] != x || wy[v] != y; v++)
        ;
    umoves[i] = 0;
    n_unit = i;
    n_vil = v;
    t_met[wtribe[v]] |= 1;
    extort();
}

void found_mission(void) __banked                                /* the missionary stays */
{
    uint8_t v, t = wtribe[n_vil], mood = factor(t), n = 0;
    int16_t alarm;

    for (v = 0; v < nv; v++)
        if (wtribe[v] == t && ours(v))
            n++;
    if (has_father(SEPULVEDA))
        n += n;
    if (has_father(LAS_CASAS))
        n >>= 1;
    n = eased(n);
    alarm = n * 8 - (mood == 0 ? 25 : 20 - 5 * mood);
    if (alarm && v_flags[n_vil] & CAPITAL)
        alarm += alarm < 0 ? -8 : 8;
    if (alarm >= -5 && mood < 1)
        mood = 1;
    if (alarm > 0 && mood < 2)
        mood = 2;
    if (alarm >= 10)
        mood = 3;
    v_mission[n_vil] = uspec[n_unit] == 24 || has_father(BREBEUF) ? EXPERT : 0;
    remove_unit(n_unit);
    offend(t, alarm);
    say(MISSION_SAID + mood, 0);
}

void native_key(uint16_t keys) __banked                          /* the last line is always to leave */
{
    uint8_t last = n_pick == n_lines - 1, what;

    if (keys & DIR_N)
        n_pick = n_pick ? n_pick - 1 : n_lines - 1;
    else if (keys & DIR_S)
        n_pick = last ? 0 : n_pick + 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (visit == SAID && n_said == GRUDGED)
            trade();
        else if (visit == SAID || (last && visit != SELL))
            visit = 0;
        else if (visit == GREET) {
            what = n_can;
            if (n_pick)
                extort();
            else if (what == TRADE)
                drive_in();
            else if (what == LIVE)
                live();
            else
                see_chief();
        } else if (visit == HOLD) {
            n_hold = n_pick;
            offer_hold();
        } else if (visit == SELL)
            sell_key(last ? 3 : n_pick);
        else if (visit == BUY_WHICH)
            price_of(n_offer[n_pick]);
        else
            buy_key(n_pick);
    }
}

void natives_father(uint8_t f) __banked                          /* what a father who joins changes at once */
{
    uint8_t i;

    if (f == POCAHONTAS) {
        for (i = 0; i < 8; i++)
            if (t_anger[i])
                offend(i, -t_anger[i]);
        for (i = 0; i < nv; i++)
            v_anger[i] = 0;
    }
    if (f == BREBEUF)
        for (i = 0; i < nv; i++)
            if (ours(i))
                v_mission[i] = EXPERT;
}

uint8_t missions_to(uint8_t who) __banked                        /* the missions of power who & 15 are now those of who >> 4 */
{
    static uint8_t i, n;

    for (i = 0; i < nv; i++) {
        n = v_mission[i];
        if (n != 255 && (n & 15) == (who & 15))
            v_mission[i] = (n & 240) | who >> 4;
    }
    return 0;
}

/* ---- for the other banks: this one's variables (their addresses are only good here) ---- */
uint8_t d_get(const uint8_t *p) __banked { return *p; }
int16_t d_get16(const int16_t *p) __banked { return *p; }
void d_put(uint8_t *p, uint8_t n) __banked { *p = n; }
void d_put16(int16_t *p, int16_t n) __banked { *p = n; }

void d_copy(uint8_t *to, const uint8_t *from, uint8_t n) __banked                         /* (the other end is in the main memory) */
{
    while (n--)
        *to++ = *from++;
}

void tribe_facts(uint8_t tribe, uint8_t village) __banked                /* for pioneer.c, as the next */
{
    o_met = t_met[tribe];
    o_anger = t_anger[tribe];
    o_capital = v_flags[village] & CAPITAL;
}

void land_sold(uint8_t tribe) __banked
{
    if (t_met[tribe] < 254)
        t_met[tribe] += 2;
}

/* ---- not of the natives, but there is room here: what stands on the squares round a town, and what its buildings make (colony.c), as in the PC's version ---- */
#define EMPTY_PIC 159                   /* in the atlas: nothing but what is seen through */
void totem(uint8_t x, uint8_t y) __banked               /* the square is the natives' */
{
    plat_tile(0, SPARE_ROW, EMPTY_PIC);
    plat_aside(1);
    art(1, ASIDE_Y, ART_TOTEM);
    plat_aside(0);
    plat_edge(x - 1, y);
    art(x, y, ART_TOTEM);
}

#define PACKED 4                        /* pixels: no nearer to each other */
void made_here(uint8_t x, uint8_t y, uint8_t wide, uint8_t n, uint8_t good, uint8_t ink) __banked       /* how much is made, in a row `wide` pixels long, and as many of the good as there is room for */
{
    static char line[4];
    static uint8_t p, w, k, left, span, step;
    static const uint8_t *size;

    if (!n && ink != RED)
        return;
    p = put_num(line, 0, n);
    show_on(x >> 2, (uint8_t)(y + 6) >> 3, line, p, ink, BLACK);
    size = art_size(ART_GOODS + good);
    w = size[0];
    y += 1 + ((uint8_t)(13 - size[1]) >> 1);
    left = x + (p << 2) + 1;
    span = wide - 1 - (p << 2) - w;
    k = span / PACKED + 1;
    if (n < k)
        k = n;
    step = w + 1;
    if (k > 1 && span / (uint8_t)(k - 1) < step)
        step = span / (uint8_t)(k - 1);
    if (k > 4 && step > 6)                              /* (a long row hides less of the building) */
        step = 6;
    for (; k; k--) {
        art_good(left, y, good);
        left += step;
    }
}

/* ---- from pioneer.c, for the room ---- */
uint8_t go_inside(uint8_t i) __banked
{
    sure = 0;
    if (!can_join(i))
        return 0;
    join_colony(open_col, utype[i], uspec[i]);
    add_stock(G_TOOLS, -20 * (int16_t)(uwork[i] >> 4));
    save_colony();
    remove_unit(i);
    if (sel == i)
        sel = NONE;
    return rec[R_POP];
}

/* ---- the Amiga's hint (hints.c): is this a good place for the first town?  The good it is good for + 1, or 0 ---- */
/* what a prime resource makes a place good for (good + 1), in the order of the resource map; WEAK: only if there is nothing better */
#define WEAK 0x80
static const uint8_t good_for[16] = { 0, 0, 0, WEAK | 1, 4, 3, 2, 7, 5, WEAK | 6, 8, 7, 0, 5, 0, 0 };

uint8_t good_place(uint8_t x, uint8_t y) __banked         /* level ground by the sea, no town next to it, a prime resource, and five squares where food grows */
{
    static uint8_t d, n, r, v, a, b, what_good;
    static uint16_t at;

    v = terrain_map[(uint16_t)y * MAP_W + x];
    if (is_water_sq(v) || v & 0x20 || !coastal(x, y))
        return 0;
    n = 1;
    what_good = 0;
    for (d = 0; d < 9; d++) {
        a = x;
        b = y;
        if (d < 8) {
            a += DX[d];
            b += DY[d];
        }
        if (colony_at(a, b) != 255)
            return 0;
        at = (uint16_t)b * MAP_W + a;
        v = terrain_map[at];
        if (!is_water_sq(v) && (v & 31) != 24 && (v & 0xA0) != 0xA0)
            n++;
        r = resource_map[at >> 1];
        if (at & 1)
            r >>= 4;
        r = good_for[r & 15];
        if (!r || (r & WEAK && what_good))
            continue;
        what_good = r & 15;
    }
    return n > 4 ? what_good : 0;
}
