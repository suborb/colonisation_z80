/* The first meeting with a tribe: the player's unit has come next to one of its villages or braves.  The rules are in tools/natives.py meet_near(); what follows is in natives.c meet() and pipe.c.
   In code bank R (bank 42), on the Aquarius+ in B (24). */
#include "game.h"
#include "tribes.h"

#ifdef AQPLUS
#pragma codeseg BANK_24
#pragma constseg BANK_24
#pragma bssseg BANK_24
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif

static uint8_t k, x, y;

static uint8_t met(uint8_t v)                           /* somebody of village v is at x, y */
{
    return (uint8_t)(x - p_unit + 1) < 3 && (uint8_t)(y - p_first + 1) < 3 && meet(v);
}

void meet_near(uint8_t i) __banked
{
    if (is_ship(utype[i]) || uboard[i])
        return;
    p_unit = ux[i];
    p_first = uy[i];
    for (k = 0; k < nv; k++) {
        x = wx[k];
        y = wy[k];
        if (met(k))
            return;
    }
    for (k = 0; k < nu; k++) {
        x = ux[k];
        y = uy[k];
        if (unation[k] == NATIVE && met(uspec[k]))
            return;
    }
}
