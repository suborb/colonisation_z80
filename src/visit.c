/* The screen of a visit to a native village (the rules are in natives.c), and the variables the two share.  The first part is in the main code and memory, the rest in code
   bank H (bank 36). */
#pragma constseg BANK_36
#include "game.h"
#include "visit.h"
#include "visit_text.h"
#include "texts.h"

uint8_t visit, n_unit, n_pick, n_lines, n_can, n_tribe, n_mission, n_feel, n_good, n_tons, n_kind, n_round, n_said, n_arg;
int16_t n_price, n_limit, n_strength;
uint8_t n_offer[3], n_wants[3];

uint8_t hold_of(uint8_t unit, uint8_t n)
{
    uint8_t i;

    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == unit && !n--)
            return i;
    return 255;
}

#pragma codeseg BANK_36

static const char *const how_good[4] = { "poor", "good", "fine", "excellent" };         /* n_kind: some ... furs */
static const uint8_t mood_text[4] = { T_VILLAGEHAPPY, T_VILLAGEMEDIUM, T_VILLAGEBAD, T_VILLAGEWAR };
static const uint8_t said_text[TRIBUTE_NO + 1] = {      /* by n_said; NONE: in our own words */
    T_DONTKNOWSHIPS, T_MADATSHIPS, T_MADATWAGONS, T_BADCARGO, T_BADHAGGLE1, T_BADHAGGLE0, T_DEFICIT, T_NOTENOUGH, NONE, T_LEARNMAD, T_LEARNCRIMINAL, T_TEACHCONVERT, T_LEARNMASTER,
    T_LEARNALREADY, T_LEARNSLOW, T_LEARNDONE, T_CHIEFBORED, T_CHIEFKILL, T_CHIEFGUIDES, T_CHIEFAREA, T_CHIEFGIFT, T_MISSION0, T_MISSION1, T_MISSION2, T_MISSION3,
    T_EXTORTSTUFF, T_EXTORTPOOR, T_EXTORTLAUGH, T_EXTORTNO
};

static uint8_t screen_text(void)                        /* the text with the answers of this screen */
{
    return visit == BUY_WHICH ? T_BUYWHICH : visit == SELL ? (n_round ? T_TRADE1 : T_TRADE0) : n_round ? T_BUY1 : T_BUY0;
}

static void draw_line(uint8_t i)                        /* a line to choose */
{
    static uint8_t h, paper, row;

    paper = i == n_pick ? GOLD : BG_HEAD;
    row = 22 + (n_lines > 5 ? i - n_lines : 2 * (i - n_lines));               /* (each has a second row, beside the chief) */
    if (visit == BUY_WHICH || visit == SELL || visit == BUY) {
        tell_line(row, screen_text(), i + 1, paper);
        return;
    }
    small_line(row, "", paper);
    if (visit == SAID)
        para_add("Go on");
    else if (i == n_lines - 1)
        para_add(visit == HOLD ? "Nothing" : "Leave");
    else if (visit == GREET)
        para_add(what_word[i ? 4 : n_can - 1]);
    else {
        h = hold_of(n_unit, i);
        para_num(hold_tons[h]);
        para_add(" ");
        para_add(good_name[hold_good[h]]);
    }
    small_end();
}

static uint8_t they_want(uint8_t row, uint8_t text, uint8_t first)      /* what they need, from told_s[first] on */
{
    static uint8_t i;

    for (i = 0; i < 3; i++)
        told_s[first + i] = good_name[n_wants[i]];
    return tell(row, text);
}

static void draw_said(void)
{
    char name[33];
    static const char *tribe;
    static uint8_t row, text;

    tribe = told_s[0];
    text = said_text[n_said];
    row = 3;
    if (n_said == NO_NEED) {
        told_s[0] = good_name[n_good];
        they_want(3, text, 1);
        return;
    }
    if (n_said == DONE) {
        para(3);
        para_add("They thank you for the trade.");
        para_end();
        return;
    }
    if (n_said == NO_MORE)
        told_s[0] = good_name[n_good];
    else if (n_said == HAGGLED) {
        told_s[1] = good_name[n_good];
        if (n_arg)                                      /* (they were selling) */
            text = T_BADHAGGLE2;
    } else if (n_said == POOR)
        told_n[0] = gold > 65000 ? 65000 : gold;
    else if (n_said == LEARN_MASTER || n_said == LEARNED)
        told_s[1] = job_name[n_arg];
    else if (n_said >= CHIEF_BORED && n_said < MISSION_SAID) {
        if (n_said != CHIEF_KILL) {
            told_s[0] = job_name[n_arg];
            row = they_want(3, T_CHIEFHOWDY, 1) + 1;
        }
        told_s[0] = tribe;
        told_s[1] = n_said == CHIEF_GUIDES ? place_word[n_tribe] : people_of(PLAYER);
        told_n[0] = n_price;
    } else if (n_said >= MISSION_SAID && n_said < TRIBUTE_PAID) {
        told_s[0] = people_of(PLAYER);
        told_s[3] = tribe;
    } else if (n_said == TRIBUTE_PAID || n_said == TRIBUTE_POOR) {
        told_s[0] = "One";
        told_s[1] = tribe;
        if (n_said == TRIBUTE_PAID) {
            name[put_colony_name(name, 0, n_arg)] = 0;
            told_s[2] = good_name[n_good];
            told_s[3] = name;
            told_n[0] = n_tons;
        }
    } else if (n_said == TRIBUTE_NO)
        told_s[2] = tribe;
    row = tell(row, text);
    if (n_said == EMPTY)
        they_want(row + 1, T_BRING, 0);
}

