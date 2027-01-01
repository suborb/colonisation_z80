/* The front end: the keyboard (the Amiga game's keys: docs/PLAYING.md) and the mouse, turned into what the game proper takes: game_key() and more_key().  Nothing here is a rule.
   It runs once a frame, in a code bank of its own (L: bank 40): it gives the game its commands by press() and the like in game.c.
   A click on a line of a list walks the choice there as the arrows would, without showing it, and does it: no list needs to know about the mouse. */
#pragma codeseg BANK_40
#pragma constseg BANK_40
#pragma bssseg BANK_40
#include "game.h"
#include "zoom.h"
#include "combat.h"
#include "menu.h"

enum { ON_MAP, ON_AIM, ON_TOWN, ON_EUROPE, ON_LIST, ON_BACK, ON_CONGRESS, ON_TAX, ON_OVER, ON_FOREIGN, ON_ZOOM, ON_BARE, ON_PAGE, NONE_YET = 255 };

static const char *const bar_text[] = {                             /* the bar: a line of 64 small letters.  Its buttons, a | between them ... */
    "Game|View|Orders|Reports|Trade|Pedia|Europe|Wait|Next turn",
    "Set the place|Cancel",
    "Exit|Build|Buy|Jobs",
    "Exit|Sail",
    "OK",
    "OK|Back",
    "Back|Save|Score|Powers|Independence",
    "Pay the tax|Hold a party",
    "OK",
    "Exit",
    "Closer|Farther|Back",
    "Back",
    "Next|Previous|Back"
};
#define KEY_SYM(c) ((c) | SYM)
static const uint8_t bar_keys[][10] = {                              /* ... which do what these keys do */
    { KEY_SYM('g'), KEY_SYM('v'), KEY_SYM('o'), KEY_SYM('r'), KEY_SYM('t'), KEY_SYM('p'), 'e', 'w', 'n', 0 },
    { K_ENTER, K_ESC, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ESC, 'c', 'b', 'j', 0, 0, 0, 0, 0, 0 },
    { K_ESC, 's', 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ENTER, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ENTER, K_ESC, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ESC, 's', 'b', 'g', 't', 0, 0, 0, 0, 0 },
    { K_ENTER, 'p', 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ENTER, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_ESC, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 'z', 'x', K_ESC, 0, 0, 0, 0, 0, 0, 0 },
    { K_ESC, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { K_RIGHT, K_LEFT, K_ESC, 0, 0, 0, 0, 0, 0, 0 }
};

/* the menus are in menu.c: these are the keys of their lines that have none on the keyboard */
#define MISSIONARY 3                                                /* a unit type */
#define SAVE_LOAD   0x91                                            /* (lines without a key of their own) */
#define LIBERTY     0x92
#define MUSIC_LINE  0x95
#define RETIRE_LINE 0x96
#define OPTIONS_LINE 0x97
#define TOWNS_LINE  0x98
#define CONGRESS_KEY KEY_SYM('3')                                   /* the Amiga's F3, F8 and F10 */
#define POWERS_KEY  KEY_SYM('8')
#define SCORE_KEY   KEY_SYM('0')
#define REPORT_LINE(n) (0xA0 + (n))                                 /* LEAF_...: a report without a key, or a list of the Colonizopedia */
#define PEDIA_LINE  REPORT_LINE(LEAF_PEDIA)
#define ROUTES_LINE 0x93
#define FIND_LINE   0x94

static uint8_t context, shown_bar = NONE_YET;
static uint8_t old_x, old_y, buttons, down, up, right, held, moved, fresh, grab, from_spot, from_what, seen_mouse;
static uint8_t won, cut_up, peek, mid_x, mid_y, zoom_x, zoom_y;     /* a woodcut is up; the map is zoomed out (zoom.h), or BARE; the middle of it, and its corner */
#define BARE (ZOOMS + 1)
static uint8_t blinks;                                              /* frames: how long the selected unit has been seen, and then not */
#define SEEN_FOR 26
#define GONE_FOR 10
static uint8_t line_y;                                              /* the row of characters under the pointer */

static uint8_t where(void)                                          /* in the order of game.c's act() */
{
    if (cut_up)
        return ON_OVER;
    if (naming)
        return ON_OVER;
    if (hint)
        return ON_BACK;
    if (peek)
        return peek == BARE ? ON_BARE : ON_ZOOM;
    if (leaf)
        return leaf_chooses() ? ON_BACK : ON_PAGE;
    if (title && !disk)
        return title == TITLE_MENU ? ON_LIST : ON_BACK;
    if (ended() || scoring)
        return ON_OVER;
    if (tax_rise)
        return ON_TAX;
    if (choosing | declaring | sailing | plea | visit | fight | talk | envoy | barter | rumor | claim | disk)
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

static void show_again(void);

static uint8_t part(uint8_t off, uint8_t n)                         /* with Shift only some of it is loaded or unloaded: how much? */
{
    if (!plat_shift())
        return 0;
    n = ask_amount(off, n);
    if (n)
        naming = N_AMOUNT;
    else
        show_again();
    return 1;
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
        n = order_row(row);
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

/* ---- the map ---- */
static void cursor_to(uint8_t x, uint8_t y)
{
    sel = 255;
    curx = x < 1 ? 1 : x > MAP_W - 2 ? MAP_W - 2 : x;
    cury = y < 1 ? 1 : y > MAP_H - 2 ? MAP_H - 2 : y;
}

static void look_round(void)                                        /* let go of the unit: the cursor is where it is */
{
    viewing = 1;
    if (sel != 255)
        press(KEY_OPEN);
}

static void order(uint8_t what)
{
    if (order_now(what))
        press(KEY_BUILD);
}

static void found_here(void)
{
    if (founds_at_once())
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
    if (wait_next(0) != 255)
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

/* ---- the map from farther away ---- */
static uint8_t corner(uint8_t mid, uint8_t n, uint8_t all)          /* where n squares begin round the middle, of `all` */
{
    mid = mid > n >> 1 ? mid - (n >> 1) : 0;
    return mid + n > all ? all - n : mid;
}

static void zoom_to(uint8_t level)
{
    if (!level) {                                                   /* the view, there */
        peek = 0;
        center_on(mid_x, mid_y);
        redraw();
        return;
    }
    if (level > ZOOMS)
        return;
    peek = level;
    zoom_x = corner(mid_x, zoom_w[level], MAP_W);
    zoom_y = corner(mid_y, zoom_h[level], MAP_H);
    draw_zoom(level, zoom_x, zoom_y);
}

static const uint8_t report_key[8] = { LEAF_RELIGION, 0, LEAF_LABOR, LEAF_TRADE, LEAF_COLONY, LEAF_NAVY, 0, LEAF_INDIAN };       /* the Amiga's F2 to F9 */

static void map_key(uint8_t key)
{
    static uint16_t way;
    static uint8_t what;

    way = direction(key);
    if (way) {
        if (sel == 255)
            viewing = 1;
        press(way);
        return;
    }
    what = key >= REPORT_LINE(LEAF_TERRAIN) && key <= PEDIA_LINE + 6 ? key - REPORT_LINE(0) : 0;
    if (key >= KEY_SYM('2') && key <= KEY_SYM('9'))
        what = report_key[key - KEY_SYM('2')];
    if (what) {
        open_leaf(what);
        return;
    }
    switch (key) {
    case KEY_SYM('g'): case K_ESC: open_menu(GAME_MENU); return;
    case KEY_SYM('v'): open_menu(VIEW_MENU); return;
    case KEY_SYM('o'): open_menu(ORDERS_MENU); return;
    case KEY_SYM('r'): open_menu(REPORTS_MENU); return;
    case KEY_SYM('t'): open_menu(TRADE_MENU); return;
    case KEY_SYM('p'): open_menu(PEDIA_MENU); return;
    case CONGRESS_KEY: press(KEY_LOAD); return;
    case POWERS_KEY:
        if (!rebellion)
            in_the_congress(KEY_GOOD);
        return;
    case SCORE_KEY: in_the_congress(KEY_BUILD); return;
    case SAVE_LOAD: in_the_congress(KEY_SHIPS); return;
    case MUSIC_LINE: open_menu(MUSIC_MENU); return;
    case OPTIONS_LINE: open_menu(OPTIONS_MENU); return;
    case TOWNS_LINE: open_menu(TOWNS_MENU); return;
    case RETIRE_LINE: open_menu(QUIT_MENU); return;
    case LIBERTY: in_the_congress(KEY_ENDTURN); return;
    case ROUTES_LINE:
        look_round();
        press_more(KEY_OUT);
        return;
    case FIND_LINE:
        open_menu(FIND_MENU);
        return;
    case 'x':
        mid_x = vx + VIEW_W / 2;
        mid_y = vy + VIEW_H / 2;
        zoom_to(1);
        return;
    case 'h':
        peek = BARE;
        draw_bare();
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
        look_at(sel);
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
        if (can_join(sel) || good_site(0))
            found_here();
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
    case 'l': case 'u':
        if (trader() && !uboard[sel] && is_town(ux[sel], uy[sel]))
            open_menu(key == 'l' ? LOAD_MENU : UNLOAD_MENU);
        return;
    case 'D': order(DO_DISBAND); return;
    }
}

/* ---- a town ---- */
static void send_to(uint8_t job)                                    /* the chosen colonist to a workshop: as J, but straight there */
{
    static uint8_t n;

    if (rec[R_FOLK + 2 * csel] == job || !can_do(job))
        return;
    for (n = 0; n < 12 && rec[R_FOLK + 2 * csel] != job; n++)
        step(KEY_ENDTURN);
    redraw_town();
}

static void rename_town(void)
{
    sure = 0;
    naming = N_TOWN;
    name_col = open_col;
}

static void town_key_of(uint8_t key)
{
    static uint8_t n;

    n = rec[R_POP] - 1;
    if (key != 'j')
        outsider = 255;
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
    case 'j': open_menu(JOB_MENU); return;
    case 'i': press(KEY_ENDTURN); return;
    case 'n': press(KEY_BUILD); return;
    case 'c': open_menu(ITEM_MENU); return;
    case 'h': customs(0); return;
    case 'b': open_menu(BUY_MENU); return;
    case 's': press(KEY_SHIPS); return;
    case 'l': press(KEY_LOAD); return;
    case 'u': press(KEY_UNLOAD); return;
    case 'o': send_out(0); return;
    case 'p': press_more(KEY_TRADE); return;
    case 'r': rename_town(); return;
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

static void take_job(uint8_t job)                                   /* a line of the jobs menu, for the chosen colonist, or the one outside */
{
    static uint8_t d, n;

    if (job >= JOB_OUTSIDE) {
        go_out_as(job - JOB_OUTSIDE);
        return;
    }
    if (outsider < A_GOODS_LINE) {
        if (!go_inside(outsider))
            return;
        csel = rec[R_POP] - 1;
        outsider = 255;
    }
    if (job > JOB_FISHERMAN) {
        send_to(job);
        return;
    }
    d = field_of(csel);
    if (d == 255 || !job_yield(csel, job, JOB_HERE)) {              /* to the best square for it */
        if (!job_yield(csel, job, JOB_BEST))
            return;
        d = job_yield(csel, job, JOB_WHERE);
        if (rec[R_FIELD + d] != csel)
            press(1 << d);
        if (claim)
            return;
    }
    for (n = 0; n < 9 && rec[R_FOLK + 2 * csel] != job; n++)
        step(1 << d);
}

/* a press chooses who or what is there; let go of over something else, it goes there */
static void town_down(void)
{
    from_what = town_spot(0);
    from_spot = spot;
    fresh = 0;
    switch (from_what) {
    case A_PERSON:
        if (spot == csel && outsider == 255)
            return;
        fresh = 1;                                                  /* (chosen only now: the first click does no more) */
        csel = spot;
        outsider = 255;
        break;
    case AN_OUTSIDER:
        if (spot == outsider)
            return;
        fresh = 1;
        outsider = spot;
        break;
    case A_GOOD:                                                    /* (and the header tells what becomes of it) */
        if (spot == cur_good && outsider == A_GOODS_LINE)
            return;
        cur_good = spot;
        outsider = A_GOODS_LINE;
        break;
    case THE_SHIP:
        if (spot == cur_ship)
            return;
        fresh = 1;
        cur_ship = spot;
        break;
    default:
        if (!line_y && px < 112)                                    /* the town's name */
            rename_town();
        return;
    }
    redraw_town();
}

static void load_there(uint8_t what)                                /* the chosen good, let go of over a ship or its holds */
{
    if (what == THE_SHIP)
        cur_ship = spot;
    if (!part(0, 0))
        press(KEY_LOAD);
}

/* somebody from outside, let go of over `what` */
static void bring_in(uint8_t what)
{
    static uint8_t there;

    there = spot;
    if (what == A_GOOD)
        hand_back(from_spot);
    else if (what == THE_SHIP || what == A_HOLD)
        board_next(from_spot, 1);
    else if (what == THE_GATE)
        board_next(from_spot, 0);
    else if (what == A_SHOP && there == JOB_PREACHER && utype[from_spot] != MISSIONARY)
        bless(from_spot);
    else if (what == A_FIELD || what == A_SHOP || what == A_PERSON || what == THE_LINE || what == THE_TOWN) {
        if (go_inside(from_spot)) {
            csel = rec[R_POP] - 1;
            outsider = 255;
            redraw_town();
            if (what == A_FIELD && rec[R_FIELD + there] == 255)     /* (unless he has gone there by himself) */
                press(1 << there);
            else if (what == A_SHOP)
                send_to(there);
            return;
        }
    }
    redraw_town();
}

static void town_up(void)
{
    static uint8_t what, d;

    what = town_spot(0);
    if (what == from_what && spot == from_spot) {                   /* a click */
        if (what == A_FIELD)
            press(1 << spot);
        else if (what == A_SHOP)
            send_to(spot);
        else if (what == THE_ITEM)
            open_menu(ITEM_MENU);
        else if (what == NO_SPOT)
            customs(1);
        else if (!fresh) {                                          /* he is chosen already: what else can he do? */
            if (what == A_PERSON)
                open_menu(JOB_MENU);
            else if (what == AN_OUTSIDER || what == THE_SHIP)
                open_menu(STAND_MENU);
        }
        return;
    }
    switch (from_what) {
    case A_PERSON:
        if (what == A_FIELD)
            press(1 << spot);
        else if (what == A_SHOP)
            send_to(spot);
        else if (what == A_PERSON && field_of(spot) == 255)         /* (to where somebody works indoors) */
            send_to(rec[R_FOLK + 2 * spot]);
        else if (what == THE_TOWN || what == THE_GATE || what == AN_OUTSIDER)
            send_out(0);
        else if (what == THE_SHIP || what == A_HOLD) {
            if (what == THE_SHIP)
                cur_ship = spot;
            send_out(1);
        }
        return;
    case AN_OUTSIDER:
        bring_in(what);
        return;
    case A_GOOD:
        if (what == THE_SHIP || what == A_HOLD)
            load_there(what);
        else if (what == AN_OUTSIDER) {
            outsider = spot;
            take_gear(spot, from_spot);
            redraw_town();
        } else if (what == A_PERSON) {
            d = equip(spot, from_spot);
            if (d)
                outsider = d - 1;
            redraw_town();
        }
        return;
    case THE_SHIP:
        if (what == A_GOOD)
            press(KEY_UNLOAD);
        return;
    case A_HOLD:
        if (what == A_GOOD && from_spot != 255 && !part(1, from_spot)) {
            empty_hold(from_spot);
            redraw_town();
        }
    }
}

/* ---- Europe ---- */
static void next_outsider(void);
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
    case 'r': open_menu(RECRUIT_MENU); return;
    case 'p': open_menu(PURCHASE_MENU); return;
    case 't': open_menu(TRAIN_MENU); return;
    case 'c': next_outsider(); return;
    case 'a':
        if (cur_ship != 255) {
            sell_all();
            draw_europe();
        }
        return;
    case 'o':
        if (outsider >= A_GOODS_LINE)
            next_outsider();
        if (outsider < A_GOODS_LINE)
            open_menu(DOCK_MENU);
        return;
    }
}

/* a press chooses who or what is there; let go of over something else, it goes there: as in a town */
static void europe_down(void)
{
    from_what = port_spot();
    from_spot = spot;
    switch (from_what) {
    case A_GOOD:
        if (spot == cur_good && outsider == A_GOODS_LINE)
            return;
        cur_good = spot;
        outsider = A_GOODS_LINE;
        break;
    case AN_OUTSIDER:
        if (spot == outsider)
            return;
        outsider = spot;
        break;
    case THE_SHIP:
        if (spot == cur_ship)
            return;
        cur_ship = spot;
        break;
    default:
        return;
    }
    draw_europe();
}

static void sell_gear(uint8_t i, uint8_t g)                         /* of a dragoon's two, the one he is let go of over */
{
    if (g == G_HORSES && dock_can(i, DOCK_SELL_HORSES))
        dock_do(i, DOCK_SELL_HORSES);
    else if (g == G_MUSKETS && dock_can(i, DOCK_SELL_ARMS))
        dock_do(i, DOCK_SELL_ARMS);
    else {
        dock_do(i, DOCK_SELL_ARMS);
        dock_do(i, DOCK_SELL_TOOLS);
        dock_do(i, DOCK_SELL_HORSES);
    }
}

static void europe_up(void)
{
    static uint8_t what, there;

    what = port_spot();
    there = spot;
    if (what == from_what && there == from_spot) {                  /* a click */
        if (what == AN_OUTSIDER)                                    /* what can he do? */
            open_menu(DOCK_MENU);
        else if (what == A_SHOP)
            open_menu(RECRUIT_MENU + there);
        return;
    }
    switch (from_what) {
    case A_GOOD:
        if (what == AN_OUTSIDER) {
            outsider = there;
            dock_do(there, from_spot == G_MUSKETS ? DOCK_ARM : from_spot == G_TOOLS ? DOCK_TOOLS : from_spot == G_HORSES ? DOCK_HORSES : DOCK_NOTHING);
            break;
        }
        if (what == THE_SHIP)
            cur_ship = there;
        else if (what != A_HOLD && what != A_PASSENGER)
            return;
        if (boycott >> from_spot & 1)                               /* (the back taxes are not paid by mistake) */
            break;
        if (!part(0, 0))
            press(KEY_LOAD);
        return;
    case AN_OUTSIDER:
        if (what == A_GOOD)
            sell_gear(from_spot, there);
        else if (what == THE_SHIP || what == A_HOLD || what == A_PASSENGER) {
            if (what == THE_SHIP)
                cur_ship = there;
            go_aboard(from_spot);
        } else
            return;
        break;
    case A_PASSENGER:
        if (what != THE_GATE && what != AN_OUTSIDER)
            return;
        go_aboard(from_spot);
        outsider = from_spot;
        break;
    case A_HOLD:
        if (from_spot == 255 || what != A_GOOD || part(1, from_spot))
            return;
        sell_one(from_spot);
        break;
    case THE_SHIP:
        if (what == THE_SEA) {
            press(KEY_ENDTURN);
            return;
        }
        if (what != A_GOOD)
            return;
        sell_all();
        break;
    default:
        return;
    }
    draw_europe();
}

static void next_outsider(void)                                     /* the next on the docks */
{
    static uint8_t i, n;

    i = outsider < nu ? outsider : nu - 1;
    for (n = 0; n < nu; n++) {
        if (++i >= nu)
            i = 0;
        if (unation[i] == PLAYER && ux[i] == IN_PORT && !uboard[i] && (utype[i] < 13 || utype[i] > 18)) {
            outsider = i;
            break;
        }
    }
    draw_europe();
}

/* ---- any key ---- */
static void ui_key(uint8_t key)
{
    if ((key == 'L' || key == 'U') && (context == ON_TOWN || context == ON_EUROPE)) {
        part(key == 'U', 255);
        return;
    }
    if (key >= 'A' && key <= 'Z' && context != ON_MAP)
        key += 32;
    switch (context) {
    case ON_MAP: map_key(key); return;
    case ON_TOWN:
        town_kept = 1;
        town_key_of(key);
        town_kept = 0;
        return;
    case ON_EUROPE:
        town_kept = 1;
        europe_key_of(key);
        town_kept = !(menu | naming);                               /* (for europe_key(), which does what was pressed) */
        return;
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
    if (key == K_ENTER) {
        if (context == ON_OVER && ended() && scoring)
            naming = N_OVER;                                        /* the end */
        else
            press(KEY_BUILD);
    } else if (key == K_ESC) {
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
static void show_again(void)                                        /* what the menu or the woodcut covered */
{
    context = where();
    if (context == ON_TOWN || context == ON_FOREIGN)
        redraw_town();
    else if (context == ON_EUROPE)
        draw_europe();
    else                                                            /* (a question may stand over the town) */
        redraw();
}

static void close_menu(void)
{
    menu = NO_MENU;
    show_again();
}

static void take_line(void)
{
    static uint8_t key;

    if (menu == MUSIC_MENU) {
        music_pick(menu_pick);
        if (menu_pick < 3)
            menu_again();
        else
            close_menu();
        return;
    }
    if (menu == OPTIONS_MENU) {
        if (menu_pick == 6)
            autosave ^= 1;
        else
            options ^= 1 << menu_pick;
        menu_again();
        return;
    }
    if (menu == TOWNS_MENU) {
        town_off ^= 1 << menu_pick;
        menu_again();
        return;
    }
    if (menu == CUSTOM_MENU) {
        put16(R_CUSTOM, get16(R_CUSTOM) ^ (uint16_t)1 << (menu_pick - 1));
        save_colony();
        menu_again();
        return;
    }
    if (menu == BUY_MENU) {
        if (menu_key)
            buy_item(1);
        close_menu();
        return;
    }
    key = menu_key;
    if (menu == DOCK_MENU) {
        dock_do(outsider, key);
        close_menu();
        return;
    }
    if (menu >= RECRUIT_MENU) {
        menu = NO_MENU;
        entry = key;
        press(KEY_BUILD);
        return;
    }
    if (menu == FIND_MENU) {
        close_menu();
        if (key == MORE_TOWNS)
            open_menu(MORE_MENU);
        else if (key != NO_TOWNS) {
            if (sel == 255) {
                viewing = 1;
                cursor_to(cx[key], cy[key]);
            }
            center_on(cx[key], cy[key]);
            redraw();
        }
        return;
    }
    if (menu == STAND_MENU) {
        key = stand_does(menu_pick);
        close_menu();
        if (key)
            open_menu(JOB_MENU);
        return;
    }
    if (menu == JOB_MENU) {
        if (key == JOB_MORE || key == JOB_CLEAR) {
            menu = NO_MENU;
            redraw_town();
            open_menu(key == JOB_MORE ? OTHER_MENU : CLEAR_MENU);
            return;
        }
        take_job(key);
        close_menu();
        return;
    }
    if (menu == QUIT_MENU) {
        if (key)
            naming = N_RETIRES;
        close_menu();
        return;
    }
    if (menu == LOAD_MENU || menu == UNLOAD_MENU) {                 /* one good after another, up to 100 tons each time */
        if (menu == UNLOAD_MENU)
            empty_hold(key);
        else
            load_some(key);
        key = menu;
        close_menu();
        open_menu(key);
        return;
    }
    if (menu == CLEAR_MENU) {
        if (key) {
            sure = 0;
            quiet = 1;
            press_more(KEY_TRADE);
            quiet = 0;
            press_more(KEY_TRADE);
        }
        close_menu();
        return;
    }
    if (menu == ITEM_MENU) {
        for (; menu_pick; menu_pick--)
            step(KEY_BUILD);
        close_menu();
        return;
    }
    close_menu();
    map_key(key);
}

static uint8_t bar_key(void)                                        /* the key of the button under the pointer, or 0 */
{
    static uint8_t at, i, n;
    static const char *p;

    p = bar_text[context];
    at = px >> 2;
    n = 0;
    for (i = 0; i < at; i++) {
        if (!p[i])
            return 0;
        if (p[i] == '|')
            n++;
    }
    if (!p[at] || p[at] == '|')
        return 0;
    return bar_keys[context][n];
}

static void menu_frame(uint8_t key)
{
    switch (menu_does(key, line_y, moved | right << 1 | down << 2)) {
    case MENU_TAKES: take_line(); break;
    case MENU_CLOSES: close_menu(); break;
    case MENU_LEFT:                                                 /* (a press beside it) */
        key = py < BAR ? bar_key() : 0;
        close_menu();
        if (key && context == ON_MAP)
            map_key(key);                                           /* (another menu) */
    }
    if (down)
        grab = NONE_YET;
}

/* ---- the mouse on the map ---- */
#define HOLD 25                                                     /* frames: half a second and it is "go there" */

static uint8_t map_square(uint8_t *x, uint8_t *y)
{
    if (py < BAR || line_y >= 2 * VIEW_H)
        return 0;
    if (mouse_out)
        return 0;
    *x = vx + (px >> 4);
    *y = vy + ((py - BAR) >> 4);
    return 1;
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
#ifdef AQPLUS
        if (panel_square(&x, &y)) {                                 /* the little map: that is what is looked at */
            if (sel == 255) {
                viewing = 1;
                cursor_to(x, y);
            }
            center_on(x, y);
            redraw();
        } else if ((mouse_out || line_y >= 2 * VIEW_H) && py >= BAR && sel == 255)      /* below it, or below the map: on with the turn */
            go_on();
#else
        if (little_click())
            redraw();
        else if ((mouse_out || line_y >= 2 * VIEW_H) && sel == 255)
            go_on();
#endif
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
        look_at(255);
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

/* ---- what covers the screen until it is dismissed ---- */
static void cut_frame(uint8_t key)                                  /* the woodcuts, one after the other */
{
    if (!cut_up) {
        next_cut();
        cut_up = 1;
        return;
    }
    if (!key && !down && !right)                                    /* (not when the button that led to it is let go) */
        return;
    cut_up = 0;
    grab = NONE_YET;
    if (cuts_due)
        return;
    show_again();
}

static uint8_t name_or_amount(uint8_t key)
{
    return naming == N_AMOUNT ? amount_key(key) : name_key(key);
}

static void naming_frame(uint8_t key)                               /* a name is asked for, or a page of fame.c is shown */
{
    static uint8_t asked;

    if (!asked) {
        asked = 1;
        grab = NONE_YET;
        name_or_amount(0);
        return;
    }
    if (down | right) {
        key = down && py < BAR ? bar_key() : 0;
        if (!key)
            key = A_CLICK;
    }
    if (!key)
        return;
    key = name_or_amount(key);
    if (!key)
        return;
    asked = 0;
    if (key == 2)
        plat_restart();
    if (!naming)
        show_again();
}

static void peek_frame(uint8_t key)
{
    static uint8_t x, y;
    static uint16_t way;

    if (down)
        grab = context;
    if (up && grab != context)                                      /* (it went down on the menu) */
        up = 0;
    if (up && py < BAR)
        key = bar_key();
    if (key == K_ESC || key == K_ENTER || right || (peek == BARE && (key || up))) {
        peek = 0;
        redraw();
        return;
    }
    if (key == 'z')
        zoom_to(peek - 1);
    else if (key == 'x')
        zoom_to(peek + 1);
    else if (key) {
        way = direction(key);
        x = zoom_x;
        y = zoom_y;
        mid_x = x + (zoom_w[peek] >> 1);
        mid_y = y + (zoom_h[peek] >> 1);
        if (way & (DIR_NW | DIR_W | DIR_SW))
            mid_x -= mid_x > 8 ? 8 : mid_x;
        if (way & (DIR_NE | DIR_E | DIR_SE))
            mid_x += 8;
        if (way & (DIR_NW | DIR_N | DIR_NE))
            mid_y -= mid_y > 8 ? 8 : mid_y;
        if (way & (DIR_SW | DIR_S | DIR_SE))
            mid_y += 8;
        if (corner(mid_x, zoom_w[peek], MAP_W) != x || corner(mid_y, zoom_h[peek], MAP_H) != y)
            zoom_to(peek);
        mid_x = zoom_x + (zoom_w[peek] >> 1);
        mid_y = zoom_y + (zoom_h[peek] >> 1);
    } else if (up && py >= BAR && px >= zoom_left[peek] && py - BAR >= zoom_top[peek]) {
        x = (px - zoom_left[peek]) / zoom_size[peek];
        y = (uint8_t)(py - BAR - zoom_top[peek]) / zoom_size[peek];
        if (x < zoom_w[peek] && y < zoom_h[peek]) {
            mid_x = zoom_x + x;
            mid_y = zoom_y + y;
            zoom_to(0);
        }
    }
}

static void leaf_frame(uint8_t key)
{
    if (down)
        grab = context;
    if (up && grab != context)
        up = 0;
    if (right)
        key = K_ESC;
    if (up && py < BAR) {
        up = 0;
        key = bar_key();
    }
    if (!key && !up)
        return;
    leaf_key(key, up && !key);
    if (!leaf)
        redraw();
}

/* ---- once a frame ---- */
static void read_mouse(void)
{
    static uint8_t dx, dy, was;

    plat_mouse();
    dx = mouse_x - old_x;
    dy = old_y - mouse_y;
#ifndef AQPLUS
    dy = mouse_below(dy);
#endif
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
    }
    down = buttons & ~was & LEFT_BUTTON;
    up = was & ~buttons & LEFT_BUTTON;
    right = buttons & ~was & RIGHT_BUTTON;
    if (down)
        held = 0;
    else if (buttons & LEFT_BUTTON && held < 255)
        held++;
}

#ifdef AQPLUS
static uint8_t bar_left;
#endif

static void set_bar(void)
{
    context = where();
#ifdef AQPLUS
    if (panel_on != bar_left)                                       /* (it has moved, and is empty) */
        shown_bar = 255;
    bar_left = panel_on;
#endif
    if (context == shown_bar)
        return;
    shown_bar = context;
    plat_bar(bar_text[context]);
}

static void answer_hint(uint8_t key)
{
    static uint8_t does;

    does = hint_does(key, key ? 255 : line_y);
    if (does == HINT_STAYS)
        return;
    if (does == HINT_MOVED) {
        picking = 1;
        draw_map();
        picking = 0;
        return;
    }
    if (hint == BATTLE)
        battle_seen();
    hint = 0;
    grab = NONE_YET;
    if (does == HINT_TOWN)
        show_town(spot);
    else {
        show_again();
        if (does == HINT_EUROPE)
            press(KEY_SHIPS);
        else if (does == HINT_FOUND)
            found_here();
    }
}

static void show_unit(void)
{
    if (blinks > SEEN_FOR)
        blink(1);
    blinks = 0;
}

static void wait_for_player(void)                                   /* the selected unit blinks, unless there is something to tell */
{
    hint = context == ON_MAP ? hint_due() : tutor_here(context == ON_EUROPE);
    if (hint) {
        if (hint == DISK_FAILS)
            hint = 0;
        blinks = 0;
        redraw();
        return;
    }
    if (context != ON_MAP)
        return;
    if (++blinks == SEEN_FOR + 1)
        blink(0);
    else if (blinks > SEEN_FOR + GONE_FOR)
        show_unit();
}

void ui_frame(void) __banked
{
    static uint8_t key, arrow;

    town_kept = 0;
    music_frame(face_seen, cut_seen);
    face_seen = cut_seen = 255;
    set_bar();
    key = new_key(!menu && (context == ON_MAP || context == ON_AIM || context == ON_ZOOM));
    read_mouse();
    arrow = carry(buttons & LEFT_BUTTON ? from_what : NOT_HELD, from_spot);
    if (seen_mouse == 2)
        plat_pointer(px, py, arrow);
    if (rebellion != VICTORY)
        won = 0;
    else if (!won && ended()) {
        won = 1;
        naming |= N_WON;
    }
    if (title | disk)
        hint_forget();
    if (left_town())
        redraw();
    line_y = (uint8_t)(py - BAR) >> 3;
    if (py < BAR)
        line_y = 255;
    if (sel != 255)
        viewing = 0;
    if (menu) {
        menu_frame(key);
        return;
    }
    if (cut_up || cuts_due) {
        cut_frame(key);
        return;
    }
    if (naming) {
        naming_frame(key);
        return;
    }
    if (peek) {
        peek_frame(key);
        return;
    }
    if (leaf) {
        leaf_frame(key);
        return;
    }
    if (hint) {
        if (key | down | right)
            answer_hint(right ? K_ESC : key);
        return;
    }
    if (context == ON_MAP || context == ON_TOWN || context == ON_EUROPE) {
        if (key | down | right)
            show_unit();
        else if (!(up | (buttons & LEFT_BUTTON)))
            wait_for_player();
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
        else {
            town_kept = 1;
            if (down)
                town_down();
            else if (up)
                town_up();
            town_kept = 0;
        }
        return;
    case ON_EUROPE:
        if (right)
            press(KEY_OPEN);
        else {
            town_kept = 1;
            if (down)
                europe_down();
            else if (up)
                europe_up();
            town_kept = !(menu | naming);
        }
        return;
    case ON_TAX:
        if (down && (line_y == TAX_PAY_ROW || line_y == TAX_PARTY_ROW))
            press(line_y == TAX_PAY_ROW ? KEY_OPEN : KEY_BUILD);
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
