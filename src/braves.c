/* A brave's turn: whom he attacks, when he comes to a town and where he goes.  The rules, and where the Amiga's program has them, are in tools/braves.py: tools/play_check.py compares this with it.
   What he says in a town is in demand.c, how much an attack is worth in worth.c.  In code bank P (bank 30; on the Aquarius+ 43). */
#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_30
#pragma constseg BANK_30
#pragma bssseg BANK_30
#endif
#include <string.h>
#include "game.h"
#include "tribes.h"
#include "saves.h"

#define NONE 255
#define BRAVE 19                        /* and armed, mounted, both */
#define WAGON 12
#define NEAR_HOME 3
#define REACH 8                         /* from home, for a quarrel with another power */

/* natives.c, in bank D */
extern uint8_t t_met[], brave_mood[];
extern int16_t t_anger[], v_anger[];

static uint8_t far_off;                 /* nearest_town() */
static uint8_t b_v, b_t, cross;         /* brave_turn(): his village, its tribe, and is it at war, or his village? */
static int16_t anger, grim;             /* of the tribe and the village */

static uint8_t gap(uint8_t a, uint8_t b) { return a > b ? a - b : b - a; }

static uint8_t span(uint8_t x, uint8_t y, uint8_t x2, uint8_t y2)
{
    x = gap(x, x2);
    y = gap(y, y2);
    return x > y ? x + (y >> 1) : y + (x >> 1);
}

static uint8_t region_at(uint8_t x, uint8_t y)
{
    uint8_t b;                                          /* (on the stack: plat_peek() has its page over half of this bank) */

    plat_peek(REGION_PAGE, (uint16_t)y * MAP_W + x, &b, 1);
    return b;
}

uint8_t nearest_town(uint8_t x, uint8_t y) __banked     /* town of the player's on the same land, and far_off; or NONE */
{
    static uint8_t k, best, d, land;

    land = region_at(x, y);
    best = NONE;
    far_off = 255;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER) {
            d = span(cx[k], cy[k], x, y);
            if (d < far_off && region_at(cx[k], cy[k]) == land) {
                far_off = d;
                best = k;
            }
        }
    return best;
}

/* ---- his turn ---- */
static uint8_t here[9];                                 /* the squares round him, row by row: is there somebody he may attack? */

static uint8_t stopped;                                 /* and a wagon train of the player's on its way, or NONE */

static uint8_t look_round(uint8_t i, uint8_t foe)
{
    static uint8_t k, x, y, dx, dy, any;

    memset(here, 0, 9);
    any = 0;
    stopped = NONE;
    x = ux[i] - 1;
    y = uy[i] - 1;
    for (k = 0; k < nu; k++) {
        dx = ux[k] - x;
        if (dx > 2)
            continue;
        dy = uy[k] - y;
        if (dy > 2)
            continue;
        if (unation[k] == foe)
            here[dy * 3 + dx] = any = 1;
        if (utype[k] == WAGON && stopped == NONE && unation[k] == PLAYER && colony_at(ux[k], uy[k]) == NONE)
            stopped = k;
    }
    for (k = 0; k < nc; k++) {
        dx = cx[k] - x;
        if (dx > 2 || cnation[k] != foe)
            continue;
        dy = cy[k] - y;
        if (dy < 3)
            here[dy * 3 + dx] = any = 1;
    }
    return any;
}

uint8_t brave_turn(uint8_t i) __banked                  /* 1 when that decided his turn */
{
    static uint8_t n, d, x, y, k, start, foe, known, mad, since, away, calls, gx, gy, bx, by;
    static int16_t s, best;
    static uint16_t folk;

    b_v = uspec[i];
    b_t = wtribe[b_v];
    anger = d_get16(t_anger + b_t);
    grim = d_get16(v_anger + b_v);
    known = d_get(t_met + b_t) & 1;
    mad = known && anger >= 75;
    cross = mad || (known && grim >= 128);
    foe = cross ? 0 : tribe_foe[b_t] & 3;               /* incited against another power: tribes.c */
    n = look_round(i, foe);
    k = nearest_town(ux[i], uy[i]);
    since = turn - turn / 25 - uwork[i];
    calls = 0;                                          /* is he due? */
    if (!mad && k != NONE && (far_off == 1 || stopped != NONE) && (grim >= 128 || since >= 2 * span(ux[i], uy[i], wx[b_v], wy[b_v]) + 5))
        calls = 1;
    if (umoves[i] >= 3 && (!calls || cross || foe)) {   /* (who has come for a visit attacks nobody on the way) */
        start = rnd();
        best = NOT_WORTH;
        if (n && (foe || (known && d_get(brave_mood + b_t) != 2)))
            for (n = 0; n < 8; n++) {
                d = (start + n) & 7;
                if (!here[3 * (1 + DY[d]) + 1 + DX[d]])
                    continue;
                x = ux[i] + DX[d];
                y = uy[i] + DY[d];
                if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2 || is_water_sq(terrain_map[(uint16_t)y * MAP_W + x]))
                    continue;
                s = foe ? 500 : worth(i, x, y, cross);
                if (s > best) {
                    best = s;
                    bx = x;
                    by = y;
                }
            }
        if (best != NOT_WORTH) {
            if (!foe) {
                d_put(brave_mood + b_t, 1);
                k = nearest_town(bx, by);
                if (!mad && k != NONE)
                    tell_tale(TALE_SURPRISE, b_t, k);
            }
            raid(i, bx, by);
            return 1;
        }
    }
    gx = 0;                                             /* where he goes: nowhere */
    if (!mad && k != NONE) {
        if (calls) {
            if (!plea) {                                /* (else he waits) */
                uwork[i] += since;
                if (far_off != 1)
                    brave_at(i, ux[stopped], uy[stopped]);
                else
                    brave_in_town(i, k);
            }
            umoves[i] = 0;
            return 1;
        }
        away = span(cx[k], cy[k], wx[b_v], wy[b_v]);
        if (!cross && !foe && (away <= 2 || away <= cpop[k] >> 1)) {
            folk = 0;
            for (n = 0; n < nc; n++)
                if (cnation[n] == PLAYER)
                    folk += cpop[n];
            if (since >= 2 * away + 5 + (folk >> 3)) {
                gx = cx[k];
                gy = cy[k];
            }
        }
    }
    if (!gx && ux[i] == wx[b_v] && uy[i] == wy[b_v] && arms_himself(i, b_t)) {
        umoves[i] = 0;
        return 1;
    }
    if (!gx && cross) {
        if (k != NONE && (mad || (gap(cx[k], wx[b_v]) <= NEAR_HOME && gap(cy[k], wy[b_v]) <= NEAR_HOME))) {
            gx = cx[k];
            gy = cy[k];
        }
    } else if (!gx && foe) {
        away = 255;
        for (k = 0; k < nc; k++)
            if (cnation[k] == foe && gap(cx[k], uhx[i]) <= REACH && gap(cy[k], uhy[i]) <= REACH) {
                x = gap(cx[k], ux[i]);
                y = gap(cy[k], uy[i]);
                if (y > x)
                    x = y;
                if (x < away) {
                    away = x;
                    gx = cx[k];
                    gy = cy[k];
                }
            }
    }
    if (!gx && (gap(ux[i], uhx[i]) > 2 || gap(uy[i], uhy[i]) > 2)) {
        gx = uhx[i];
        gy = uhy[i];
    }
    if (!gx)
        return 0;
    brave_march(i, gx, gy);
    return 1;
}

