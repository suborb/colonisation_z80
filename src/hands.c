/* What the player's hand does on the map and on a colony's screen: the next unit, the cursor, founding a town and its name, the orders in a town.  In code bank L (bank 40), with the front end.  The rules are in tools/game_ref.py: tools/play_check.py compares this with it. */
#pragma codeseg BANK_40
#pragma constseg BANK_40
#include "game.h"
#include "sounds.h"

#include "towns_tab.h"

#define MAX_COLONISTS 32

static uint8_t at_sea(uint8_t i)                        /* aboard a ship with no land beside her: he has nowhere to go, and is not asked */
{
    static uint8_t d, x, y;

    if (!uboard[i])
        return 0;
    for (d = 0; d < 8; d++) {
        x = ux[i] + DX[d];
        y = uy[i] + DY[d];
        if (x < MAP_W && y < MAP_H && !is_water_sq(terrain_map[(uint16_t)y * MAP_W + x]))
            return 0;
    }
    return 1;
}

void select_next(void) __banked                      /* the next of the player's units that still has movement, after the selected one */
{
    uint8_t n, i = sel == 255 ? nu - 1 : sel;

    for (n = 0; n < nu; n++) {
        if (++i >= nu)
            i = 0;
        if (unation[i] == PLAYER && umoves[i] > 0 && !(uflag[i] & PASSED) && !at_sea(i)) {
            sel = i;
            center_on(ux[i], uy[i]);
            curx = ux[i];
            cury = uy[i];
            return;
        }
    }
    sel = 255;
}

static void name_town(uint8_t k)                        /* the next name on its nation's list that no town has had */
{
    static uint8_t i, n;
    static const uint8_t *p;

    town_name[k] = NO_NAME;
    if (cnation[k] > 3)
        return;
    for (p = name_list + name_first[power_of(cnation[k])]; (n = *p) != NO_NAME; p++) {
        for (i = 0; i < k && town_name[i] != n; i++)
            ;
        if (i == k) {
            town_name[k] = n;
            return;
        }
    }
}

void add_town(uint8_t x, uint8_t y, uint8_t nation, uint8_t spec) __banked
{
    raze_city((uint16_t)y * MAP_W + x);
    cx[nc] = x; cy[nc] = y; cnation[nc] = nation;
    nc++;
    name_town(nc - 1);
    new_colony(nc - 1, spec);
}

void found_colony(uint8_t i) __banked
{
    uint8_t x = ux[i], y = uy[i], used = uwork[i] >> 4;

    noise = SND_HAMMERS;
    cut(CUT_TOWN);
    naming |= N_TOWN;
    name_col = nc;
    remove_unit(i);                                 /* the colonist is now the colony */
    add_town(x, y, PLAYER, uspec[i]);
    load_colony(nc - 1);                            /* and what he carried is in its store, but the tools a pioneer has used */
    hand_in(utype[i]);
    add_stock(G_TOOLS, -20 * (int16_t)used);
    save_colony();
}

/* an order on the colony screen: Space the next colonist, a direction sends him to that square (again: the next crop), T the next indoor job, B the next thing to build; S the next ship in port, G the next good,
   L loads it, U unloads a hold */
