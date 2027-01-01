/* What an older saved game does not say (disk.c loads it over this).  In code bank Q (bank 12) */
#include <string.h>
#include "game.h"
#include "saves.h"

#ifdef AQPLUS
#pragma codeseg BANK_33
#pragma constseg BANK_33
#pragma bssseg BANK_33
#else
#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#endif

void old_game(uint8_t version) __banked
{
    static uint8_t i;

    for (i = 0; i < 4; i++)                             /* (what a game of version 1 does not say) */
        purse[i] = 0;
    cause_start();                                      /* (nor one of version 2, */
    burned = 0;                                         /* nor of version 3, */
    if (version < 5)                                    /* nor of version 4, where all could be seen) */
        memset(seen_bits, 255, BITS);
    memset(tribe_foe, 0, 9);                            /* (nor one of version 5) */
    no_orders();                                        /* (nor of 6) */
    no_setup();                                         /* (nor of 7) */
    cuts_seen = SCENARIO_CUTS;                          /* (nor of 9) */
    memset(income, 0, 64);                              /* (nor of 10) */
    mark_villages();
    forget_names();                                     /* (nor of 11) */
    sailing = 0;
    turn = 0;                                           /* (nor of 13) */
    town_off = 0;                                       /* (nor of 14) */
    tutored = 0xFFFF;                                   /* (nor of 15: who has played so far is no beginner) */
    rumours = 0;                                        /* (nor of 16) */
    memset(aid, 1, AID);                                /* (nor of 17: a ship with a few) */
    PLOTS = 0;
}
