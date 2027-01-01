/* What a proven soldier or scout is called.  In code bank R on the Next (bank 42), in bank 40 on the Aquarius+: where there is room. */
#include "game.h"

#ifdef AQPLUS
#pragma codeseg BANK_40
#pragma constseg BANK_40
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
