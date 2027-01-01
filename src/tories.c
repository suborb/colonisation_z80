/* The War of Independence: how many loyalists would take up arms near a town.  The rules are in tools/revolution.py.  In code bank A (bank 25) */
#pragma codeseg BANK_25
#pragma constseg BANK_25
#pragma bssseg BANK_25
#include "game.h"
#include "siege_tab.h"

#define RISEN 8                         /* R_STATUS: they have, in this town */

int16_t tories(uint8_t k) __banked                        /* how many: fewer with a guard, none beside the King's men */
{
    static uint8_t i;
    static int16_t n;

    n = (uint16_t)(100 - rebels_in(k)) * 2 * cpop[k] / 100 + DIFFICULTY + 1;
    if (rec[R_STATUS] & RISEN)
        return 0;
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER) {
            if (ux[i] == cx[k] && uy[i] == cy[k])
                n -= siege_def[utype[i]];
        } else if (unation[i] == KING && (uint8_t)(ux[i] - cx[k] + 1) < 3 && (uint8_t)(uy[i] - cy[k] + 1) < 3 && utype[i] != MAN_O_WAR)
            return 0;
    for (i = 0; i < 8; i++)
        if (beach(cx[k] + DX[i], cy[k] + DY[i]) && !blocked_for(KING, cx[k] + DX[i], cy[k] + DY[i]))
            return n;
    return 0;
}
