/* What the King does besides taxes, and the other powers' independence.  The rules and where they come from are in tools/king.py: tools/play_check.py compares this with it.
   In code bank I (bank 37), with its screens; its variable is in the main memory, as other banks ask about it. */
#include "game.h"
#include "tribes.h"

uint8_t crown[5];

#pragma codeseg BANK_37
#pragma constseg BANK_37
#pragma bssseg BANK_37

#define SOLDIER 1
#define CARAVEL 13
#define PRIVATEER 16
#define FRIGATE 17
#define VETERAN 21
#define FRANKLIN 19
#define COOL 30
#define FOUNDERS 10
#define UTRECHT 109
#define FIRST_WAR 50

extern uint8_t t_third, t_town, t_good; /* powers.c */

static uint8_t folk_of(uint8_t n)                       /* a power's people in towns (255: or more) */
{
    static uint8_t k;
    static uint16_t all;

    all = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == n)
            all += cpop[k];
    return all > 255 ? 255 : all;
}

static uint8_t tell(uint8_t what, uint8_t them, uint16_t n, uint8_t third)
{
    talk = what;
    t_them = them;
    t_say = 0;
    t_gold = n;
    t_third = third;
    return 1;
}

static uint8_t lost_frigate(void)
{
    static uint8_t i;

    i = crown[3];
    if (!i || (utype[i - 1] == FRIGATE && unation[i - 1] == PLAYER))
        return 0;
    crown[3] = 0;
    i = 1 + rnd() % 3;
    if (i > tax)
        i = tax;
    tax -= i;
    return i ? tell(MERCY, 0, i, 0) : 0;
}

static uint8_t offer_navy(void)
{
    static uint8_t i, best, prey;

    if ((turn & 3) != 3 || turn < crown[4])
        return 0;
    best = prey = 0;
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER) {
            if (is_ship(utype[i]) && utype[i] > best)
                best = utype[i];
        } else if (unation[i] < 4 && ux[i] < OFF_MAP && (utype[i] == PRIVATEER || (utype[i] == FRIGATE && pact_of(PLAYER, unation[i]) == WAR)))
            prey = 1;
    if (!best || best >= PRIVATEER || !prey || rnd() & 1)
        return 0;
    crown[4] = turn + COOL;
    return tell(NAVY, 0, 0, 0);
}

static uint8_t sends_to_war(void)
{
    static uint8_t n, i, k, men;

    if (turn < FIRST_WAR || (turn & 15) != 8 || has_father(FRANKLIN) || rnd() & 3)
        return 0;
    n = rnd() % 3;
    for (i = 0; i < 3; i++) {
        if (++n > 3)
            n = 1;
        if (pact[n - 1] == PEACE && !(FREED >> n & 1) && folk_of(n))
            break;
    }
    if (i == 3)
        return 0;
    men = 3 - (DIFFICULTY >> 1);
    set_pact(PLAYER, n, WAR);
    gold += 100 * (5 - DIFFICULTY);
    k = 255;
    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER && (k == 255 || cpop[i] > cpop[k]))
            k = i;
    if (k != 255)
        for (i = 0; i < men; i++)
            new_unit(SOLDIER, cx[k], cy[k], VETERAN);
    return tell(NEW_WAR, n, 100 * (5 - DIFFICULTY), men);
}

static void at_peace(uint8_t n)
{
    static uint8_t m, p;

    for (m = 0; m < 4; m++)
        if (m != n) {
            set_pact(n, m, PEACE);
            p = m ? n + m : n - 1;                      /* (which pair they are) */
            pact_until[p] = 255;
        }
}

static uint8_t succession(void)
{
    static uint8_t n, i, weak, strong, folk[4];

    if (crown[2] || turn < UTRECHT || rebels < 50 || rnd() & 15)
        return 0;
    weak = strong = 0;
    for (n = 1; n < 4; n++) {
        folk[n] = FREED >> n & 1 ? 0 : folk_of(n);
        if (folk[n] && (!weak || folk[n] < folk[weak]))
            weak = n;
    }
    for (n = 1; n < 4; n++)
        if (n != weak && folk[n] && (!strong || folk[n] > folk[strong]))
            strong = n;
    if (!strong)
        return 0;
    crown[2] = 1;
    for (i = 0; i < nc; i++)
        if (cnation[i] == weak)
            cnation[i] = strong;
    for (i = 0; i < nu; i++)
        if (unation[i] == weak)
            unation[i] = strong;
    call_in(3, missions_to, strong << 4 | weak, 8);
    for (i = 0; i < 8; i++)
        if ((tribe_foe[i] & 3) == weak)
            tribe_foe[i] += strong - weak;
    pay_in(strong, purse[weak]);
    purse[weak] = 0;
    at_peace(weak);
    return tell(CEDED, weak, 0, strong);
}

