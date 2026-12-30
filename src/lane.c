/* The way home: a ship of the player's that goes on east along the sea lane, or off the map, is asked whether it sails for Europe,
   and one with people aboard that goes against the shore, whether they land (tools/lane.py: tools/play_check.py compares this with it).
   In code bank C (bank 23); only `sailing` is in the main memory. */
#include "plat.h"
#include "game.h"
#include "texts.h"

uint8_t sailing;

#pragma codeseg BANK_23
#pragma constseg BANK_23
#pragma bssseg BANK_23

#define SEA_LANE 26

uint8_t l_pick, l_dir;

static uint8_t passenger(uint8_t ship)                  /* the first of those aboard who can still move, or 255 */
{
    static uint8_t j;

    for (j = 0; j < nu; j++)
        if (uboard[j] == ship + 1 && umoves[j])
            return j;
    return 255;
}

static void ask(uint8_t what, uint8_t d)
{
    sailing = what;
    l_pick = 0;
    l_dir = d;
}

uint8_t ask_sail(uint8_t i, uint8_t d) __banked         /* the player's unit i is about to go in direction d: 1 when there is a question first */
{
    static uint8_t x, y, k;
    static uint16_t at;

    if (!is_ship(utype[i]) || !umoves[i])
        return 0;
    x = ux[i] + DX[d];
    y = uy[i] + DY[d];
    if ((uint8_t)(x - 1) < MAP_W - 2 && (uint8_t)(y - 1) < MAP_H - 2) {
        k = terrain_map[(uint16_t)y * MAP_W + x];
        if (!is_water_sq(k)) {
            if (colony_at(x, y) != 255 || blocked_for(PLAYER, x, y))
                return 0;
            d |= k & 0x40;                              /* (a river's mouth) */
            k = passenger(i);
            if (k == 255)
                return 0;
            ask(d & 0x40 ? UP_RIVER : LANDFALL, d & 7);
            return 1;
        }
    }
    at = (uint16_t)uy[i] * MAP_W + ux[i];
    if ((terrain_map[at] & 31) != SEA_LANE)
        return 0;
    if (x < MAP_W) {
        at += DX[d] + DY[d] * MAP_W;
        if (DX[d] != 1 || at >= MAP_W * MAP_H || (terrain_map[at] & 31) != SEA_LANE)
            return 0;
    }
    ask(rebellion != 0 ? NO_WAY_HOME : SAIL_HOME, d);
    return 1;
}

static void ashore(void)                                /* everybody aboard wakes, and the first of them is the one who goes */
{
    static uint8_t j;

    for (j = 0; j < nu; j++)
        if (uboard[j] == sel + 1)
            uflag[j] &= ~SENTRY;
    sel = passenger(sel);
}

uint8_t sail_key(uint16_t keys) __banked                /* when it is answered: SAILS, STAYS, or the direction for the selected unit to go in */
{
    if (sailing != NO_WAY_HOME && keys & (DIR_N | DIR_S))
        l_pick ^= 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        keys = sailing;
        sailing = 0;
        if (keys == SAIL_HOME && !l_pick)
            return SAILS;
        if (keys >= LANDFALL) {
            if (!l_pick)
                return STAYS;
            ashore();
        }
    }
    return l_dir;
}

void draw_sail(void) __banked
{
    static uint8_t text;

    box();
    if (sailing == NO_WAY_HOME) {
        tell(3, T_EUROPENOTLEAVE);
        para_text(23, go_hint);
        return;
    }
    text = T_SAILHOME;
    if (sailing == LANDFALL)
        text = T_LANDFALL;
    else if (sailing == UP_RIVER)
        text = T_LANDFALL2;
    speaker(text == T_SAILHOME ? SAILOR : SCOUT_MAN);
    tell(3, text);
    para_width = 62;                                    /* (below the portrait) */
    tell_line(13, text, 1, l_pick ? BG_HEAD : GOLD);
    tell_line(15, text, 2, l_pick ? GOLD : BG_HEAD);
    para_text(23, choose_hint);
}
