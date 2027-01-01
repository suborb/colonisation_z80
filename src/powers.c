/* Peace and war between the European powers, and the screen where they talk to the player.  The rules and where they come from are in tools/powers.py: tools/play_check.py compares this with it.
   In code bank I (bank 37), with its screen; what the other files ask about it (at_war ...) and its variables are in the main memory. */
#include "game.h"
#include "texts.h"

uint8_t pact[6], talk, t_them, t_say;
uint16_t pact_until[6], t_gold;

static uint8_t pair(uint8_t a, uint8_t b) { return a && b ? a + b : a + b - 1; }

uint8_t pact_of(uint8_t a, uint8_t b)
{
    if ((a == KING && b == PLAYER) || (b == KING && a == PLAYER))
        return WAR;
    return a == b || a > 3 || b > 3 ? STRANGERS : pact[pair(a, b)];
}

uint8_t embattled(uint8_t n)
{
    uint8_t m;

    for (m = 0; m < 4; m++)
        if (pact_of(n, m) == WAR)
            return 1;
    return 0;
}

void set_pact(uint8_t a, uint8_t b, uint8_t what)
{
    a = pair(a, b);
    pact[a] = what;
    pact_until[a] = turn + TRUCE;
}

void pay_in(uint8_t n, uint16_t money)                  /* to a rival's purse */
{
    purse[n] = purse[n] > FULL_PURSE - money || money > FULL_PURSE ? FULL_PURSE : purse[n] + money;
}

#pragma codeseg BANK_37
#pragma constseg BANK_37
#pragma bssseg BANK_37
#define SOME
#define USES_ATTACK_OF
#include "combat_tab.h"
#include "tribe_text.h"
#include "tribes.h"

#define CONT_ARMY 9
#define CONT_CAVALRY 7
#define ARTILLERY 11
#define PRIVATEER 16
#define VETERAN 21
#define G_LAST 16

uint8_t t_firm, t_third, t_town, t_good, t_village;     /* do they demand it, or request; the third power (or which mercenaries); the town and the good; the village */
static const char *const folk[8] = { TRIBE_WORDS };

static const uint8_t pair_a[6] = { 0, 0, 0, 1, 1, 2 }, pair_b[6] = { 1, 2, 3, 2, 3, 3 };

static uint8_t close(uint8_t a, uint8_t b)              /* is a unit of one near a town of the other? */
{
    static uint8_t i, k, n, x, y;

    for (i = 0; i < nu; i++) {
        n = unation[i];
        if (n != a && n != b)
            continue;
        n = n == a ? b : a;
        x = ux[i] + CLOSE;
        y = uy[i] + CLOSE;
        if (ux[i] >= OFF_MAP)
            continue;
        for (k = 0; k < nc; k++)
            if (cnation[k] == n && (uint8_t)(x - cx[k]) <= 2 * CLOSE && (uint8_t)(y - cy[k]) <= 2 * CLOSE)
                return 1;
    }
    return 0;
}

static uint8_t home_with(uint8_t kind, uint8_t b)       /* the player's soldiers and guns beside the towns of b (SIEGE), or privateers at sea (PIRATES): are there any?  `b` 255: send them to Europe */
{
    static uint8_t i, j, k, any, t, x, y, power;

    any = 0;
    power = b == 255 ? t_them : b;
    for (i = 0; i < nu; i++) {
        t = utype[i];
        x = ux[i];
        y = uy[i];
        if (unation[i] != PLAYER || x >= OFF_MAP || colony_at(x, y) != 255)
            continue;
        if (kind == PIRATES) {
            if (t != PRIVATEER)
                continue;
        } else {
            if (t >= 13 || attack_of[t] < 2 || uboard[i])
                continue;
            for (k = 0; k < nc; k++)
                if (cnation[k] == power && (uint8_t)(cx[k] - x + 1) < 3 && (uint8_t)(cy[k] - y + 1) < 3)
                    break;
            if (k == nc)
                continue;
        }
        any = 1;
        if (b != 255)
            continue;
        for (j = 0; j < nu; j++)
            if (j == i || uboard[j] == i + 1) {
                ux[j] = IN_PORT;
                uy[j] = umoves[j] = uboard[j] = 0;
                uflag[j] &= ~FORT;
            }
    }
    return any;
}

static uint8_t treaty_with_foe(uint8_t b)               /* are we at peace with somebody they fight? */
{
    static uint8_t c;

    for (c = 1; c < 4; c++)
        if (c != b && pact_of(b, c) == WAR && pact_of(PLAYER, c) == PEACE) {
            talk = APOSTATES;
            t_third = c;
            return 1;
        }
    return 0;
}

static uint8_t grievance(uint8_t b)
{
    t_firm = 1;
    if (home_with(SIEGE, b))
        talk = SIEGE;
    else if (home_with(PIRATES, b))
        talk = PIRATES;
    else
        return treaty_with_foe(b);
    return 1;
}

static void hirelings(void)                             /* which, and what they cost */
{
    t_third = range(0, (4 - DIFFICULTY) >> 1);          /* (the infantry, less 2; and 8 for a gun, else cavalry) */
    t_gold = (200 * DIFFICULTY + 600 + 100 * (uint16_t)range(0, 6)) * (t_third + 4);
    if (range(0, 1))
        t_third |= 8;
}

