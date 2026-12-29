/* The front end: the keyboard (the Amiga game's keys: docs/PLAYING.md) and the mouse, turned into what the game proper takes: game_key() and more_key().  Nothing here is a rule.
   It runs once a frame, in a code bank of its own (L: bank 40); what it calls in the main code brings that bank back in (press() and the like in game.c).
   A click on a line of a list walks the choice there as the arrows would, without showing it, and does it: no list needs to know about the mouse. */
#pragma codeseg BANK_40
#pragma constseg BANK_40
#pragma bssseg BANK_40
#include "game.h"
#include "combat.h"

enum { ON_MAP, ON_AIM, ON_TOWN, ON_EUROPE, ON_LIST, ON_BACK, ON_CONGRESS, ON_TAX, ON_OVER, ON_FOREIGN, NONE_YET = 255 };

static const char *const bar_text[] = {                             /* two rows of 32; a word is a button (_ is a space inside one) ... */
    "GAME  VIEW  ORDERS REPORTS TRADEEUROPE  WAIT  CENTRE   NEXT_TURN",
    "SET_THE_PLACE            CANCEL                                 ",
    "EXIT BUILD BUY INDOORS SEND_OUT  GOODS SHIP LOAD UNLOAD RETRAIN ",
    "EXIT    RECRUIT  BUY  TRAIN      PAY   SHIP  LOAD  SELL   SAIL  ",
    "OK                                                              ",
    "OK   BACK                                                       ",
    "BACK  SAVE  SCORE  POWERS        INDEPENDENCE                   ",
    "PAY_THE_TAX   HOLD_A_PARTY                                      ",
    "OK                                                              ",
    "EXIT                                                            "
};
#define KEY_SYM(c) ((c) | SYM)
static const uint8_t bar_keys[][10] = {                              /* ... which does what this key does */
    { KEY_SYM('g'), KEY_SYM('v'), KEY_SYM('o'), KEY_SYM('r'), KEY_SYM('t'), 'e', 'w', 'c', 'n', 0 },
    { K_ENTER, K_ESC, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ESC, 'c', 'b', 'j', 'o', 'g', 's', 'l', 'u', 'p' },
    { K_ESC, 'r', 'p', 't', K_ENTER, ' ', 'l', 'u', 's', 0 },
    { K_ENTER, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ENTER, K_ESC, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ESC, 's', 'b', 'g', 't', 0, 0, 0, 0, 0 },
    { K_ENTER, 'p', 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ENTER, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ESC, 0, 0, 0, 0, 0, 0, 0, 0, 0 }
};

/* the menus: each line is its key and its words */
enum { NO_MENU, GAME_MENU, VIEW_MENU, ORDERS_MENU, REPORTS_MENU, TRADE_MENU, ITEM_MENU, BUY_MENU };
#define BUY_TEXT 3                                                  /* BUY_MENU: lines that only tell, before those to choose */
#define SAVE_LOAD   0x91                                            /* (lines without a key of their own) */
#define LIBERTY     0x92
#define CONGRESS_KEY KEY_SYM('3')                                   /* the Amiga's F3, F8 and F10 */
#define POWERS_KEY  KEY_SYM('8')
#define SCORE_KEY   KEY_SYM('0')
static const char *const menu_line[] = {
    "\x91" "Save or load a game", "\x92" "Declare independence", "nEnd the turn        N", 0,
    "mMove pieces         M", "vView the map        V", "cCentre the view     C", "eEurope              E", 0,
    "aActivate            A", "wWait                W", "fFortify             F", "sSentry              S", "bFound a colony      B", "jJoin the colony     B", "pClear or plow       P",
    "rBuild a road        R", "RSail to Europe      R", "qTake up gear        Q", "gGo to a town        G", "GGo to a place shift G", "tTrade route         T", "PPillage       shift P",
    "oThrow overboard     O", "DDisband       shift D", " No orders       space", 0,
    "\xB3" "The Congress     sym 3", "\xB8" "The powers       sym 8", "\xB0" "The score        sym 0", 0,
    "tBegin a route       T", "\x93" "The trade routes", 0
};
#define ROUTES_LINE 0x93
#define MENU_WIDTH 23
#define MOST_LINES 21
static const uint8_t menu_from[] = { 0, 0, 4, 9, 25, 29 };          /* where each begins in menu_line */
static const uint8_t menu_col[] = { 0, 0, 5, 8, 8, 8, 9, 9 };

