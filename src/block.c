/* Land that an enemy keeps from being worked, and the computer's soldiers who dig in beside a town.  The rules are in tools/combat.py (keeps_land, blockade, hold_land).  In code bank R (bank 42) on the Next, in banks 41, 40 and 12 on the Aquarius+. */
#include "game.h"

#ifdef AQPLUS
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif

#define PIONEER 2
#define TREASURE 10

static uint8_t holds(uint8_t i)                         /* dug in, and somebody who fights, or a pioneer of the player's */
{
    uint8_t t;

    if (!(uflag[i] & FORT) || unation[i] == NATIVE)
        return 0;
    t = utype[i];
    if (t == PIONEER)
        return unation[i] == PLAYER;
    return t == 1 || t == 4 || (t > 5 && t < 12 && t != TREASURE);
}

uint8_t holder(uint8_t x, uint8_t y, uint8_t nation) __banked
{
    static uint8_t i;

    for (i = 0; (i = plat_find(ux, x, i, nu)) != 255; i++)          /* (asked for every field of every town) */
        if (uy[i] == y && unation[i] != nation && holds(i))
            return ++i;
    return 0;
}

#ifdef AQPLUS
#pragma codeseg BANK_40
#pragma constseg BANK_40
#pragma bssseg BANK_40
#endif

uint8_t taken(uint8_t x, uint8_t y) __banked             /* a square without anybody in a town of ours: 0, 1 the natives' land, or 2 + what unit of an enemy's keeps it */
{
    static uint8_t i;

    i = holder(x, y, PLAYER);
    return i ? 2 + utype[i - 1] : claimed(x, y);
}

#ifdef AQPLUS
#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#endif

uint8_t blockade(uint8_t i) __banked                      /* alone on his square, beside another nation's town, he stays there */
{
    static uint8_t k, x, y, d;

    x = ux[i];
    y = uy[i];
    if (colony_at(x, y) != 255)
        return 0;
    for (k = 0; k < nu; k++)
        if (k != i && ux[k] == x && uy[k] == y)
            return 0;
    for (d = 0; d < 8; d++) {
        k = colony_at(x + DX[d], y + DY[d]);
        if (k != 255 && cnation[k] != unation[i]) {
            uflag[i] |= FORT | SENTRY;                  /* (one in a garrison has FORT alone, and stays) */
            return 1;
        }
    }
    return 0;
}

#ifdef AQPLUS
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#endif

void hold_land(void) __banked                           /* whoever works where an enemy has dug in finds something else to do */
{
    static uint8_t i, x, y;

    for (i = 0; i < nu; i++)
        if (holds(i)) {
            x = ux[i];
            y = uy[i];
            if (colony_at(x, y) == 255)                 /* (nobody works where a town is, nor beside Europe) */
                clear_square(x, y);
        }
}