static void friendly(uint8_t b)
{
    static uint8_t v, t;

    t_firm = 0;
    if (treaty_with_foe(b))
        return;
    for (v = 0; v < nv; v++) {
        t = wtribe[v];
        if (wx[v] != 255 && tribe_foe[t] && (tribe_foe[t] & 3) == b && !(tribe_foe[MAD] >> t & 1)) {
            talk = HEATHENS;
            t_village = v;
            return;
        }
    }
}

static uint8_t wants_stuff(void)
{
    static uint8_t k, g;
    static uint16_t most;

    most = 39;
    for (k = 0; k < nc; k++) {
        if (cnation[k] != PLAYER)
            continue;
        load_colony(k);
        for (g = 1; g < G_LAST; g++)
            if (stock(g) > most) {
                most = stock(g);
                t_town = k;
                t_good = g;
            }
    }
    if (most < 40 || rnd() & 1)
        return 0;
    talk = STUFF;
    most >>= 1;
    t_gold = most > 100 ? 100 : most;
    return 1;
}

static void negotiate(uint8_t p)
{
    static uint8_t a, b, i, n, war, leads, towns;
    static int16_t power[4], people[4], more, less;

    a = pair_a[p];
    b = pair_b[p];
    towns = 0;
    for (n = 0; n < 4; n++)
        power[n] = people[n] = 0;
    for (i = 0; i < nu; i++)
        if (unation[i] < 4 && utype[i] < 13 && attack_of[utype[i]] > 1)
            power[unation[i]] += attack_of[utype[i]];
    for (i = 0; i < nc; i++)
        if (cnation[i] < 4) {
            people[cnation[i]] += cpop[i];
            if (cnation[i] == PLAYER)
                towns++;
        }
    if (a) {
        more = power[a];
        less = power[b];
        if (more < less) {
            more = less;
            less = power[a];
        }
        war = turn >= 40 && (people[a] >= 8 || people[b] >= 8) && more * 2 > less * 3 && rnd() & 1;
        war = war ? WAR : PEACE;
        if (pact[p] != war)
            minor_news(war == WAR ? EV_RIVAL_WAR : EV_RIVAL_PEACE, 255, a << 2 | b);
        set_pact(a, b, war);
        return;
    }
    cut(CUT_POWERS);
    war = pact[p] == WAR;
    more = power[b] > power[0] ? power[b] - power[0] : 0;
    leads = turn >= 80 && towns > 3 && people[0] > people[1] && people[0] > people[2] && people[0] > people[3];
    t_them = b;
    t_say = 0;
    if ((!more && !leads) || power[0] > 3 * power[b] || has_father(FRANKLIN) || (!war && turn < 100 - 10 * DIFFICULTY)) {
        if (pact[p] == PEACE) {
            friendly(b);
            return;
        }
        talk = OFFER;
        if (war && power[0] > 3 * power[b]) {
            t_gold = purse[b] >> 2;
            if (t_gold > 1000)
                t_gold = 1000;
            t_gold -= t_gold % 50;
            if (t_gold)
                talk = RANSOM;
        }
        return;
    }
    if ((pact[p] == PEACE && grievance(b)) || wants_stuff())
        return;
    if (war)
        more += more;
    more = more * (DIFFICULTY + 1) >> 3;
    t_gold = (more > 400 ? 400 : more) * 50;
    if (leads && t_gold < DIFFICULTY * 200 + 100)
        t_gold = DIFFICULTY * 200 + 100;
    if (t_gold > gold)
        t_gold = gold >= 300 && t_gold < 2 * gold ? (uint16_t)gold / 50 * 50 : 0;
    if (t_gold) {
        talk = DEMAND;
        return;
    }
    if (!war)
        talk = DECLARED;
    set_pact(0, b, WAR);
}

void powers_turn(void) __banked
{
    uint8_t p = turn % 6;

    if (rebellion) {                                    /* a power that stays out of the war offers mercenaries */
        if (!talk && rebellion == 1 && (next_father == HELP || !AID_SHIPS) && !range(0, 2)) {
            hirelings();
            if (gold >= t_gold) {
                talk = MERCS;
                t_them = HIRER;
                t_say = 0;
            }
        }
        return;
    }
    if (turn >= pact_until[p] && !(p < 3 && secret(p + 1)) && close(pair_a[p], pair_b[p]))
        negotiate(p);
}

void parley(uint8_t b) __banked                                  /* a scout has gone to one of their mayors: a peace that still holds is not talked about */
{
    if (!secret(b) && (turn >= pact_until[b - 1] || pact[b - 1] != PEACE))
        negotiate(b - 1);
}

static void hire(void)                                  /* they come to the biggest town */
{
    static uint8_t k, j, best;

    best = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER && cpop[k] > best) {
            best = cpop[k];
            j = k;
        }
    new_unit(t_third & 8 ? ARTILLERY : CONT_CAVALRY, cx[j], cy[j], VETERAN);
    for (k = (t_third & 7) + 2; k; k--)
        new_unit(CONT_ARMY, cx[j], cy[j], VETERAN);
}

