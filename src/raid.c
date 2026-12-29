/* What raids do to a town, how a tribe replaces its braves and loses a village, and what a town's new owner takes: the parts of tools/combat.py that need nothing of combat.c's own variables.
   In code bank M (bank 41). */
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "game.h"
#include "combat.h"
#include "tribes.h"
#include "raid_tab.h"

extern uint8_t v_flags[], v_size[], v_mission[], v_growth[], t_count[];
extern int16_t t_muskets[], t_herds[], t_horses[]; /* natives.c, bank D: by d_get() and the like */

#define NONE 255
#define BRAVE 19
#define LACKS_BRAVE 1                   /* v_flags */
#define JOB_NONE 19
#define B_CHURCH 37
#define B_WAREHOUSE 15

void raise_braves(void) __banked                                 /* a village that has lost a brave brings up another */
{
    static uint8_t n, i, f, g, t, kind;

    for (n = 0; n < nv; n++) {
        f = d_get(v_flags + n);
        if (wx[n] == 255 || !(f & LACKS_BRAVE))
            continue;
        g = d_get(v_growth + n) + d_get(v_size + n);
        if (g < 20) {
            d_put(v_growth + n, g);
            continue;
        }
        d_put(v_growth + n, 0);
        d_put(v_flags + n, f & ~LACKS_BRAVE);
        for (i = 0; i < nu && !(unation[i] == DEAD && utype[i] >= BRAVE && uspec[i] == n); i++)
            ;
        if (i == nu)
            continue;
        t = wtribe[n];
        kind = BRAVE;
        if (d_get16(t_muskets + t) > 0) {
            if (range(0, DIFFICULTY) == 0)
                d_add(t_muskets + t, -1);
            kind++;
        }
        if (d_get16(t_horses + t) >= 50) {
            d_add(t_horses + t, -50);
            kind += 2;
        }
        ux[i] = wx[n];
        uy[i] = wy[n];
        utype[i] = kind;
        unation[i] = NATIVE;
        umoves[i] = full_moves(i);
    }
}

void lose_village(uint8_t n, uint8_t ours) __banked
{
    static uint8_t i, t, left;

    for (i = 0; i < nu; i++)
        if (unation[i] == NATIVE && uspec[i] == n)
            remove_unit(i);
    wx[n] = wy[n] = 255;
    d_put(v_mission + n, NONE);
    if (ours && burned != 255)
        burned++;
    t = wtribe[n];
    left = d_get(t_count + t) - 1;
    d_put(t_count + t, left);
    if (left) {
        left++;
        d_add(t_herds + t, -(d_get16(t_herds + t) / left));
        d_add(t_horses + t, -(d_get16(t_horses + t) / left));
    }
}

void plunder(uint8_t k, uint8_t winner) __banked          /* town k is about to change hands */
{
    static uint8_t j, loser;
    static uint16_t people, n;

    loser = cnation[k];
    if (loser == KING)                                  /* (he keeps none here) */
        return;
    people = 1;
    for (j = 0; j < nc; j++)
        if (cnation[j] == loser)
            people += cpop[j];
    n = loser == PLAYER ? (gold > FULL_PURSE ? FULL_PURSE : gold) : purse[loser];
    n = (uint32_t)n * cpop[k] / people;
    if (loser == PLAYER)
        gold -= n;
    else
        purse[loser] -= n;
    if (winner == PLAYER)
        gold += n;
    else if (winner != KING)
        pay_in(winner, n);
}

static void burn(uint8_t b)
{
    uint8_t j, job = b == 3 ? 15 : b == 12 ? 18 : b == B_CHURCH ? 16 : NONE;

    if (building_base[b] == B_WAREHOUSE) {
        if (rec[R_WAREHOUSES])
            rec[R_WAREHOUSES]--;
        b = rec[R_WAREHOUSES] != 0 ? B_WAREHOUSE + 1 : B_WAREHOUSE;
        rec[(B_WAREHOUSE + 1) >> 3] &= ~(1 << ((B_WAREHOUSE + 1) & 7));
    }
    rec[b >> 3] &= ~(1 << (b & 7));
    for (j = 0; j < rec[R_POP]; j++)
        if (job != NONE && rec[R_FOLK + 2 * j] == job)
            rec[R_FOLK + 2 * j] = JOB_NONE;
}

int8_t sack(uint8_t k, uint8_t t, uint8_t forced) __banked                /* what a raid that was beaten off still does to the town: how much better the tribe feels */
{
    static uint8_t what, n, g, b, i;
    static uint16_t s, most;
    static uint32_t rich;

    load_colony(k);
    what = 0;
    if (range(0, 12) - 1 >= 1 + 3 * count_forts() || forced) {
        what = range(1, 4);
        if (what == 2 && (range(0, 8) > DIFFICULTY + 2 || has_building(1)))
            what = 1;
        if (what == 4 && has_building(0))
            what = 1;
        if (what == 3 && has_building(2))
            what = 0;
        if (what == 1 && has_building(0) && range(0, 8) > DIFFICULTY)
            what = 0;
    }
    if (what == 1) {
        for (n = 0; n < 100; n++) {
            g = range(0, 15);
            if (n == 0 && d_get16(t_herds + t) == 0 && stock(g) > 52 && range(0, 1) == 0)
                g = G_HORSES;
            s = stock(g);
            if (s >= 10) {
                most = s >> 1;
                s = range(most < 10 ? most : 10, most);
                add_stock(g, -(int16_t)s);
                save_colony();
                if (g == G_HORSES) {
                    d_add(t_herds + t, 1);
                    d_add(t_horses + t, 25);
                }
                if (g == G_MUSKETS)
                    d_add(t_muskets + t, s >= 50 ? 2 : 1);
                news_of(EV_STOLEN, k, g);
                return -4;
            }
        }
    } else if (what == 2) {
        for (n = 0; n < 100; n++) {
            b = range(0, 41);
            if (has_building(b) && raiders_burn[b] && !(rec[R_ITEM] < 42 && building_base[b] == building_base[rec[R_ITEM]])) {
                while (b < 41 && building_base[b + 1] == building_base[b] && has_building(b + 1))
                    b++;
                burn(b);
                save_colony();
                news_of(EV_BURNT, k, b);
                return -12;
            }
        }
    } else if (what == 3) {
        for (i = 0; i < nu; i++)
            if (unation[i] == PLAYER && is_ship(utype[i]) && ux[i] == cx[k] && uy[i] == cy[k]) {
                news_of(EV_SHIP_HIT, k, utype[i]);
                send_home(i, 16);
                return -16;
            }
    } else if (what == 4) {
        s = 1;
        for (i = 0; i < nc; i++)
            if (cnation[i] == PLAYER)
                s += cpop[i];
        rich = gold > 32767 ? 32767 : gold;
        rich = rich * rec[R_POP] / s + 10;
        most = rich > 32767 ? 32767 : (uint16_t)rich;
        if (most >= 50) {
            s = range(50, most);
            if (gold >= s) {
                gold -= s;
                news_of(EV_LOOTED, k, 0);
                return -8;
            }
        }
    }
    news_of(EV_BEATEN, k, TOWNSMEN);
    return 0;
}
