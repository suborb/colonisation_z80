/* The Europe screen, in code bank H (bank 36), on the Amiga's own harbour (tools/portraits.py harbour()): at the top who can be recruited, bought or trained; the ships at sea, the ships in
   port with the chosen one's holds, and the people on the quay; the warehouse with what Europe pays and asks.  The rules are in europe.c, the hand in ui.c. */
#pragma codeseg BANK_36
#pragma constseg BANK_36
#pragma bssseg BANK_36
#include "game.h"
#include "art_ids.h"
#include "leaf.h"

#define LIST_TOP 2                                                  /* rows: the headings, and under them ten lines */
#define SEA_TOP 104                                                 /* pixel lines: the harbour */
#define STORE_TOP 163
#define BOX 40                                                      /* the two boxes of ships at sea are as wide */
#define PORT_LEFT 80
#define HOLDS 84
#define HOLD_STEP 12
#define HOLDS_TOP 144
#define QUAY 160
#define FEET 160                                                    /* of the people there */
#define SHOWN 4                                                     /* ships */

static uint8_t on_quay(uint8_t i)
{
    return unation[i] == PLAYER && ux[i] == IN_PORT && !is_ship(utype[i]) && !uboard[i];
}

static uint8_t in_dock(uint8_t i) { return unation[i] == PLAYER && ux[i] == IN_PORT && is_ship(utype[i]); }

static uint8_t quay_step(void)                                      /* how far apart they stand */
{
    static uint8_t i, n;

    n = 0;
    for (i = 0; i < nu; i++)
        n += on_quay(i);
    return n < 7 ? 13 : 76 / (n - 1);
}

static uint8_t docks_passed(void)                                   /* ships left out at the left, for the chosen one to be seen */
{
    static uint8_t i, n;

    n = 0;
    if (cur_ship != 255)
        for (i = 0; i < cur_ship; i++)
            n += in_dock(i);
    return n < SHOWN ? 0 : n - SHOWN + 1;
}

/* where entry n of the list is */
static uint8_t list_col, list_row;
static void list_place(uint8_t n)
{
    list_col = 0;
    list_row = LIST_TOP + 1 + n;
    if (n >= 3 + BUY_LINES) {
        n -= 3 + BUY_LINES;
        list_col = n < 10 ? 21 : 42;
        list_row = LIST_TOP + 1 + (n < 10 ? n : n - 10);
    } else if (n >= 3)
        list_row++;                                                 /* (the heading between) */
}

uint8_t port_spot(void) __banked
{
    static uint8_t x, y, i, n, at, step;

    if (py < BAR)
        return NO_SPOT;
    x = px;
    y = py - BAR;
    if (y >= STORE_TOP) {
        spot = x >> 4;
        return A_GOOD;
    }
    if (y < SEA_TOP) {
        for (i = 0; i < SHOP_LINES; i++) {
            list_place(i);
            if (y >> 3 == list_row && x >= list_col * 4 && x < (list_col + 21) * 4) {
                spot = i;
                return A_SHOP;
            }
        }
        return NO_SPOT;
    }
    if (x < PORT_LEFT)
        return x < BOX ? NO_SPOT : THE_SEA;
    if (x >= QUAY) {
        step = quay_step();
        n = 0;
        for (i = 0; i < nu; i++)
            n += on_quay(i);
        for (i = nu; i--;)
            if (on_quay(i)) {
                at = QUAY + 2 + --n * step;
                if (x >= at && x < at + 14 && y >= FEET - 20) {
                    spot = i;
                    return AN_OUTSIDER;
                }
            }
        return THE_GATE;
    }
    n = 0;
    if (y < HOLDS_TOP - 8) {
        at = (x - PORT_LEFT - 4) / 18 + docks_passed();
        for (i = 0; i < nu; i++)
            if (in_dock(i) && n++ == at) {
                spot = i;
                return THE_SHIP;
            }
        return NO_SPOT;
    }
    if (cur_ship == 255 || x < HOLDS)
        return NO_SPOT;
    at = (x - HOLDS) / HOLD_STEP;
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == cur_ship && n++ == at) {
            spot = i;
            return A_HOLD;
        }
    for (i = 0; i < nu; i++)
        if (uboard[i] == cur_ship + 1 && n++ == at) {
            spot = i;
            return A_PASSENGER;
        }
    spot = 255;
    return A_HOLD;
}

static void who_is(uint8_t i, uint8_t x, uint8_t y)
{
    if (utype[i])
        unit_at(x, y, utype[i]);
    else
        art_person(x + 2, y, uspec[i]);
}

static void at_sea(uint8_t where, uint8_t x)                        /* the ships on their way there, one behind the other */
{
    static uint8_t i, n;

    n = 0;
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && ux[i] == where && is_ship(utype[i]) && n < 5) {
            unit_at(x + 3 + n * 4, 118 + n * 6, utype[i]);
            n++;
        }
}

