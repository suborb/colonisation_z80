/* What the player is told on the map between his moves: the prices in Europe that have changed, and three of the Amiga's hints, once in a game.  Nothing here changes the game.
   In code bank J (bank 38); only `hint` is in the main memory.
   When and what: the Amiga's program, hunk 96 +$39C (@PRICEUP, @PRICEDOWN; not during the War of Independence, and a box for each), hunk 15 +$A6 (@TUTORIAL1: the ship is at sea on the first turn), +$30 (@TUTORIAL2: land has been found) and +$2F0
   (@TUTORIAL3: a pioneer stands where a first colony would do well).  PORT: the prices are together in one box, when the map is next there; a land of 7 squares or more, which counts there as one more good
   square, is taken for granted. */
#include "plat.h"
#include "game.h"
#include "texts.h"

uint8_t hint;
extern uint8_t was[16], known, sea_told;
extern uint16_t rose, fell;

static uint8_t prices(void)                             /* (in the main code, as its own bank is full, which is there when this is called) */
{
    static uint8_t g, any;

    any = 0;
    rose = fell = 0;
    for (g = 0; g < 16; g++) {
        if (price[g] != was[g]) {
            any = 1;
            if (price[g] > was[g])
                rose |= (uint16_t)1 << g;
            else
                fell |= (uint16_t)1 << g;
        }
        was[g] = price[g];
    }
    if (!known)
        any = sea_told = 0;
    known = 1;
    return rebellion || options & NO_REPORTS ? 0 : any;
}

#pragma codeseg BANK_38
#pragma constseg BANK_38
#pragma bssseg BANK_38

enum { PRICES = 1, NEW_LAND, GOOD_PLACE, AT_SEA = 6 };    /* hint; or NEWS and TALE, which are news.c's */
#define PIONEER 2

uint8_t was[16], known, sea_told;
uint16_t rose, fell;
static uint8_t was_turn, was_sel, was_x, was_y, what_good;

void hint_forget(void) __banked
{
    known = 0;
    news_forget();
    battles_forget();
    tales_forget();
}

uint8_t hint_due(void) __banked
{
    static uint8_t i;

    if (battle_due())
        return BATTLE;
    if (tale_due())
        return TALE_BOX;
    i = news_due();
    if (i)
        return i;
    if (known && TICK == was_turn && sel == was_sel && (sel == 255 || (ux[sel] == was_x && uy[sel] == was_y)))
        return 0;
    if ((uint8_t)(TICK - was_turn) > 1)                 /* (another game) */
        known = 0;
    was_turn = TICK;
    was_sel = sel;
    if (sel != 255) {
        was_x = ux[sel];
        was_y = uy[sel];
    }
    if (prices()) {
        was_sel = 254;                                  /* (and look again afterwards) */
        return PRICES;
    }
    if (options & NO_HINTS || sel == 255 || rebellion || !no_town())
        return 0;
    if (turn == 1 && !sea_told && is_ship(utype[sel])) {
        sea_told = 1;
        return AT_SEA;
    }
    if (!(options & LAND_TOLD) && cuts_seen & 1 << CUT_LAND && is_ship(utype[sel]))
        for (i = 0; i < nu; i++)
            if (uboard[i] == sel + 1) {
                options |= LAND_TOLD;
                return NEW_LAND;
            }
    if (!(options & PLACE_TOLD) && utype[sel] == PIONEER && !uboard[sel] && ux[sel] < MAP_W && can_found(sel)) {
        what_good = good_place(ux[sel], uy[sel]);
        if (what_good) {
            options |= PLACE_TOLD;
            return GOOD_PLACE;
        }
    }
    return 0;
}

void draw_hint(void) __banked
{
    static uint8_t g, row;
    static uint16_t bit_of;

    box();
    if (hint == AT_SEA) {
        speaker(SAILOR);
        told_s[0] = unit_name[utype[sel]];
        tell(3, T_TUTORIAL1);
    } else if (hint == BATTLE)
        draw_battle();
    else if (hint == TALE_BOX) {
        draw_tale();
        return;
    } else if (hint >= NEWS) {
        draw_news();
        return;
    } else if (hint == PRICES) {
        row = 3;
        bit_of = 1;
        for (g = 0; g < 16; g++) {
            if ((rose | fell) & bit_of) {
                told_s[0] = good_name[g];
                told_s[1] = home_port;
                told_n[0] = price[g] ? price[g] - 1 : 0;
                row = tell(row, rose & bit_of ? T_PRICEUP : T_PRICEDOWN);
            }
            bit_of <<= 1;
        }
    } else if (hint == NEW_LAND) {
        speaker(SAILOR);
        tell(3, T_TUTORIAL2);
    } else {
        speaker(SCOUT_MAN);
        told_s[0] = good_name[what_good - 1];
        tell(3, T_TUTORIAL3);
    }
    para_text(23, go_hint);
}
