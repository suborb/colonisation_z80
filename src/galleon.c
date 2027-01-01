/* Treasure, and the galleon it needs: which ships have room, and the answer to the King's offer (the rest is in treasure.c).
   In code bank R on the Next (bank 42), in bank 43 on the Aquarius+: where there is room. */
#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif
#include "game.h"
#include "combat.h"

#define TREASURE 10

uint8_t takes(uint8_t ship, uint8_t i) __banked         /* has the ship room for him?  Treasure needs all six holds of a galleon */
{
    return free_holds(ship) > (utype[i] == TREASURE ? 5 : 0);
}

void treasure_key(uint16_t keys) __banked
{
    if (fight == KINGS_OFFER && keys & (DIR_N | DIR_S))
        h_pick ^= 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (fight == KINGS_OFFER && !h_pick)
            treasure_sold(h_unit);
        else
            fight = 0;
    }
}
