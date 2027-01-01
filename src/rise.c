/* The War of Independence: loyalists take up arms.  The rules are in tools/revolution.py.  In code bank I (bank 37) */
#pragma codeseg BANK_37
#pragma constseg BANK_37
#pragma bssseg BANK_37
#include "game.h"

#define SOLDIER 1
#define DRAGOON 4
#define VETERAN 21
#define RISEN 8                         /* R_STATUS: they have, in this town */

static uint8_t x, y;

static uint8_t next_to(uint8_t k, uint8_t d)            /* a square where they can stand? */
{
    x = cx[k] + DX[d];
    y = cy[k] + DY[d];
    return beach(x, y) && !blocked_for(KING, x, y);
}

void uprising(void) __banked                            /* in one town, where they are most */
{
    static uint8_t k, at, d, i;
    static int16_t n, best;

    if (!range(0, DIFFICULTY + 1) || free_slot() >= WAR_ROOM)
        return;
    best = 0;
    for (k = 0; k < nc; k++) {
        if (cnation[k] != PLAYER)
            continue;
        n = tories(k);
        if (n > best) {
            best = n;
            at = k;
        }
    }
    if (!best)
        return;
    load_colony(at);
    rec[R_STATUS] |= RISEN;
    save_colony();
    while (best && free_slot() < WAR_ROOM)
        for (d = 0; d < 8 && best && free_slot() < WAR_ROOM; d++) {
            if (!next_to(at, d))
                continue;
            i = new_unit(SOLDIER, x, y, NO_SPECIALTY) - 1;
            unation[i] = KING;
            umoves[i] = 0;
            if (best & 1 && range(0, DIFFICULTY + 1))
                uspec[i] = VETERAN;
            if (!((uint8_t)best % 3) && range(0, DIFFICULTY + 1))
                utype[i] = DRAGOON;
            best--;
        }
    ev_count++;
    if (EV_TORIES > ev_kind) {
        ev_kind = EV_TORIES;
        ev_col = at;
        ev_arg = 0;
    }
}