static uint8_t context, shown_bar = NONE_YET, last_key, menu, menu_n, menu_pick, menu_key[MOST_LINES];
static uint8_t old_x, old_y, buttons, down, up, right, held, moved, fresh, grab, from_spot, from_what, seen_mouse;
static uint8_t line_y;                                              /* the row of characters under the pointer */

static uint8_t where(void)                                          /* in the order of game.c's act() */
{
    if (title && !disk)
        return title == TITLE_MENU ? ON_LIST : ON_BACK;
    if (turn > last_turn || scoring)
        return ON_OVER;
    if (tax_rise)
        return ON_TAX;
    if (choosing | declaring | plea | visit | fight | talk | envoy | barter | rumor | claim | disk)
        return ON_LIST;
    if (in_congress)
        return ON_CONGRESS;
    if (open_col != 255)
        return cnation[open_col] == PLAYER ? ON_TOWN : ON_FOREIGN;
    if (orders)
        return ON_BACK;
    if (aim != 255)
        return ON_AIM;
    return in_europe ? ON_EUROPE : ON_MAP;
}

static uint8_t is_town(uint8_t x, uint8_t y)                        /* one of the player's */
{
    x = colony_at(x, y);
    return x != 255 && cnation[x] == PLAYER;
}

static uint8_t trader(void) { return utype[sel] >= 12 && utype[sel] <= 18; }

/* ---- lists ---- */
static void step(uint16_t keys)                                     /* without showing it */
{
    quiet = 1;
    press(keys);
    quiet = 0;
}

static void choose_row(uint8_t row)
{
    static uint8_t first, n;

    if (orders) {
        n = call_in(9, order_row, row, 11);
        if (n) {
            if (n == 1)
                press(KEY_BUILD);
            return;
        }
    }
    if (gold_top == 255) {                                          /* there is nothing to choose */
        press(KEY_BUILD);
        return;
    }
    first = gold_top;
    for (n = 0; n < 70; n++) {
        if (row >= gold_top && row <= gold_end) {
            press(KEY_BUILD);
            return;
        }
        step(DIR_S);
        if (gold_top == first)
            return;                                                 /* (all the way round: no such line) */
    }
}

/* ---- the menus ---- */
static uint8_t offered(uint8_t key)
{
    static uint8_t t;

    if (menu == GAME_MENU)
        return key != LIBERTY || !rebellion;
    if (menu != ORDERS_MENU)
        return key != POWERS_KEY || !rebellion;
    if (sel == 255)
        return key == 'a' || key == 'w';
    t = utype[sel];
    switch (key) {
    case 'a': return 0;
    case 'f': return !is_ship(t) && !uboard[sel];
    case 'b': return can_found(sel);
    case 'j': return can_join(sel);
    case 'p': case 'r': return t == PIONEER && !uboard[sel] && !is_town(ux[sel], uy[sel]);
    case 'R': return is_ship(t) && !rebellion;
    case 'q': return t <= 5 && !uboard[sel] && is_town(ux[sel], uy[sel]);
    case 'g': case 'G': return !uboard[sel];
    case 't': return trader();
    case 'P': return t <= 11 && !uboard[sel];
    case 'o':
        for (t = 0; t < nhold && hold_ship[t] != sel; t++)
            ;
        return t < nhold;
    }
    return 1;
}

