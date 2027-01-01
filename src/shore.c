/* The squares where the King's men land: what they are and who is there.  The rules are in tools/revolution.py.  In code bank P (bank 30; on the Aquarius+ 43) */
#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_30
#pragma constseg BANK_30
#pragma bssseg BANK_30
#endif
#include "game.h"

#define MAN_O_WAR 18

uint8_t beach(uint8_t x, uint8_t y) __banked            /* is it land, outside every town and village? */
{
    return x && x < MAP_W - 1 && y && y < MAP_H - 1 && !is_water_sq(terrain_map[(uint16_t)y * MAP_W + x]) && !settled(x, y);
}

uint8_t lands_on(uint8_t k, uint8_t x, uint8_t y) __banked      /* and is it beside town k? */
{
    return (uint8_t)(x - cx[k] + 1) < 3 && (uint8_t)(y - cy[k] + 1) < 3 && beach(x, y);
}

uint8_t occupants(uint8_t x, uint8_t y) __banked           /* how many are on the square, 128 more when one is a man-o-war, 255: the King's men */
{
    static uint8_t i, n, big;

    n = big = 0;
    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y && unation[i] != DEAD) {
            if (unation[i] == KING)
                return 255;
            if (utype[i] == MAN_O_WAR)
                big = 128;
            n++;
        }
    return n | big;
}
