/* What the keys do when there is a question, or a screen other than the map's.  In code bank E (bank 33). */
#include <string.h>
#include "game.h"
#include "saves.h"
#include "sounds.h"
#include "texts.h"
#include "combat.h"

#pragma codeseg BANK_33
#pragma constseg BANK_33
#pragma bssseg BANK_33

uint8_t answer_key(uint16_t keys) __banked           /* the keys that have just gone down: 0 when they are for the map */
{
    uint8_t d;

    if (title && !disk) {
        d = title_key(keys);
        if (d == DO_NEW)
            new_game();
        else if (d == DO_HALL)
            naming = N_HALL;
        else if (d == DO_LOAD) {
            open_disk();
            draw_disk();
            return 1;
        }
        draw_map();
        return 1;
    }
    if (ended() || scoring) {              /* the game is over, or the player looks at the score */
        if (keys & (KEY_BUILD | KEY_OPEN)) {
            scoring = !scoring;
            draw_map();
        }
        return 1;
    }
    if (tax_rise) {                                 /* the King waits for an answer */
        if (keys & KEY_BUILD)
            hold_party();
        else if (!(keys & KEY_OPEN))
            return 1;
        tax_rise = 0;
        draw_map();
        return 1;
    }
    if (choosing) {                                 /* who shall join the Congress, or emigrate? */
        d = congress_key(keys);
        if (d != 255) {
            emigrate(d);
            if (fountain && --fountain) {               /* the Fountain of Youth: the next, while there is room */
                if (free_slot() < MAXU)
                    choosing = CHOOSE_EMIGRANT;
                else
                    fountain = 0;
            }
        }
        draw_map();
        return 1;
    }
    if (declaring) {
        d = declare_key(keys);
        if (d) {
            grudges();
            end_turn();
        }
        draw_map();
        return 1;
    }
    if (sailing) {
        d = sail_key(keys);
        if (!sailing && d < SAILS) {
            unit_step(d);                                /* (sel is not 255) */
            return 1;
        }
        if (!sailing && d == SAILS) {
            sail_to_europe(sel);
            select_next();
        }
        draw_map();
        return 1;
    }
    if (plea) {                                     /* the natives ask for something, or a missionary speaks to them */
        d = plea_key(keys);
        if (d)
            found_mission();
        else if (p_delta)
            temper();
        if (!plea && !visit && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return 1;
    }
    if (visit) {
        native_key(keys);
        if (!visit)
            select_next();
        draw_map();
        return 1;
    }
    if (fight) {
        fight_key(keys);
        if (fight == TRIBUTE) {
            fight = 0;
            demand_of(f_unit, f_x, f_y);
        } else if (!fight && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return 1;
    }
    if (talk) {
        talk_key(keys);
        if (p_delta)
            temper();
        if (sel != 255 && ux[sel] >= OFF_MAP)           /* (withdrawn to Europe) */
            select_next();
        if (!talk && envoy && pact_of(PLAYER, cnation[e_town]) != PEACE) {      /* (it was a mayor's word) */
            envoy = 0;
            select_next();
        }
        draw_map();
        return 1;
    }
    if (envoy) {                                    /* a scout at a foreign town, or the Foreign Affairs report */
        d = envoy_key(keys);
        if (d == GO_MEET) {
            parley(cnation[e_town]);
            received();
        } else if (d == GO_LOOK) {
            select_next();
            show_town(e_town);
            return 1;
        } else if (d == GO_FIGHT) {
            d = can_attack(e_unit, e_dir);
            if (d)
                ask_fight(e_unit, e_dir);
        }
        if (!envoy && !fight && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return 1;
    }
    if (barter || rumor) {                          /* in a foreign town, or a lost city */
        if (barter)
            barter_key(keys);
        else
            rumor_key(keys);
        if (!barter && !rumor && !umoves[sel])
            select_next();
        draw_map();
        return 1;
    }
    if (claim) {                                    /* the natives and their land */
        claim_key(keys);
        if (!claim && open_col != 255) {
            load_colony(open_col);
            if (c_say != C_LEAVE) {
                order_field(csel, c_dir, 1);
                save_colony();
            }
            show_colony();
            return 1;
        }
        if (!claim)
            select_next();
        draw_map();
        return 1;
    }
    if (disk) {
        disk_key(keys);
        if (uncharted)
            chart();
        uncharted = 0;
        if (disk)
            draw_disk();
        else
            draw_map();
        return 1;
    }
    if (in_congress) {
        if (keys & KEY_BUILD) {
            in_congress = 0;
            scoring = 1;
            draw_map();
            return 1;
        }
        if (keys & KEY_GOOD && !rebellion) {            /* G: Foreign Affairs */
            in_congress = 0;
            envoy = REPORT;
            draw_map();
            return 1;
        }
        if (keys & KEY_ENDTURN) {                       /* T: independence */
            d = ready();
            if (d) {
                in_congress = 0;
                ask_liberty();
                draw_map();
                return 1;
            }
        }
        if (keys & (KEY_OPEN | KEY_LOAD | KEY_SHIPS)) {
            in_congress = 0;
            if (keys & KEY_SHIPS) {                     /* S: save and load */
                open_disk();
                draw_disk();
            } else
                draw_all();
        }
        return 1;
    }
    if (open_col != 255) {                          /* a colony screen is open: Enter closes it, the rest are orders */
        sure = 0;
        if (keys & KEY_OPEN) {
            open_col = 255;
            draw_all();
        } else if (cnation[open_col] == PLAYER && colony_key(keys)) {
            save_colony();
            if (claim)
                draw_map();                             /* (the question is over the town) */
            else
                show_colony();
        }
        return 1;
    }
    if (orders) {
        d = orders_key(keys);
        if (d) {
            found_colony(sel);
            select_next();
        }
        if (!orders && sel != 255 && (uflag[sel] & PASSED || !umoves[sel]))
            select_next();
        draw_map();
        return 1;
    }
    if (aim != 255) {                               /* choosing a place to go to, with the cursor */
        if (keys & KEY_BUILD) {
            aim_here();
            select_next();
        } else if (keys & KEY_OPEN) {
            sel = aim;
            aim = 255;
        }
        for (d = 0; d < 8; d++)
            if (keys & (1 << d)) {
                move_cursor(d);
                break;
            }
        draw_map();
        return 1;
    }
    if (in_europe) {
        europe_key(keys);
        if (!in_europe)
            draw_all();
        return 1;
    }
    return 0;
}

/* ---- for news.c, whose bank is full ---- */
#define WAITS 16
static uint8_t w_kind[WAITS], w_x[WAITS], w_y[WAITS], w_arg[WAITS], w_turn[WAITS], w_next;                      /* what goes on for many turns: when it was last so */
#define A_WHILE 10                      /* turns */

uint8_t still(uint8_t kind, uint8_t k, uint8_t arg) __banked                  /* has he been told of this, and is it as it was?  "Waits for tools" and "no pupils" come every turn */
{
    static uint8_t i, ago;

    if (!kind) {
        memset(w_kind, 0, WAITS);
        return 0;
    }
    for (i = 0; i < WAITS; i++)
        if (w_kind[i] == kind && w_x[i] == cx[k] && w_y[i] == cy[k] && w_arg[i] == arg) {
            ago = TICK - w_turn[i];
            w_turn[i] = TICK;
            return ago <= A_WHILE;
        }
    w_kind[w_next] = kind;
    w_x[w_next] = cx[k];
    w_y[w_next] = cy[k];
    w_arg[w_next] = arg;
    w_turn[w_next] = TICK;
    w_next = (w_next + 1) & (WAITS - 1);
    return 0;
}

/* ---- for pioneer.c, whose bank is full too ---- */
void wait_for_ship(uint8_t i) __banked
{
    sure = 0;
    uflag[i] ^= SENTRY;
}
