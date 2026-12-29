/* The player's ships and wagon trains in the towns of the other powers.  The rules are in tools/merchants.py: tools/play_check.py compares this with it.
   In code bank G (bank 35).  Only `barter`, which screen it is, is in the main memory: a quarrel or a bargain cannot be saved half way. */
#include "game.h"
#include "visit.h"

uint8_t barter;

/* a line of a screen: words, a number (0: none) and words */
void words(uint8_t row, const char *a, uint16_t n, const char *b, const char *c, uint8_t paper)
{
    char line[32];
    uint8_t p;

    blank(line, 32);
    p = put_str(line, 1, a);
    if (n)
        p = put_num(line, p, n);
    p = put_str(line, p, b);
    put_str(line, p, c);
    show_on(0, row, line, 32, BLACK, paper);
}

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35

#define DE_WITT 4                       /* a father */
#define WAGON 12
#define WARES 1                         /* barter */
#define DEAL 2
#define NO_WANT 3
#define NO_CARGO 4
#define NOT_NOW 5
#define FORBIDDEN 6
#define SWAP 0
#define CASH 1
#define REFUSE 2
#define KEEP 20
#define LEAST 10

uint8_t m_unit, m_town, m_pick, m_hold, m_good, m_tons, m_swap, m_swap_tons;
uint16_t m_cash;

static uint8_t wares(void)                              /* how many holds of the trader have something in them */
{
    static uint8_t i, n;

    n = 0;
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == m_unit)
            n++;
    return n;
}

uint8_t enter_market(uint8_t i, uint8_t d) __banked              /* does a step that way take a trader to a foreign town? */
{
    m_town = colony_at(ux[i] + DX[d], uy[i] + DY[d]);
    if (!umoves[i] || utype[i] < WAGON || utype[i] > 18 || m_town == 255 || !cnation[m_town] || cnation[m_town] > 3)
        return 0;
    m_unit = i;
    m_pick = 0;
    barter = pact_of(PLAYER, cnation[m_town]) != PEACE ? NOT_NOW : !has_father(DE_WITT) ? FORBIDDEN : wares() ? WARES : NO_CARGO;
    return 1;
}

static void bargain(void)                               /* what they offer for hold m_hold */
{
    static uint8_t g, n, ask;
    static uint16_t value, best, most;
    static int16_t over;

    g = hold_of(m_unit, m_hold);
    m_good = hold_good[g];
    m_tons = hold_tons[g];
    m_cash = 0;
    m_swap = m_swap_tons = m_pick = 0;
    barter = NO_WANT;
    load_colony(m_town);
    if (stock(m_good) >= 100 + 100 * (int16_t)rec[R_WAREHOUSES])
        return;
    value = price[m_good];
    if (stock(m_good) < KEEP)
        value += value >> 1;
    value *= m_tons;
    m_cash = purse[cnation[m_town]];
    if (m_cash > value)
        m_cash = value;
    best = 0;
    for (g = 0; g < 16; g++) {
        over = stock(g) - KEEP;
        if (g == m_good || over < LEAST)
            continue;
        ask = price[g] + 1;
        most = value / ask;
        n = over > 100 ? 100 : over;
        if (most < n)
            n = most;
        most = (uint16_t)n * ask;
        if (n >= LEAST && most > best) {
            best = most;
            m_swap = g;
            m_swap_tons = n;
        }
    }
    if (m_cash || m_swap_tons) {
        barter = DEAL;
        m_pick = m_swap_tons ? SWAP : CASH;
    }
}

static void strike(void)                                /* the bargain is made */
{
    static uint8_t h;

    h = hold_of(m_unit, m_hold);
    load_colony(m_town);
    add_stock(m_good, m_tons);
    if (m_pick == SWAP) {
        add_stock(m_swap, -(int16_t)m_swap_tons);
        hold_good[h] = m_swap;
        hold_tons[h] = m_swap_tons;
    } else {
        for (nhold--; h < nhold; h++) {
            hold_ship[h] = hold_ship[h + 1];
            hold_good[h] = hold_good[h + 1];
            hold_tons[h] = hold_tons[h + 1];
        }
        purse[cnation[m_town]] -= m_cash;
        gold += m_cash;
    }
    save_colony();
    umoves[m_unit] = 0;
}

