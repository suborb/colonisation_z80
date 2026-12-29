/* The advisers' reports, as the Amiga has them (hunk 82 of its program): crosses, labor, trade and what the towns hold, garrisons and rebels, ships, the tribes.  They only look; each fills `pages` in when it is drawn.
   (The Congress, the other powers and the score are elsewhere: congress.c, envoy.c, score.c.)  In code bank N (bank 6), with the Colonizopedia (pedia.c), which draws the page and turns it. */
#include "plat.h"
#include "game.h"

#pragma codeseg BANK_6
#pragma constseg BANK_6
#pragma bssseg BANK_6
#include "atlas.h"
#include "art_ids.h"
#include "reports_tab.h"
#include "leaf.h"
#include "tribe_text.h"

static const char *const tribe_name[8] = { TRIBE_WORDS };

#define NONE 255
#define A_PAGE 10                       /* rows with a picture on a page */
#define TOWNS_A_PAGE 19
#define TREASURE 10
#define WAGON 12

extern uint8_t v_mission[], t_met[];    /* natives.c, in bank D */
extern int16_t t_muskets[], t_herds[];

static uint8_t town[MAXC], towns;

static void our_towns(void)
{
    static uint8_t k;

    towns = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER)
            town[towns++] = k;
}

static uint8_t pages_for(uint8_t n, uint8_t a_page) { return n ? (uint8_t)(n + a_page - 1) / a_page : 1; }

/* ---- the religious adviser ---- */
#define CROSSES_ROW 20

static void a_cross(uint8_t x, uint8_t y, uint8_t colour)
{
    plat_fill(x + 2, y, 2, 8, colour);
    plat_fill(x, y + 2, 6, 2, colour);
}

static void religion(void)
{
    static uint8_t i, each, all, have, churches, cathedrals, preachers, k;
    static uint16_t made;

    speaker(PRIEST);
    pen(1, 2);
    say("Crosses: ");
    say_num(crosses);
    say(" of ");
    say_num(need);
    pen(1, 3);
    say("When there are enough, somebody");
    pen(1, 4);
    say("decides to come to the New World.");
    each = need / (3 * CROSSES_ROW) + 1;                            /* (what a cross on the page stands for) */
    all = (need + each - 1) / each;
    have = crosses / each;
    for (i = 0; i < all; i++)
        a_cross(4 + 7 * (i % CROSSES_ROW), 46 + 10 * (i / CROSSES_ROW), i < have ? WHITE : PAPER);
    churches = cathedrals = preachers = 0;
    made = 0;
    for (k = 0; k < towns; k++) {
        load_colony(town[k]);
        colony_facts(0);
        made += cs_net[G_CROSSES];
        if (has_building(38))
            cathedrals++;
        else if (has_building(37))
            churches++;
        for (i = 0; i < rec[R_POP]; i++)
            preachers += rec[R_FOLK + 2 * i] == JOB_PREACHER;
    }
    pen(1, 11);
    say("Made in the towns each turn: ");
    say_num(made);
    pen(1, 12);
    say("Churches: ");
    say_num(churches);
    say("   Cathedrals: ");
    say_num(cathedrals);
    pen(1, 13);
    say("Preachers: ");
    say_num(preachers);
    if (rebellion)
        return;
    heading(15, "Those who think of emigrating:");
    for (i = 0; i < 3; i++) {
        pen(5, 17 + 2 * i);
        say(recruit[i] < NO_SPECIALTY ? expert_of(recruit[i]) : "Free Colonists");
        art_person(6, ROW_PIXELS(16 + 2 * i) + 5, recruit[i]);
    }
}

/* ---- the labor adviser ---- */
static const uint8_t trades[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, NO_SPECIALTY, 20, 21, 22, 24, 25, 26, 27 };       /* (as on the Amiga: nobody is a teacher by trade, and dragoons are soldiers) */
static uint16_t of_trade[NO_SPECIALTY + 1];
static uint8_t in_town[MAXC];
static uint16_t abroad, on_map;

static void count_one(uint8_t spec) { of_trade[spec == JOB_IDLE || spec > NO_SPECIALTY ? NO_SPECIALTY : spec]++; }

static void count_people(uint8_t wanted)                            /* everybody of ours, by trade; and where those of trade `wanted` are */
{
    static uint8_t i, k, s, t;

    for (i = 0; i <= NO_SPECIALTY; i++)
        of_trade[i] = 0;
    abroad = on_map = 0;
    for (k = 0; k < towns; k++) {
        load_colony(town[k]);
        t = of_trade[wanted];
        for (i = 0; i < rec[R_POP]; i++)
            count_one(rec[R_FOLK + 1 + 2 * i]);
        in_town[k] = (uint8_t)of_trade[wanted] - t;
    }
    for (i = 0; i < nu; i++) {
        t = utype[i];
        if (unation[i] != PLAYER || !(t < 6 || t == 7 || t == 9))
            continue;
        s = (uint8_t)of_trade[wanted];
        count_one(uspec[i]);
        if (s == (uint8_t)of_trade[wanted])
            continue;
        if (ux[i] >= OFF_MAP) {
            abroad++;
            continue;
        }
        for (k = 0; k < towns && !(cx[town[k]] == ux[i] && cy[town[k]] == uy[i]); k++)
            ;
        if (k < towns)
            in_town[k]++;
        else
            on_map++;
    }
}

