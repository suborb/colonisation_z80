/* Which of the atlas's pictures a unit has.  In code bank A (bank 25). */
#ifdef AQPLUS
#pragma codeseg BANK_33
#pragma constseg BANK_33
#else
#pragma codeseg BANK_25
#pragma constseg BANK_25
#endif
#include "game.h"
#include "atlas.h"

static const uint8_t expert_at[6] = { 0, 21, 20, 24, 21, 22 };      /* the specialty of who is an expert at what a unit of this type does */
#define ARTILLERY 11

/* TABLE (the Amiga program's hunk 31): a unit's picture.  A colonist's is by his trade, others who are no experts and a damaged gun have their own (tools/terrain.py unit_picture()) */
uint8_t picture(uint8_t i) __banked
{
    uint8_t t = utype[i], s = uspec[i];

    if (!t)
        return PIC_TRADE + (s < 28 ? s : 19);
    if (t < 6 && s != expert_at[t])
        return PIC_ORDINARY - 1 + t;
    if (t == ARTILLERY && uflag[i] & HURT)
        return PIC_HURT;
    return PIC_UNIT(t);
}
