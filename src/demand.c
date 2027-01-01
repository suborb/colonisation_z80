/* The visits of braves to towns and wagon trains: how they feel, and what they give, beg for or demand.  The rules are in tools/braves.py.  In code bank H (bank 36); the villages' variables are in bank D. */
#pragma codeseg BANK_36
#pragma constseg BANK_36
#pragma bssseg BANK_36
#include "game.h"
#include "tribes.h"

#define NONE 255
#define CAPITAL 4

/* natives.c, in bank D */
extern uint8_t v_flags[], t_met[], brave_mood[];
extern int16_t t_anger[], v_anger[], t_herds[];

uint8_t brave_says;                     /* mood_of() the one who has come */

/* ---- the visit ---- */
static uint8_t mood_of(uint8_t v)                       /* of the village whose brave has come: 0 he says nothing */
{
    static uint8_t t, angry;
    static int16_t a, g, r;

    t = wtribe[v];
    a = d_get16(t_anger + t);
    g = d_get16(v_anger + v);
    angry = g >= 128 || d_get(brave_mood + t) == 1;
    if (a >= 75 || (angry && g - 128 > range(1, 128)))
        return 0;
    r = range(1, 328);
    if (r < (a > 25 ? 4 * (a - 25) : 0) + g || angry)
        return DEMANDING;
    if (a < 50)
        return CALM;
    d_put(brave_mood + t, 2);
    return GRUMBLING;
}

static void give(uint8_t fed)
{
    d_put(brave_mood + wtribe[p_village], 2);
    brave_gives(p_village, p_town, fed);
}

static void demand(void)                                /* the goods of the town that are worth most, or only a complaint */
{
    static uint8_t t, g, n;
    static int16_t price, best;

    t = wtribe[p_village];
    best = 0;
    if (d_get(brave_mood + t) != 2) {
        load_colony(p_town);
        for (g = 0; g < 16; g++) {
            n = stock(g) > 100 ? 100 : stock(g);
            price = bid(g);
            if (g == G_HORSES)
                price += 10 - d_get16(t_herds + t);
            if (g == G_MUSKETS)
                price += (int16_t)DIFFICULTY + 4 - level_of(t) + range(1, 4);
            price *= n;
            if (price > best) {
                best = price;
                p_good = g;
                p_sum = n;
            }
        }
    }
    if (!best) {
        plea = COMPLAIN;
        d_put16(v_anger + p_village, 0);
        return;
    }
    plea = WANT_GOODS;
    d_put(brave_mood + t, 1);
    p_worth = best / 25;
    if (!range(0, DIFFICULTY + 1) && p_sum > 1)
        p_sum >>= 1;
}

void brave_in_town(uint8_t i, uint8_t k) __banked
{
    static uint8_t v;
    static int16_t lacks;

    v = uspec[i];
    if (greeted(v, k))                                  /* the first meeting */
        return;
    brave_says = mood_of(v);
    if (!brave_says)
        return;
    p_town = k;
    p_village = v;
    p_brave = i;
    lacks = food_lacks(v);
    load_colony(k);
    if (lacks > 0 && stock(0) >= 75 && range(1, 100) <= lacks) {
        plea = BEG_FOOD;
        p_sum = stock(0) >> 1;
    } else if (brave_says == CALM)
        give(0);
    else
        demand();
}

void begged(uint8_t given) __banked                     /* has he given them food?  And how the visit goes on */
{
    static uint8_t t, capital;
    static int16_t n;

    t = wtribe[p_village];
    capital = d_get(v_flags + p_village) & CAPITAL;
    if (given) {
        load_colony(p_town);
        add_stock(0, -(int16_t)p_sum);
        save_colony();
        d_put16(v_anger + p_village, 0);
        calm_down(t, capital ? 10 : 5);
        if (brave_says == CALM || !range(0, DIFFICULTY))
            give(1);
        return;
    }
    n = d_get16(v_anger + p_village);
    d_put16(v_anger + p_village, n + (n >> 1));
    n = ((DIFFICULTY + 1) >> 1) + 1;
    if (capital)
        n += n;
    if (brave_says != DEMANDING)
        n >>= 1;
    offend(t, n);
    d_put(brave_mood + t, 0);
    if (brave_says != CALM)
        demand();
}

void brave_at(uint8_t i, uint8_t x, uint8_t y) __banked   /* he is beside a wagon train: he may want all that is in its first hold */
{
    static uint8_t v, t, h;

    stop_x = x;
    stop_y = y;
    h = wagon_at();
    v = uspec[i];
    t = wtribe[v];
    if (h == NONE || !(d_get(t_met + t) & 1) || mood_of(v) != DEMANDING)
        return;
    d_put(brave_mood + t, 1);
    plea = WANT_WAGON;
    p_village = v;
    p_good = hold_good[h];
    p_sum = hold_tons[h];
}
