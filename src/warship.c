/* What a warship sees.  The rules are in tools/combat.py (hunts, prey, lies_off): tools/play_check.py compares this with it.
   In code bank I (bank 37), for combat.c, which has no room; the first part is in the main code. */
#include "game.h"

#define PRIVATEER 16

uint8_t p_x, p_y;                                       /* look_out: where the ship is */

uint8_t hunts(uint8_t i, uint8_t j)                     /* would warship i attack ship j?  (a privateer flies no flag: she needs no war) */
{
    return pact_of(unation[i], unation[j]) == WAR || (utype[i] == PRIVATEER && unation[i] != unation[j] && unation[i] < 4 && unation[j] < 4);
}

#ifdef AQPLUS
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#else
#pragma codeseg BANK_33
#pragma constseg BANK_33
#pragma bssseg BANK_33
#endif

static uint8_t off_by(uint8_t a, uint8_t b) { return a > b ? a - b : b - a; }

uint8_t look_out(uint8_t i) __banked                             /* the nearest ship at sea for warship i, the first of equals: how far, at (p_x, p_y); LIES_OFF, or HUNT + 1: none */
{
    static uint8_t j, n, k, least;

    least = HUNT + 1;
    for (j = 0; j < nu; j++) {
        n = off_by(ux[j], ux[i]);
        k = off_by(uy[j], uy[i]);
        if (k > n)
            n = k;
        if (n < least && is_ship(utype[j]) && ux[j] < OFF_MAP && hunts(i, j) && colony_at(ux[j], uy[j]) == 255) {
            least = n;
            p_x = ux[j];
            p_y = uy[j];
        }
    }
    if (least > HUNT)
        for (k = 0; k < nc; k++)
            if (off_by(cx[k], ux[i]) < 2 && off_by(cy[k], uy[i]) < 2 && (pact_of(unation[i], cnation[k]) == WAR || (utype[i] == PRIVATEER && cnation[k] < 4 && cnation[k] != unation[i])))
                return LIES_OFF;
    return least;
}
