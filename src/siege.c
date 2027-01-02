/* A town under siege, and who may leave a town.  The rules are in tools/game_ref.py (besieged, must_stay).  In code bank R (bank 42) on the Next; on the Aquarius+ in banks 35 and 36, where there is room. */
#include "game.h"

#ifdef AQPLUS
#pragma codeseg BANK_36
#pragma constseg BANK_36
#pragma bssseg BANK_36
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif

uint8_t besieged(void) __banked                         /* is the enemy stronger than we are, in the open town and on the squares around it? */
{
    static uint8_t i, n, x, y, left, top;
    static int16_t sum, s;

    left = cx[open_col] - 1;
    top = cy[open_col] - 1;
    sum = 0;
    for (i = 0; i < nu; i++) {
        x = ux[i] - left;
        if (x > 2)
            continue;
        y = uy[i] - top;
        if (y > 2)
            continue;
        if (x == 1 && y == 1) {                         /* (neither a ship in port nor people at sea) */
            if (is_ship(utype[i]))
                continue;
        } else if (uboard[i])
            continue;
        n = unation[i];
        if (n != PLAYER && n != KING && (n > 3 || treaty(n)))
            continue;
        s = force_of(i, 1);
        sum += n == PLAYER ? -s : s;
    }
    return sum > 0;
}

#ifdef AQPLUS
#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#endif

uint8_t must_stay(uint8_t armed) __banked               /* why nobody may leave the open town: 0 he may, 1 he is the last, 2 the stockade, 3 the siege (soldiers and dragoons may) */
{
    if (has_building(0) && rec[R_POP] <= 3)
        return 2;
    if (!armed && besieged())
        return 3;
    return rec[R_POP] == 1;
}

uint8_t held_back(uint8_t armed) __banked               /* the same, and the header will say why; the last one is not told */
{
    refused = must_stay(armed);
    if (refused == 1) {
        refused = 0;
        return 1;
    }
    return refused;
}
