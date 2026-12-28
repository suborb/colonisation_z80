/* How a game starts: the title menu, the difficulty, the player's nation, the questions about a new world (made in newland.c), and 1492.  The rules and where they come from are in tools/start.py: tools/play_check.py compares this with it.
   In code bank I (bank 37): call it through IN_CODE_I.  What every bank asks about is in the main memory. */
#include <string.h>
#include "game.h"
#include "saves.h"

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

#pragma codeseg BANK_37
#pragma constseg BANK_37
#pragma bssseg BANK_37
#include "start_tab.h"
#include "pioneer_tab.h"

#define CARAVEL 13
#define MERCHANTMAN 14
#define SOLDIER 1
#define SEA_LANE 26

uint8_t t_level;                        /* the difficulty chosen, while he chooses his nation */
static const uint8_t last_line[7] = { 4, 4, 3, 2, 2, 2, 2 };

void discover(void)                     /* a new game: the natives are there already, and nobody else */
{
    static uint8_t i, x, y;
    static uint16_t off;

    for (i = 0; i < nu; i++)
        if (unation[i] != NATIVE)
            remove_unit(i);
    nc = nc0 = 0;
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
    for (i = 0; i < 4; i++)
        force[i] = force[i] * (DIFFICULTY + 2) >> 2;
    y = row_of[REALM];
    for (x = MAP_W - 2; (terrain_map[(uint16_t)y * MAP_W + x - 1] & 31) == SEA_LANE; x--)
        ;
    port_x = x;
    port_y = y;
    i = new_unit(REALM == NETHERLANDS ? MERCHANTMAN : CARAVEL, x, y, NO_SPECIALTY);
    uboard[new_unit(SOLDIER, x, y, NO_SPECIALTY) - 1] = i;
    uboard[new_unit(PIONEER, x, y, NO_SPECIALTY) - 1] = i;
    need = REALM == ENGLAND ? 9 : 14;                   /* (three people) */
    sel = 255;
}

uint8_t title_key(uint16_t keys)
{
    if (keys & DIR_S)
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
        } else if (title == TITLE_NATION) {
            DIFFICULTY = t_level;
            REALM = title_pick;
            title = 0;
            name_nations();
            return DO_NEW;
        } else if (title_pick < 3) {
            memset(world_kind, title_pick ? 1 : 0, 5);
            title = title_pick == 2 ? TITLE_WORLD : TITLE_LEVEL;
            title_pick = title_pick == 2 ? 1 : CONQUISTADOR;
        } else if (title_pick == 3)
            title = 0;
        else
            return DO_LOAD;
    }
    return 0;
}

static void say(uint8_t row, uint8_t col, const char *a, uint8_t paper)
{
    char line[32];

    blank(line, 32);
    put_str(line, col, a);
    show_on(0, row, line, 32, BLACK, paper);
}

static const char *const menu_word[5] = { "A new game in America", "A new game in a New World", "Customise a New World", "An America already settled", "Load a game" };

void draw_title(void)
{
    static uint8_t i;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    say(1, 10, "COLONISATION", BG_HEAD);
    say(5, 1, title == TITLE_MENU ? "The New World, 1492" : title == TITLE_LEVEL ? "How hard shall it be?" : title == TITLE_NATION ? "Which nation do you lead?" : ask_word[title - TITLE_WORLD], BG_HEAD);
    for (i = 0; i <= last_line[title - 1]; i++)
        say(8 + 2 * i, 2, title == TITLE_MENU ? menu_word[i] : title == TITLE_LEVEL ? level_word[i] : title == TITLE_NATION ? power_name[i] : answer_word[3 * (title - TITLE_WORLD) + i], i == title_pick ? GOLD : BG_HEAD);
    if (title == TITLE_NATION) {
        say(18, 1, boon[2 * title_pick], BG_HEAD);
        say(19, 1, boon[2 * title_pick + 1], BG_HEAD);
    }
    say(23, 1, title == TITLE_MENU ? "W,X choose  B do it" : "W,X choose  B do it  Enter back", BG_HEAD);
}
