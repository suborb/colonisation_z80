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

static void met(uint8_t v)                              /* somebody of village v is at x, y (one question at a time) */
{
    if (!plea && (uint8_t)(x - p_unit + 1) < 3 && (uint8_t)(y - p_first + 1) < 3)
        meet(v);
}

static void braves(void)                                /* is one next to p_unit, p_first? */
{
    for (k = 0; k < nu; k++)
        if (unation[k] == NATIVE) {                     /* (first: this is done for each of our units, every turn) */
            x = ux[k];
            y = uy[k];
            met(uspec[k]);
        }
}

static uint8_t stands(uint8_t i)                        /* unit i, on land */
{
    if (is_ship(utype[i]) || uboard[i])
        return 0;
    p_unit = ux[i];
    p_first = uy[i];
    return 1;
}

void meet_near(uint8_t i) __banked
{
    if (!stands(i))
        return;
    for (k = 0; k < nv; k++) {
        x = wx[k];
        y = wy[k];
        met(k);
    }
    braves();
}

void braves_near(void) __banked                         /* the braves have moved: next to a town or to somebody of ours? */
{
    static uint8_t i;

    hold_land();                                        /* (everybody has moved: src/block.c) */
    for (i = 0; i < nc && !plea; i++)
        if (cnation[i] == PLAYER) {
            p_unit = cx[i];
            p_first = cy[i];
            braves();
        }
    for (i = 0; i < nu && !plea; i++)
        if (unation[i] == PLAYER && stands(i))
            braves();
}
