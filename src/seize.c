/* Whoever is on a square where the King's men land is lost, and so are those at sea when the war begins.  The rules are in tools/revolution.py.  In code bank B (bank 24; on the Aquarius+ K, 39) */
#ifdef AQPLUS
#pragma codeseg BANK_39
#pragma constseg BANK_39
#pragma bssseg BANK_39
#else
#pragma codeseg BANK_24
#pragma constseg BANK_24
#pragma bssseg BANK_24
#endif
#include "plat.h"
#include "game.h"

static uint8_t i, n, at_y;

void seize(uint8_t x, uint8_t y) __banked               /* whoever is on a square he lands on is lost */
{
    at_y = y;                                           /* (those who are dead are at 255) */
    i = 0;
    while ((i = plat_find(ux, x, i, nu)) != 255) {
        n = unation[i];
        if (uy[i] == at_y && n != KING) {
            if (!(n | uboard[i]))                       /* (PLAYER; nothing is said of those aboard a ship) */
                seized(i);
            lose_unit(i);
        }
        i++;
    }
}
