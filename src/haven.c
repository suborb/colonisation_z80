/* Where the King's ship lands.  The rules are in tools/revolution.py.  In code bank K (bank 39; on the Aquarius+ L, 40) */
#ifdef AQPLUS
#pragma codeseg BANK_40
#pragma constseg BANK_40
#pragma bssseg BANK_40
#else
#pragma codeseg BANK_39
#pragma constseg BANK_39
#pragma bssseg BANK_39
#endif
#include "game.h"

uint8_t sea_side(uint8_t k) __banked                    /* the square of the sea beside town k with the most land to step on: 0 to 7, or 8 */
{
    static uint8_t d, n, x, y, best, at;
    uint8_t there;

    at = 8;
    best = 0;
    for (d = 0; d < 8; d++) {
        x = cx[k] + DX[d];
        y = cy[k] + DY[d];
        if (!bit(ocean_bits, (uint16_t)y * MAP_W + x))
            continue;
        n = landings(k, x, y);
        there = occupants(x, y);
        if (n && there > 127 && there != 255)
            n = 1;
        if (n > best) {
            best = n;
            at = d;
        }
    }
    return at;
}
