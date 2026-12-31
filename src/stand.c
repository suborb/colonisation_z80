/* The menu of somebody outside the gate of the open town, or of a ship or wagon train in its port: the Amiga's @UNITOPTIONS and @SHIPOPTIONS, for menu.c and ui.c.
   PORT: without "Move to front", which nothing here depends on; and with "Change profession", for the list of professions.
   In code bank B (bank 24). */
#pragma codeseg BANK_24
#pragma constseg BANK_24
#pragma bssseg BANK_24
#include "game.h"

#define ORDERS_OFF 1                    /* the lines; the first only tells */
#define ON_SENTRY 2
#define DIG 3
#define OTHER 4
#define TRADER 12

static uint8_t who, put_x;

uint8_t stand_menu(uint8_t i) __banked                  /* whose it is; the line it begins with: the orders he has now can be cleared, else he digs in */
{
    who = i;
    return uflag[i] & PASSED ? ORDERS_OFF : DIG;
}

static void put(const char *s, uint8_t row, uint8_t ink)
{
    while (*s)
        put_x = wood_put(put_x, row, *s++, ink);
}

void stand_row(uint8_t i, uint8_t x, uint8_t ink) __banked
{
    static uint8_t trader;

    trader = utype[who] >= TRADER;
    put_x = x;
    if (!i) {
        put("Options for ", 1, ink);
        put(unit_name[utype[who]], 1, ink);
        put(":", 1, ink);
    } else if (i == ORDERS_OFF)
        put("Clear orders (activate)", i + 1, ink);
    else if (i == ON_SENTRY)
        put(trader ? "Sentry" : "Sentry / Board ship", i + 1, ink);
    else if (i == DIG)
        put(trader ? "Anchor in harbor (fortify)" : "Fortify", i + 1, ink);
    else if (i == OTHER)
        put(trader ? "Unload all cargo" : "Change profession", i + 1, ink);
    else
        put("No changes", i + 1, ink);
}

uint8_t stand_does(uint8_t i) __banked                  /* line i; 1: he wants the list of professions */
{
    static uint8_t n;

    if (i == OTHER) {
        if (utype[who] < TRADER)
            return 1;
        for (n = nhold; n--; )
            if (hold_ship[n] == who)
                empty_hold(n);
    } else if (i <= DIG) {
        uflag[who] &= ~PASSED;
        if (i == ON_SENTRY)
            uflag[who] |= SENTRY;
        else if (i == DIG)
            uflag[who] |= FORT;
    }
    return 0;
}
