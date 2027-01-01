/* The menus, on the wood and in the letters of the Amiga's: what is in them, how they look and how a line is chosen.  What a line does is in ui.c.
   In code bank I (bank 37) */
#include <string.h>
#include "plat.h"
#include "game.h"
#include "combat.h"
#include "menu.h"

uint8_t menu, menu_pick, menu_key;

enum { COLONIST, SOLDIER, DIGGER, PRIEST_TYPE, DRAGOON, SCOUT };    /* unit types */
/* (these in the main code, as the bank is full) */
static const char *const report_text[] = { "Colonists trained", "Food shortages", "Raw material shortages", "Tools needed", "Inefficient government", "New cargos", "Sons of Liberty", "Rebel majorities" };     /* (the bits of town_off) */

static uint8_t outside(void) { return outsider < A_GOODS_LINE; }

static uint8_t has_kit(uint8_t t)                                   /* is there what a unit of type t takes with it?  (one outside gives back what he has) */
{
    static uint8_t was;

    was = outside() ? utype[outsider] : 0;
    if (t == PRIEST_TYPE)
        return has_building(37);
    if (t == DIGGER && was != DIGGER && stock(G_TOOLS) < 100)
        return 0;
    if ((t == SOLDIER || t == DRAGOON) && was != SOLDIER && was != DRAGOON && stock(G_MUSKETS) < 50)
        return 0;
    return (t != SCOUT && t != DRAGOON) || was == SCOUT || was == DRAGOON || stock(G_HORSES) >= 50;
}

static const char *const kit_text[] = { "", "100 Tools", "50 Muskets", "50 Horses", "Muskets, Horses", "" };       /* what each trade outside takes with it; in the main code, as the bank is full */

#ifdef AQPLUS                           /* (in the main code there) */
static const char *const shop_text[] = { "Whom shall we recruit?", "What shall we purchase?", "Which skill, of the University?" };
#endif

#pragma codeseg BANK_37
#pragma constseg BANK_37
#pragma bssseg BANK_37
#ifndef AQPLUS
static const char *const shop_text[] = { "Whom shall we recruit?", "What shall we purchase?", "Which skill, of the University?" };
#endif
#include "tune_names.h"

#define KEY_SYM(c) ((c) | SYM)
#define LIBERTY     0x92
#define POWERS_KEY  KEY_SYM('8')
#define FRAME 24                        /* the wood's light brown, and its dark one */
#define FRAME_DARK 27
#define TAN 97                          /* what he cannot pay */
#define YELLOW 34
#define JOB_TEACHER 18
#define BUY_TEXT 3                      /* BUY_MENU: lines that only tell, before those to choose */
#define MOST_LINES 21
#define LINE 40
#define NOTHING 255                     /* the key of a line that only tells */
static const char *const menu_line[] = {
    "\x91" "Save or load a game", "\x96" "Retire", "\x95" "Music", "\x97" "Options", "\x98" "Colony reports", "\x92" "Declare independence", "nEnd the turn        N", 0,
    "mMove pieces         M", "vView the map        V", "cCentre the view     C", "eEurope              E", "\x94" "Find a town", "xZoom out            X", "hHidden terrain      H", 0,
    "aActivate            A", "wWait                W", "fFortify             F", "sSentry              S", "bFound a colony      B", "jJoin the colony     B", "pClear or plow       P",
    "rBuild a road        R", "RSail to Europe      R", "gGo to a town        G", "GGo to a place  shift G", "tTrade route         T", "PPillage       shift P",
    "lLoad cargo          L", "uUnload cargo        U", "oThrow overboard     O", "DDisband       shift D", " No orders       space", 0,
    "\xA1" "Terrain information", "\xB2" "Religious       sym 2", "\xB3" "The Congress    sym 3", "\xB4" "Labor           sym 4", "\xB5" "Economic        sym 5", "\xB6" "Colony          sym 6",
    "\xB7" "Naval           sym 7", "\xB8" "Foreign Affairs  sym 8", "\xB9" "Indian          sym 9", "\xB0" "The score       sym 0", 0,
    "tBegin a route       T", "\x93" "The trade routes", 0,
    "\xA8" "Cargo Types", "\xA9" "Unit Types", "\xAA" "Terrain Types", "\xAB" "Colonist Skills", "\xAC" "Colony Buildings", "\xAD" "Founding Fathers", "\xAE" "Miscellaneous", 0
};

