/* The rivals' ships from Europe, with settlers or, in a war, soldiers.  The rules are in tools/voyages.py: tools/play_check.py compares this with it.
   In code bank G (bank 35).  A ship's errand is its specialty (uspec), its goal is its home (uhx, uhy), and uwork counts its turns: so it is all in a saved game. */
#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#include "game.h"

#define SETTLERS 100                    /* errands */
#define TROOPS 101
#define MERCHANTMAN 14
#define GALLEON 15
#define PRIVATEER 16
#define FRIGATE 17
#define ENEMY 254
#define NEAR 5                          /* a warship so near a town threatens it */
#define TOWNS 48
#define TRIES 40
#define PATIENCE 30
#define ROOM (MAXU - 20)
#define VETERAN 21
#define NONE 255
#define FARE 600                        /* what a ship with settlers costs; */
#define FIRST 50                        /* a power without a town sends no ship after that */
#define CHARTER 8
#define EASY 30                         /* more than any land is worth */
#define TROOP_FARE 800                  /* with soldiers */

static uint8_t g_x, g_y, g_nation;      /* the goal, and whose ship it is */

static uint8_t apart(uint8_t x, uint8_t y)              /* from the goal */
{
    x = x > g_x ? x - g_x : g_x - x;
    y = y > g_y ? y - g_y : g_y - y;
    return x > y ? x : y;
}

static uint8_t is_site(void)                            /* could they found a town at the goal? */
{
    static uint8_t v;

    v = terrain_map[(uint16_t)g_y * MAP_W + g_x];
    if (is_water_sq(v) || (v >> 5) == 5 || (v & 31) == 24 || !coastal(g_x, g_y) || blocked_for(g_nation, g_x, g_y))
        return 0;
    for (v = 0; v < nc; v++)
        if (cnation[v] != DEAD && apart(cx[v], cy[v]) < 3)
            return 0;
    for (v = 0; v < nv; v++)
        if (wx[v] != 255 && apart(wx[v], wy[v]) < 2)
            return 0;
    return 1;
}

static uint8_t rate_site(void)
{
    static uint8_t d, n;
    static uint16_t at;

    n = 0;
    for (d = 0; d < 8; d++) {
        at = (uint16_t)(uint8_t)(g_y + DY[d]) * MAP_W + (uint8_t)(g_x + DX[d]);
        if (!is_water_sq(terrain_map[at]))
            n++;
        if (at & 1 ? resource_map[at >> 1] >> 4 : resource_map[at >> 1] & 15)
            n += 2;
    }
    return n;
}

static uint8_t on_errand(uint8_t i) { return unation[i] && unation[i] < 4 && is_ship(utype[i]) && (uspec[i] == SETTLERS || uspec[i] == TROOPS); }

static uint8_t l_x, l_y;

static uint8_t find_lane(void)                          /* the sea lane nearest the goal, looked for in wider and wider squares round it: 0 if there is none */
{
    static uint8_t r, i;

    for (r = 1; r < MAP_H; r++)
        for (i = 0; i <= 2 * r; i++) {                  /* (what lies off the map, below 0 too, is large) */
            l_x = g_x - r + i;
            if (l_x && l_x < MAP_W - 1) {
                l_y = g_y - r;
                if (l_y && l_y < MAP_H - 1 && (terrain_map[(uint16_t)l_y * MAP_W + l_x] & 31) == 26)
                    return 1;
                l_y = g_y + r;
                if (l_y < MAP_H - 1 && (terrain_map[(uint16_t)l_y * MAP_W + l_x] & 31) == 26)
                    return 1;
            }
            l_y = g_y - r + i;
            if (l_y && l_y < MAP_H - 1) {
                l_x = g_x - r;
                if (l_x && l_x < MAP_W - 1 && (terrain_map[(uint16_t)l_y * MAP_W + l_x] & 31) == 26)
                    return 1;
                l_x = g_x + r;
                if (l_x < MAP_W - 1 && (terrain_map[(uint16_t)l_y * MAP_W + l_x] & 31) == 26)
                    return 1;
            }
        }
    return 0;
}

static uint8_t clear_way(void)                          /* is it all sea, the straight way (as sail() steers) from the nearest sea lane? */
{
    if (!find_lane())
        return 0;
    while (apart(l_x, l_y) > 1) {
        if (l_x != g_x)
            l_x += l_x < g_x ? 1 : -1;
        if (l_y != g_y)
            l_y += l_y < g_y ? 1 : -1;
        if (!is_water_sq(terrain_map[(uint16_t)l_y * MAP_W + l_x]))
            return 0;
    }
    return 1;
}

