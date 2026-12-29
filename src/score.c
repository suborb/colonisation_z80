/* The Colonization score, with what is named after the player.  The rules and where they come from are in tools/score.py: tools/play_check.py compares this with it.
   In code bank M (bank 41). */
#include "game.h"

uint8_t burned, scoring;

#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "score_tab.h"
#include "saves.h"
#include <string.h>
extern char name_line[24];

uint16_t s_people, s_congress, s_gold, s_lost, s_bells, s_total, s_rating;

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
    para(row);
    para_add(what);
    para_to(28);
    para_add(sign);
    para_num(n);
    para_end();
}

static void get_leader(void)                            /* into name_line: the name he gave, or his nation's */
{
    plat_peek(REGION_PAGE, LEADER_AT, (uint8_t *)name_line, 24);
    if (!name_line[0])
        strcpy(name_line, leader_name[REALM]);
}

void draw_score(void) __banked
{
    static const char *p;
    static uint8_t k;

    count_score();
    planks();
    para_text(0, turn > last_turn ? "Your Colonization score" : "Your Colonization score so far");
    get_leader();
    para(1);
    para_add(name_line);
    para_add(",  ");
    plat_peek(REGION_PAGE, COUNTRY_AT, (uint8_t *)name_line, 24);
    if (!name_line[0])
        strcpy(name_line, land_name[REALM]);
    para_add(name_line);
    para_end();
    item(3, "Citizens", s_people, " ");
    item(4, "Continental Congress", s_congress, " ");
    item(5, "Gold", s_gold, " ");
    item(6, "Rebel sentiment", rebels, " ");
    item(7, "Villages burned", s_lost, s_lost ? "-" : " ");
    if (rebellion)
        item(8, "Bells, France with us", s_bells, " ");
    k = free_powers();
    if (rebellion == VICTORY)
        para_text(9, !k ? "Independence achieved:  doubled" : k == 1 ? "Independence achieved:  + half" : k == 2 ? "Independence:  + a quarter" : "Independence achieved");
    item(11, "Total", s_total, " ");
    item(12, "Colonization rating, %", s_rating, " ");
    k = s_rating >= (HONOURS - 1) * HONOUR ? HONOURS - 1 : s_rating / HONOUR;
    for (p = honour_text; k; k--) {                     /* (for each a text, and the two parts of its name, before his and after) */
        while (*p++)
            ;
        while (*p++)
            ;
        while (*p++)
            ;
    }
    para(15);
    para_add("In memory of your deeds, the citizens give your name to ");
    para_add(p);
    para_add(":");
    para_end();
    while (*p++)
        ;
    get_leader();                                       /* (his surname: "Raleigh Ivy") */
    for (k = strlen(name_line); k && name_line[k - 1] != ' '; k--)
        ;
    small_line(18, p, GOLD);
    para_add(name_line + k);
    while (*p++)
        ;
    para_add(p);
    small_end();
    para_text(23, turn > last_turn ? "Enter: the hall of fame" : go_hint);
}
