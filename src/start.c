/* How a game starts: the title menu, the difficulty, the player's nation, the questions about a new world (made in newland.c), and 1492.  The rules and where they come from are in tools/start.py: tools/play_check.py compares this with it.
   In code bank K (bank 39).  What every bank asks about is in the main memory. */
#include <string.h>
#include "game.h"
#include "saves.h"
#include "texts.h"

uint8_t setup[SETUP], title, title_pick, world_kind[5], uncharted;
const char *home_port;

uint8_t power_of(uint8_t n)
{
    if (!n)
        return REALM;
    return n == REALM ? ENGLAND : n;
}

void name_nations(void)
{
    uint8_t i;

    for (i = 0; i < 4; i++)
        nation_name[i] = power_name[power_of(i)];
    home_port = port_name[REALM];
}

void no_setup(void)
{
    DIFFICULTY = CONQUISTADOR;
    REALM = ENGLAND;
    memset(town_name, NO_NAME, MAXC);
}

#pragma codeseg BANK_39
#pragma constseg BANK_39
#pragma bssseg BANK_39
#include "start_tab.h"
#include "pioneer_tab.h"

#define CARAVEL 13
#define MERCHANTMAN 14
#define SOLDIER 1
#define SEA_LANE 26
#define HARDY 20
#define VETERAN 21

uint8_t t_level;                        /* the difficulty chosen, while he chooses his nation */
static const uint8_t last_line[7] = { 5, 4, 3, 2, 2, 2, 2 };

void discover(void) __banked                     /* a new game: the natives are there already, and nobody else */
{
    static uint8_t i, x, y;
    static uint16_t off;

    for (i = 0; i < nu; i++)
        if (unation[i] != NATIVE)
            remove_unit(i);
    nc = nc0 = 0;
    cuts_seen = 0;
    memset(town_name, NO_NAME, MAXC);
    memset(road_bits, 0, BITS);
    memset(plow_bits, 0, BITS);
    memset(seen_bits, 0, BITS);
    memset(rec, 0, REC_SIZE);
    for (off = 0; off < BITS; off += x) {
        x = BITS - off > REC_SIZE ? REC_SIZE : BITS - off;
        plat_poke(REGION_PAGE, BOUGHT_AT + off, rec, x);
    }
    gold = gold_of[DIFFICULTY];
    i = DIFFICULTY;                                     /* the King's army */
    force[0] = 15 + 8 * i;
    force[1] = 5 + 5 * i;
    force[2] = 2 + 6 * i;
    force[3] = 2 + 3 * i;
    y = 1 + (rnd() & 3);                                /* one of four rows; in a new world one of the middle two */
    if (world_kind[0])
        y = 2 + (y - 1 & 1);
    y *= ROWS;
    for (x = MAP_W - 2; (terrain_map[(uint16_t)y * MAP_W + x - 1] & 31) == SEA_LANE; x--)
        ;
    port_x = x;
    port_y = y;
    i = new_unit(REALM == NETHERLANDS ? MERCHANTMAN : CARAVEL, x, y, NO_SPECIALTY);
    uboard[new_unit(SOLDIER, x, y, REALM == SPAIN || DIFFICULTY < 2 ? VETERAN : NO_SPECIALTY) - 1] = i;
    uboard[new_unit(PIONEER, x, y, REALM == FRANCE ? HARDY : NO_SPECIALTY) - 1] = i;
    need = REALM == ENGLAND ? 9 : 14;                   /* (three people) */
    sel = 255;
}

uint8_t title_key(uint16_t keys) __banked
{
    if (title >= TITLE_STORY) {                         /* (title_pick is still his nation) */
        if (keys & KEY_OPEN)
            title = TITLE_NATION;
        else if (keys & KEY_BUILD && ++title == TITLE_STORY + 2) {
            DIFFICULTY = t_level;
            REALM = title_pick;
            title = 0;
            name_nations();
            return DO_NEW;
        }
    } else if (keys & DIR_S)
        title_pick = title_pick == last_line[title - 1] ? 0 : title_pick + 1;
    else if (keys & DIR_N)
        title_pick = title_pick ? title_pick - 1 : last_line[title - 1];
    else if (keys & KEY_OPEN) {
        title = TITLE_MENU;
        title_pick = 0;
    } else if (keys & KEY_BUILD) {
        if (title >= TITLE_WORLD) {
            world_kind[title - TITLE_WORLD + 1] = title_pick;
            title_pick = 1;
            if (++title == TITLE_WORLD + 4) {
                title = TITLE_LEVEL;
                title_pick = CONQUISTADOR;
            }
        } else if (title == TITLE_LEVEL) {
            t_level = title_pick;
            title = TITLE_NATION;
            title_pick = 0;
        } else if (title == TITLE_NATION)
            title = TITLE_STORY;
        else if (title_pick < 3) {
            memset(world_kind, title_pick ? 1 : 0, 5);
            title = title_pick == 2 ? TITLE_WORLD : TITLE_LEVEL;
            title_pick = title_pick == 2 ? 1 : CONQUISTADOR;
        } else if (title_pick == 3)
            title = 0;
        else
            return title_pick == 4 ? DO_LOAD : DO_HALL;
    }
    return 0;
}

static const char *const menu_word[6] = { "Start a Game in AMERICA", "Start a Game in NEW WORLD", "CUSTOMIZE New World", "America already settled", "LOAD Game", "View Hall of Fame" };

void draw_title(void) __banked                          /* beside the ship (tools/screens.py) */
{
    static uint8_t i, was, row;

    if (title >= TITLE_STORY) {                         /* what the Amiga tells of the nation, and what it is good at */
        planks();
        para_width = 62;
        para_in = 1;
        para_text(1, power_name[title_pick]);
        tell(3, T_NATION0A + 2 * title_pick + title - TITLE_STORY);
        para_in = 0;
        para_text(23, go_hint);
        return;
    }
    if (box_up != TITLE_UP || was != title) {
        full_picture(0);
        if (!quiet)
            was = title;
    }
    para_width = 21;
    row = 3;
    if (title != TITLE_MENU) {
        para_text(3, title == TITLE_LEVEL ? "Select a Difficulty Level" : title == TITLE_NATION ? "Which nation do you lead?" : ask_word[title - TITLE_WORLD]);
        row = 7;
    }
    for (i = 0; i <= last_line[title - 1]; i++) {
        small_line(row, title == TITLE_MENU ? menu_word[i] : title == TITLE_LEVEL ? level_word[i] : title == TITLE_NATION ? power_name[i] : answer_word[3 * (title - TITLE_WORLD) + i], i == title_pick ? GOLD : BG_HEAD);
        row = para_end() + 1;
        para_paper = BG_HEAD;
        para_in = 0;
    }
    para_width = 62;
    para_text(23, choose_hint);
    if (!quiet)
        box_up = TITLE_UP;
}
