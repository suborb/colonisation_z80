/* How much of a good is loaded or unloaded, in a town or in Europe: asked when it is carried with Shift held, as on the Amiga (@HOWMUCH1 to 5, @TUTORIAL18).  ui.c gives it the keys.
   On the Next in bank 32, after the small letters; in bank 43 on the Aquarius+. */
#include "plat.h"
#include "game.h"
#include "texts.h"

#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_32
#pragma constseg BANK_32
#pragma bssseg BANK_32
#endif

extern char name_line[24];                                          /* fame.c */
static uint8_t from, out, limit, amount, fresh;             /* fresh: the first digit takes the place of what is there */

uint8_t ask_amount(uint8_t off, uint8_t n) __banked
{
    static uint8_t g, price;
    static uint16_t shut;                                           /* what Europe does not trade */

    if (cur_ship == 255)
        return 0;
    shut = in_europe ? boycott : 0;
    out = off;
    if (off) {
        if (n == 255)
            for (n = 0; n < nhold; n++)
                if (hold_ship[n] == cur_ship && !(shut >> hold_good[n] & 1))
                    break;
        if (n >= nhold)
            return 0;
        g = hold_good[n];
        limit = hold_tons[n];
        price = bid(g);
    } else {
        g = cur_good;
        limit = hold_room(cur_ship, g);
        if (limit > 100)
            limit = 100;
        if (in_europe) {
            price = asking_price(g);
            if (gold < (uint16_t)price * limit)
                limit = (uint16_t)gold / price;
        } else if (stock(g) < limit)
            limit = stock(g);
    }
    if (!limit || shut >> g & 1)
        return 0;
    from = n;
    told_s[0] = good_name[g];
    for (n = 0; told_s[0][n]; n++)
        ;
    told_s[3] = told_s[0][n - 1] == 's' ? "many" : "much";      /* (tools, but rum) */
    told_s[1] = unit_name[utype[cur_ship]];
    told_s[2] = country_of(PLAYER);
    if (!in_europe) {
        name_line[put_colony_name(name_line, 0, open_col)] = 0;
        told_s[2] = name_line;
    }
    told_n[0] = amount = limit;
    told_n[1] = price;
    return 1;
}

static void do_it(void)
{
    most = amount;
    if (!out) {
        quiet = 1;                                                  /* (ui.c shows it) */
        press(KEY_LOAD);
        quiet = 0;
    } else if (in_europe)
        sell_one(from);
    else
        empty_hold(from);
    most = 200;
}

static void ask(void)
{
    static uint8_t row;

    box();
    if (in_europe)
        row = tell(1, out ? T_HOWMUCH5 : T_HOWMUCH4);
    else
        row = tell(1, out ? T_HOWMUCH2 : T_HOWMUCH1);
    small_line(row + 1, "Amount: ", GOLD);
    para_num(amount);
    para_add("_");
    small_end();
    para_text(23, "Type the amount, then press Enter (Esc: none)");
}

uint8_t amount_key(uint8_t key) __banked
{
    static uint16_t n;

    if (key == K_ENTER || key == K_ESC) {
        naming = box_up = 0;
        if (key == K_ENTER && amount)
            do_it();
        return 1;
    }
    picking = key;                                                  /* (0: the whole box for the first time) */
    if (!key)
        fresh = 1;
    else {
        if (key == K_DELETE || key == K_LEFT)
            amount /= 10;
        else {
            if (key < '0' || key > '9') {
                picking = 0;
                return 0;
            }
            if (fresh)
                amount = 0;
            n = (uint16_t)amount * 10 + key - '0';
            amount = n > limit ? limit : n;
        }
        fresh = 0;
    }
    gold_top = 255;
    box_begin();
    do
        ask();
    while (box_again());
    ask();
    box_done();
    picking = 0;
    return 0;
}

/* ---- over the menu of jobs: "Select Profession (Master Distiller)" ---- */
static uint8_t title_x;

static void to_title(const char *s)
{
    while (*s)
        title_x = wood_put(title_x, 1, *s++, WHITE);
}

void job_title(uint8_t x, uint8_t spec) __banked
{
    static char name[28];
    static uint8_t n;

    for (n = 0; n < 24; n++) {
        name[n] = expert_letter(spec, n);
        if (!name[n])
            break;
    }
    name[n] = 0;
    if (name[n - 1] == 'n')                                         /* the table has them all, and one: statesmen, fishermen */
        name[n - 2] = 'a';
    else if (name[n - 1] == 's') {
        name[n - 1] = 0;
        if (name[n - 2] == 'e' && name[n - 3] == 'i') {             /* missionaries */
            name[n - 3] = 'y';
            name[n - 2] = 0;
        }
    }
    title_x = x;
    to_title("Select Profession (");
    to_title(name);
    to_title(")");
}
