/* The other powers' soldiers, horsemen and guns.  The rules are in tools/rivals.py: tools/play_check.py compares this with it.
   In code bank R (bank 42) on the Next; on the Aquarius+ at the end of bank 30, after the towns' records and the palettes. */
#ifdef AQPLUS
#pragma codeseg BANK_30
#pragma constseg BANK_30
#pragma bssseg BANK_30
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif
#include "game.h"

#define SOLDIER 1
#define DRAGOON 4
#define GUN 11
#define ARMORY 3
#define SCOUT 5

void arm(void) __banked                                 /* the open town: one of three has a garrison, and every 16 turns what its power can pay for */
{
    static uint8_t x, y, i, t, men, guns, foot, need, ships;
    static uint16_t cost;

    x = cx[rec_col];
    y = cy[rec_col];
    ships = ((TICK + rec_col) & 15) == 0;
    if (ships && stock(G_MUSKETS) < 50 && pays(50 * (price[G_MUSKETS] + 1)))
        add_stock(G_MUSKETS, 50);
    men = guns = 0;
    foot = 255;
    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y) {
            t = utype[i];
            if (t == GUN)
                guns++;
            else if (t == SOLDIER) {
                foot = i;
                men++;
            } else if (t == DRAGOON)
                men++;
        }
    need = need_men(men);
    if (men >= rec[R_POP] >> 1)                         /* (half the people at most) */
        need &= 2;
    if (need && stock(G_MUSKETS) >= 50) {
        t = rec[R_POP] - 1;
        i = enlist(SOLDIER, rec[R_FOLK + 1 + 2 * t], !(need & 1), 0);
        if (i != 255) {
            foot = i;
            men++;
            remove_colonist(t);
            add_stock(G_MUSKETS, -50);
        }
    }
    if (!ships)
        return;
    t = 10 - DIFFICULTY;
    cost = 100 * t;
    if (has_building(ARMORY))
        cost >>= 1;
    if (turn >= 40 && guns < (need & 2 ? 2 : 1))
        enlist(GUN, NO_SPECIALTY, guns, cost);
    if (turn < 100)                                     /* (from then on the level makes them cheaper) */
        t = 10;
    if (men > 1 && foot != 255 && pays(5 * (price[G_HORSES] + 1) * t))
        utype[foot] = DRAGOON;
}

void not_at_war(uint8_t i) __banked                     /* for combat.c, whose bank is full: unit i would go into another power's town during the War of Independence */
{
    tell_tale(TALE_WAR, utype[i] == SCOUT ? WAR_NO_MAYORS : WAR_NO_ATTACK, 255);
}
