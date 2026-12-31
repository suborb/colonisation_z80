/* For the Europe screen (port.c), in code bank C (bank 23), where there is room */
#include "plat.h"
#include "game.h"

#pragma codeseg BANK_23
#pragma constseg BANK_23
#pragma bssseg BANK_23

static uint16_t sum;

static void add(uint8_t v) { sum = sum * 25173 + v + 1; }

uint16_t port_sum(void) __banked                        /* another when something else is to be seen in the harbour: the ships, the people, the holds, who is chosen */
{
    static uint8_t i;

    sum = 0;
    add(cur_ship);
    add(outsider < A_GOODS_LINE ? outsider : 255);
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER) {
            add(i);
            add(ux[i]);
            add(utype[i]);
            add(uspec[i]);
            add(uflag[i]);
            add(uboard[i]);
        }
    for (i = 0; i < nhold; i++) {
        add(hold_ship[i]);
        add(hold_good[i]);
        add(hold_tons[i]);
    }
    return sum;
}