void draw_village(void) __banked
{
    static uint8_t i;

    box();
    if (visit == SAID && n_said >= MISSION_SAID && n_said < TRIBUTE_PAID)
        speaker(PRIEST);
    else if (visit != SAID || (n_said != NOT_MET && n_said != LEARN_CONVERT))
        speaker(2 * n_tribe + (n_feel > 1));
    para(0);
    para_add(tribe_name[n_tribe]);
    para_add(" ");
    para_add(place_word[n_tribe]);
    para_end();
    if (n_mission) {
        para(1);
        para_add("a mission of ");
        para_add(country_of(n_mission - 1));
        para_end();
    }
    told_s[0] = tribe_name[n_tribe];
    if (visit == GREET) {
        told_s[0] = place_word[n_tribe];
        told_s[1] = tribe_name[n_tribe];
        i = tell(3, mood_text[n_feel]);
        if (n_arg) {
            told_s[0] = tribe_name[n_tribe];
            told_s[1] = people_of(PLAYER);
            tell(i + 1, T_INDIANPEACE);
        }
    } else if (visit == HOLD)
        tell(3, T_TRADEWHICH);
    else if (visit == SAID)
        draw_said();
    else {
        told_n[0] = n_price;
        told_n[1] = n_limit;
        told_n[2] = n_tons;
        told_n[3] = gold > 65000 ? 65000 : gold;
        if (visit == BUY_WHICH)
            for (i = 0; i < 3; i++)
                told_s[i] = good_name[n_offer[i]];
        else if (visit == SELL) {
            told_s[0] = how_good[n_kind];
            told_s[1] = good_name[n_good];
        } else {
            told_s[0] = good_name[n_good];
            told_s[1] = unit_name[utype[n_unit]];
        }
        i = tell(3, screen_text());
        if (visit == SELL) {
            para(i + 1);
            para_add("(You have brought ");
            para_num(n_tons);
            para_add(" tons.)");
            para_end();
        }
    }
    for (i = 0; i < n_lines; i++)
        draw_line(i);
    para_text(23, choose_hint);
}

/* ---- @INDIANSCONVERT, @DEADCONVERTS: for news.c ---- */
#pragma bssseg BANK_36

static const uint8_t tale_text[4] = { T_DEADCONVERTS, T_TIMECHANGE, T_SOONRETIRING0, T_SOONRETIRING1 };       /* (told by news.c in a box, as EV_FAITH with these) */

void tidings(void) __banked                             /* PORT: he is warned ten years before the end */
{
    if (turn == 108 && !(options & NO_HINTS))
        tell_later(EV_FAITH, 255, 1, 0);
    else if (turn == PEACE_ENDS - 20 && !rebellion)
        tell_later(EV_FAITH, 255, 2, 0);
    else if (turn == WAR_ENDS - 20 && rebellion == AT_WAR)
        tell_later(EV_FAITH, 255, 3, 0);
}

void draw_converts(uint8_t k, uint8_t tribe) __banked
{
    static char name[33];

    speaker(k != 255 ? 2 * tribe : tribe ? GENTLEMAN : PRIEST);
    if (k != 255) {
        name[put_colony_name(name, 0, k)] = 0;
        told_s[0] = name;
    }
    tell(3, k == 255 ? tale_text[tribe] : T_INDIANSCONVERT);
    para_text(23, go_hint);
}

void says_boarding(void) __banked                       /* in the town's header, of one who is to go aboard */
{
    para_add(cur_ship != 255 && !free_holds(cur_ship) ? ": waits, for this ship is full" : ": will board the next ship to leave");
}
