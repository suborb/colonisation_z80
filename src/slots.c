/* The page of the saved games: what it does is in disk.c.  In code bank Q (bank 12) */
#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#include "game.h"
#include "saves.h"

static void slot_line(uint8_t row, const char *a, uint8_t slot, uint8_t paper)
{
    small_line(row, a ? a : "Load the autosave", paper);
    if (a)
        para_num(slot);
    if (slot_turn[slot - 1]) {
        para_add(": ");
        para_date(slot_turn[slot - 1]);
    } else
        para_add(": empty");
    small_end();
}

void disk_hint(void) __banked { para_text(23, "S:save  B:score  G:powers  Esc:back"); }

static const char *const said_word[5] = { "The game is saved.", "The card cannot be written.", "Nothing is saved there.", "That saved game is damaged.", "The card failed: start again." };

void draw_disk(void) __banked
{
    uint8_t i;

    planks();
    para_text(0, "Save and load");
    if (disk == MESSAGE) {
        para(4);
        para_add(said_word[disk_said - 1]);
        if (disk_said == FAILED) {
            para_add("  (Error ");
            para_num(file_error);
            para_add(")");
        }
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
    slot_line(20, 0, SLOTS + 1, disk_pick > 2 * SLOTS ? GOLD : BG_HEAD);
    para_text(23, choose_hint);
}

void says_refused(void) __banked                        /* in the town's header: why the chosen colonist cannot leave, or what the order would do */
{
    para_add(sure == 2 ? "Abandon this colony and all of our hard work?  Once more: yes" : sure ? "This colonist forgets the trade?  Once more: yes" :
        refused == 1 ? "The last colonist cannot leave while a ship is in port" : "With a stockade three colonists must stay in the town");
    refused = 0;
}