static void menu_row(uint8_t i)
{
    static char line[MENU_WIDTH];
    static uint8_t p;

    blank(line, MENU_WIDTH);
    if (menu == ITEM_MENU || (menu == BUY_MENU && !i))
        p = put_str(line, 1, item_name(menu == ITEM_MENU ? menu_key[i] : rec[R_ITEM]));
    else if (menu == BUY_MENU) {
        p = put_str(line, 1, i == 1 ? "Cost to finish " : i == 2 ? "Treasury " : i == 3 ? "Never mind" : "Complete it");
        if (i == 1)
            put_num(line, p, buy_cost);
        if (i == 2)
            put_num(line, p, gold > 60000 ? 60000 : (uint16_t)gold);
    }
    else {
        for (p = menu_from[menu]; (uint8_t)menu_line[p][0] != menu_key[i]; p++)
            ;
        put_str(line, 1, menu_line[p] + 1);
    }
    show_on(menu_col[menu], i, line, MENU_WIDTH, BLACK, i == menu_pick ? GOLD : BG_HEAD);
}

static void open_menu(uint8_t which)
{
    static uint8_t i, first;

    if (which == BUY_MENU && !call_in(5, buy_item, 0, 11))
        return;
    menu = which;
    menu_n = menu_pick = 0;
    if (which == BUY_MENU) {
        menu_n = BUY_TEXT + 1 + (gold >= buy_cost);
        menu_pick = menu_n - 1;
    } else if (which == ITEM_MENU) {                                       /* all that this town may build, from what it is building on */
        first = i = rec[R_ITEM];
        do {
            menu_key[menu_n++] = i;
            i = call_in(0, next_item, 0, 11);
        } while (i != first && i != menu_key[0] && menu_n < MOST_LINES && (menu_n < 2 || i != menu_key[1]));
        rec[R_ITEM] = first;
    } else
        for (i = menu_from[which]; menu_line[i]; i++)
            if (offered((uint8_t)menu_line[i][0]))
                menu_key[menu_n++] = (uint8_t)menu_line[i][0];
    for (i = 0; i < menu_n; i++)
        menu_row(i);
    plat_fill(menu_col[which] * 8, menu_n * 8, MENU_WIDTH * 8, 1, BLACK);
}

/* ---- the map ---- */
static void look_round(void)                                        /* let go of the unit: the cursor is where it is */
{
    viewing = 1;
    if (sel != 255)
        press(KEY_OPEN);
}

static void order(uint8_t what)
{
    if (call_in(9, order_now, what, 11))
        press(KEY_BUILD);
}

static void wake_here(void)                                         /* the next of our units under the cursor, awake */
{
    static uint8_t i, n;

    i = sel;
    sel = 255;
    if (i == 255) {
        press(KEY_UNLOAD);
        if (sel != 255)
            return;
        i = nu - 1;
    }
    for (n = 0; n < nu; n++) {
        if (++i >= nu)
            i = 0;
        if (unation[i] == PLAYER && ux[i] == curx && uy[i] == cury) {
            if (uflag[i] & (PASSED | PLOWING | ROADWORK))
                uflag[i] &= ~(PASSED | PLOWING | ROADWORK);
            sel = i;
            break;
        }
    }
    redraw();
}

static void next_turn(void)
{
    viewing = 0;
    press(KEY_ENDTURN);
}

static void go_on(void)                                             /* Space, with nobody selected: back to who waits, or the turn is done */
{
    viewing = 0;
    if (call_in(0, wait_next, 0, 11) != 255)
        redraw();
    else
        next_turn();
}

static void in_the_congress(uint16_t keys)                          /* what is found there, without going by way of it */
{
    in_congress = 1;
    press(keys);
    if (in_congress) {                                              /* (not yet: the Congress says how many are for it) */
        in_congress = 0;
        press(KEY_LOAD);
    }
}

