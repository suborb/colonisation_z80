/* How much an attack on the player is worth to a brave, and what a village makes of a demand for tribute.  The rules are in tools/braves.py.  In code bank R (bank 42) on the Next, G (bank 35) on the Aquarius+; the villages' variables are in bank D. */
#ifdef AQPLUS
#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif
#include "game.h"
#include "tribes.h"
#include "saves.h"

#define NONE 255
#define PAID 16                         /* v_flags */
#define DRAGOON 4
#define WAGON 12
#define WORTH_IT 10

/* natives.c, in bank D */
extern uint8_t v_flags[];
extern int16_t t_anger[], v_anger[];

static uint8_t near(uint8_t a, uint8_t b) { return (uint8_t)(a - b + 1) < 3; }

int16_t worth(uint8_t i, uint8_t x, uint8_t y, uint8_t cross) __banked   /* points for an attack on the player there */
{
    static uint8_t j, k, h, town, there, v, bait, rich, forced;
    static int16_t s, anger;

    v = uspec[i];
    anger = d_get16(t_anger + wtribe[v]);
    k = colony_at(x, y);
    town = k != NONE && cnation[k] == PLAYER;
    there = 0;
    for (j = 0; j < nu; j++)
        if (ux[j] == x && uy[j] == y && unation[j] == PLAYER)
            there++;
    s = anger - 50;
    bait = rich = 0;
    forced = cross;
    for (j = 0; j < nu; j++) {
        if (ux[j] != x || uy[j] != y || unation[j] != PLAYER)
            continue;
        k = utype[j];
        if (k == 1 || k == DRAGOON) {
            if (near(x, wx[v]) && near(y, wy[v]))
                s += 20;
        } else if (k == 5)
            s += 10;
        else if (k == 0 || k == 2 || k == 11) {
            s += k == 0 ? 5 : k == 2 ? 10 : 35;
            if (there == 1)
                bait = 1;
        } else if (k == 10 && there == 1) {
            s += 50;
            bait = rich = 1;
        } else if (k == WAGON) {
            s += 2;
            for (h = 0; h < nhold && hold_ship[h] != j; h++)
                ;
            if (h < nhold)
                s += 8;
            if ((h < nhold || range(50, 100) < anger) && there == 1) {
                s += 10;
                bait = 1;
            }
        }
    }
    if (town) {
        if (anger >= 75)
            s += 20;
        else if (anger >= 50)
            s += 10;
    }
    if (anger <= 25 && !forced) {
        if (!rich || range(0, 7))
            return NOT_WORTH;
    } else if (!town && d_get16(v_anger + v) >= 32)
        forced = 1;
    if (!bait && !forced)
        return NOT_WORTH;
    if (cross) {
        if (town)
            return s + 505;
        s += 5 + brave_odds(i, x, y);
    }
    return s + range(1, 5) > WORTH_IT ? s : NOT_WORTH;
}

/* ---- tribute ---- */
uint8_t threat(uint8_t v) __banked                      /* what the village makes of the demand */
{
    static uint8_t t, land, won, what;
    static uint16_t forced, resist;
    static int16_t a, n;
    uint8_t b;

    t = wtribe[v];
    a = d_get16(t_anger + t);
    plat_peek(REGION_PAGE, (uint16_t)wy[v] * MAP_W + wx[v], &b, 1);
    land = b;
    forced = (might_of(PLAYER, land) >> 1) + might_there;
    if (REALM == SPAIN)
        forced += forced >> 1;
    if (has_father(CORTES))
        forced += forced >> 1;
    resist = might_of(NATIVE + t, land);
    resist = ((resist >> 1) + might_there) * 2 + (a >> 1);
    won = 0;
    n = range(0, forced);
    if (n > range(0, resist))
        won = 1;
    if (nearest_town(wx[v], wy[v]) == NONE)
        won = 0;
    if ((!won && resist >= forced) || a >= 75)
        what = LAUGHS;
    else if (!won && a >= 50)
        what = SEES_THROUGH;
    else if (!won || d_get(v_flags + v) & PAID)
        return TREMBLES;
    else
        what = BOWS;
    offend(t, (DIFFICULTY + 1) * (what == BOWS ? 2 : 1));
    return what;
}