static const char *const dock_text[] = { "Board the next ship", "Stay on the docks", "Go to the front", "Arm: 50 muskets", "Sell the muskets", "Equip: 100 tools", "Sell the tools", "Equip: 50 horses", "Sell the horses",
    "Bless as missionary", "No longer missionary", "No changes" };
static const uint8_t shop_from[] = { 0, 3, 3 + BUY_LINES, SHOP_LINES };        /* entries of Europe's list */
static const char *const option_text[] = { "Show Indian Moves", "Show Foreign Moves", "Show My Moves", "Fast Piece Slide", "Turn Reports", "Combat Analysis", "Tutorial Hints" };        /* (the bits of options) */
#define TABLE_LINE 5
static uint8_t option_bit(uint8_t i) { return i > TABLE_LINE ? NO_HINTS : 1 << i; }

static uint8_t is_on(uint8_t i)
{
    if (i == TABLE_LINE)
        return !(rumours & NO_TABLE);
    return (options ^ (NO_REPORTS | NO_HINTS)) & option_bit(i);
}

void toggle_option(void) __banked
{
    if (menu_pick == TABLE_LINE)
        rumours ^= NO_TABLE;
    else
        options ^= option_bit(menu_pick);
}
static const uint8_t type_of[] = { COLONIST, DIGGER, SOLDIER, SCOUT, DRAGOON, PRIEST_TYPE };                   /* the trades outside, as the Amiga lists them */
static const uint8_t menu_col[] = { 0, 0, 5, 10, 17, 25, 31, 5, 11, 5, 0, 0, 0, DOCK_COL, 5, 5, 5, 0, 5, 10, 10, 2, 23, 44 };     /* below its word in the bar */

static uint8_t menu_n, menu_from, find_from, menu_page, menu_keys[MOST_LINES], menu_left, menu_wide, menu_tab;  /* (menu_from: where it begins in menu_line; left, wide and tab, where the second column is: pixels) */

static uint8_t first_line(void) { return menu == BUY_MENU ? BUY_TEXT : menu == FIND_MENU || menu == JOB_MENU || menu >= CLEAR_MENU ? 1 : 0; }      /* those above it only tell */

static uint8_t in_town(void)                                        /* the chosen unit, in one of the player's */
{
    static uint8_t k;

    k = colony_at(ux[sel], uy[sel]);
    return k != 255 && cnation[k] == PLAYER;
}

static uint8_t trader_here(void) { return utype[sel] >= 12 && utype[sel] <= 18 && in_town(); }

static uint8_t offered(uint8_t key)
{
    static uint8_t t;

    if (menu == GAME_MENU)
        return key != LIBERTY || !rebellion;
    if (menu != ORDERS_MENU && !(menu == TRADE_MENU && key == 't'))
        return key != POWERS_KEY || !rebellion;
    if (sel == 255)
        return key == 'a' || key == 'w';
    t = utype[sel];
    switch (key) {
    case 'a': return 0;
    case 'f': return !is_ship(t) && !uboard[sel];
    case 'b': return t <= 5 && !in_town();       /* (good_site() says why he cannot) */
    case 'j': return can_join(sel);
    case 'p': case 'r': return t == PIONEER && !uboard[sel] && !in_town();
    case 'R': return is_ship(t) && !rebellion;
    case 'g': case 'G': return !uboard[sel];
    case 't': return t >= 12 && t <= 18;
    case 'P': return t <= 11 && !uboard[sel];
    case 'l': case 'u': return trader_here();
    case 'o':
        for (t = 0; t < nhold && hold_ship[t] != sel; t++)
            ;
        return t < nhold;
    }
    return 1;
}

/* ---- the jobs, as the Amiga has them (hunk 95 of its program): what the chosen one would make at each on his own square and on the best that is free ---- */
static void job_keys(void)
{
    static uint8_t i, n, was, t;

    was = outside() ? 255 : rec[R_FOLK + 2 * csel];
    menu_keys[menu_n++] = NOTHING;
    if (!menu_page)
        for (i = 0; i < JOB_OUTSIDE; i++)
            if (i <= JOB_FISHERMAN || i == was || job_yield(was == 255 ? 255 : csel, i, JOB_OPEN)) {
                if (i == was)
                    menu_pick = menu_n;
                menu_keys[menu_n++] = i;
            }
    if (menu_page || (outside() && menu_n + 7 <= MOST_LINES) || (!outside() && menu_n + 8 <= MOST_LINES)) {
        n = outside() || rec[R_POP] > (has_building(0) ? 3 : 1);    /* (may he leave?) */
        for (t = 0; t < 6; t++)
            if (n && has_kit(type_of[t])) {
                if (outside() && utype[outsider] == type_of[t])
                    menu_pick = menu_n;
                menu_keys[menu_n++] = JOB_OUTSIDE + t;
            }
        if (!outside() && rec[R_FOLK + 1 + 2 * csel] < 25 && rec[R_FOLK + 1 + 2 * csel] != JOB_OUTSIDE)
            menu_keys[menu_n++] = JOB_CLEAR;
        if (!menu_page)
            return;
    }
    menu_keys[menu_n++] = JOB_MORE;
}

