/* The War of Independence: the King's army, the declaration, his landings, help from another power, and how it ends.  The rules and where they come from are in tools/revolution.py: tools/play_check.py compares this with it.
   In code bank G (bank 35).  Its variables are in the main memory, as the other banks ask about them. */
#include <string.h>
#include "game.h"
#include "texts.h"

uint8_t cause[CAUSE], aid[AID], declaring, war_waits, the_guard;

void cause_start(void)                                  /* also for a saved game from before there was a war */
{
    rebellion = NOT_YET;
    going = 1;
    levy = 0;
    crown[0] = crown[1] = crown[2] = crown[3] = crown[4] = 0;
    force[0] = FORCE_0;
    force[1] = FORCE_1;
    force[2] = FORCE_2;
    force[3] = FORCE_3;
}

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#include "war_tab.h"

#define MAN_O_WAR 18
#define NONE 255

uint8_t w_pick;

static uint8_t port(uint8_t k) { return cnation[k] == PLAYER && coastal(cx[k], cy[k]); }

static uint8_t biggest_port(void)                       /* the first of equals; NONE when there is none */
{
    static uint8_t k, best;

    best = NONE;
    for (k = 0; k < nc; k++)
        if (port(k) && (best == NONE || cpop[k] > cpop[best]))
            best = k;
    return best;
}

uint8_t ready(void) __banked { return !rebellion && rebels >= MAJORITY && biggest_port() != NONE; }

/* ---- the declaration ---- */
static void declare(void)
{
    static uint8_t i, k;

    rebellion = AT_WAR;
    levy = 0;                                           /* (rally.c sets it on the first turn) */
    tax = 0;
    boycott = 0;
    liberty = 0;
    next_father = HELP;
    find_allies();
    tell_tale(TALE_CONSIDER, ALLY, 255);
    for (i = 0; i < 3; i++) {                           /* (the pairs of powers with the player) */
        pact[i] = PEACE;
        pact_until[i] = NEVER;
    }
    for (i = 0; i < nu; i++) {
        k = unation[i];                                 /* the other powers' people go home: they stay out of it; and the King's navy takes our ships at sea */
        if (!k)
            k = ux[i] < OFF_MAP ? NATIVE : 1;
        if (k < 4)
            seize(ux[i], uy[i]);
    }
}

uint8_t declare_key(uint16_t keys) __banked                      /* 1: it is war, and the turn ends */
{
    if (keys & (DIR_N | DIR_S))
        w_pick ^= 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        declaring = 0;
        if (w_pick) {
            cut(CUT_FREEDOM);
            declare();
            return 1;
        }
    }
    return 0;
}

void ask_liberty(void) __banked
{
    declaring = 1;
    w_pick = 0;
}

/* ---- a turn of the war ---- */
static uint8_t x, y, sx, sy;                            /* a square to land on, and the ship's */

static uint8_t arrive(uint8_t kind)                     /* from the ship on to the square, for all to see (the ship: where she is) */
{
    static uint8_t i;

    seize(x, y);
    i = new_unit(kind, sx, sy, NO_SPECIALTY) - 1;
    unation[i] = KING;
    umoves[i] = 0;
    show_step(i, x, y);
    ux[i] = x;
    uy[i] = y;
    return i;
}

static uint8_t left, many, least, taking;         /* of a landing */

static void expedition(void)                            /* a ship lands 3 to 6 men at the port he picks */
{
    static uint8_t k, d, n, guard, kind, horse, guns, placed, ship, seen;

    k = target();
    d = k == NONE ? 8 : sea_side(k);
    if (d == 8) {                                       /* (they stay at home) */
        if (force[0] + force[1] + force[2] + force[3] < 5)
            force[0] = force[1] = force[2] = force[3] = 0;
        return;
    }
    if (free_slot() >= WAR_ROOM - 1)                    /* no room for more units */
        return;
    guard = the_guard;
    sx = x = cx[k] + DX[d];
    sy = y = cy[k] + DY[d];
    many = guard >> 3;
    if (force[0] > 1 && many > 2)
        many = 2;
    if (!many || force[0] >= force[1] + force[2])
        many = 1;
    left = guard > 6 ? 6 : guard < 3 ? 3 : guard;
    horse = guns = taking = 0;
    ship = arrive(MAN_O_WAR);                           /* she is there first */
    force[3]--;
    least = 99;
    while (left) {
        placed = seen = 0;
        for (d = 0; d < 8 && left && free_slot() < WAR_ROOM; d++) {
            x = sx + DX[d];
            y = sy + DY[d];
            if (!lands_on(k, x, y))
                continue;
            kind = 0;
            n = occupants(x, y);
            if (n == 255) {
                if (horse < many && force[1]) {
                    kind = 1;
                    horse++;
                } else if (guns < many && force[2]) {
                    kind = 2;
                    guns++;
                }
            } else if (!taking) {
                if (n < least) {
                    least = n;
                    seen = 1;
                }
                continue;
            } else if (n > least)
                continue;
            if (!force[kind])
                continue;
            arrive(war_force[kind]);
            force[kind]--;
            left--;
            placed = 1;
        }
        if (placed) {
            taking = 0;
            least = 99;
        } else if (taking || !seen)
            break;
        else
            taking = 1;
    }
    fort_fire(ship);
    tell_tale(TALE_INVASION, 0, k);
}

