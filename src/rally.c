/* The War of Independence: who takes up arms.  The rules and where they come from are in tools/revolution.py: tools/play_check.py compares this with it.
   In code bank A (bank 25). */
#pragma codeseg BANK_25
#pragma constseg BANK_25
#pragma bssseg BANK_25
#include "game.h"

#define SOLDIER 1
#define DRAGOON 4
#define CONT_CAVALRY 7
#define CONT_ARMY 9
#define VETERAN 21

static void tell_of(uint8_t kind, uint8_t k, uint8_t arg)
{
    ev_count++;
    if (kind > ev_kind) {
        ev_kind = kind;
        ev_col = k;
        ev_arg = arg;
    }
}

static void mobilise(uint8_t k)                         /* the Continental Army: the veterans of town k, soldiers first, then those at work, for 50 muskets each */
{
    static uint8_t i, n, left;

    n = rebels_in(k);
    if (n < MAJORITY)
        return;
    left = (uint16_t)cpop[k] * (uint8_t)(n - 50) / 50;
    if (left > cpop[k] >> 1)
        left = cpop[k] >> 1;
    if (!left)
        left = 1;
    n = left;
    for (i = 0; i < nu && left; i++)
        if (unation[i] == PLAYER && ux[i] == cx[k] && uy[i] == cy[k] && uspec[i] == VETERAN && (utype[i] == SOLDIER || utype[i] == DRAGOON)) {
            utype[i] = utype[i] == SOLDIER ? CONT_ARMY : CONT_CAVALRY;
            left--;
        }
    i = 0;
    while (left && i < rec[R_POP] && rec[R_POP] > 1 && stock(G_MUSKETS) >= 50 && free_slot() < WAR_ROOM) {
        if (rec[R_FOLK + 1 + 2 * i] != VETERAN) {
            i++;
            continue;
        }
        remove_colonist(i);
        add_stock(G_MUSKETS, -50);
        save_colony();
        new_unit(CONT_ARMY, cx[k], cy[k], VETERAN);
        left--;
    }
    if (n > left)
        tell_of(EV_MUSTERED, k, n - left);
}

void rally(void) __banked                                        /* before the King's ships */
{
    static uint8_t k;

    if (!rebellion)
        return;
    if (!levy) {                                        /* the first turn */
        levy = 1;
        for (k = 0; k < nc; k++)
            if (cnation[k] == PLAYER)
                mobilise(k);
    }
}

/* ---- for congress.c, whose bank is full ---- */
#define NFATHERS 25
void freedom_level(void) __banked                                /* the bells the next father costs */
{
    uint8_t f, n = 0;
    uint16_t v = (DIFFICULTY * 2 + 6) * 8;

    if (turn >= 108)                                    /* from 1600 */
        v += v / 2;
    if (rebellion) {                                    /* (those that bring help: tools/revolution.py) */
        freedom = next_father == HELP ? 2000 + 1500 * DIFFICULTY : MOST_BELLS;          /* (once it has come, they are counted for the score) */
        return;
    }
    for (f = 0; f < NFATHERS; f++)
        n += has_father(f);
    freedom = (n + 1) * v + 1;
    if (!n)
        freedom /= 2;
}