static uint16_t direction(uint8_t key)                              /* the arrows, or the digits as the Amiga's number pad */
{
    switch (key) {
    case K_UP: case '8': return DIR_N;
    case '9': return DIR_NE;
    case K_RIGHT: case '6': return DIR_E;
    case '3': return DIR_SE;
    case K_DOWN: case '2': return DIR_S;
    case '1': return DIR_SW;
    case K_LEFT: case '4': return DIR_W;
    case '7': return DIR_NW;
    }
    return 0;
}

static void map_key(uint8_t key)
{
    static uint16_t way;

    way = direction(key);
    if (way) {
        if (sel == 255)
            viewing = 1;
        press(way);
        return;
    }
    switch (key) {
    case KEY_SYM('g'): case K_ESC: open_menu(GAME_MENU); return;
    case KEY_SYM('v'): open_menu(VIEW_MENU); return;
    case KEY_SYM('o'): open_menu(ORDERS_MENU); return;
    case KEY_SYM('r'): open_menu(REPORTS_MENU); return;
    case KEY_SYM('t'): open_menu(TRADE_MENU); return;
    case CONGRESS_KEY: press(KEY_LOAD); return;
    case POWERS_KEY:
        if (!rebellion)
            in_the_congress(KEY_GOOD);
        return;
    case SCORE_KEY: in_the_congress(KEY_BUILD); return;
    case SAVE_LOAD: in_the_congress(KEY_SHIPS); return;
    case LIBERTY: in_the_congress(KEY_ENDTURN); return;
    case ROUTES_LINE:
        look_round();
        press_more(KEY_OUT);
        return;
    case 'O': press_more(KEY_OUT); return;
    case 'w': press(KEY_SELECT); return;
    case 'n': next_turn(); return;
    case 'e': press(KEY_SHIPS); return;
    case 'v': look_round(); return;
    case 'm':
        if (sel == 255)
            press(KEY_SELECT);
        return;
    case 'c':
        call_in(0, look_at, sel, 11);
        redraw();
        return;
    case 'f': press(KEY_UNLOAD); return;
    case 'a':
        if (sel == 255)
            wake_here();
        return;
    case ' ':
        if (sel == 255)
            go_on();
        else
            press(KEY_IDLE);
        return;
    case K_ENTER:
        if (sel != 255)
            return;
        if (is_town(curx, cury))
            press(KEY_OPEN);
        else
            go_on();
        return;
    }
    if (sel == 255)
        return;
    switch (key) {
    case 'j':
    case 'b':
        if (can_join(sel) || (utype[sel] != PIONEER && can_found(sel)))
            press(KEY_BUILD);
        else
            order(DO_FOUND);
        return;
    case 'r':
        if (utype[sel] == PIONEER ? !is_town(ux[sel], uy[sel]) : can_sail(sel))
            press(KEY_BUILD);
        else
            order(DO_EUROPE);
        return;
    case 'R':
        if (can_sail(sel))
            press(KEY_BUILD);
        else
            order(DO_EUROPE);
        return;
    case 'p':
        if (utype[sel] == PIONEER && !is_town(ux[sel], uy[sel]))
            press(KEY_GOOD);
        return;
    case 'q':
        if (utype[sel] <= 5 && is_town(ux[sel], uy[sel]))
            press(KEY_GOOD);
        return;
    case 'g':
        if (trader())
            press(KEY_GOOD);
        else
            order(DO_TOWN);
        return;
    case 'G': order(DO_PLACE); return;
    case 's': order(DO_SENTRY); return;
    case 't': order(DO_ROUTE); return;
    case 'P': order(DO_PILLAGE); return;
    case 'o': order(DO_DUMP); return;
    case 'D': order(DO_DISBAND); return;
    }
}

/* ---- a town ---- */
static void send_to(uint8_t job)                                    /* the chosen colonist to a workshop: as J, but straight there */
{
    static uint8_t n;

    if (rec[R_FOLK + 2 * csel] == job || !call_in(0, can_do, job, 11))
        return;
    for (n = 0; n < 12 && rec[R_FOLK + 2 * csel] != job; n++)
        step(KEY_ENDTURN);
    redraw_town();
}