void revolution_turn(void) __banked                              /* after the rivals' ships */
{
    static uint8_t i;

    if (!rebellion)                                     /* (his army before the war: army.c) */
        return;
    if (joined == HELP) {
        joined = NONE;
        tell_tale(TALE_JOINS, ALLY, biggest_port());
    }
    help_lands();
    if (force[0]) {
        if (!force[3] && !(TICK & 3)) {                 /* a ship goes back for more men; if he has none left he builds one */
            for (i = 0; i < nu; i++)
                if (unation[i] == KING && utype[i] == MAN_O_WAR) {
                    lose_unit(i);
                    break;
                }
            force[3] = 1;
        }
        if (force[3]) {
            expedition();
            return;
        }
    }
    uprising();
}

static uint8_t count_king(uint8_t ships)
{
    static uint8_t i, k, n;

    n = 0;
    for (i = 0; i < nu; i++)
        if (unation[i] == KING) {
            k = utype[i];
            if (k == MAN_O_WAR)
                n += ships;
            else if (!ships && (k == war_force[0] || k == war_force[1] || k == war_force[2]))    /* (not the loyalists) */
                n++;
        }
    return n;
}

void tide(void) __banked                                         /* how the war stands, when everybody has moved */
{
    static uint8_t k;
    static uint16_t ours, his;

    if (rebellion != AT_WAR)
        return;
    ours = his = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER)
            ours += cpop[k];
        else if (cnation[k] == KING)
            his += cpop[k];
    if (his)
        levy = 2;
    if (biggest_port() == NONE || his >= 9 * ours + 8 || turn >= WAR_ENDS)
        rebellion = DEFEAT;
    else if (!his && count_king(0) < (levy > 1 ? 8 : 1) && force[0] + (force[1] != 0) + (force[2] != 0) < 4)
        rebellion = VICTORY;
    else
        return;
    going = 0;
}

/* ---- the screens ---- */
static uint8_t line;

static void part(uint8_t n)                             /* of what the screens say */
{
    para(line);
    tell_part(T_OURWAR, n);
    line = para_end() + 1;
}

void draw_cause(void) __banked                                   /* on the Congress screen, in peace */
{
    for (line = 0; line < 4; line++)                    /* (the Amiga: hunk 82 +$BA4) */
        told_n[line] = force[line];
    line = 6;
    part(11);
    line = 4;
    told_n[0] = rebels;
    told_n[1] = 100 - rebels;
    part(6);
    if (ready()) {
        para_width = 38;                                /* (beside the father) */
        small_line(22, "T: declare independence", GOLD);
        small_end();
        return;
    }
    line = 5;
    told_n[0] = MAJORITY;
    part(7);
}

void draw_war(void) __banked                                     /* in its place, at war */
{
    planks();
    line = 0;
    part(10);
    speaker(TROOPER);
    line = 3;
    told_n[0] = count_king(0);
    told_n[1] = force[0] + force[1] + force[2];
    told_n[2] = force[3] + count_king(1);
    told_n[3] = levy > 1 ? 8 : 1;
    part(0);
    part(1);
    part(2);
    told_s[0] = nation_name[ALLY];
    told_n[0] = AID_SHIPS;
    if (next_father == HELP) {
        told_n[0] = liberty;
        told_n[1] = freedom;
        part(4);
    } else
        part(5);
    part(3);
}

void draw_declare(void) __banked
{
    box();
    speaker(TROOPER);
    told_s[0] = country_of(PLAYER);
    line = tell(3, T_DECLARE) + 1;
    part(8);
    para_width = 62;                                    /* (below the portrait) */
    tell_line(13, T_DECLARE, 1, w_pick ? BG_HEAD : GOLD);
    tell_line(15, T_DECLARE, 2, w_pick ? GOLD : BG_HEAD);
    para_text(23, choose_hint);
}

void draw_end(void) __banked
{
    if (rebellion == VICTORY && !won)                   /* (the picture comes first: ui.c) */
        return;
    planks();
    speaker(rebellion != 0 ? TROOPER : GENTLEMAN);
    told_s[0] = home_port;
    para(tell(3, rebellion == VICTORY ? T_WINNING : rebellion != 0 ? turn > WAR_ENDS ? T_RETIRING2 : T_LOSING1 : going != 0 ? T_RETIRING : T_LOSENOCOLONIES) + 1);
    para_date(turn);
    para_end();
    line = 23;
    part(9);
}
