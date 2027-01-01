/* What the King does besides taxes, and the other powers' independence.  The rules and where they come from are in tools/king.py: tools/play_check.py compares this with it.
   In code bank I (bank 37), with its screens; its variable is in the main memory, as other banks ask about it. */
#include "plat.h"
#include "game.h"
#include "tribes.h"
#include "texts.h"

uint8_t crown[5];

#pragma codeseg BANK_37
#pragma constseg BANK_37
#pragma bssseg BANK_37

#define SOLDIER 1
#define PRIVATEER 16
#define FRIGATE 17
#define VETERAN 21
#define FRANKLIN 19
#define NEAR 5
#define FRIGATE_TAX 10
#define UTRECHT 109
#define FIRST_WAR 800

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

/* the player refuses: up to 100 tons are lost, as many bells rung, the tax is as before and Europe will not trade the good */
void hold_party(void) __banked
{
    static uint16_t n, bells, cap;

    load_colony(party_col);
    n = stock(party_good);
    if (n > 100)
        n = 100;
    add_stock(party_good, -(int16_t)n);
    bells = get16(R_BELLS) + n;
    cap = get16(R_BELLS_CAP);
    put16(R_BELLS, bells > cap ? cap : bells);
    save_colony();
    tax -= tax_rise;
    boycott |= (uint16_t)1 << party_good;
    note(EV_PARTY, party_good);
    ev_col = party_col;
    news = 1;
}

static uint8_t beside(uint8_t i, uint8_t k)             /* unit i is near town k */
{
    return (uint8_t)(ux[i] - cx[k] + NEAR) <= 2 * NEAR && (uint8_t)(uy[i] - cy[k] + NEAR) <= 2 * NEAR;
}

static uint8_t offer_navy(void)
{
    static uint8_t i, k, near_it, all;

    if (TICK & 7)
        return 0;
    all = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER) {
            near_it = 0;
            for (i = 0; i < nu; i++)
                if (utype[i] == FRIGATE || utype[i] == PRIVATEER) {
                    if (!unation[i]) {
                        if (utype[i] == FRIGATE)
                            return 0;
                    } else if (unation[i] < 4 && beside(i, k))
                        near_it |= utype[i] == FRIGATE ? 4 : 1;         /* (one frigate is enough) */
                }
            all += near_it;
        }
    return all > 3 ? report(NAVY, 0, 0, 0) : 0;
}

static uint8_t sends_to_war(void)
{
    static uint8_t n, friends, men;
    static uint16_t sum, most;

    if (turn * (DIFFICULTY + 2) < FIRST_WAR || tax_turn() || has_father(FRANKLIN))
        return 0;
    friends = 0;
    for (n = 1; n < 4; n++)
        if (!(FREED >> n & 1)) {
            if (pact[n - 1] == WAR)
                return 0;
            if (pact[n - 1] == PEACE)
                friends++;
        }
    if (!friends || rnd() % (81 - 20 * friends) > DIFFICULTY)
        return 0;
    do
        n = rnd() & 3;
    while (!n || pact[n - 1] != PEACE || FREED >> n & 1);
    sum = out_armed(n);
    men = (sum >> 3) + 1;
    if (men > 6 - DIFFICULTY)
        men = 6 - DIFFICULTY;
    sum = 100 * (DIFFICULTY + 1) + 25 * sum;
    most = 500 * (5 - DIFFICULTY);
    if (sum > most)
        sum = most;
    set_pact(PLAYER, n, WAR);
    gold += sum;
    for (friends = 0; friends < men; friends++)
        new_unit(SOLDIER, IN_PORT, 0, VETERAN);
    return report(NEW_WAR, n, sum, men);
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

void cede(uint8_t weak, uint8_t strong) __banked        /* as we declare our independence */
{
    static uint8_t i;

    crown[2] |= 1;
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
    report(CEDED, weak, 0, strong);
}

static uint16_t all;

uint16_t rebels_of(uint8_t n) __banked                   /* how many of power n's people are for independence */
{
    static uint8_t k;

    all = 0;
    for (k = 0; (k = plat_find(cnation, n, k, nc)) != 255; k++)
        all += (uint16_t)cpop[k] * rebels_in(k);
    return all / 100;
}

static uint8_t next_free(uint8_t n)                     /* does power n become independent? */
{
    static uint8_t k, people, need, at;

    if (!n || turn < 100 || FREED >> n & 1)
        return 0;
    people = folk_of(n);
    if (!people)
        return 0;
    k = turn > 350 ? 100 : 2 * (turn - 100) / 5;
    all = rebels_of(n) + (uint16_t)people * k / 100;
    if (all > 100)
        all = 100;
    need = 40 + 10 * (4 - DIFFICULTY);
    t_town = people;
    t_good = need;
    if (all >= need) {
        FREED |= 1 << n;
        at_peace(n);
        return report(GRANTED, n, 0, 0);
    }
    at = n == 1 ? 1 : n + 1;                            /* (crown[]: how many we were last told of) */
    k = all;
    if (k >= need - 20 && k > crown[at])
        n = report(MIGHT, n, k, 0);
    else if (k + 5 < crown[at])
        n = report(LESS, n, k, 0);
    else
        return 0;
    crown[at] = k;
    return n;
}

void king_turn(void) __banked                                    /* after the powers have talked, if none has */
{
    if (turn >= UTRECHT && !rebellion && !folk_of(PLAYER))
        going = 0;                                      /* (without a town the game ends from 1600 on) */
    if (!talk && !rebellion && !next_free(TICK & 3) && !offer_navy())
        sends_to_war();
}

void king_key(void)                                     /* the player has read it, or answered */
{
    if (talk == NAVY && !t_say) {                       /* (she sails at once) */
        new_unit(FRIGATE, TO_AMERICA, 1, NO_SPECIALTY);
        raise_tax(FRIGATE_TAX);
    }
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