static void town_key_of(uint8_t key)
{
    static uint8_t n;

    n = rec[R_POP] - 1;
    switch (key) {
    case K_ENTER: case K_ESC: press(KEY_OPEN); return;
    case ' ': press(KEY_SELECT); return;
    case K_RIGHT: press(KEY_SELECT); return;
    case K_LEFT:
        csel = csel ? csel - 1 : n;
        redraw_town();
        return;
    case K_DOWN: case 'g': press(KEY_GOOD); return;
    case K_UP:
        cur_good = (cur_good - 1) & 15;
        redraw_town();
        return;
    case 'j': press(KEY_ENDTURN); return;
    case 'n': press(KEY_BUILD); return;
    case 'c': open_menu(ITEM_MENU); return;
    case 'b': open_menu(BUY_MENU); return;
    case 's': press(KEY_SHIPS); return;
    case 'l': press(KEY_LOAD); return;
    case 'u': press(KEY_UNLOAD); return;
    case 'o': press_more(KEY_OUT); return;
    case 'p': press_more(KEY_TRADE); return;
    }
    if (direction(key))
        press(direction(key));
}

static uint8_t field_of(uint8_t i)                                  /* the square colonist i works, or 255 */
{
    static uint8_t d;

    for (d = 0; d < 8; d++)
        if (rec[R_FIELD + d] == i)
            return d;
    return 255;
}

/* a press chooses who or what is there; let go of over something else, it goes there */
static void town_down(void)
{
    from_what = call_in(5, town_spot, 0, 11);
    from_spot = spot;
    fresh = 0;
    if (from_what == A_PERSON && spot != csel) {
        fresh = 1;                                                  /* (chosen only now: the first click does no more) */
        csel = spot;
        redraw_town();
    } else if (from_what == A_GOOD && spot != cur_good) {
        cur_good = spot;
        redraw_town();
    }
}

static void town_up(void)
{
    static uint8_t what, d;

    what = call_in(5, town_spot, 0, 11);
    if (what == from_what && spot == from_spot) {                   /* a click */
        if (what == A_FIELD)
            press(1 << spot);
        else if (what == A_SHOP)
            send_to(spot);
        else if (what == THE_ITEM)
            open_menu(ITEM_MENU);
        else if (what == THE_SHIP)
            press(KEY_SHIPS);
        else if (what == A_PERSON && !fresh) {                      /* he is chosen already: the next thing that grows there */
            d = field_of(spot);
            if (d != 255)
                press(1 << d);
        }
    } else if (from_what == A_PERSON) {
        if (what == A_FIELD)
            press(1 << spot);
        else if (what == A_SHOP)
            send_to(spot);
        else if (what == A_PERSON && field_of(spot) == 255)         /* (to where somebody works indoors) */
            send_to(rec[R_FOLK + 2 * spot]);
        else if (what == THE_TOWN)
            press_more(KEY_OUT);
    } else if (from_what == A_GOOD && what == THE_SHIP)
        press(KEY_LOAD);
    else if (from_what == THE_SHIP && what == A_GOOD)
        press(KEY_UNLOAD);
}

/* ---- Europe ---- */
static void go_entry(uint8_t n)
{
    entry = n ? n - 1 : SHOP_LINES - 1;
    press(DIR_S);
}

static void europe_key_of(uint8_t key)
{
    switch (key) {
    case K_ESC: case 'e': press(KEY_OPEN); return;
    case K_UP: press(DIR_N); return;
    case K_DOWN: press(DIR_S); return;
    case K_LEFT: press(DIR_W); return;
    case K_RIGHT: press(DIR_E); return;
    case K_ENTER: case 'b': press(KEY_BUILD); return;
    case ' ': press(KEY_SELECT); return;
    case 'l': press(KEY_LOAD); return;
    case 'u': press(KEY_UNLOAD); return;
    case 's': press(KEY_ENDTURN); return;
    case 'r': go_entry(0); return;
    case 'p': go_entry(3); return;
    case 't': go_entry(3 + BUY_LINES); return;
    }
}

