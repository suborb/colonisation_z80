/* What the keys do on the map.  In code bank L (bank 40). */
#include "game.h"
#include "saves.h"
#include "texts.h"
#include "combat.h"

#pragma codeseg BANK_40
#pragma constseg BANK_40
#pragma bssseg BANK_40

void unit_step(uint8_t d) __banked                           /* the selected unit's */
{
    uint8_t k;

    if (try_move(sel, d)) {
        if (ux[sel] <= vx || ux[sel] >= vx + VIEW_W - 1 || uy[sel] <= vy || uy[sel] >= vy + VIEW_H - 1)
            center_on(ux[sel], uy[sel]);
        if (is_ship(utype[sel]) && fort_fire(sel)) {
            select_next();
            draw_map();
            return;
        }
        k = treasure_home(sel);
        explore(sel);
        if (!k && !rumor && !plea && umoves[sel] == 0)
            select_next();
    } else if (is_ship(utype[sel]))             /* against the shore: whoever sleeps aboard wakes */
        for (k = 0; k < nu; k++)
            if (uboard[k] == sel + 1)
                uflag[k] &= ~SENTRY;
    draw_map();
}

void orders_on_map(uint16_t keys) __banked                    /* the keys that have just gone down, when there is no question */
{
    uint8_t d, k;

    news = 0;
    if (keys & KEY_SHIPS) {
        if (!rebellion)
            open_europe();
        else
            draw_all();
        return;
    }
    if (keys & KEY_LOAD) {                          /* L: liberty */
        in_congress = 1;
        if (rebellion)
            draw_war();
        else {
            draw_congress();
            draw_cause();
        }
        disk_hint();
        return;
    }
    if (keys & KEY_BUILD) {
        if (sel != 255 && utype[sel] != PIONEER && can_found(sel)) {        /* (a pioneer builds roads with B: he founds by way of O) */
            found_colony(sel);
            select_next();
        } else if (sel != 255 && can_join(sel)) {
            join_colony(colony_at(ux[sel], uy[sel]), utype[sel], uspec[sel]);
            add_stock(G_TOOLS, -20 * (int16_t)(uwork[sel] >> 4));       /* (what a pioneer has used) */
            save_colony();
            remove_unit(sel);
            select_next();
        } else if (sel != 255 && can_sail(sel)) {
            sail_to_europe(sel);
            select_next();
        } else {                                    /* a pioneer: a road */
            k = order_work(sel, ROADWORK);
            if (k && !claim)
                select_next();
        }
    } else if (keys & KEY_SELECT) {
        if (keys & KEY_ENDTURN && sel != 255)       /* no orders this turn */
            umoves[sel] = 0;
        select_next();
    } else if (keys & KEY_UNLOAD) {                   /* U: dig in */
        dig_in();
        if (sel != 255 && uflag[sel] & FORT)
            select_next();
    } else if (keys & KEY_GOOD) {                   /* G: a pioneer's ground, or gear */
        k = order_work(sel, PLOWING);
        if (!k && sel != 255 && utype[sel] >= 12 && utype[sel] <= 18)
            go_to();                     /* G: a ship or wagon train goes to a town, or to Europe */
        else if (!k)
            gear();
        else if (!claim)
            select_next();
    }
    else if (keys & KEY_ENDTURN)
        end_turn();
    else if (keys & KEY_OPEN) {
        if (sel != 255) {                           /* with a unit selected, Enter lets go of it and returns to the map cursor */
            curx = ux[sel];
            cury = uy[sel];
            sel = 255;
        } else {
            k = colony_at(curx, cury);
            if (k != 255 && cnation[k] == PLAYER) {     /* (a foreign one opens only to a scout: envoy.c) */
                show_town(k);
                return;
            }
        }
    } else {
        for (d = 0; d < 8; d++)
            if (keys & (1 << d))
                break;
        if (d == 8)
            return;
        if (sel != 255) {
            k = at_gates(sel, d);
            if (k) {
                draw_map();
                return;
            }
            k = can_attack(sel, d);
            if (k) {
                ask_fight(sel, d);
                draw_map();
                return;
            }
            for (k = 0; k < nv; k++)
                if (umoves[sel] && wx[k] == (uint8_t)(ux[sel] + DX[d]) && wy[k] == (uint8_t)(uy[sel] + DY[d])) {
                    enter_village(sel, k);
                    draw_map();
                    return;
                }
            k = enter_market(sel, d) || ask_sail(sel, d);
            if (k) {
                draw_map();
                return;
            }
            unit_step(d);
            return;
        } else
            move_cursor(d);
    }
    draw_map();
}

void empty_hold(uint8_t n) __banked
{
    static uint8_t g;

    sure = 0;
    g = hold_good[n];
    add_stock(g, take_from(n));
    save_colony();
}
