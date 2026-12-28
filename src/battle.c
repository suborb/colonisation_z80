/* The screen of a fight (the rules are in combat.c), and the variables the two share.  Those are in the main memory, the rest in code bank C (bank 23): call it through IN_CODE_C. */
#pragma constseg BANK_23
#include "game.h"
#include "combat.h"

uint8_t uflag[MAXU];                    /* FORT, HURT, PLOWING, ROADWORK */
uint8_t uwork[MAXU];
uint8_t fight, f_unit, f_x, f_y, f_pick, f_who, f_end, f_fate, f_town, f_extra, f_kind, f_breaks, f_lines;
int16_t f_att, f_def;
uint16_t f_sum;

#pragma codeseg BANK_23

static const char *const fate_word[4] = { " destroyed", " captured", " driven back", " damaged" };

static const char *who(void) { return f_who == VILLAGERS ? "The villagers" : f_who == TOWNSMEN ? "The townsmen" : unit_name[f_who]; }

static void three(uint8_t row, const char *a, const char *b, uint16_t n, const char *c)         /* two words, a number (0: none) and a word */
{
    char line[32];
    uint8_t p;

    blank(line, 32);
    p = put_str(line, 1, a);
    p = put_str(line, p, b);
    if (n)
        p = put_num(line, p, n);
    put_str(line, p, c);
    show_on(0, row, line, 32, BLACK, BG_HEAD);
}

void draw_fight(void)
{
    plat_fill(0, 0, 0, 192, BG_HEAD);
    if (f_end == CASHED && fight == RESULT) {
        line_of(0, "Treasure for London", 1, BG_HEAD);
        line_of(3, "The King's galleon takes it.", 1, BG_HEAD);
        three(4, "His share: ", "", f_who, "%");
        three(5, "You receive ", "", f_sum, " gold");
    } else {
        three(0, unit_name[f_kind], " against", 0, "");
        three(1, who(), "", 0, "");
        three(3, "Your strength   ", "", f_att, "");
        three(4, "Their strength  ", "", f_def, "");
        if (fight == RESULT) {
            line_of(7, f_end == WON ? "Victory!" : f_end == EVADED ? "They got away." : "You are beaten.", 1, BG_HEAD);
            if (f_town == TAKEN)
                line_of(8, "The town is yours!", 1, BG_HEAD);
            else if (f_town == BURNT)
                line_of(8, "The village is burnt down.", 1, BG_HEAD);
            else if (f_town == SMALLER)
                line_of(8, "Part of the village is burnt.", 1, BG_HEAD);
            else if (f_end != EVADED)
                three(8, f_end == WON ? "They are" : "Yours are", fate_word[f_fate], 0, ".");
            if (f_sum)
                three(10, "Treasure worth ", "", f_sum * 100, " gold!");
            if (f_extra & PROMOTED)
                line_of(11, "Your men have learned from it.", 1, BG_HEAD);
            if (f_extra & JOINED)
                line_of(12, "A convert joins you.", 1, BG_HEAD);
            if (f_extra & BOWED)
                line_of(13, "The whole tribe submits.", 1, BG_HEAD);
        }
    }
    if (fight == ASK) {
        if (f_breaks)
            line_of(6, "This breaks the peace!", 1, BG_HEAD);
        line_of(12, "Leave them in peace", 2, f_pick ? BG_HEAD : GOLD);
        line_of(14, "Attack!", 2, f_pick == 1 ? GOLD : BG_HEAD);
        if (f_lines > 2)
            line_of(16, "Demand tribute", 2, f_pick == 2 ? GOLD : BG_HEAD);
        line_of(23, "W, X: choose    B: do it", 1, BG_HEAD);
    } else
        line_of(23, "B: go on", 1, BG_HEAD);
}
