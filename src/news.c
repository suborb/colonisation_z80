/* What the turn brought to the player's towns and docks, on the map.  The Amiga's program tells it in a box for each, with "Continue turn." and "Zoom to colony."; PORT: a list, from which one town after
   another can be seen.  In code bank B (bank 24). */
#include "plat.h"
#include "game.h"

#pragma codeseg BANK_24
#pragma constseg BANK_24
#pragma bssseg BANK_24

#define MOST 16                         /* lines */

static uint8_t n_rep, rep_turn, chosen, r_kind[MOST], r_x[MOST], r_y[MOST], r_arg[MOST], r_much[MOST];     /* (where, as the towns' numbers change; r_x 255: Europe) */

static uint8_t tale, tribe;

void news_forget(void) __banked
{
    n_rep = 0;
    still(EV_NONE, 0, 0);
}

void tell_later(uint8_t kind, uint8_t k, uint8_t arg, uint8_t much) __banked
{
    if (options & NO_REPORTS && (kind != EV_FAITH || !arg))         /* (that the end is near is always told) */
        return;
    if ((kind == EV_TOOLS || kind == EV_NO_PUPIL) && still(kind, k, arg))
        return;
    if (rep_turn != TICK) {
        rep_turn = TICK;
        n_rep = 0;
    }
    if (n_rep == MOST)
        return;
    r_kind[n_rep] = kind;
    r_x[n_rep] = r_y[n_rep] = 255;
    if (k != 255) {
        r_x[n_rep] = cx[k];
        r_y[n_rep] = cy[k];
    }
    r_arg[n_rep] = arg;
    r_much[n_rep++] = much;
}

static uint8_t where_is(uint8_t i)                      /* the town of line i: 255 for Europe, 254 when he has lost it since */
{
    static uint8_t k;

    if (r_x[i] == 255)
        return 255;
    k = colony_at(r_x[i], r_y[i]);
    return k != 255 && !cnation[k] ? k : 254;
}

static void drop(uint8_t i)
{
    for (n_rep--; i < n_rep; i++) {
        r_kind[i] = r_kind[i + 1];
        r_x[i] = r_x[i + 1];
        r_y[i] = r_y[i + 1];
        r_arg[i] = r_arg[i + 1];
        r_much[i] = r_much[i + 1];
    }
}

uint8_t news_due(void) __banked
{
    static uint8_t i;

    for (i = 0; i < n_rep; i++)
        if (where_is(i) == 254)
            drop(i--);
    for (i = 0; i < n_rep; i++)                         /* converts come with a box of their own, first */
        if (r_kind[i] == EV_CONVERT || r_kind[i] == EV_FAITH) {
            tale = where_is(i);
            tribe = r_arg[i];
            drop(i);
            return TALE;
        }
    chosen = 0;
    return n_rep ? NEWS : 0;
}

uint8_t hint_does(uint8_t key, uint8_t row) __banked
{
    static uint8_t i;

    if (hint != NEWS)
        return HINT_CLOSES;
    if (row != 255) {                                   /* (a line is a row) */
        row += chosen - gold_top;
        if (row > n_rep)
            return HINT_STAYS;
        chosen = row;
    } else if (key == K_UP) {
        chosen = chosen ? chosen - 1 : n_rep;
        return HINT_MOVED;
    } else if (key == K_DOWN) {
        chosen = chosen == n_rep ? 0 : chosen + 1;
        return HINT_MOVED;
    } else if (key == K_ESC)
        chosen = 0;
    else if (key != K_ENTER && key != ' ')
        return HINT_STAYS;
    if (!chosen) {
        n_rep = 0;
        return HINT_CLOSES;
    }
    spot = where_is(chosen - 1);
    for (i = 0; i < n_rep; i++)                         /* he sees there what else has happened: an emigrant may be at sea before he is back */
        if (where_is(i) == spot)
            drop(i--);
    return spot == 255 ? HINT_EUROPE : HINT_TOWN;
}

void draw_news(void) __banked
{
    static uint8_t i, kind, col, arg;

    if (hint == TALE) {
        draw_converts(tale, tribe);
        return;
    }
    small_letters = 1;
    para_text(0, "News of the colonies, Your Excellency:");
    small_line(2, "Continue turn.", chosen ? BG_HEAD : GOLD);
    small_end();
    kind = ev_kind;
    col = ev_col;
    arg = ev_arg;
    for (i = 0; i < n_rep; i++) {
        small_line(3 + i, "", chosen == i + 1 ? GOLD : BG_HEAD);
        ev_kind = r_kind[i];
        ev_col = where_is(i);
        ev_arg = r_arg[i];
        if (ev_kind == EV_FULL) {
            para_town(ev_col);
            para_add(": the warehouse is full of ");
            para_add(good_name[ev_arg]);
            if (r_much[i]) {
                para_add(", ");
                para_num(r_much[i]);
                para_add(" lost");
            }
        } else
            event_words();
        small_end();
    }
    ev_kind = kind;
    ev_col = col;
    ev_arg = arg;
    para_text(23, "Press Enter to go there, Esc to continue");
}
