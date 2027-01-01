/* Who goes aboard a ship that leaves Europe.  In code bank R (bank 42), on the Aquarius+ in M (41) */
#ifdef AQPLUS
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif
#include "game.h"

void all_aboard(uint8_t ship) __banked                  /* whoever is on the docks, as long as there is a hold free, but those who were told to stay */
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        if (ux[i] == IN_PORT && !is_ship(utype[i]) && !uboard[i] && !(uflag[i] & FORT) && free_holds(ship))
            uboard[i] = ship + 1;
}
