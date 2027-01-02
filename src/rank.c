/* What a proven soldier or scout is called, and a line of our own words.  In code bank R on the Next (bank 42), in bank 33 on the Aquarius+: where there is room. */
#include "game.h"
#include "texts.h"

#ifdef AQPLUS
#pragma codeseg BANK_33
#pragma constseg BANK_33
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#endif

void para_rank(uint8_t t, uint8_t spec) __banked        /* a soldier or dragoon who is a veteran (21), a scout who is seasoned (22) */
{
    if (spec == 21 && (t == 1 || t == 4))
        para_add("Veteran ");
    else if (spec == 22 && t == 5)
        para_add("Seasoned ");
}

/* (not for a line with a %STRING that is in the caller's bank: that one is away meanwhile) */
uint8_t our_line(uint8_t row, uint8_t n) __banked
{
    para(row);
    tell_part(T_OURPOWERS, n);
    return para_end();
}
