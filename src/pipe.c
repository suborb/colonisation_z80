/* The peace pipe: what comes of the answer when a tribe has welcomed us.  The rules are in tools/tribes.py smoke().  In code bank R (bank 42), on the Aquarius+ in N (6). */
#include "game.h"
#include "tribes.h"

#ifdef AQPLUS
#pragma codeseg BANK_6
#pragma constseg BANK_6
#pragma bssseg BANK_6
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif

void smoke(uint8_t no) __banked
{
    uint8_t t;

    t = wtribe[p_village];
    if (no) {
        plea = SHUNNED;
        tribe_foe[MAD] |= 1 << t;                       /* (they have said so) */
        offend(t, home_of(PLAYER) - 1 ? 100 : 50);      /* (the French half) */
    } else {
        plea = PIPE;
        settle_at(p_unit, p_first);
    }
}
