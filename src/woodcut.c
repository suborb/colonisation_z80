/* The woodcuts: a picture for the first time something happens (tools/woodcuts.py; tools/play_check.py compares this with it).  What happens calls cut(); ui.c shows the pictures that are due before anything else.
   In code bank K (bank 39); which have been seen, and which are due, are in the main memory. */
#include <string.h>
#include "plat.h"
#include "game.h"
#include "faces.h"
#include "saves.h"

uint16_t cuts_seen = SCENARIO_CUTS, cuts_due;           /* bit CUT_... */

#pragma codeseg BANK_39
#pragma constseg BANK_39
#pragma bssseg BANK_39

void cut(uint8_t n) __banked
{
    static uint16_t it;

    it = 1 << n;
    if (cuts_seen & it)
        return;
    cuts_seen |= it;
    cuts_due |= it;
}

static const char *const caption[] = {
    "DISCOVERY OF THE NEW WORLD", "BUILDING A COLONY", "MEETING THE NATIVES", "THE AZTEC EMPIRE", "THE INCA NATION", "DISCOVERY OF THE PACIFIC OCEAN", "ENTERING INDIAN VILLAGE",
    "THE FOUNTAIN OF YOUTH", "CARGO FROM THE NEW WORLD", "MEETING FELLOW EUROPEANS", "INDIAN RAID", "COLONY BURNING", "DECLARE INDEPENDENCE"
};

uint8_t cut_seen = 255;                                 /* for the music */

void next_cut(void) __banked                            /* the first that is due */
{
    static uint8_t n;
    static uint16_t it;

    it = 1;
    for (n = 0; !(cuts_due & it); n++)
        it += it;
    cuts_due &= ~it;
    cut_seen = n;
    if (n == CUT_LAND)
        naming |= N_LAND;
    box_up = 0;
    plat_panel(0);
    plat_fill(0, 0, 0, 192, BLACK);
    draw_face(WOODCUTS + n, 32, 24);
    para_ink = GOLD;
    para_paper = BLACK;
    para_width = 62;
    it = 31 - ((strlen(caption[n]) + 1) >> 1);
    para(19);
    para_to(it);
    para_add(caption[n]);
    para_end();
    para_ink = INK;
}

void sights(uint8_t x, uint8_t y, uint8_t ship) __banked  /* a unit of the player's is at (x, y): does it see land for the first time, or the Pacific, which has no land to the west of it? (tools/woodcuts.py) */
{
    static uint8_t a, b, n, west;
    static uint16_t at;

    west = x > 2 ? x - 1 : 1;
    for (b = y - 1, n = 3; n; n--, b++) {
        if (b < 1 || b > MAP_H - 2)                     /* (or 255) */
            continue;
        at = (uint16_t)b * MAP_W;
        if (ship)
            for (a = west; a <= x + 1 && a < MAP_W - 1; a++)
                if (!is_water_sq(terrain_map[at + a]))
                    cut(CUT_LAND);
        for (a = 1; a <= west && is_water_sq(terrain_map[at + a]); a++)
            ;
        if (a > west)
            cut(CUT_PACIFIC);
    }
}

uint8_t no_town(void) __banked                           /* (for hints.c, whose bank is full) */
{
    static uint8_t i;

    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER)
            return 0;
    return 1;
}
