/* He has raised the tax, and waits: pay, or a party (game_key(), europe.c).  TABLE: his reasons, @KINGNAVACT, @KINGWAR, @KINGWIFE and @KINGSTAMPACT, with @COUNTRIES and @ORDINAL.
   They change nothing, so which one it is comes from the turn and the colonists' mood (PORT), and is neither saved nor in the reference. 
   In code bank M (bank 41). */
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "game.h"
#include "texts.h"

#define UNGRATEFUL 30                   /* percent for independence: the Stamp Act rather than the Navigation Act */

static const char *const enemy_land[8] = { "the Holy Roman Empire", "the Portuguese", "the Ottoman Turks", "the Barbary Pirates", "Russia", "Prussia", "Sweden", "Denmark" };
static const char *const which_wife[14] = { "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth", "eleventh", "twelfth", "thirteenth", "fourteenth" };

void draw_tax(void) __banked
{
    char name[33];
    static uint8_t why, n;

    why = turn / 9 % 3;                                 /* (he does it every 18 turns, later every 15: they take turns) */
    n = turn / 40;
    name[put_colony_name(name, 0, party_col)] = 0;
    plat_fill(0, 0, 0, 192, BG_HEAD);
    para_text(0, "Word from our King");
    told_n[0] = tax_rise;
    told_n[1] = tax;
    told_s[2] = why == 1 ? enemy_land[n & 7] : why == 2 ? which_wife[n > 13 ? 13 : n] : name;
    tell(3, why == 1 ? T_KINGWAR : why == 2 ? T_KINGWIFE : rebels >= UNGRATEFUL ? T_KINGSTAMPACT : T_KINGNAVACT);
    small_line(TAX_PAY_ROW, "Kiss pinky ring  (Enter)", GOLD);
    small_end();
    small_line(TAX_PARTY_ROW, "Hold the ", GOLD);
    para_add(good_name[party_good]);
    para_add(" Party  (P)");
    small_end();
    para(18);
    para_add("If you hold it, up to 100 tons go into the sea at ");
    para_add(name);
    para_add(", the tax stays as it was, and Europe trades no more ");
    para_add(good_name[party_good]);
    para_add(" until the boycott is lifted.");
    para_end();
}
