/* How strong the player, or a tribe, is on land.  In code bank R (bank 42) on the Next, in bank 33 on the Aquarius+. */
#ifdef AQPLUS
#pragma codeseg BANK_33
#pragma constseg BANK_33
#pragma bssseg BANK_33
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif
#include "game.h"
#include "tribes.h"
#include "saves.h"

#define NONE 255

uint16_t might_of(uint8_t side, uint8_t land) __banked
{
    static uint8_t i, s;
    static uint16_t every, there;
    uint8_t b;

    every = there = 0;
    for (i = 0; i < nu; i++) {
        if (unation[i] != (side == PLAYER ? PLAYER : NATIVE) || (side != PLAYER && wtribe[uspec[i]] != side - NATIVE))
            continue;
        if (ux[i] >= MAP_W || is_ship(utype[i]))
            continue;
        s = force_of(i, 0);
        every += s;
        plat_peek(REGION_PAGE, (uint16_t)uy[i] * MAP_W + ux[i], &b, 1);
        if (b == land && (side != PLAYER || colony_at(ux[i], uy[i]) == NONE))
            there += s;
    }
    if (there > 255)
        there = 255;
    might_there = there;
    if (side != PLAYER && every > 255)                  /* (not as ?: with that condition: 80cc then returns what happens to be in hl) */
        every = 255;
    return every;
}
