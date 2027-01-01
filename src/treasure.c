/* A treasure in one of the player's ports, and those of the other powers: what they find in the lost cities and in the villages they burn, and the way home with it.  The rules are in tools/rivals.py and
   tools/combat.py: tools/play_check.py compares this with them.  In code bank Q (bank 12). */
#include "game.h"
#include "combat.h"

#define TREASURE 10
#define CAPITAL 4                       /* v_flags */

extern uint8_t v_flags[];               /* natives.c, in bank D */

#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12

uint8_t treasure_home(uint8_t i) __banked                        /* treasure in a port: the King's galleon takes it to Europe, for his share */
{
    static uint16_t n, pct;

    if (utype[i] != TREASURE || rebellion || colony_at(ux[i], uy[i]) == 255 || !coastal(ux[i], uy[i]))
        return 0;
    pct = tax;
    if (!has_father(CORTES)) {
        pct += pct;
        if (pct < 60)
            pct = 60;
    }
    if (pct > 90)
        pct = 90;
    n = uspec[i] * (100 - pct);                         /* (hundreds of gold, and hundredths) */
    gold += n;
    lose_unit(i);
    fight = RESULT;
    f_end = CASHED;
    f_sum = n;
    f_who = pct;
    return 1;
}

/* ---- the other powers' ---- */
void rival_hoard(uint8_t n, uint8_t x, uint8_t y, uint8_t much) __banked        /* in hundreds of gold: somebody has to take it to a town of theirs */
{
    static uint8_t u;

    u = new_unit(TREASURE, x, y, much);
    if (u)
        unation[u - 1] = n;
    else
        pay_in(n, 100 * (uint16_t)much);
}

void rival_loots(uint8_t n, uint8_t v, uint8_t level) __banked          /* they burn a village */
{
    level = loot(level | RIVALS, d_get(v_flags + v) & CAPITAL);
    if (level)
        rival_hoard(n, wx[v], wy[v], level);
}

void rival_cash(uint8_t i) __banked                     /* it has come to their town: it is theirs, and we hear of it */
{
    tell_tale(TALE_FLEET, uspec[i], unation[i]);
    pay_in(unation[i], 100 * (uint16_t)uspec[i]);
    lose_unit(i);
}

void rival_finds(uint8_t i) __banked                    /* in a lost city */
{
    static uint8_t what, v;

    v = terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]];
    what = rnd() % 9;
    if (what == 1)                                      /* burial mounds: treasure, nothing, or trinkets */
        what = rnd() % 3;
    else if (!what) {                                   /* the Seven Cities are in high land or in deserts */
        if (!((v & 32) || (v < 24 && (v & 7) == 1)) || (rumours & 56) == 56)
            return;
        rumours += 8;
    }
    if (!what)
        rival_hoard(unation[i], ux[i], uy[i], range(21, 40));
    else if (what == 2)                                 /* ruins, or trinkets */
        pay_in(unation[i], 10 * range(3, 24));
}
