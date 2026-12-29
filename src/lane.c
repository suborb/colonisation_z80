/* The way home: a ship of the player's that goes on east along the sea lane, or off the map, is asked whether it sails for Europe (tools/lane.py: tools/play_check.py compares this with it).
   In code bank G (bank 35); only `sailing` is in the main memory. */
#include "plat.h"
#include "game.h"
#include "texts.h"

uint8_t sailing;

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35

#define SEA_LANE 26

uint8_t l_pick, l_dir;

uint8_t ask_sail(uint8_t i, uint8_t d) __banked         /* the player's unit i is about to go in direction d: 1 when there is a question first */
{
    static uint8_t x;
    static uint16_t at;

    if (!is_ship(utype[i]) || !umoves[i])
        return 0;
    at = (uint16_t)uy[i] * MAP_W + ux[i];
    if ((terrain_map[at] & 31) != SEA_LANE)
        return 0;
    x = ux[i] + DX[d];
    if (x < MAP_W) {
        at += DX[d] + DY[d] * MAP_W;
        if (DX[d] != 1 || at >= MAP_W * MAP_H || (terrain_map[at] & 31) != SEA_LANE)
            return 0;
    }
    sailing = rebellion != 0 ? NO_WAY_HOME : SAIL_HOME;
    l_pick = 0;
    l_dir = d;
    return 1;
}

uint8_t sail_key(uint16_t keys) __banked                /* when it is answered: SAILS, or the direction to go in after all */
{
    if (sailing == SAIL_HOME && keys & (DIR_N | DIR_S))
        l_pick ^= 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        keys = sailing;
        sailing = 0;
        if (keys == SAIL_HOME && !l_pick)
            return SAILS;
    }
    return l_dir;
}

void draw_sail(void) __banked
{
    plat_fill(0, 0, 0, 192, BG_HEAD);
    if (sailing == NO_WAY_HOME) {
        tell(3, T_EUROPENOTLEAVE);
        para_text(23, go_hint);
        return;
    }
    speaker(SAILOR);
    tell(3, T_SAILHOME);
    para_width = 62;                                    /* (below the portrait) */
    tell_line(13, T_SAILHOME, 1, l_pick ? BG_HEAD : GOLD);
    tell_line(15, T_SAILHOME, 2, l_pick ? GOLD : BG_HEAD);
    para_text(23, choose_hint);
}
