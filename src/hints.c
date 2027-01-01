/* What the player is told on the map between his moves: the prices in Europe that have changed, and three of the Amiga's hints, once in a game.  Nothing here changes the game.
   In code bank J (bank 38); only `hint` is in the main memory.
   When and what: the Amiga's program, hunk 96 +$39C (@PRICEUP, @PRICEDOWN; not during the War of Independence, and a box for each), hunk 15 +$A6 (@TUTORIAL1: the ship is at sea on the first turn), +$30 (@TUTORIAL2: land has been found) and +$2F0
   (@TUTORIAL3: a pioneer stands where a first colony would do well).  PORT: the prices are together in one box, when the map is next there; a land of 7 squares or more, which counts there as one more good
   square, is taken for granted. */
#include "plat.h"
#include "game.h"
#include "texts.h"

uint8_t hint;

#pragma codeseg BANK_38
#pragma constseg BANK_38
#pragma bssseg BANK_38

enum { PRICES = 1, NEW_LAND, GOOD_PLACE, AT_SEA = 6 };    /* hint; or NEWS and TALE, which are news.c's */
#define PIONEER 2

static uint8_t known, sea_told, was_turn, was_sel, was_x, was_y, what_good;

void hint_forget(void) __banked
{
    known = 0;
    news_forget();
    battles_forget();
    tales_forget();
}

uint8_t hint_due(void) __banked
{
    static uint8_t i, early;

    if (sneak_due())                                    /* (before the fight itself) */
        return TALE_BOX;
    if (battle_due())
        return BATTLE;
    if (tale_due())
        return TALE_BOX;
    i = news_due();
    if (i)
        return i;
    if (tutor_news())
        return TUTOR;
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
    early = !known;
    known = 1;
    if (early)
        sea_told = 0;
    if (prices_due(early)) {
        was_sel = 254;                                  /* (and look again afterwards) */
        return PRICES;
    }
    if (options & NO_HINTS || sel == 255 || rebellion)
        return 0;
    early = no_town();
    if (early && turn == 1 && !sea_told && is_ship(utype[sel])) {
        sea_told = 1;
        return AT_SEA;
    }
    if (early && !(options & LAND_TOLD) && cuts_seen & 1 << CUT_LAND && is_ship(utype[sel]))
        for (i = 0; i < nu; i++)
            if (uboard[i] == sel + 1) {
                options |= LAND_TOLD;
                return NEW_LAND;
            }
    if (tutor_map())
        return TUTOR;
    if (early && !(options & PLACE_TOLD) && utype[sel] == PIONEER && !uboard[sel] && ux[sel] < MAP_W && can_found(sel)) {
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
    box();
    if (hint == AT_SEA) {
        speaker(SAILOR);
        told_s[0] = unit_name[utype[sel]];
        tell(3, T_TUTORIAL1);
    } else if (hint == BATTLE)
        draw_battle();
    else if (hint == TUTOR)
        draw_tutor();
    else if (hint == TALE_BOX) {
        draw_tale();
        return;
    } else if (hint >= NEWS) {
        draw_news();
        return;
    } else if (hint == PRICES) {
        draw_prices();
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

int16_t eased(int16_t much) __banked                    /* a tribe is half as angry at the French, and at one who has Pocahontas */
{
    if (REALM == FRANCE)
        much >>= 1;
    if (has_father(POCAHONTAS))
        much >>= 1;
    return much;
}
