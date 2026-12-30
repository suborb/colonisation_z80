/* What the King does besides taxes, and the other powers' independence.  The rules and where they come from are in tools/king.py: tools/play_check.py compares this with it.
   In code bank I (bank 37), with its screens; its variable is in the main memory, as other banks ask about it. */
#include "game.h"
#include "tribes.h"
#include "texts.h"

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

static uint8_t report(uint8_t what, uint8_t them, uint16_t n, uint8_t third)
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
    return i ? report(MERCY, 0, i, 0) : 0;
}

static uint8_t offer_navy(void)
{
    static uint8_t i, best, prey;

    if ((TICK & 3) != 3 || (uint8_t)(turn >> 2) < crown[4])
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
    crown[4] = (turn + COOL) >> 2;
    return report(NAVY, 0, 0, 0);
}

static uint8_t sends_to_war(void)
{
    static uint8_t n, i, k, men;

    if (turn < FIRST_WAR || (TICK & 15) != 8 || has_father(FRANKLIN) || rnd() & 3)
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
    return report(NEW_WAR, n, 100 * (5 - DIFFICULTY), men);
}

static void at_peace(uint8_t n)
{
    static uint8_t m, p;

    for (m = 0; m < 4; m++)
        if (m != n) {
            set_pact(n, m, PEACE);
            p = m ? n + m : n - 1;                      /* (which pair they are) */
            pact_until[p] = NEVER;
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
    missions_to(strong << 4 | weak);
    for (i = 0; i < 8; i++)
        if ((tribe_foe[i] & 3) == weak)
            tribe_foe[i] += strong - weak;
    pay_in(strong, purse[weak]);
    purse[weak] = 0;
    at_peace(weak);
    return report(CEDED, weak, 0, strong);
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
            all += (uint16_t)cpop[k] * rebels_in(k);
    all /= 100;
    k = turn > 350 ? 100 : 2 * (turn - 100) / 5;
    all += (uint16_t)people * k / 100;
    need = (people >> 1) + FOUNDERS;
    t_town = people;
    t_good = need;
    if (all >= need) {
        FREED |= 1 << n;
        at_peace(n);
        return report(GRANTED, n, 0, 0);
    }
    near_it = all >= (uint16_t)need * 3 >> 2;
    if (near_it == (NEARLY >> n & 1))
        return 0;
    NEARLY ^= 1 << n;
    return report(near_it ? MIGHT : LESS, n, all, 0);
}

void king_turn(void) __banked                                    /* after the powers have talked, if none has */
{
    if (turn >= UTRECHT && !rebellion && !folk_of(PLAYER))
        going = 0;                                      /* (without a town the game ends from 1600 on) */
    if (talk || rebellion > 1 || next_free(TICK & 3) || rebellion)
        return;
    if (!lost_frigate() && !offer_navy() && !sends_to_war())
        succession();
}

void king_key(void)                                     /* the player has read it, or answered */
{
    if (talk == NAVY && !t_say)
        crown[3] = new_unit(FRIGATE, IN_PORT, 0, NO_SPECIALTY);
}

void draw_king(void)
{
    box();
    para_text(0, talk < CEDED ? "Word from our King" : "News from Europe");
    if (talk >= CEDED && talk != GRANTED)
        speaker(GENTLEMAN);
    told_n[0] = t_gold;
    told_s[0] = country_of(t_them);
    if (talk == NEW_WAR) {
        told_s[2] = people_of(t_them);
        told_n[1] = t_third;
        tell(3, T_KINGNEWWAR);
    } else if (talk == NAVY) {
        told_s[2] = people_of(PLAYER);
        tell(3, T_KINGFRIGATE);
        tell_line(12, T_KINGFRIGATE, 1, t_say ? BG_HEAD : GOLD);
        tell_line(14, T_KINGFRIGATE, 2, t_say ? GOLD : BG_HEAD);
        para(17);
        para_add("(She will wait for us in Europe.)");
        para_end();
    } else if (talk == MERCY) {
        told_s[2] = unit_name[FRIGATE];
        told_n[1] = tax;
        tell(3, T_KINGMERCY);
    } else if (talk == CEDED) {
        if (home_of(t_them) == 3)
            told_s[0] = "The Netherlands";              /* (it begins a sentence) */
        told_s[1] = "all it has";
        told_s[2] = people_of(t_third);
        told_s[3] = people_of(t_them);
        tell(3, T_SUCCESSION);
    } else if (talk == GRANTED) {
        told_s[1] = "its colonies";
        tell(3, T_OTHERGRANTED);
    } else {
        told_s[1] = people_of(t_them);
        told_n[1] = t_town;
        told_n[2] = t_good;
        tell(3, talk == MIGHT ? T_OTHERMIGHT : T_OTHERLESS);
    }
    para_text(23, talk == NAVY ? choose_hint : go_hint);
}
