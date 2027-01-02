/* The end of a turn, and which question is to be drawn.  In code bank D (bank 31). */
#include "game.h"
#include "saves.h"
#include "sounds.h"
#include "texts.h"
#include "combat.h"

#pragma codeseg BANK_31
#pragma constseg BANK_31
#pragma bssseg BANK_31

void end_turn(void) __banked
{
    uint8_t i;

    mend();
    for (i = 0; i < nu; i++)
        umoves[i] = full_moves(i);
    ev_kind = EV_NONE;
    ev_count = 0;
    europe_turn();
    freedom_level();
    colony_turn();
    taxes();
    kings_army();
    i = joined;
    congress_turn();
    natives_father(i);                   /* (255: nobody joined) */
    raise_braves();
    natives_turn();
    if (!rebellion) {                               /* (the other powers stay out of the war of independence) */
        rivals_turn();
        voyages_turn();
        rival_missions();
        smite();
        if (p_lost != 255)
            lose_village(p_lost, 0);
    }
    rally();
    revolution_turn();
    ai_turn();
    braves_near();                                  /* (and hold_land(): there is no room here) */
    natives_ask();
    tide();
    warn();
    powers_turn(); king_turn();                       /* (after the raids: what they ask for is still there, and war is declared before it comes) */
    pioneers_turn();
    tidings();
    turn++;
    news = ev_kind != EV_NONE;
    sel = 255;
    select_next();
    at_order = 0;
    end_order = 255;
}

/* the question that has come up */
uint8_t draw_question(void) __banked            /* 0: there is none */
{
#ifdef AQPLUS                                   /* (on the Next it is in draw_map()) */
    if (sneak_due())                            /* (before any question) */
        hint = TALE_BOX;
#endif
    if (title)
        draw_title();
    else if (hint)
        draw_hint();
    else if (scoring)
        draw_score();
    else if (ended())
        draw_end();
    else if (tax_rise)
        draw_tax();
    else if (choosing)
        draw_congress();
    else if (declaring)
        draw_declare();
    else if (sailing)
        draw_sail();
    else if (plea)
        draw_plea();
    else if (visit)
        draw_village();
    else if (fight == PRIZE)
        draw_prize();
    else if (fight >= KINGS_OFFER)
        draw_treasure();
    else if (fight)
        draw_fight();
    else if (talk)
        draw_talk();
    else if (envoy)
        draw_envoy();
    else if (claim)
        draw_claim();
    else if (barter)
        draw_barter();
    else if (rumor)
        draw_rumor();
    else if (orders)
        draw_orders();
    else
        return 0;
    return 1;
}

void dig_in(void) __banked                                       /* U: the chosen soldier digs in, and is passed over until he is woken: U again with the cursor on him */
{
    uint8_t i;

    if (sel != 255) {
        if (!is_ship(utype[sel]) && !uboard[sel]) {
            uflag[sel] |= FORT;
            noise = SND_DIG_IN;
        }
        return;
    }
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && ux[i] == curx && uy[i] == cury && uflag[i] & (PASSED | PLOWING | ROADWORK)) {
            uflag[i] &= ~(PASSED | PLOWING | ROADWORK);
            sel = i;
            return;
        }
}

uint8_t founds_at_once(void) __banked                   /* he joins the town or founds one with B; a pioneer, for whom that is a road, by way of the orders */
{
    return can_join(sel) || (utype[sel] != 2 && can_found(sel)) || order_now(DO_FOUND);
}