static uint8_t some_port(uint8_t whose)                 /* a coastal town of that power's, or (ENEMY) of any that g_nation is at war with: any one, or NONE */
{
    static uint8_t i, k, n;

    k = rnd() % nc;
    for (i = 0; i < nc; i++) {
        n = cnation[k];
        if (whose == ENEMY && pact_of(g_nation, n) == WAR)
            n = ENEMY;
        if (n == whose && coastal(cx[k], cy[k]))
            return k;
        if (++k == nc)
            k = 0;
    }
    return NONE;
}

static uint8_t warship(uint8_t i) { return unation[i] < 4 && (utype[i] == PRIVATEER || utype[i] == FRIGATE); }

static void send_warship(void)                          /* g_nation may get a warship, in answer to the others' or to keep up with them */
{
    static uint8_t i, k, what, where, towns, others, kinds, by_p, by_f, his_p, his_f, my_p, my_f, fleet[4];
    static uint16_t n, gold, price;

    if (FREED >> g_nation & 1 || turn < 60 || free_slot() >= ROOM)
        return;
    his_p = his_f = my_p = my_f = others = 0;
    for (i = 0; i < 4; i++)
        fleet[i] = 0;
    for (i = 0; i < nu; i++)
        if (warship(i)) {
            k = unation[i];
            fleet[k]++;
            what = utype[i] == FRIGATE;
            if (k == g_nation) {
                my_p++;
                my_f += what;
            } else {
                others += what ? 4 : 1;
                if (!k) {
                    his_p++;
                    his_f += what;
                }
            }
        }
    others = others > 3 && his_p;                       /* do they matter? */
    my_p -= my_f;
    his_p -= his_f;
    towns = by_p = by_f = 0;
    n = 0;
    where = NONE;
    for (k = 0; k < nc; k++)
        if (cnation[k] == g_nation) {
            towns++;
            n += cpop[k];
            if (others) {
                g_x = cx[k];
                g_y = cy[k];
                kinds = 0;
                for (i = 0; i < nu; i++)
                    if (warship(i) && unation[i] != g_nation && apart(ux[i], uy[i]) <= NEAR)
                        kinds |= utype[i] == FRIGATE ? 2 : 1;
                if (kinds) {
                    where = k;
                    by_p += kinds & 1;
                    by_f += kinds >> 1;
                }
            }
        }
    if (!towns)
        return;
    gold = purse[g_nation];
    what = 0;
    if (where != NONE) {
        k = towns >> 1;
        if (his_f && !my_f && (by_f >= k || (turn > 200 && gold >= 2000)))
            what = FRIGATE;
        else if (his_p && my_p < 2 && (by_p >= k || (turn > 100 && gold >= 1000)))
            what = PRIVATEER;
    }
    if (!what) {
        k = fleet[g_nation];
        fleet[g_nation] = 0;
        if ((k > fleet[0] && k > fleet[1] && k > fleet[2] && k > fleet[3]) || 4 * my_f + 2 * my_p > (n >> 1) + towns)
            return;
        where = NONE;
        i = rnd();
        if (k < 8 && i & 1 && gold >= 2500)
            what = FRIGATE;
        else if (k < 4 && !(i & 6) && gold >= 1000)
            what = PRIVATEER;
        else
            return;
    }
    price = what == FRIGATE ? 2500 : 1000;
    if (gold < price)                                   /* when it answers them: what is missing is made up */
        gold = price;
    purse[g_nation] = gold - price;
    if (where == NONE)
        where = some_port(what == PRIVATEER || pact_of(g_nation, PLAYER) == WAR ? PLAYER : g_nation);
    if (where == NONE)
        return;
    g_x = cx[where];
    g_y = cy[where];
    if (find_lane() && !blocked_for(g_nation, l_x, l_y))
        unation[new_unit(what, l_x, l_y, NO_SPECIALTY) - 1] = g_nation;
}

