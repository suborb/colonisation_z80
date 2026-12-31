/* A treasure in one of the player's ports.  In code bank E (bank 33) on the Next, M (bank 41) on the Aquarius+. */
#include "game.h"
#include "combat.h"

#ifdef AQPLUS
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#else
#pragma codeseg BANK_33
#pragma constseg BANK_33
#pragma bssseg BANK_33
#endif

uint8_t treasure_home(uint8_t i) __banked                        /* treasure in a port: the King's galleon takes it to Europe, for his share */
{
    static uint16_t n, pct;

    if (utype[i] != 10 || rebellion || colony_at(ux[i], uy[i]) == 255 || !coastal(ux[i], uy[i]))
        return 0;
    pct = tax;
    if (!has_father(CORTES)) {
        pct += pct;
        if (pct < 60)
            pct = 60;
    }
    if (pct > 90)
        pct = 90;
    n = uspec[i] * (100 - pct);                         /* (hundreds of gold, and hundredths) */
    gold += n;
    lose_unit(i);
    fight = RESULT;
    f_end = CASHED;
    f_sum = n;
    f_who = pct;
    return 1;
}
