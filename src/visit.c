/* The screen of a visit to a native village (the rules are in natives.c), and the variables the two share.  The first part is in the main code and memory, the rest in code
   bank C (bank 23), like the Congress: call it through IN_CODE_C. */
#pragma constseg BANK_23
#include "game.h"
#include "visit.h"
#include "visit_text.h"

uint8_t visit, n_unit, n_pick, n_lines, n_can, n_tribe, n_mission, n_feel, n_good, n_tons, n_kind, n_round, n_said, n_arg;
int16_t n_price, n_limit;
uint8_t n_offer[3], n_wants[3];

uint8_t hold_of(uint8_t unit, uint8_t n)
{
    uint8_t i;

    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == unit && !n--)
            return i;
    return 255;
}

#pragma codeseg BANK_23

static void two_words(uint8_t row, const char *a, const char *b, const char *c)
{
    char line[32];
    uint8_t p;

    blank(line, 32);
    p = put_str(line, 1, a);
    p = put_str(line, p, b);
    put_str(line, p, c);
    show_on(0, row, line, 32, BLACK, BG_HEAD);
}

static uint8_t put_load(char *line, uint8_t p, uint8_t tons, uint8_t good)
{
    p = put_num(line, p, tons);
    p = put_str(line, p, " ");
    return put_str(line, p, good_name[good]);
}

static uint8_t put_gold_of(char *line, const char *text, int16_t n)
{
    uint8_t p = put_str(line, 2, text);

    p = put_num(line, p, n);
    return put_str(line, p, " gold");
}

static void draw_line(uint8_t i)                        /* a line to choose */
{
    char line[32];
    static uint8_t h, last;

    last = i == n_lines - 1;
    blank(line, 32);
    if (visit == SAID)
        put_str(line, 2, "Go on");
    else if (last)
        put_str(line, 2, visit == BUY_WHICH ? "Nothing" : "Leave");
    else if (visit == GREET)
        put_str(line, 2, what_word[i ? 4 : n_can - 1]);
    else if (visit == HOLD) {
        h = hold_of(n_unit, i);
        put_load(line, 2, hold_tons[h], hold_good[h]);
    } else if (visit == BUY_WHICH)
        put_str(line, 2, good_name[n_offer[i]]);
    else if (i == 2)
        put_str(line, 2, "Give it to them, as a gift");
    else if (visit == SELL)
        put_gold_of(line, i ? "Ask for " : "Take ", i ? n_limit : n_price);
    else
        put_gold_of(line, i ? "Offer " : "Pay ", i ? n_limit : n_price);
    show_on(0, 12 + (n_lines > 5 ? i : 2 * i), line, 32, BLACK, i == n_pick ? GOLD : BG_HEAD);
}

static void draw_wants(void)
{
    line_of(8, "They need:", 1, BG_HEAD);
    two_words(9, good_name[n_wants[0]], ", ", good_name[n_wants[1]]);
    two_words(10, "and ", good_name[n_wants[2]], "");
}

void draw_village(void)
{
    char line[32];
    uint8_t i, p;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    two_words(0, tribe_name[n_tribe], " ", place_word[n_tribe]);
    if (n_mission)
        two_words(1, "with a mission of ", nation_name[n_mission - 1], "");
    if (visit == GREET) {
        line_of(3, mood_word[n_feel], 1, BG_HEAD);
        if (n_arg)
            line_of(5, "They offer you peace.", 1, BG_HEAD);
    } else if (visit == HOLD)
        line_of(3, "What do you offer them?", 1, BG_HEAD);
    else if (visit == BUY_WHICH)
        line_of(3, "What would you like to buy?", 1, BG_HEAD);
    else if (visit == SELL || visit == BUY) {
        blank(line, 32);
        put_load(line, 1, n_tons, n_good);
        show_on(0, 3, line, 32, BLACK, BG_HEAD);
        if (visit == SELL) {
            two_words(5, "They find it ", value_word[n_kind], ".");
            if (n_round)
                line_of(6, "They offer more.", 1, BG_HEAD);
        } else {
            blank(line, 32);
            p = put_str(line, 1, "You have ");
            p = put_num(line, p, gold > 65535 ? 65535 : (uint16_t)gold);
            put_str(line, p, " gold");
            show_on(0, 5, line, 32, BLACK, BG_HEAD);
        }
    } else {
        line_of(3, said_word[2 * n_said], 1, BG_HEAD);
        line_of(4, said_word[2 * n_said + 1], 1, BG_HEAD);
        if (n_said == LEARNED || n_said == LEARN_MASTER)
            two_words(6, "A master ", job_name[n_arg], n_said == LEARNED ? "!" : ".");
        if (n_said >= CHIEF_BORED && n_said < MISSION_SAID && n_said != CHIEF_KILL)
            two_words(6, "They teach: ", job_name[n_arg], "");
        if (n_said == TRIBUTE_PAID) {
            blank(line, 32);
            put_load(line, 1, n_tons, n_good);
            show_on(0, 6, line, 32, BLACK, BG_HEAD);
            blank(line, 32);
            put_colony_name(line, put_str(line, 1, "to "), n_arg);
            show_on(0, 7, line, 32, BLACK, BG_HEAD);
        }
        if (n_said == CHIEF_GIFT) {
            blank(line, 32);
            put_gold_of(line, "A gift of ", n_price);
            show_on(0, 5, line, 32, BLACK, BG_HEAD);
        }
        if (n_said == NO_NEED || n_said == EMPTY || (n_said >= CHIEF_BORED && n_said < MISSION_SAID && n_said != CHIEF_KILL))
            draw_wants();
    }
    for (i = 0; i < n_lines; i++)
        draw_line(i);
    line_of(23, "W, X: choose    B: do it", 1, BG_HEAD);
}
