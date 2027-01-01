/* The cargo of a beaten ship, and the question which of it the player takes.  The rules are in tools/combat.py: tools/play_check.py compares this with it.  In code bank Q (bank 12). */
#include "plat.h"
#include "game.h"
#include "combat.h"

#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#include "texts.h"

#define PRIVATEER 16                    /* the first ship that is no trader */
#define HOLDS 6                         /* the most a ship has */

uint8_t prizes, prize_good[HOLDS], prize_tons[HOLDS];           /* what the player may choose from */
uint8_t prize_pick;

static void rival_cargo(uint8_t i)                      /* what a trader of the other powers carries, which nobody has to know before the player has beaten it */
{
    static uint8_t h, n, g;

    if (rebellion || utype[i] >= PRIVATEER || uspec[i] == 100 || uspec[i] == 101)          /* (on an errand: voyages.c) */
        return;
    for (h = rnd() & 3; h; h--) {
        n = range(20, 100);
        g = 1 + rnd() % 15;
        if (hold_room(i, g) >= n)
            stow(i, g, n);
    }
}

void take_cargo(uint8_t i, uint8_t by) __banked         /* ship `by` has beaten ship i, and takes what it has room for; the player is asked when it was he who attacked */
{
    static uint8_t h, n, g, ask;

    prizes = 0;
    ask = unation[by] == PLAYER && fight == RESULT;
    if (unation[by] == PLAYER)
        rival_cargo(i);
    for (h = 0; h < nhold; h++)
        if (hold_ship[h] == i) {
            g = hold_good[h];
            n = hold_tons[h];
            if (ask) {
                prize_good[prizes] = g;
                prize_tons[prizes++] = n;
                continue;
            }
            if (n > hold_room(by, g))
                n = hold_room(by, g);
            if (n) {
                stow(by, g, n);
                if (!rebellion)
                    tell_tale(TALE_CARGO + ((utype[by] - 13) << 5), n, unation[i] << 6 | unation[by] << 4 | g);
            }
        }
}

uint8_t prize_left(void) __banked                       /* what there is room for */
{
    static uint8_t i, n;

    for (i = n = 0; i < prizes; i++)
        if (hold_room(f_unit, prize_good[i])) {
            prize_good[n] = prize_good[i];
            prize_tons[n++] = prize_tons[i];
        }
    prize_pick = 0;
    return prizes = n;
}

void prize_key(uint16_t keys) __banked
{
    static uint8_t n, g;

    if (keys & DIR_N)
        prize_pick = prize_pick ? prize_pick - 1 : prizes;
    else if (keys & DIR_S)
        prize_pick = prize_pick == prizes ? 0 : prize_pick + 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (prize_pick < prizes) {
            g = prize_good[prize_pick];
            n = hold_room(f_unit, g);
            if (n > prize_tons[prize_pick])
                n = prize_tons[prize_pick];
            stow(f_unit, g, n);
            prizes--;
            for (n = prize_pick; n < prizes; n++) {
                prize_good[n] = prize_good[n + 1];
                prize_tons[n] = prize_tons[n + 1];
            }
            if (prize_left())
                return;
        }
        prizes = 0;
        fight = 0;
    }
}

void draw_prize(void) __banked
{
    static uint8_t i;

    box();
    speaker(SAILOR);
    tell(1, T_PICKACARGO);
    for (i = 0; i <= prizes; i++) {
        small_line(4 + 2 * i, "", i == prize_pick ? GOLD : BG_HEAD);
        if (i == prizes)
            para_add(prizes == 1 ? "Leave it" : "Leave the rest");
        else {
            para_num(prize_tons[i]);
            para_add(" ");
            para_add(good_name[prize_good[i]]);
        }
        small_end();
    }
    para_text(23, choose_hint);
}
