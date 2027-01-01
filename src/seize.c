/* Whoever is on a square where the King's men land is lost.  The rules are in tools/revolution.py.  In code bank B (bank 24; on the Aquarius+ K, 39) */
#ifdef AQPLUS
#pragma codeseg BANK_39
#pragma constseg BANK_39
#pragma bssseg BANK_39
#else
#pragma codeseg BANK_24
#pragma constseg BANK_24
#pragma bssseg BANK_24
#endif
#include "game.h"

void seize(uint8_t x, uint8_t y) __banked               /* whoever is on a square he lands on is lost */
{
    static uint8_t i;

    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y && unation[i] != KING && unation[i] != DEAD) {
            if (unation[i] == PLAYER) {
                ev_count++;
                if (EV_SEIZED > ev_kind) {
                    ev_kind = EV_SEIZED;
                    ev_col = 255;
                    ev_arg = utype[i];
                }
            }
            lose_unit(i);
        }
}