static uint8_t skill(void)                                          /* the job he is an expert in: NOTHING for a common colonist */
{
    static uint8_t s;

    s = outside() ? uspec[outsider] : rec[R_FOLK + 1 + 2 * csel];
    return s < 25 && s != JOB_OUTSIDE ? s : NOTHING;
}

static void job_line(char *line, uint8_t key)
{
    static uint8_t p, i, n;

    if (key == JOB_CLEAR || key == JOB_MORE) {
        put_str(line, 1, key == JOB_MORE ? "(More)" : "(CLEAR SPECIALTY)");
        return;
    }
    put_str(line, 1, job_name[key]);
    if (key >= JOB_OUTSIDE) {
        put_str(line, 17, kit_text[key - JOB_OUTSIDE]);         /* (put_str() stops at 32) */
        return;
    }
    if (key == JOB_TEACHER)
        return;
    i = outside() ? 255 : csel;
    p = 20;
    if (key <= JOB_FISHERMAN && (n = job_yield(i, key, JOB_HERE)) != 255) {
        p = put_num(line, p, n);
        p = put_str(line, p, "/");
    }
    p = put_num(line, p, job_yield(i, key, JOB_BEST));
    put_str(line, p + 1, good_name[key == JOB_FISHERMAN ? G_FOOD : key == JOB_CARPENTER ? G_HAMMERS : key == JOB_PREACHER ? G_CROSSES : key == JOB_STATESMAN ? G_BELLS : key]);
}

/* ---- how it looks: an empty row, and the lines ---- */
static void plank(uint8_t row, uint8_t paper)
{
    wood_line(menu_left >> 2, row, menu_wide >> 2, 1, paper);
    plat_fill(menu_left, row << 3, 1, 8, FRAME);
    plat_fill(menu_left + menu_wide - 1, row << 3, 1, 8, FRAME_DARK);
}

