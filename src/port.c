/* The Europe screen, in code bank H (bank 36), on the Amiga's own harbour (tools/portraits.py harbour()): at the top a button each for who can be recruited, bought or trained, which opens a menu; the ships at sea, the ships in
   port with the chosen one's holds, and the people on the quay; the warehouse with what Europe pays and asks.  The rules are in europe.c, the hand in ui.c. */
#pragma codeseg BANK_36
#pragma constseg BANK_36
#pragma bssseg BANK_36
#include "game.h"
#include "art_ids.h"
#include "atlas.h"
#include "plat.h"
#include "leaf.h"

#define BUTTONS_TOP 3                                               /* rows: the three buttons */
#define BUTTONS_END 9
#define BUTTON_STEP 84                                              /* pixels */
#define BUTTON_WIDE 80
#define SEA_TOP 104                                                 /* pixel lines: the harbour */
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
        if (y < BUTTONS_TOP * 8 || y >= BUTTONS_END * 8 || x < 4)
            return NO_SPOT;
        spot = (uint8_t)(x - 4) / BUTTON_STEP;
        return A_SHOP;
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
        unit_at(x, y, i);
    else
        art_person(x + 2, y, uspec[i]);
}

static void at_sea(uint8_t where, uint8_t x)                        /* the ships on their way there, one behind the other */
{
    static uint8_t i, n;

    n = 0;
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && ux[i] == where && is_ship(utype[i]) && n < 5) {
            unit_at(x + 3 + n * 4, 118 + n * 6, i);
            n++;
        }
}

#define FRAME 24                        /* the wood's light brown, and its dark one */
#define FRAME_DARK 27
static const char *const button_text[] = { "Recruit", "Purchase", "Train" };
static const uint8_t shown_from[] = { 0, 4, 3 + BUY_LINES };

static void draw_harbour(void)                                      /* and who and what is there */
{
    char line[24];
    static uint8_t i, n, x, step;

    harbour();
    plat_fill(0, STORE_TOP, 0, 1, BLACK);                           /* (the edge of the goods' boxes, which it covers) */
    plat_fill(0, STORE_TOP + 1, 0, 1, WHITE);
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
            unit_at(x, 113, i);
            if (i == cur_ship)
                plat_fill(x, 130, 16, 2, GOLD);
            x += 18;
        }
    if (cur_ship != 255) {
        x = HOLDS;
        for (i = 0; i < nhold; i++)
            if (hold_ship[i] == cur_ship) {
                n = hold_tons[i];
                plat_fill(x + 1, HOLDS_TOP + 6, HOLD_STEP - 2, 11, BG_HEAD);        /* (light behind a good: most are dark) */
                art_good(x + 1, HOLDS_TOP + 5, hold_good[i]);
                if (n < 100) {                                      /* (a full one needs no number) */
                    n = put_num(line, 0, n);
                    show_on((x >> 2) + 1, 17, line, n, BLACK, BG_HEAD);
                }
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
            show_letter(x, FEET / 8 - 2, uflag[i] & FORT ? 0 : 2);  /* (S: boards the next ship) */
            if (i == outsider)
                plat_fill(x, FEET - 1, 11, 2, GOLD);
            x += step;
        }
}

#define P_RECRUITS 0                                                /* the screen's parts */
#define P_HARBOUR 1
#define P_WARES 2                                                   /* one for each good */
static uint16_t shown[P_WARES + 16], sum;                           /* what is seen of each, as a number */
static uint8_t anew;

static uint8_t same(uint8_t part)
{
    if (!anew && shown[part] == sum)
        return 1;
    shown[part] = sum;
    return 0;
}

void draw_europe(void) __banked                         /* all of it, or (town_kept) what has changed */
{
    static uint8_t i, n, x, paper;
    static uint16_t cost;
    static const char *p;

    if (cuts_due)                                       /* (a woodcut comes first: ui.c) */
        return;
    if (outsider < A_GOODS_LINE && !on_quay(outsider))
        outsider = 255;
    wooden = box_up = 0;
    anew = !town_kept;
    if (anew) {
        plat_panel(0);
        plat_fill(0, 0, 0, SEA_TOP, BG_HEAD);
        plat_fill(0, 160, 0, 32, BG_HEAD);                          /* (from the row of letters on where the goods begin: a box may have written there) */
    }
    picking = !anew;                                                /* (only a line that says something else) */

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
    if (outsider >= A_GOODS_LINE)
        para_good();
    else {
        para_add(unit_name[utype[outsider]]);
        if (uspec[outsider] < 18) {
            para_add(", ");
            para_add(job_name[uspec[outsider]]);
        }
        para_add(uflag[outsider] & FORT ? ": stays" : ": boards the next ship");
        para_add(".  Click: more");
    }
    para_end();

    sum = 0;                                                        /* the buttons, with some of those behind each: only who can be recruited changes */
    for (n = 0; n < 3; n++) {
        shop_price(n);
        sum = (sum << 5) + spot;
    }
    i = same(P_RECRUITS) ? 3 : anew ? 2 : 0;
    for (; i < 3; i--) {
        x = 4 + i * BUTTON_STEP;
        wood_line(x >> 2, BUTTONS_TOP, BUTTON_WIDE / 4, BUTTONS_END - BUTTONS_TOP, BG_HEAD);
        plat_fill(x, BUTTONS_TOP * 8, BUTTON_WIDE, 1, FRAME);
        plat_fill(x, BUTTONS_TOP * 8, 1, (BUTTONS_END - BUTTONS_TOP) * 8, FRAME);
        plat_fill(x, BUTTONS_END * 8 - 1, BUTTON_WIDE, 1, FRAME_DARK);
        plat_fill(x + BUTTON_WIDE - 1, BUTTONS_TOP * 8, 1, (BUTTONS_END - BUTTONS_TOP) * 8, FRAME_DARK);
        paper = x + 6;
        for (p = button_text[i]; *p; p++)
            paper = wood_put(paper, BUTTONS_TOP + 1, *p, WHITE);
        for (n = 0; n < 3; n++) {
            cost = shop_price(shown_from[i] + n);
            paper = x + 10 + n * 22;
            if (i == 1)
                picture_at(paper, BUTTONS_TOP * 8 + 24, PIC_UNIT(spot));
            else
                art_person(paper + 2, BUTTONS_TOP * 8 + 24, spot);
        }
    }
    cost = shop_price(entry);                                       /* the one who came last: Enter, for another */
    para(10);
    para_add("Press Enter for: ");
    para_add(entry >= 3 && entry < 3 + BUY_LINES ? unit_name[spot] : spot == 28 ? "Colonist" : job_name[spot]);
    para_add(", ");
    para_num(cost);
    para_add(" gold");
    para_end();
    picking = 0;

    sum = port_sum();
    if (!same(P_HARBOUR))
        draw_harbour();
    for (i = 0; i < 16; i++) {                                      /* the warehouse: what Europe pays, and asks */
        x = boycott >> i & 1;
        paper = i == cur_good ? GOLD : BG_HEAD;
        sum = ((bid(i) << 6) + asking_price(i)) * 2 + x;
        if (i == cur_good)
            sum = ~sum;
        if (same(P_WARES + i))
            continue;
        good_box(i, i == cur_good ? 16 : 0);
        box_number(i, 22, bid(i), 0, x ? RED : BLACK, paper);
        box_number(i, 23, asking_price(i), 0, x ? RED : HOT, paper);
    }
}
