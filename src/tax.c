/* He has raised the tax, and waits: pay, or a party (game_key(), europe.c).  AMIGA (hunk 96 +$62A6): his reason goes with how much it is: 1 @KINGWIFE, 2 @KINGWAR, 3 and 4 @KINGNAVACT, 5 to 8 @KINGSTAMPACT;
   for the frigate @KINGTAX, which is also for a rise that would have been more than 75.
   In code bank M (bank 41). */
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "game.h"
#include "texts.h"

static const char *const enemy_land[8] = { "the Holy Roman Empire", "the Portuguese", "the Ottoman Turks", "the Barbary Pirates", "Russia", "Prussia", "Sweden", "Denmark" };
static const char *const which_wife[14] = { "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth", "eleventh", "twelfth", "thirteenth", "fourteenth" };

void draw_tax(void) __banked
{
    char name[33];
    static uint8_t why;

    why = tax == 75 ? 9 : tax_rise;
    name[put_colony_name(name, 0, party_col)] = 0;
    box();
    para_text(0, "Word from our King");
    told_n[0] = tax_rise;
    told_n[1] = tax;
    told_s[2] = why == 2 ? enemy_land[HIS_FOE] : why == 1 ? which_wife[WEDDINGS - 1] : name;
    tell(3, why == 1 ? T_KINGWIFE : why == 2 ? T_KINGWAR : why < 5 ? T_KINGNAVACT : why < 9 ? T_KINGSTAMPACT : T_KINGTAX);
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