void barter_key(uint16_t keys) __banked
{
    static uint8_t n, go;

    go = keys & (KEY_BUILD | KEY_OPEN) ? 1 : 0;
    if (barter == WARES) {
        n = wares();
        if (keys & DIR_S)
            m_pick = m_pick == n ? 0 : m_pick + 1;
        else if (keys & DIR_N)
            m_pick = m_pick ? m_pick - 1 : n;
        else if (go) {
            if (m_pick == n)
                barter = 0;
            else {
                m_hold = m_pick;
                bargain();
            }
        }
    } else if (barter == DEAL) {
        if (keys & (DIR_N | DIR_S))
            do
                m_pick = (m_pick + (keys & DIR_S ? 1 : 2)) % 3;
            while (m_pick != REFUSE && !(m_pick == SWAP ? m_swap_tons : m_cash));
        else if (go) {
            if (m_pick != REFUSE)
                strike();
            m_pick = 0;
            barter = wares() ? WARES : 0;
        }
    } else if (go) {
        m_pick = 0;
        barter = barter == NO_WANT ? WARES : 0;
    }
}

void draw_barter(void) __banked
{
    char line[32];
    static uint8_t i, n, h;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    blank(line, 32);
    put_colony_name(line, 1, m_town);
    show_on(0, 0, line, 32, BLACK, BG_HEAD);
    words(1, nation_name[cnation[m_town]], 0, "", "", BG_HEAD);
    if (barter == WARES) {
        words(3, "What do you offer them?", 0, "", "", BG_HEAD);
        n = wares();
        for (i = 0; i < n; i++) {
            h = hold_of(m_unit, i);
            words(8 + 2 * i, " ", hold_tons[h], " ", good_name[hold_good[h]], i == m_pick ? GOLD : BG_HEAD);
        }
        words(8 + 2 * n, " Leave", 0, "", "", m_pick == n ? GOLD : BG_HEAD);
    } else if (barter == DEAL) {
        words(3, "For your ", m_tons, " ", good_name[m_good], BG_HEAD);
        words(4, "they offer:", 0, "", "", BG_HEAD);
        if (m_swap_tons)
            words(8, " ", m_swap_tons, " ", good_name[m_swap], m_pick == SWAP ? GOLD : BG_HEAD);
        if (m_cash)
            words(10, " ", m_cash, " gold", "", m_pick == CASH ? GOLD : BG_HEAD);
        words(12, " Do you take us for fools?", 0, "", "", m_pick == REFUSE ? GOLD : BG_HEAD);
    } else if (barter == NO_WANT) {
        words(3, "\"We are not interested in your", 0, "", "", BG_HEAD);
        words(4, "", m_tons, " ", good_name[m_good], BG_HEAD);
        words(5, "Come back with something else.\"", 0, "", "", BG_HEAD);
    } else if (barter == NO_CARGO) {
        words(3, "\"You have brought nothing to", 0, "", "", BG_HEAD);
        words(4, "trade with us.\"", 0, "", "", BG_HEAD);
    } else if (barter == NOT_NOW) {
        words(3, "Traders cannot enter the towns", 0, "", "", BG_HEAD);
        words(4, "of a power we are at war with,", 0, "", "", BG_HEAD);
        words(5, "or have not met.", 0, "", "", BG_HEAD);
    } else {
        words(3, "\"Our King has ordered us not to", 0, "", "", BG_HEAD);
        words(4, "trade with foreign merchants.\"", 0, "", "", BG_HEAD);
        words(6, "(Jan de Witt would change that.)", 0, "", "", BG_HEAD);
    }
    words(23, barter <= DEAL ? choose_hint : go_hint, 0, "", "", BG_HEAD);
}