static void menu_row(uint8_t i)
{
    static char line[LINE + 1];
    static uint8_t p, x, ink, key, gold_one;
    static uint16_t cost;

    key = menu_keys[i];
    gold_one = i == menu_pick;
    ink = gold_one ? BLACK : WHITE;
    blank(line, LINE);
    line[LINE] = 0;
    switch (menu) {
    case ITEM_MENU:
        put_str(line, 1, item_name(key));
        break;
    case FIND_MENU:
        if (i && key < MAXC)
            put_colony_name(line, 1, key);
        else
            put_str(line, 1, !i ? "Where the heck is . . ." : key == MORE_TOWNS ? "More . . ." : "(You have no towns.)");
        break;
    case MUSIC_MENU:
        if (i > 2)
            put_str(line, 1, tune_name[i - 3]);
        else {
            put_str(line, 1, !i ? "Background music" : i == 1 ? "Event music" : "Sound effects");
            put_str(line, 20, music_on & 1 << i ? "on" : "off");
        }
        break;
    case OPTIONS_MENU:
        put_str(line, 1, option_text[i]);
        put_str(line, 23, is_on(i) ? "on" : "off");
        break;
    case TOWNS_MENU:                                                /* @COLONYOPTIONS */
        put_str(line, 1, report_text[i]);
        put_str(line, 25, town_off >> i & 1 ? "off" : "on");
        break;
    case CUSTOM_MENU:                                               /* @CUSTOM */
        put_str(line, 1, i ? good_name[i - 1] : "Which cargos shall we export?");
        if (i)
            put_str(line, 20, get16(R_CUSTOM) >> (i - 1) & 1 ? "yes" : "no");
        break;
    case BUY_MENU:
        put_str(line, 1, !i ? item_name(rec[R_ITEM]) : i == 1 ? "Cost to finish" : i == 2 ? "Treasury" : i == 3 ? "Never mind" : "Complete it");
        if (i == 1)
            put_num(line, 20, buy_cost);
        if (i == 2)
            put_num(line, 20, gold > 60000 ? 60000 : (uint16_t)gold);
        break;
    case DOCK_MENU:
        put_str(line, 1, dock_text[key]);
        cost = dock_price(key);
        if (cost)
            put_num(line, 22, cost);
        if (key < DOCK_NOTHING && dock_can(outsider, key) == 2)
            ink = RED;
        break;
    case STAND_MENU:
        plank(i + 1, gold_one ? GOLD : BG_HEAD);
        stand_row(i, menu_left + 5, ink);
        return;
    case JOB_MENU:
        if (!i) {
            plank(1, BG_HEAD);
            job_title(menu_left + 5, outside() ? uspec[outsider] : rec[R_FOLK + 1 + 2 * csel]);
            return;
        }
        job_line(line, key);
        if (!gold_one && key == skill())           /* what he has learnt stands out */
            ink = YELLOW;
        break;
    case LOAD_MENU:
    case UNLOAD_MENU:
        if (!i) {
            put_str(line, 1, menu == LOAD_MENU ? "Select a cargo to load" : "Select a cargo to unload");
            break;
        }
        put_str(line, 1, good_name[menu == LOAD_MENU ? key : hold_good[key]]);
        put_num(line, 20, menu == LOAD_MENU ? stock(key) : hold_tons[key]);
        break;
    case RECRUIT_MENU:
    case PURCHASE_MENU:
    case TRAIN_MENU:
        if (!i) {
            put_str(line, 1, shop_text[menu - RECRUIT_MENU]);
            break;
        }
        cost = shop_price(key);
        put_str(line, 1, menu == PURCHASE_MENU ? unit_name[spot] : spot == 28 ? "Colonist" : job_name[spot]);
        put_num(line, 22, cost);
        if (cost > gold)
            ink = i == menu_pick ? BLACK : TAN;           /* (dim: too dear) */
        break;
    case QUIT_MENU:
    case CLEAR_MENU:
        put_str(line, 1, !i ? menu == QUIT_MENU ? "Do you really want to quit?" : "Make him an ordinary free colonist?" : i == 1 ? "No" : "Yes");
        break;
    default:
        for (p = menu_from; (uint8_t)menu_line[p][0] != key; p++)
            ;
        put_str(line, 1, menu_line[p] + 1);
    }
    plank(++i, gold_one ? GOLD : BG_HEAD);
    x = menu_left + 5;
    for (p = 1; p < LINE; p++) {                                    /* the words; and after two spaces what is in the second column */
        if (line[p] == ' ' && line[p + 1] == ' ') {
            while (p < LINE && line[p] == ' ')
                p++;
            if (p == LINE)
                break;
            x = x + 5 > (uint8_t)(menu_left + menu_tab) ? x + 5 : menu_left + menu_tab;
        }
        x = wood_put(x, i, line[p], ink);
    }
}

void menu_again(void) __banked { menu_row(menu_pick); }