void labor_line(uint8_t i)
{
    i = trades[i];
    say(i == NO_SPECIALTY ? "Free Colonist" : job_name[i]);
    say(" ");
    say_num(of_trade[i]);
}

void labor_picture(uint8_t i, uint8_t x, uint8_t y) { art_person(x, y, trades[i]); }

void draw_labor(void)
{
    our_towns();
    count_people(0);
    sheet("Labor Adviser: who they are  (Click on item to zoom)");
    list_shape(sizeof(trades), 9, 21, 2);
    draw_list();
}

void draw_job(uint8_t i)
{
    static uint8_t k, n, row;

    our_towns();
    i = trades[i];
    count_people(i);
    sheet("Labor Adviser");
    pen(5, 3);
    say(expert_of(i));
    say(": ");
    say_num(of_trade[i]);
    art_person(6, 21, i);
    pen(5, 5);
    say("Off Mapboard: ");
    say_num(abroad);
    pen(25, 5);
    say("On Mapboard: ");
    say_num(on_map);
    pen(44, 5);
    say("In Colonies: ");
    say_num(of_trade[i] - abroad - on_map);
    n = 0;
    for (k = 0; k < towns; k++)
        if (in_town[k]) {
            row = n >> 1;                                           /* (two columns of 16: there is room for the longest names) */
            if (row > 15)
                break;
            pen(n & 1 ? 33 : 2, 7 + row);
            say_town(town[k]);
            say(": ");
            say_num(in_town[k]);
            n++;
        }
}

/* ---- the economic adviser ---- */
static void trade(void)
{
    static uint8_t g, half, row;

    pages = 1 + 2 * pages_for(towns, TOWNS_A_PAGE);
    if (!leaf_page) {
        heading(2, "European Trade");
        pen(26, 2);
        say("Tons      Gold   Bid Price   Ask Price");
        for (g = 0; g < 16; g++) {
            pen(2, 4 + g);
            say(good_name[g]);
            say_right(30, sold[g]);
            say_right(40, income[g]);
            say_right(50, bid(g));
            say_right(62, price[g] + ask_more[g]);
            if (boycott >> g & 1) {
                pen_to(15);
                say("(boycott)");
            }
        }
        return;
    }
    half = (leaf_page - 1) & 1;
    heading(1, half ? "Cargo in Port (2)" : "Cargo in Port");
    half <<= 3;
    for (g = 0; g < 8; g++)
        art_good(92 + 20 * g, 10, half + g);
    for (row = 0; row < TOWNS_A_PAGE; row++) {
        g = (leaf_page - 1) / 2 * TOWNS_A_PAGE + row;
        if (g >= towns)
            break;
        load_colony(town[g]);
        pen(1, 4 + row);
        say_town(town[g]);
        for (g = 0; g < 8; g++)
            if (stock(half + g))
                say_right(26 + 5 * g, stock(half + g));
    }
}

/* ---- the colony adviser ---- */
static void colonies(void)
{
    static uint8_t half, i, k, row, tx, n;

    half = pages_for(towns, A_PAGE);
    pages = 2 * half;
    heading(1, leaf_page < half ? "Military Garrisons" : "Sons of Liberty");
    if (leaf_page >= half) {
        pen(23, 1);
        say("Rebels   Bells a turn   Statesmen");
    }
    for (row = 0; row < A_PAGE; row++) {
        k = (leaf_page < half ? leaf_page : leaf_page - half) * A_PAGE + row;
        if (k >= towns)
            break;
        k = town[k];
        plat_sprite(0, row + 1, PIC_COLONY);
        pen(5, 3 + 2 * row);
        say_town(k);
        if (leaf_page < half) {
            tx = 6;
            n = 0;
            for (i = 0; i < nu; i++)
                if (unation[i] == PLAYER && ux[i] == cx[k] && uy[i] == cy[k] && !is_ship(utype[i]) && armed(i)) {
                    if (tx < 15)
                        plat_sprite(tx++, row + 1, PIC_UNIT(utype[i]));
                    n++;
                }
            if (n > 9)
                pen(60, 3 + 2 * row);
            else
                pen(24, 3 + 2 * row);
            if (n > 9)
                say_num(n);
            else if (!n)
                say("nobody");
            continue;
        }
        load_colony(k);
        colony_facts(0);
        say_right(28, cs_sons);
        say("%");
        say_right(39, cs_net[G_BELLS]);
        n = 0;
        for (i = 0; i < rec[R_POP]; i++)
            if (rec[R_FOLK + 2 * i] == JOB_STATESMAN)
                art_person(190 + 10 * n++, ROW_PIXELS(2 + 2 * row) + 1, rec[R_FOLK + 1 + 2 * i]);
        if (has_building(20)) {
            pen_to(42 + 13);
            say("Newsp.");
        } else if (has_building(19)) {
            pen_to(42 + 13);
            say("Press");
        }
    }
}

