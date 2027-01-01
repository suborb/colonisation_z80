/* The menu of somebody outside the gate of the open town, or of a ship or wagon train in its port: the Amiga's @UNITOPTIONS and @SHIPOPTIONS, for menu.c and ui.c.
   PORT: without "Move to front", which nothing here depends on; and with "Change profession", for the list of professions.
   In code bank B (bank 24). */
#pragma codeseg BANK_24
#pragma constseg BANK_24
#pragma bssseg BANK_24
#include "game.h"
#include "art_ids.h"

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

void load_some(uint8_t g) __banked
{
    static uint8_t tons;

    tons = hold_room(sel, g);
    if (tons > 100)
        tons = 100;
    if (stock(g) < tons)
        tons = stock(g);
    stow(sel, g, tons);
    add_stock(g, -(int16_t)tons);
    save_colony();
}

/* ---- the goods along the bottom, in a town and in Europe: each in a box of its own, as the Amiga has them ---- */
#define BOX_TOP 162
#define SHADE 10
#ifdef AQPLUS
#define EDGE 1                                          /* its letters stand in columns of 4 pixels: the box's sides go where they are in the middle */
#else
#define EDGE 0
#endif

void good_box(uint8_t i, uint8_t gold) __banked         /* gold: so many lines behind the figures, of the chosen one */
{
    static uint8_t x, h;
    static const uint8_t *size;

    x = i << 4;
    size = art_size(ART_GOODS + i);
    h = size[1];
    plat_fill(x, BOX_TOP - 1, 16, 1, BLACK);
    plat_fill(x, BOX_TOP, 16, 1, WHITE);
    x += EDGE;
    plat_fill(x, BOX_TOP + 1, 1, 191 - BOX_TOP, SHADE);
    plat_fill(x + 1, BOX_TOP + 1, 1, 191 - BOX_TOP, WHITE);
    plat_fill(x + 2, BOX_TOP + 1, 14 - EDGE, 191 - BOX_TOP, BG_HEAD);
    if (gold)
        plat_fill(x + 2, 192 - gold, 14 - EDGE, gold, GOLD);
    art_good(x + 2 + ((uint8_t)(14 - size[0]) >> 1), BOX_TOP + 1 + ((uint8_t)(14 - h) >> 1), i);
}

void box_number(uint8_t i, uint8_t row, uint16_t n, uint8_t sign, uint8_t ink, uint8_t paper) __banked
{
    static char text[6];
    static uint8_t len;
#ifndef AQPLUS
    static uint8_t x, k;
#endif

    text[0] = sign;
    len = put_num(text, sign != 0, n);
#ifdef AQPLUS
    show_on((i << 2) + (len < 2 ? 2 : len < 4), row, text, len, ink, paper);
#else
    (void)paper;                                        /* (good_box() has drawn it) */
    x = (i << 4) + 8 - (len << 1);                      /* (a letter is the last three of its four pixels) */
    small_letters = 1;
    for (k = 0; k < len; k++) {
        plat_letter(x, row, text[k], ink);
        x += 4;
    }
    small_letters = 0;
#endif
}

uint16_t gathered(void) __banked        /* the crosses, as they are shown: somebody comes when there are more than `need`, at the start of a turn, and until then there may be some to spare */
{
    return crosses > need ? need + 1 : crosses;
}
