/* He has raised the tax, and waits: pay, or a party (game_key(), europe.c).  TABLE: his reasons, @KINGNAVACT, @KINGWAR, @KINGWIFE and @KINGSTAMPACT, with @COUNTRIES and @ORDINAL.
   They change nothing, so which one it is comes from the turn and the colonists' mood (PORT), and is neither saved nor in the reference. 
   In code bank M (bank 41). */
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "game.h"

#define UNGRATEFUL 30                   /* percent for independence: the Stamp Act rather than the Navigation Act */

static const char *const enemy_land[8] = { "the Holy Roman Empire", "the Portuguese", "the Ottoman Turks", "the Barbary Pirates", "Russia", "Prussia", "Sweden", "Denmark" };
static const char *const which_wife[14] = { "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth", "eleventh", "twelfth", "thirteenth", "fourteenth" };

static void answer(uint8_t row, const char *a, const char *b, const char *c, uint8_t paper)
{
    char line[32];

    blank(line, 32);
    put_str(line, put_str(line, put_str(line, 1, a), b), c);
    show_on(0, row, line, 32, BLACK, paper);
}

static void tax_now(const char *by)                     /* "... by 3%.  The tax rate is now 12%. ..." */
{
    para_add(by);
    para_num(tax_rise);
    para_add("%.  The tax rate is now ");
    para_num(tax);
    para_add("%.  ");
}

void draw_tax(void) __banked
{
    char name[33];
    static uint8_t why, n;

    why = turn / 9 % 3;                                 /* (he does it every 18 turns, later every 15: they take turns) */
    n = turn / 40;
    name[put_colony_name(name, 0, party_col)] = 0;
    plat_fill(0, 0, 0, 192, BG_HEAD);
    answer(0, "Word from our King", "", "", BG_HEAD);
    para(3);
    para_add("\"Your Excellency.  ");
    if (why == 1) {
        para_add("Because of recent developments in our ongoing war with ");
        para_add(enemy_land[n & 7]);
        tax_now(", we have decided to raise your tax rate by ");
    } else if (why == 2) {
        para_add("In honor of our recent wedding to our ");
        para_add(which_wife[n > 13 ? 13 : n]);
        tax_now(" wife, we have graciously decided to raise your tax rate by ");
    } else if (rebels >= UNGRATEFUL) {
        para_add("The ungrateful attitude of the colonists in ");
        para_add(name);
        tax_now(" makes us ill.  We have therefore decided to teach them proper respect for their sovereign by imposing a new Stamp Act, raising the tax rate by ");
    } else
        tax_now("We are concerned that the Crown is not receiving its due share of New World revenue.  We have therefore decided to impose a new Navigation Act, raising your tax rate by ");
    para_add("If you wish, you may kiss our royal pinky ring.\"");
    para_end();
    answer(TAX_PAY_ROW, " Kiss pinky ring         Enter", "", "", GOLD);
    answer(TAX_PARTY_ROW, " Hold the ", good_name[party_good], " Party", GOLD);
    show_on(30, TAX_PARTY_ROW, "P", 1, BLACK, GOLD);
    para(18);
    para_add("If you hold it, up to 100 tons go into the sea at ");
    para_add(name);
    para_add(", the tax stays as it was, and Europe trades no more ");
    para_add(good_name[party_good]);
    para_add(" until the boycott is lifted.");
    para_end();
}