static uint8_t europe_spot(void)
{
    if (py >= BAR + 145) {
        spot = (py >= BAR + 168 ? 8 : 0) + (px >> 5);
        return A_GOOD;
    }
    return px >= 136 && py >= BAR + 118 ? THE_SHIP : NO_SPOT;
}

static void europe_down(void)
{
    static uint8_t n;

    from_what = europe_spot();
    from_spot = spot;
    if (from_what == A_GOOD && spot != cur_good) {
        cur_good = spot - 1;
        press(DIR_E);
    } else if (line_y >= 2 && line_y < 2 + LIST_ROWS) {
        n = shop_top + line_y - 2;
        if (n == entry)                                             /* the one that is chosen: pay */
            press(KEY_BUILD);
        else
            go_entry(n);
    }
}

static void europe_up(void)
{
    static uint8_t what;

    what = europe_spot();
    if (from_what == A_GOOD && what == THE_SHIP)
        press(KEY_LOAD);
    else if (from_what == THE_SHIP && what == A_GOOD)
        press(KEY_UNLOAD);
    else if (from_what == THE_SHIP && what == THE_SHIP)
        press(KEY_SELECT);
}

/* ---- any key ---- */
static void ui_key(uint8_t key)
{
    if (key >= 'A' && key <= 'Z' && context != ON_MAP)
        key += 32;
    switch (context) {
    case ON_MAP: map_key(key); return;
    case ON_TOWN: town_key_of(key); return;
    case ON_EUROPE: europe_key_of(key); return;
    case ON_FOREIGN:
        if (key == K_ESC || key == K_ENTER)
            press(KEY_OPEN);
        return;
    case ON_CONGRESS:
        if (key == K_ESC || key == K_ENTER)
            press(KEY_OPEN);
        else if (key == 's')
            press(KEY_SHIPS);
        else if (key == 'b')
            press(KEY_BUILD);
        else if (key == 'g')
            press(KEY_GOOD);
        else if (key == 't')
            press(KEY_ENDTURN);
        return;
    case ON_TAX:
        if (key == K_ENTER)
            press(KEY_OPEN);
        else if (key == 'p')
            press(KEY_BUILD);
        return;
    }
    if (key == K_ENTER)
        press(KEY_BUILD);
    else if (key == K_ESC) {
        if (context == ON_BACK || context == ON_AIM)
            press(KEY_OPEN);
    } else if (context == ON_AIM) {
        if (direction(key))
            press(direction(key));
    } else if (key == K_UP)
        press(DIR_N);
    else if (key == K_DOWN)
        press(DIR_S);
}

/* ---- the open menu ---- */
static void close_menu(void)
{
    menu = NO_MENU;
    if (context == ON_TOWN)
        redraw_town();
    else
        redraw();
}

static void take_line(void)
{
    static uint8_t key;

    if (menu == BUY_MENU) {
        if (menu_pick > BUY_TEXT)
            call_in(5, buy_item, 1, 11);
        close_menu();
        return;
    }
    key = menu_key[menu_pick];
    if (menu == ITEM_MENU) {
        for (; menu_pick; menu_pick--)
            step(KEY_BUILD);
        close_menu();
        return;
    }
    close_menu();
    map_key(key);
}

static void menu_to(uint8_t i)
{
    static uint8_t was;

    if (menu == BUY_MENU && i < BUY_TEXT)
        i = i ? menu_n - 1 : BUY_TEXT;
    was = menu_pick;
    if (i == was)
        return;
    menu_pick = i;
    menu_row(was);
    menu_row(i);
}

