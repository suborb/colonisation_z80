/* The marks of all the villages on the map (signs.c).  In code bank G on the Next (bank 35), in bank 23 on the Aquarius+: where there is room. */
#include "game.h"
#include "visit.h"

#ifdef AQPLUS
#pragma codeseg BANK_23
#pragma constseg BANK_23
#pragma bssseg BANK_23
#else
#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#endif

void mark_villages(void) __banked
{
    static uint8_t v;

    colony_worths();
    for (v = 0; v < nv; v++)
        if (wx[v] != 255)
            mark_village(v, anger_by(v));
}
