/* Why a colonist cannot leave his town.  In code bank Q on the Next (bank 12), in bank 43 on the Aquarius+: where there is room. */
#include "game.h"
#include "texts.h"

#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#endif

void says_refused(void) __banked                        /* in the town's header: why the chosen colonist cannot leave, or what the order would do */
{
    tell_part(T_OURWAR, sure ? 24 - sure : 23 + refused);
    refused = 0;
}