uint8_t colony_key(uint16_t keys) __banked
{
    uint8_t d;
    uint16_t n;

    if (keys & KEY_SELECT) {
        if (++csel >= rec[R_POP])
            csel = 0;
    } else if (keys & KEY_ENDTURN)
        order_indoors(csel);
    else if (keys & KEY_BUILD)
        order_build();
    else if (keys & KEY_SHIPS)
        next_ship(cx[open_col], cy[open_col]);
    else if (keys & KEY_GOOD)
        cur_good = (cur_good + 1) & 15;
    else if (keys & KEY_LOAD) {                         /* up to 100 tons aboard the chosen ship */
        if (cur_ship == 255)
            return 0;
        n = hold_room(cur_ship, cur_good);
        if (n > 100)
            n = 100;
        if (n > stock(cur_good))
            n = stock(cur_good);
        stow(cur_ship, cur_good, n);
        add_stock(cur_good, -(int16_t)n);
    } else if (keys & KEY_UNLOAD) {
        n = cur_ship == 255 ? 0 : take_hold(cur_ship, 0, &d);
        if (n)
            add_stock(d, n);
        else if (has_building(B_CUSTOM_HOUSE))          /* nothing to unload: does the custom house sell the good? */
            put16(R_CUSTOM, get16(R_CUSTOM) ^ (uint16_t)1 << cur_good);
    } else {
        for (d = 0; d < 8; d++)
            if (keys & (1 << d)) {
                order_field(csel, d, 0);
                return 1;
            }
        return 0;
    }
    return 1;
}

/* move the map cursor one square in direction d, keeping it on the map and in view (the view scrolls when it gets within a square of the edge) */
void move_cursor(uint8_t d) __banked
{
    uint8_t x = curx + DX[d], y = cury + DY[d];

    if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2)
        return;
    curx = x;
    cury = y;
    if (curx < vx + 1 && vx > 0)
        vx--;
    if (curx + 2 > vx + VIEW_W && vx < MAP_W - VIEW_W)
        vx++;
    if (cury < vy + 1 && vy > 0)
        vy--;
    if (cury + 2 > vy + VIEW_H && vy < MAP_H - VIEW_H)
        vy++;
}

static uint8_t walk_out(void)                           /* the chosen colonist: his unit's number + 1, or 0 */
{
    static uint8_t u;

    u = new_unit(0, cx[open_col], cy[open_col], rec[R_FOLK + 1 + 2 * csel]);
    if (u) {
        remove_colonist(csel);
        if (csel >= rec[R_POP])
            csel = 0;
    }
    return u;
}

void town_key(uint8_t keys) __banked                     /* O and P on the colony screen */
{
    static uint8_t was, i, why;

    if (keys & KEY_OUT) {
        was = sure;
        sure = 0;
        why = must_stay(0);
        if (why == 1) {      /* the last colonist: is the town abandoned? */
            if (was != 2) {
                sure = 2;
                return;
            }
            for (i = 0; i < nu; i++)
                if (unation[i] == PLAYER && is_ship(utype[i]) && ux[i] == cx[open_col] && uy[i] == cy[open_col])
                    return;
            if (!new_unit(0, cx[open_col], cy[open_col], rec[R_FOLK + 1]))
                return;
            remove_colonist(0);
            cx[open_col] = 255;                         /* (not where the dead units are) */
            cy[open_col] = 254;
            cnation[open_col] = DEAD;
            open_col = 255;
        } else if (!why)
            walk_out();
    } else if (sure == 1) {
        clear_trade(csel);
        sure = 0;
    } else
        sure = rec[R_FOLK + 1 + 2 * csel] < 25 && rec[R_FOLK + 1 + 2 * csel] != 19;
}

/* ---- a trade outside the town, from the menu of jobs (menu.c) ---- */
static const uint8_t trade_type[] = { 0, PIONEER, 1, 5, 4, 3 };          /* unit types: a colonist, pioneer, soldier, scout, dragoon, missionary */

void go_out_as(uint8_t what) __banked
{
    uint8_t u;

    what = trade_type[what];
    if (outsider >= A_GOODS_LINE) {                                               /* first out of the gate */
        if (held_back(what == 1 || what == 4))
            return;
        u = walk_out();
        if (!u)
            return;
        save_colony();
        outsider = u - 1;
    } else if (utype[outsider] != what)
        hand_back(outsider);
    else
        return;
    if (what == PIONEER)
        take_gear(outsider, G_TOOLS);
    if (what == 1 || what == 4)
        take_gear(outsider, G_MUSKETS);
    if (what == 5 || what == 4)
        take_gear(outsider, G_HORSES);
    if (what == 3)
        bless(outsider);
}