static uint8_t bar_key(void)                                        /* the key of the word under the pointer, or 0 */
{
    static uint8_t at, i, n;
    static const char *p;

    p = bar_text[context];
    at = (py >> 3) * 32 + (px >> 3);
    if (p[at] == ' ')
        return 0;
    n = 0;
    for (i = 1; i <= at; i++)                                       /* (a row ends a word too) */
        if (p[i] != ' ' && (p[i - 1] == ' ' || !(i & 31)))
            n++;
    return bar_keys[context][n];
}

static void menu_frame(uint8_t key)
{
    static uint8_t in, i;

    in = line_y < menu_n && !(menu == BUY_MENU && line_y < BUY_TEXT) && px >= menu_col[menu] * 8 && px < (menu_col[menu] + MENU_WIDTH) * 8;
    if (moved && in)
        menu_to(line_y);
    if (key == K_UP)
        menu_to(menu_pick ? menu_pick - 1 : menu_n - 1);
    else if (key == K_DOWN)
        menu_to(menu_pick == menu_n - 1 ? 0 : menu_pick + 1);
    else if (key == K_ESC || right)
        close_menu();
    else if (key == K_ENTER)
        take_line();
    else if (down) {
        if (in) {
            menu_to(line_y);
            take_line();
        } else {
            key = py < BAR ? bar_key() : 0;
            close_menu();
            if (key && context == ON_MAP)
                map_key(key);                                       /* (another menu) */
        }
        grab = NONE_YET;
    } else if (key && menu < ITEM_MENU)                            /* the key of one of its lines */
        for (i = 0; i < menu_n; i++)
            if (menu_key[i] == key) {
                menu_pick = i;
                take_line();
                return;
            }
}

/* ---- the mouse on the map ---- */
#define HOLD 25                                                     /* frames: half a second and it is "go there" */

static uint8_t map_square(uint8_t *x, uint8_t *y)
{
    if (py < BAR || line_y >= 2 * VIEW_H)
        return 0;
    *x = vx + (px >> 4);
    *y = vy + ((py - BAR) >> 4);
    return 1;
}

static void cursor_to(uint8_t x, uint8_t y)
{
    sel = 255;
    curx = x < 1 ? 1 : x > MAP_W - 2 ? MAP_W - 2 : x;
    cury = y < 1 ? 1 : y > MAP_H - 2 ? MAP_H - 2 : y;
}

static uint8_t ours_at(uint8_t x, uint8_t y)
{
    static uint8_t i;

    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && ux[i] == x && uy[i] == y)
            return 1;
    return 0;
}

static void map_click(void)
{
    static uint8_t x, y, d, e;

    if (!map_square(&x, &y)) {
        if (line_y >= 2 * VIEW_H && sel == 255)                     /* the lines below the map: on with the turn */
            go_on();
        return;
    }
    if (sel != 255 && umoves[sel])
        for (d = 0; d < 8; d++)
            if ((uint8_t)(ux[sel] + DX[d]) == x && (uint8_t)(uy[sel] + DY[d]) == y) {      /* next to him: a step */
                press(1 << d);
                return;
            }
    if (is_town(x, y)) {
        cursor_to(x, y);
        press(KEY_OPEN);
    } else if (ours_at(x, y)) {
        d = sel;
        if (d != 255 && !(ux[d] == x && uy[d] == y))                /* (else: the next of those who stand there) */
            sel = 255;
        curx = x;                                                   /* (a ship may be where the cursor does not go) */
        cury = y;
        wake_here();
    } else {
        if (sel == 255) {
            viewing = 1;
            cursor_to(x, y);
        }
        d = curx;
        e = cury;
        curx = x;
        cury = y;
        call_in(0, look_at, 255, 11);
        curx = d;
        cury = e;
        redraw();
    }
}

static void map_hold(void)                                          /* the button is held: the selected unit goes there */
{
    static uint8_t x, y;

    if (sel == 255 || uboard[sel] || !map_square(&x, &y))
        return;
    aim = sel;
    cursor_to(x, y);
    press(KEY_BUILD);
}