void draw_europe(void) __banked
{
    char line[24];
    static uint8_t i, n, x, step, paper;
    static uint16_t cost;

    if (outsider < A_GOODS_LINE && !on_quay(outsider))
        outsider = 255;
    plat_fill(0, 0, 0, SEA_TOP, BG_HEAD);
    plat_fill(0, STORE_TOP, 0, 192 - STORE_TOP, BG_HEAD);
    harbour();

    para(0);
    para_add(home_port);
    para_to(24);
    para_add("Gold ");
    para_gold();
    para_to(48);
    para_add("Tax ");
    para_num(tax);
    para_add("%");
    para_end();
    para(1);
    if (outsider == A_GOODS_LINE) {
        para_add(good_name[cur_good]);
        if (boycott >> cur_good & 1) {
            para_add(": boycott. L pays the back taxes, ");
            para_num((uint16_t)asking_price(cur_good) * 500);
        } else {
            para_add(": Europe pays ");
            para_num(bid(cur_good));
            para_add(" and asks ");
            para_num(asking_price(cur_good));
        }
    } else if (outsider != 255) {
        para_add(unit_name[utype[outsider]]);
        if (uspec[outsider] < 18) {
            para_add(", ");
            para_add(job_name[uspec[outsider]]);
        }
        para_add(uflag[outsider] & FORT ? ": stays" : ": boards the next ship");
        para_add(".  Click: more");
    } else {
        para_add("Crosses ");
        para_num(crosses);
        para_add(" of ");
        para_num(need);
        para_add(" for the next emigrant");
    }
    para_end();

    show_on(1, LIST_TOP, "Recruit", 7, HOT, BG_HEAD);           /* the list */
    show_on(1, LIST_TOP + 4, "Purchase", 8, HOT, BG_HEAD);
    show_on(22, LIST_TOP, "Train", 5, HOT, BG_HEAD);
    for (i = 0; i < SHOP_LINES; i++) {
        list_place(i);
        cost = shop_price(i);
        blank(line, 21);
        put_str(line, 1, i >= 3 && i < 3 + BUY_LINES ? unit_name[spot] : spot == 28 ? "Colonist" : job_name[spot]);
        put_num(line, cost > 9999 ? 16 : cost > 999 ? 17 : cost > 99 ? 18 : 19, cost);
        show_on(list_col, list_row, line, 21, cost > gold ? RED : BLACK, i == entry ? GOLD : BG_HEAD);
    }

    show_on(1, 13, "Inbound", 7, BLACK, BG_HEAD);                   /* the ships at sea */
    show_on(11, 13, "Outbound", 8, BLACK, BG_HEAD);
    at_sea(TO_EUROPE, 0);
    at_sea(TO_AMERICA, BOX);

    n = docks_passed();                                             /* in port */
    x = PORT_LEFT + 4;
    for (i = 0; i < nu && x < PORT_LEFT + 4 + 18 * SHOWN; i++)
        if (in_dock(i)) {
            if (n) {
                n--;
                continue;
            }
            unit_at(x, 113, utype[i]);
            if (i == cur_ship)
                plat_fill(x, 130, 16, 2, GOLD);
            x += 18;
        }
    if (cur_ship != 255) {
        x = HOLDS;
        for (i = 0; i < nhold; i++)
            if (hold_ship[i] == cur_ship) {
                n = hold_tons[i];
                art_good(x, HOLDS_TOP + 5, hold_good[i]);
                blank(line, 3);
                put_num(line, n > 99 ? 0 : 1, n);
                show_on(x >> 2, 17, line, 3, BLACK, BG_HEAD);
                x += HOLD_STEP;
            }
        for (i = 0; i < nu; i++)
            if (uboard[i] == cur_ship + 1) {
                art_person(x + 2, HOLDS_TOP + 2, uspec[i]);
                x += HOLD_STEP;
            }
        for (n = free_holds(cur_ship); n; n--) {                    /* (a line under those that are free) */
            plat_fill(x + 1, HOLDS_TOP + 16, HOLD_STEP - 3, 1, WHITE);
            x += HOLD_STEP;
        }
    }

    step = quay_step();                                             /* on the quay */
    x = QUAY + 2;
    for (i = 0; i < nu; i++)
        if (on_quay(i)) {
            who_is(i, x, FEET - 16);
            if (i == outsider || !(uflag[i] & FORT))                /* (white: boards the next ship) */
                plat_fill(x, FEET, 11, 2, i == outsider ? GOLD : WHITE);
            x += step;
        }

    plat_fill(0, STORE_TOP, 0, 1, BLACK);                           /* the warehouse: what Europe pays, and asks */
    for (i = 0; i < 16; i++) {
        art_good(i * 16 + 2, STORE_TOP + 1, i);
        paper = i == cur_good ? GOLD : BG_HEAD;
        blank(line, 4);
        put_num(line, 1, bid(i));
        show_on(i * 4, 22, line, 4, boycott >> i & 1 ? RED : BLACK, paper);
        blank(line, 4);
        put_num(line, 1, asking_price(i));
        show_on(i * 4, 23, line, 4, boycott >> i & 1 ? RED : HOT, paper);
    }
}

/* ---- what can be done with the one who was chosen: a menu, as the Amiga's ---- */
static const char *const dock_text[] = { "Board the next ship", "Stay on the docks", "Go to the front", "Arm: 50 muskets", "Sell the muskets", "Equip: 100 tools", "Sell the tools", "Equip: 50 horses", "Sell the horses",
    "Bless as missionary", "No longer missionary", "No changes" };

uint8_t dock_lines(void) __banked
{
    static uint8_t i, n;

    n = 0;
    for (i = 0; i < DOCK_NOTHING; i++)
        if (dock_can(outsider, i))
            rec[n++] = i;
    rec[n++] = DOCK_NOTHING;
    return n;
}

void dock_line(uint8_t row, uint8_t paper) __banked
{
    char line[24];
    static uint16_t cost;

    blank(line, 24);
    put_str(line, 1, dock_text[rec[row]]);
    cost = dock_price(rec[row]);
    if (cost)
        put_num(line, cost > 999 ? 19 : cost > 99 ? 20 : 21, cost);
    show_on(DOCK_COL, row, line, 24, rec[row] < DOCK_NOTHING && dock_can(outsider, rec[row]) == 2 ? RED : BLACK, paper);
}
