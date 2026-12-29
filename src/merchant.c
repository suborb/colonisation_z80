/* The player's ships and wagon trains in the towns of the other powers.  The rules are in tools/merchants.py: tools/play_check.py compares this with it.
   In code bank G (bank 35).  Only `barter`, which screen it is, is in the main memory: a quarrel or a bargain cannot be saved half way. */
#include "game.h"
#include "visit.h"
#include "texts.h"

uint8_t barter;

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

static const char *const sovereign[4] = { "our Queen", "our King", "the Pope", "our Stadtholder" };

static void lot(uint16_t n, uint8_t good)
{
    para_num(n);
    para_add(" ");
    para_add(good_name[good]);
}

void draw_barter(void) __banked
{
    char name[33];
    static uint8_t i, n, h;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    name[put_colony_name(name, 0, m_town)] = 0;
    para_text(0, name);
    para_text(1, nation_name[cnation[m_town]]);
    if (barter == NOT_NOW) {
        tell(3, T_TRADEATWAR);
        para_text(23, go_hint);
        return;
    }
    speaker(MAYORS + home_of(cnation[m_town]));
    told_n[0] = m_tons;
    told_s[0] = good_name[m_good];
    if (barter == WARES) {
        tell(3, T_TRADEWHICH);
        n = wares();
        for (i = 0; i <= n; i++) {
            small_line(8 + 2 * i, "", i == m_pick ? GOLD : BG_HEAD);
            if (i == n)
                para_add("Leave");
            else {
                h = hold_of(m_unit, i);
                lot(hold_tons[h], hold_good[h]);
            }
            small_end();
        }
    } else if (barter == DEAL) {
        told_n[0] = m_swap_tons;
        told_s[0] = good_name[m_swap];
        told_n[1] = m_tons;
        told_s[1] = good_name[m_good];
        told_n[2] = m_cash;
        if (m_swap_tons && m_cash)
            tell(3, T_TRADEWITH);
        else {                                          /* (the Amiga's text is for both) */
            para(3);
            para_add("\"We will give you ");
            if (m_cash) {
                para_num(m_cash);
                para_add(" gold");
            } else
                lot(m_swap_tons, m_swap);
            para_add(" in exchange for your ");
            lot(m_tons, m_good);
            para_add(".  Is this satisfactory?\"");
            para_end();
        }
        para_width = 62;                                /* (below the portrait) */
        for (i = 0; i < 3; i++)
            if (i == REFUSE || (i == SWAP ? m_swap_tons : m_cash))
                tell_line(12 + 2 * i, T_TRADEWITH, i + 1, m_pick == i ? GOLD : BG_HEAD);
    } else if (barter == NO_WANT)
        tell(3, T_TRADENOWANT);
    else if (barter == NO_CARGO)
        tell(3, T_TRADENOCARGO);
    else {
        told_s[0] = sovereign[home_of(cnation[m_town])];
        para_text(tell(3, T_TRADEMERCANTILISM) + 1, "(Jan de Witt would change that.)");
    }
    para_text(23, barter <= DEAL ? choose_hint : go_hint);
}