static void map_mouse(void)
{
    static uint8_t x, y;

    if (right) {                                                    /* what is there? */
        if (map_square(&x, &y)) {
            viewing = 1;
            cursor_to(x, y);
            redraw();
        }
    } else if (grab == ON_MAP && held == HOLD) {
        grab = NONE_YET;
        map_hold();
    } else if (up)
        map_click();
}

static void aim_mouse(void)
{
    static uint8_t x, y;

    if (right)
        press(KEY_OPEN);
    else if (down && map_square(&x, &y)) {
        cursor_to(x, y);
        press(KEY_BUILD);
    }
}

/* ---- once a frame ---- */
static void read_mouse(void)
{
    static uint8_t dx, dy, was;

    plat_mouse();
    dx = mouse_x - old_x;
    dy = old_y - mouse_y;
    old_x = mouse_x;
    old_y = mouse_y;
    was = buttons;
    buttons = mouse_b;
    if (seen_mouse != 2) {                                          /* (the first look only says where the counters are) */
        if (!seen_mouse) {
            seen_mouse = 1;
            return;
        }
        if (dx | dy)
            seen_mouse = 2;                                         /* there is one: the arrow is shown from now on */
    }
    moved = 0;
    if (dx | dy) {
        moved = 1;
        if (dx < 128)
            px = px + dx < 256 ? px + dx : 255;
        else
            px = px > (uint8_t)-dx ? px + dx : 0;
        if (dy < 128)
            py = py + dy < BAR + 192 ? py + dy : BAR + 191;
        else
            py = py > (uint8_t)-dy ? py + dy : 0;
        plat_pointer(px, py, 1);
    }
    down = buttons & ~was & LEFT_BUTTON;
    up = was & ~buttons & LEFT_BUTTON;
    right = buttons & ~was & RIGHT_BUTTON;
    if (down)
        held = 0;
    else if (buttons & LEFT_BUTTON && held < 255)
        held++;
}

static void set_bar(void)
{
    static char text[64];
    static uint8_t i;

    context = where();
    if (context == shown_bar)
        return;
    shown_bar = context;
    for (i = 0; i < 64; i++)
        text[i] = bar_text[context][i] == '_' ? ' ' : bar_text[context][i];
    plat_bar(text);
}

void ui_frame(void)
{
    static uint8_t key;

    set_bar();
    key = plat_key();
    if (key == last_key)                                            /* act once when a key goes down */
        key = 0;
    else
        last_key = key;
    read_mouse();
    line_y = (uint8_t)(py - BAR) >> 3;
    if (py < BAR)
        line_y = 255;
    if (sel != 255)
        viewing = 0;
    if (menu) {
        menu_frame(key);
        return;
    }
    if (key) {
        ui_key(key);
        return;
    }
    if (!(down | up | right | (buttons & LEFT_BUTTON)))
        return;
    if (down) {
        grab = context;
        if (py < BAR) {
            grab = NONE_YET;
            key = bar_key();
            if (key)
                ui_key(key);
            return;
        }
    } else if (up && grab != context) {                             /* it went down on another screen */
        up = 0;
        if (!right)
            return;
    }
    switch (context) {
    case ON_MAP: map_mouse(); return;
    case ON_AIM: aim_mouse(); return;
    case ON_TOWN:
        if (right)
            press(KEY_OPEN);
        else if (down)
            town_down();
        else if (up)
            town_up();
        return;
    case ON_EUROPE:
        if (right)
            press(KEY_OPEN);
        else if (down)
            europe_down();
        else if (up)
            europe_up();
        return;
    case ON_TAX:
        if (down && line_y >= 22)
            press(line_y == 22 ? KEY_OPEN : KEY_BUILD);
        return;
    case ON_CONGRESS: case ON_FOREIGN:
        if (right)
            press(KEY_OPEN);
        return;
    }
    if (right) {
        if (context == ON_BACK)
            press(KEY_OPEN);
    } else if (down)
        choose_row(line_y);
}