/* ---- the naval adviser: ships, wagon trains and treasure ---- */
static uint8_t carries(uint8_t i) { i = utype[i]; return is_ship(i) || i == WAGON || i == TREASURE; }

static void place_name(uint8_t x, uint8_t y)
{
    static uint8_t k;

    k = colony_at(x, y);
    if (k != NONE)
        say_town(k);
    else {
        say("(");
        say_num(x);
        say(", ");
        say_num(y);
        say(")");
    }
}

static void navy(void)
{
    static uint8_t i, j, n, first, row, x, y, what;

    n = 0;
    first = leaf_page * A_PAGE;
    pen(5, 1);
    say("Ship            Cargo               Where, and where to");
    for (i = 0; i < nu; i++) {
        if (unation[i] != PLAYER || !carries(i))
            continue;
        if (n < first || n >= first + A_PAGE) {
            n++;
            continue;
        }
        row = 2 + 2 * (n - first);
        n++;
        y = ROW_PIXELS(row);
        plat_sprite(0, row >> 1, PIC_UNIT(utype[i]));
        pen(5, row);
        say(unit_name[utype[i]]);
        if (uflag[i] & HURT) {
            pen(5, row + 1);
            say("(damaged)");
        }
        x = 80;
        for (j = 0; j < nhold; j++)
            if (hold_ship[j] == i) {
                art_good(x, y + 1, hold_good[j]);
                x += 13;
            }
        for (j = 0; j < nu; j++)
            if (uboard[j] == i + 1) {
                art_person(x, y + 1, uspec[j]);
                x += 10;
            }
        pen(41, row);
        what = ux[i];
        if (what == IN_PORT)
            say(home_port);
        else if (what >= OFF_MAP)
            say("The high seas");
        else if (uboard[i])
            say("Aboard");
        else if (colony_at(what, uy[i]) == NONE && is_ship(utype[i]))
            say("At sea");
        else
            place_name(what, uy[i]);
        pen(41, row + 1);
        if (what == TO_EUROPE) {
            say("to ");
            say(home_port);
        } else if (what == TO_AMERICA)
            say("to the New World");
        else if (uflag[i] & ROUTED) {
            j_copy(rec, book + i, 1);                               /* (his orders: orders.c) */
            if (rec[0] >= 16) {
                say("trade route ");
                say_num(((rec[0] - 16) >> 2) + 1);
            } else {
                say("to ");
                if (rec[0])
                    say(home_port);
                else
                    place_name(uhx[i], uhy[i]);
            }
        }
    }
    if (!n) {
        pen(5, 4);
        say("We have no ships.");
    }
    pages = pages_for(n, A_PAGE);
}

/* ---- the Indian adviser ---- */
static void natives(void)
{
    static uint8_t t, v, ty, villages, missions, level;
    static int16_t muskets;

    ty = 1;
    for (t = 0; t < 8; t++) {
        villages = missions = 0;
        for (v = 0; v < nv; v++)
            if (wx[v] < MAP_W && wtribe[v] == t) {
                villages++;
                if (!(d_get(v_mission + v) & 15))
                    missions++;
            }
        if (villages && !(d_get(t_met + t) & 1))
            continue;                                               /* (we do not know them) */
        level = level_of[t];
        plat_sprite(0, ty, PIC_VILLAGE(level));
        pen(5, 2 * ty);
        say(tribe_name[t]);
        if (!villages) {
            pen_to(18);
            say("Extinct");
            ty++;
            continue;
        }
        pen_to(18);
        say(level_name[level]);
        pen_to(32);
        say_num(villages);
        say(" ");
        say(villages == 1 ? a_place[level] : places_name[level]);
        if (missions) {
            pen_to(46);
            say_num(missions);
            say(missions == 1 ? " Mission" : " Missions");
        }
        muskets = d_get16(t_muskets + t);
        for (v = 0; v < nu; v++)
            if (unation[v] == NATIVE && (utype[v] == 20 || utype[v] == 22) && wtribe[uspec[v]] == t)
                muskets++;
        pen(18, 2 * ty + 1);
        if (muskets > 0) {
            say_num(muskets * 50);
            say(" Muskets");
        }
        muskets = d_get16(t_herds + t);
        if (muskets > 0) {
            pen_to(32);
            say_num(muskets);
            say(muskets == 1 ? " Horse Herd" : " Horse Herds");
        }
        ty++;
    }
    if (ty == 1) {
        pen(1, 3);
        say("We have met no tribe yet.");
    }
}

void draw_report(void)
{
    our_towns();
    switch (leaf) {
    case LEAF_RELIGION: sheet("Religious Adviser"); religion(); return;
    case LEAF_TRADE: sheet("Economic Adviser"); trade(); return;
    case LEAF_COLONY: sheet("Colony Adviser"); colonies(); return;
    case LEAF_NAVY: sheet("Naval Adviser"); navy(); return;
    }
    sheet("Indian Adviser");
    natives();
}
