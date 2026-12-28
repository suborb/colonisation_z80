/* The Colonization score, with what is named after the player.  The rules and where they come from are in tools/score.py: tools/play_check.py compares this with it.
   In code bank G (bank 35): call it through IN_CODE_G. */
#include "game.h"

uint8_t burned, scoring;

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#include "score_tab.h"

uint16_t s_people, s_congress, s_gold, s_lost, s_bells, s_total, s_rating;

void words(uint8_t row, const char *a, uint16_t n, const char *b, const char *c, uint8_t paper);        /* merchant.c, in the same bank */

static uint8_t worth(uint8_t spec) { return spec >= 25 && spec <= 27 ? 1 : spec == NO_SPECIALTY || spec == 19 ? 2 : 4; }

static uint8_t free_powers(void) { return (FREED >> 1 & 1) + (FREED >> 2 & 1) + (FREED >> 3 & 1); }

void count_score(void)
{
    static uint8_t i, k;
    static int32_t n;

    s_people = s_congress = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER) {
            load_colony(k);
            for (i = 0; i < rec[R_POP]; i++)
                s_people += worth(rec[R_FOLK + 1 + 2 * i]);
        }
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && (utype[i] <= 5 || utype[i] == 7 || utype[i] == 9))
            s_people += worth(uspec[i]);
    for (i = 0; i < 25; i++)
        if (has_father(i))
            s_congress += 5;
    s_gold = gold >= 9999000 ? 9999 : gold / 1000;
    s_lost = (uint16_t)burned * (DIFFICULTY + 1);
    s_bells = rebellion && next_father != HELP ? liberty : 0;
    n = (int32_t)s_people + s_congress + s_gold + rebels + s_bells - s_lost;
    if (n < 0)
        n = 0;
    if (rebellion == VICTORY) {                         /* for how many were free before */
        i = free_powers();
        if (i < 3)
            n += n >> i;
    }
    s_total = n > 9999 ? 9999 : n;
    s_rating = s_total * (DIFFICULTY + 1) / RATE_BY;
}

static void item(uint8_t row, const char *what, uint16_t n, const char *sign)
{
    char line[32];

    blank(line, 32);
    put_str(line, 1, what);
    put_num(line, put_str(line, 24, sign), n);
    show_on(0, row, line, 32, BLACK, BG_HEAD);
}

void draw_score(void)
{
    static const char *p;
    static uint8_t k;

    count_score();
    plat_fill(0, 0, 0, 192, BG_HEAD);
    words(0, turn > last_turn ? "Your Colonization score" : "Your Colonization score so far", 0, "", "", BG_HEAD);
    item(3, "Citizens", s_people, " ");
    item(4, "Continental Congress", s_congress, " ");
    item(5, "Gold", s_gold, " ");
    item(6, "Rebel sentiment", rebels, " ");
    item(7, "Villages burned", s_lost, s_lost ? "-" : " ");
    if (rebellion)
        item(8, "Bells, France with us", s_bells, " ");
    k = free_powers();
    if (rebellion == VICTORY)
        words(9, !k ? "Independence achieved:  doubled" : k == 1 ? "Independence achieved:  + half" : k == 2 ? "Independence:  + a quarter" : "Independence achieved", 0, "", "", BG_HEAD);
    item(11, "Total", s_total, " ");
    item(12, "Colonization rating, %", s_rating, " ");
    k = s_rating >= (HONOURS - 1) * HONOUR ? HONOURS - 1 : s_rating / HONOUR;
    for (p = honour_text; k; k--) {                     /* (two texts for each) */
        while (*p++)
            ;
        while (*p++)
            ;
    }
    words(15, "In memory of your deeds, the", 0, "", "", BG_HEAD);
    words(16, "citizens give your name to", 0, "", "", BG_HEAD);
    words(18, p, 0, ":", "", BG_HEAD);
    while (*p++)
        ;
    words(19, p, 0, "", "", GOLD);
    words(23, turn > last_turn && !rebellion ? "The game is over." : "B: go on", 0, "", "", BG_HEAD);
}