static void settle(void)                                /* t_say: 0 yes, 1 no */
{
    static uint8_t war;

    war = t_say;
    if (talk == HEATHENS || talk == MERCS || (talk == APOSTATES && !t_firm))
        war = 0;
    else if (talk == PIRATES && war)
        war = rnd() & 1;
    set_pact(0, t_them, war ? WAR : PEACE);
    if (t_say)
        return;
    if (talk == DEMAND || talk == MERCS)
        gold -= t_gold;
    if (talk == DEMAND)
        pay_in(t_them, t_gold);
    else if (talk == SIEGE || talk == PIRATES)
        home_with(talk, 255);
    else if (talk == HEATHENS) {
        p_village = t_village;
        p_delta = 100;                                  /* (temper(), in natives.c) */
    } else if (talk == APOSTATES)
        set_pact(0, t_third, WAR);
    else if (talk == STUFF) {
        load_colony(t_town);
        add_stock(t_good, -(int16_t)t_gold);
        save_colony();
    } else if (talk == RANSOM) {
        gold += t_gold;
        purse[t_them] -= t_gold;
    } else if (talk == MERCS)
        hire();
}

void talk_key(uint16_t keys) __banked
{
    p_delta = 0;
    if (keys & (DIR_N | DIR_S)) {
        if (talk != DECLARED)
            t_say ^= 1;
    } else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (talk > MERCS)
            king_key();
        else if (talk != DECLARED)
            settle();
        talk = 0;
    }
}

static const char *const leader[4] = { "Our Queen", "Our King", "The Pope", "Our Stadtholder" };                /* TABLE: @GREATLEADER, and @GREATLEADER2 */
static const char *const the_leader[4] = { "the Queen", "the King", "the Pope", "the Stadtholder" };
static const uint8_t matter[11] = { 0, 0, T_TRIBUTE, 0, T_PIRACY, T_SIEGES, T_HEATHEN, T_APOSTATES, T_WANTSTUFF, T_GIVECASH, T_MERCENARIES };       /* by `talk`; 0: in our own words */

void draw_talk(void) __banked
{
    char name[33];
    static uint8_t text, row, yes;

    if (talk > MERCS) {
        draw_king();
        return;
    }
    box();
    para(0);
    para_add("Word from ");
    para_add(country_of(t_them));
    para_end();
    speaker(talk == MERCS ? TROOPER : MAYORS + home_of(t_them));
    if (talk == DECLARED) {
        tell(3, T_PROVOKE);
        para_text(23, go_hint);
        return;
    }
    if (talk == OFFER) {
        para(3);
        para_add("\"Let us live side by side in peace.\"");
        para_end();
        para_width = 62;                                /* (the answers are below the portrait) */
        small_line(12, "\"Yes, let there be peace.\"", t_say ? BG_HEAD : GOLD);
        small_end();
        small_line(14, "\"Never!  Prepare for WAR!\"", t_say ? GOLD : BG_HEAD);
        small_end();
    } else {
        text = matter[talk];
        told_n[0] = t_gold;
        told_s[0] = leader[home_of(t_them)];
        told_s[1] = people_of(PLAYER);
        told_s[2] = people_of(t_them);
        told_s[3] = "demand";
        if (talk == DEMAND)
            told_s[2] = "the New World";
        else if (talk == PIRATES)
            told_s[2] = "our colonies";
        else if (talk == HEATHENS)
            told_s[0] = told_s[1] = folk[wtribe[t_village]];
        else if (talk == APOSTATES) {
            told_s[0] = people_of(t_third);
            told_s[1] = t_firm ? "demand" : "request";
        } else if (talk == STUFF) {
            told_s[0] = the_leader[home_of(t_them)];
            told_s[1] = good_name[t_good];
        } else if (talk == MERCS) {
            told_s[0] = country_of(t_them);
            told_n[1] = (t_third & 7) + 3;
        }
        row = tell(3, text) + 1;
        if (talk == STUFF) {
            name[put_colony_name(name, 0, t_town)] = 0;
            para(row);
            para_add("(");
            para_add(name);
            para_add(" has them.)");
            para_end();
        }
        para_width = 62;
        if (talk == DEMAND || talk == MERCS)
            purse_note(17);
        yes = talk == RANSOM ? 1 : 2;                   /* (which of the two answers is yes: ours comes first) */
        tell_line(12, text, yes, t_say ? BG_HEAD : GOLD);
        tell_line(14, text, 3 - yes, t_say ? GOLD : BG_HEAD);
    }
    para_text(23, choose_hint);
}

uint8_t need_men(uint8_t men) __banked                  /* for the open town: 1 its garrison is short of some, 2 they are at war (tools/rivals.py arm()) */
{
    static uint8_t n, want;

    n = cnation[rec_col];
    want = 3 + ((uint8_t)(purse[n] >> 8) >> 4);
    n = rec[R_POP] >= 5 && embattled(n) ? 2 : 0;
    if (men < want)
        n++;
    return n;
}