void open_menu(uint8_t which) __banked
{
    static uint8_t i, first;

    if (which == BUY_MENU && !buy_item(0))
        return;
    if (which == FIND_MENU)
        find_from = 0;
    if (which == MORE_MENU)
        which = FIND_MENU;
    if (which == JOB_MENU)
        menu_page = 0;
    if (which == OTHER_MENU) {
        menu_page = !menu_page;
        which = JOB_MENU;
    }
    menu = which;
    menu_n = 0;
    menu_pick = first_line();
    menu_wide = which == JOB_MENU ? 204 : which == CLEAR_MENU ? 216 : 148;
    menu_tab = which == JOB_MENU ? 100 : 110;
    menu_left = menu_col[which] << 2;
    if (menu_left > (uint8_t)(256 - menu_wide))
        menu_left = 256 - menu_wide;
    if (which == FIND_MENU) {
        menu_keys[menu_n++] = NOTHING;
        for (i = find_from; i < nc; i++)
            if (cnation[i] == PLAYER) {
                if (menu_n == MOST_LINES - 1) {
                    menu_keys[menu_n++] = MORE_TOWNS;
                    find_from = i;
                    break;
                }
                menu_keys[menu_n++] = i;
            }
        if (menu_n == 1)
            menu_keys[menu_n++] = NO_TOWNS;
    } else if (which == DOCK_MENU) {
        menu_n = dock_lines();
        for (i = 0; i < menu_n; i++)
            menu_keys[i] = rec[i];
    } else if (which == MUSIC_MENU) {
        menu_n = 3 + NAMED_TUNES;
    } else if (which == OPTIONS_MENU) {
        menu_n = 7;
    } else if (which == TOWNS_MENU) {
        menu_n = 8;
    } else if (which == STAND_MENU) {
        menu_n = 6;
        menu_pick = stand_menu(spot);
    } else if (which == CUSTOM_MENU) {
        menu_n = 17;
    } else if (which == LOAD_MENU || which == UNLOAD_MENU) {
        load_colony(colony_at(ux[sel], uy[sel]));
        menu_keys[menu_n++] = NOTHING;
        for (i = 0; which == LOAD_MENU ? i < 16 : i < nhold; i++)
            if (which == LOAD_MENU ? stock(i) && hold_room(sel, i) : hold_ship[i] == sel)
                menu_keys[menu_n++] = i;
        if (menu_n == 1) {                                          /* (no room, or nothing there) */
            menu = NO_MENU;
            return;
        }
    } else if (which >= RECRUIT_MENU) {
        menu_n = shop_from[which - RECRUIT_MENU + 1] - shop_from[which - RECRUIT_MENU] + 1;
        for (i = 1; i < menu_n; i++)
            menu_keys[i] = shop_from[which - RECRUIT_MENU] + i - 1;
    } else if (which == CLEAR_MENU || which == QUIT_MENU) {
        menu_n = 3;
        menu_keys[1] = 0;
        menu_keys[2] = 1;
    } else if (which == JOB_MENU)
        job_keys();
    else if (which == BUY_MENU) {
        menu_n = BUY_TEXT + 1 + (gold >= buy_cost);
        menu_pick = menu_n - 1;
        menu_keys[BUY_TEXT] = 0;
        menu_keys[BUY_TEXT + 1] = 1;
    } else if (which == ITEM_MENU) {                                /* all that this town may build, from what it is building on */
        first = i = rec[R_ITEM];
        do {
            menu_keys[menu_n++] = i;
            i = next_item(0);
        } while (i != first && i != menu_keys[0] && menu_n < MOST_LINES && (menu_n < 2 || i != menu_keys[1]));
        rec[R_ITEM] = first;
    } else {
        menu_from = 0;
        for (i = GAME_MENU; i < which; i++)
            while (menu_line[menu_from++])
                ;
        for (i = menu_from; menu_line[i]; i++)
            if (offered((uint8_t)menu_line[i][0]))
                menu_keys[menu_n++] = (uint8_t)menu_line[i][0];
    }
    plank(0, BG_HEAD);
    for (i = 0; i < menu_n; i++)
        menu_row(i);
    plat_fill(menu_left, (menu_n << 3) + 7, menu_wide, 1, FRAME_DARK);
}

/* ---- a line is chosen ---- */
static void menu_to(uint8_t i)
{
    static uint8_t was;

    was = menu_pick;
    if (i == was)
        return;
    menu_pick = i;
    menu_row(was);
    menu_row(i);
}

uint8_t menu_does(uint8_t key, uint8_t row, uint8_t what) __banked
{
    static uint8_t in, i;

    row--;
    in = row < menu_n && row >= first_line() && px >= menu_left && px <= (uint8_t)(menu_left + menu_wide - 1);
    if (what & 1 && in)
        menu_to(row);
    if (key == K_UP)
        menu_to(menu_pick > first_line() ? menu_pick - 1 : menu_n - 1);
    else if (key == K_DOWN)
        menu_to(menu_pick == menu_n - 1 ? first_line() : menu_pick + 1);
    else if (key == K_ESC || what & 2)
        return MENU_CLOSES;
    else if (key == K_ENTER) {
        menu_key = menu_keys[menu_pick];
        return MENU_TAKES;
    } else if (what & 4) {
        if (!in)
            return MENU_LEFT;
        menu_to(row);
        menu_key = menu_keys[row];
        return MENU_TAKES;
    } else if (key && menu < ITEM_MENU)                             /* the key of one of its lines */
        for (i = 0; i < menu_n; i++)
            if (menu_keys[i] == key) {
                menu_pick = i;
                menu_key = key;
                return MENU_TAKES;
            }
    return MENU_STAYS;
}

void customs(uint8_t click) __banked
{
    static const uint8_t *size;

    size = art_size(B_CUSTOM_HOUSE);                                /* (where src/colony.c draws it: chain[]) */
    if (click && (px < 232 || px >= 232 + size[0] || py >= 16 + 104 || py < 16 + 104 - size[1]))
        return;
    if (cnation[open_col] == PLAYER && has_building(B_CUSTOM_HOUSE))
        open_menu(CUSTOM_MENU);
}
