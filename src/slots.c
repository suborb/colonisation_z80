/* The page of the saved games: what it does is in disk.c.  In code bank Q (bank 12) */
#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#include "game.h"
#include "saves.h"
#include "texts.h"

static void slot_line(uint8_t row, const char *a, uint8_t slot, uint8_t paper)
{
    small_line(row, a, paper);
    para_num(slot);
    if (slot_turn[slot - 1]) {
        para_add(": ");
        para_date(slot_turn[slot - 1]);
    } else
        para_add(": empty");
    small_end();
}

void disk_hint(void) __banked { para_text(23, "S:save  B:score  G:powers  Esc:back"); }

void draw_disk(void) __banked
{
    uint8_t i;

    planks();
    para_text(0, "Save and load");
    if (disk == MESSAGE) {
        para(4);
        told_n[0] = file_error;
        tell_part(T_OURWAR, 25 + disk_said);
        para_end();
        if (disk_said != BROKEN)
            para_text(23, go_hint);
        return;
    }
    small_line(3, title ? "Back" : "Back to the map", disk_pick ? BG_HEAD : GOLD);
    small_end();
    for (i = 1; i <= SLOTS; i++) {
        if (!title)
            slot_line(5 + 2 * i, "Save in ", i, disk_pick == i ? GOLD : BG_HEAD);
        slot_line(6 + 2 * SLOTS + 2 * i, "Load ", i, disk_pick == i + SLOTS ? GOLD : BG_HEAD);
    }
    para_text(23, choose_hint);
}