static uint8_t next_free(uint8_t n)                     /* does power n become independent? */
{
    static uint8_t k, people, need, near_it;
    static uint16_t all;

    if (!n || turn < 100 || FREED >> n & 1)
        return 0;
    people = folk_of(n);
    if (!people)
        return 0;
    all = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == n)
            all += (uint16_t)cpop[k] * call_in(0, rebels_in, k, 8);
    all /= 100;
    k = 2 * (uint16_t)(turn - 100) / 5;
    all += (uint16_t)people * k / 100;
    need = (people >> 1) + FOUNDERS;
    t_town = people;
    t_good = need;
    if (all >= need) {
        FREED |= 1 << n;
        at_peace(n);
        return tell(GRANTED, n, 0, 0);
    }
    near_it = all >= (uint16_t)need * 3 >> 2;
    if (near_it == (NEARLY >> n & 1))
        return 0;
    NEARLY ^= 1 << n;
    return tell(near_it ? MIGHT : LESS, n, all, 0);
}

void king_turn(void)                                    /* after the powers have talked, if none has */
{
    if (turn >= UTRECHT && !rebellion && !folk_of(PLAYER))
        last_turn = 0;                                  /* (without a town the game ends from 1600 on) */
    if (talk || rebellion > 1 || next_free(turn & 3) || rebellion)
        return;
    if (!lost_frigate() && !offer_navy() && !sends_to_war())
        succession();
}

void king_key(void)                                     /* the player has read it, or answered */
{
    if (talk == NAVY && !t_say)
        crown[3] = new_unit(FRIGATE, IN_PORT, 0, NO_SPECIALTY);
}

static void put(uint8_t row, const char *a, const char *b, const char *c, uint8_t paper)
{
    char line[32];

    blank(line, 32);
    put_str(line, put_str(line, put_str(line, 1, a), b), c);
    show_on(0, row, line, 32, BLACK, paper);
}

static void count(uint8_t row, const char *a, uint16_t n, const char *b)
{
    char line[32];

    blank(line, 32);
    put_str(line, put_num(line, put_str(line, 1, a), n), b);
    show_on(0, row, line, 32, BLACK, BG_HEAD);
}

void draw_king(void)
{
    static const char *they;

    they = nation_name[t_them];
    plat_fill(0, 0, 0, 192, BG_HEAD);
    if (talk < CEDED)
        put(0, "Word from our King", "", "", BG_HEAD);
    else
        put(0, "News from Europe", "", "", BG_HEAD);
    if (talk == NEW_WAR) {
        put(3, "\"The arrogance of ", they, "", BG_HEAD);
        put(4, "has forced us to declare war.", "", "", BG_HEAD);
        put(5, "Your peace with them is over.", "", "", BG_HEAD);
        put(6, "Teach them a lesson!\"", "", "", BG_HEAD);
        count(9, "He gives us ", t_gold, " gold, and");
        count(10, "", t_third, " of our veterans.");
    } else if (talk == NAVY) {
        put(3, "\"Enemy warships are preying on", "", "", BG_HEAD);
        put(4, "your undefended ships.  Shall", "", "", BG_HEAD);
        put(5, "we send you a frigate?\"", "", "", BG_HEAD);
        put(12, " Yes, I fear it is necessary.", "", "", t_say ? BG_HEAD : GOLD);
        put(14, " No, we defend ourselves.", "", "", t_say ? GOLD : BG_HEAD);
        put(16, "(She will wait in Europe.)", "", "", BG_HEAD);
    } else if (talk == MERCY) {
        put(3, "\"We regret the loss of our", "", "", BG_HEAD);
        put(4, "frigate, and lower your tax.", "", "", BG_HEAD);
        count(6, "It falls by ", t_gold, "%");
        count(7, "to ", tax, "%.\"");
    } else if (talk == CEDED) {
        put(3, "The War of the Spanish", "", "", BG_HEAD);
        put(4, "Succession is over.", "", "", BG_HEAD);
        put(6, they, ", ravaged by war,", "", BG_HEAD);
        put(7, "cedes all its possessions in", "", "", BG_HEAD);
        put(8, "the New World to", "", "", BG_HEAD);
        put(9, nation_name[t_third], ".", "", BG_HEAD);
    } else if (talk == GRANTED) {
        put(3, "The colonies of ", they, "", BG_HEAD);
        put(4, "are independent!", "", "", BG_HEAD);
        put(6, "The new republic makes peace", "", "", BG_HEAD);
        put(7, "with everybody.", "", "", BG_HEAD);
    } else {
        put(3, talk == MIGHT ? "The King may soon grant" : "Fewer want independence in", "", "", BG_HEAD);
        put(4, talk == MIGHT ? "independence to the colonies of" : "the colonies of", "", "", BG_HEAD);
        put(5, they, talk == MIGHT ? "!" : ".", "", BG_HEAD);
        count(7, "", t_gold, " colonists are for it");
        count(8, "out of ", t_town, ".  It takes");
        count(9, "", t_good, ".");
    }
    put(23, talk == NAVY ? "W, X: choose    B: do it" : "B: go on", "", "", BG_HEAD);
}