static void send_ship(void)                             /* for g_nation */
{
    static uint8_t i, k, best, bx, by, errand, towns, free;

    if (FREED >> g_nation & 1)                          /* (its King sends no more) */
        return;
    towns = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == g_nation)
            towns++;
    free = (turn >> 4) + 1;                             /* at the crown's expense */
    if (free > CHARTER)
        free = CHARTER;
    free = towns < free;
    if ((!free && purse[g_nation] < FARE) || (!towns && turn >= FIRST) || free_slot() >= ROOM)
        return;
    for (i = 0; i < nu; i++)
        if (unation[i] == g_nation && on_errand(i))
            return;
    errand = 0;
    if (embattled(g_nation)) {
        k = some_port(ENEMY);
        if (k != NONE) {
            errand = TROOPS;
            bx = cx[k];
            by = cy[k];
        }
    }
    if (!errand && nc < TOWNS) {
        best = 0;
        for (i = 0; i < TRIES; i++) {
            g_x = 1 + rnd() % (MAP_W - 2);
            g_y = 1 + rnd() % (MAP_H - 2);
            if (!is_site())
                continue;
            k = rate_site();
            if (clear_way())
                k += EASY;
            if (k > best) {
                best = k;
                bx = g_x;
                by = g_y;
                errand = SETTLERS;
            }
        }
    }
    if (!errand)
        return;
    g_x = bx;
    g_y = by;
    if (!find_lane() || blocked_for(g_nation, l_x, l_y))
        return;
    if (!free || errand == TROOPS) {
        if (purse[g_nation] < (errand == TROOPS ? TROOP_FARE : FARE))
            return;
        purse[g_nation] -= errand == TROOPS ? TROOP_FARE : FARE;
    }
    i = new_unit(errand == TROOPS ? GALLEON : MERCHANTMAN, l_x, l_y, errand) - 1;
    unation[i] = g_nation;
    uhx[i] = g_x;
    uhy[i] = g_y;
}

static void put_ashore(uint8_t x, uint8_t y, uint8_t flag)
{
    static uint8_t i;

    i = new_unit(1, x, y, VETERAN);
    if (!i)
        return;
    i--;
    unation[i] = g_nation;
    uflag[i] = flag;
    umoves[i] = 0;
}

static uint8_t ashore(uint8_t i)                        /* what ship i came for, if it is there: 1 when it is done, or cannot be */
{
    static uint8_t k, d, x, y, landed;

    if (uspec[i] == SETTLERS) {
        if (apart(ux[i], uy[i]) > 1)
            return 0;
        if (nc < TOWNS && is_site()) {
            add_town(g_x, g_y, g_nation, NO_SPECIALTY);
            put_ashore(g_x, g_y, FORT);
        }
        return 1;
    }
    k = colony_at(g_x, g_y);
    if (k == NONE || pact_of(g_nation, cnation[k]) != WAR)
        return 1;
    landed = 0;
    for (d = 0; d < 8 && landed < 2; d++) {
        x = ux[i] + DX[d];
        y = uy[i] + DY[d];
        if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2 || is_water_sq(terrain_map[(uint16_t)y * MAP_W + x]) || apart(x, y) > 2 || blocked_for(g_nation, x, y))
            continue;
        put_ashore(x, y, 0);
        landed++;
    }
    if (landed && cnation[k] == PLAYER) {
        ev_count++;
        if (EV_LANDED > ev_kind) {
            ev_kind = EV_LANDED;
            ev_col = k;
        }
    }
    return landed;
}

static const uint8_t toward[9] = { 7, 0, 1, 6, 0, 2, 5, 4, 3 };         /* the direction, by where it is: north-west, north ... south-east */
static const int8_t turns[6] = { 0, 1, -1, 2, -2, 3 };

static void sail(uint8_t i)
{
    static uint8_t d, s, x, y, left;

    g_x = uhx[i];
    g_y = uhy[i];
    g_nation = unation[i];
    uwork[i]++;
    for (;;) {
        if (uwork[i] > PATIENCE || ashore(i)) {
            lose_unit(i);
            return;
        }
        if (!umoves[i])
            return;
        x = ux[i];
        y = uy[i];
        d = toward[(g_y > y ? 6 : g_y == y ? 3 : 0) + (g_x > x ? 2 : g_x == x ? 1 : 0)];
        left = !(rnd() & 1);
        for (s = 0; s < 6 && !try_move(i, (left ? d - turns[s] : d + turns[s]) & 7); s++)
            ;
        if (s == 6)
            umoves[i] = 0;
        else if (fort_fire(i))
            return;
    }
}

void voyages_turn(void) __banked
{
    static uint8_t i;

    for (i = 0; i < nu; i++)
        if (on_errand(i))
            sail(i);
    g_nation = TICK & 3;
    if (!g_nation)
        return;
    send_warship();
    if (TICK & 12) {
        for (i = 0; i < nc; i++)
            if (cnation[i] == g_nation)
                return;
        if (turn >= FIRST)
            return;
    }
    send_ship();
}
