/* Peace and war between the European powers, and the screen where they talk to the player.  The rules and where they come from are in tools/powers.py: tools/play_check.py compares this with it.
   In code bank F (bank 34), with its screen; what the other files ask about it (at_war ...) and its variables are in the main memory. */
#include "game.h"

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

#pragma codeseg BANK_34
#pragma constseg BANK_34
#pragma bssseg BANK_34
#include "combat_tab.h"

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
        set_pact(a, b, war ? WAR : PEACE);
        return;
    }
    war = pact[p] == WAR;
    more = power[b] > power[0] ? power[b] - power[0] : 0;
    leads = turn >= 80 && towns > 3 && people[0] > people[1] && people[0] > people[2] && people[0] > people[3];
    t_them = b;
    t_say = 0;
    if ((!more && !leads) || power[0] > 3 * power[b] || has_father(FRANKLIN) || (!war && turn < 100 - 10 * DIFFICULTY)) {
        if (pact[p] != PEACE)
            talk = OFFER;
        return;
    }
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

void powers_turn(void)
{
    uint8_t p = turn % 6;

    if (turn >= pact_until[p] && close(pair_a[p], pair_b[p]))
        negotiate(p);
}

void parley(uint8_t b)                                  /* a scout has gone to one of their mayors: a peace that still holds is not talked about */
{
    if (turn >= pact_until[b - 1] || pact[b - 1] != PEACE)
        negotiate(b - 1);
}

void talk_key(uint16_t keys)
{
    if (keys & (DIR_N | DIR_S)) {
        if (talk != DECLARED)
            t_say ^= 1;
    } else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (talk != DECLARED) {
            set_pact(0, t_them, t_say ? WAR : PEACE);
            if (talk == DEMAND && !t_say)
            {
                gold -= t_gold;
                pay_in(t_them, t_gold);
            }
        }
        talk = 0;
    }
}

static void say(uint8_t row, const char *a, uint16_t n, const char *b, uint8_t paper)
{
    char line[32];
    uint8_t p;

    blank(line, 32);
    p = put_str(line, 1, a);
    if (n)
        p = put_num(line, p, n);
    put_str(line, p, b);
    show_on(0, row, line, 32, BLACK, paper);
}

void draw_talk(void)
{
    plat_fill(0, 0, 0, 192, BG_HEAD);
    say(0, "Word from ", 0, nation_name[t_them], BG_HEAD);
    if (talk == DECLARED) {
        say(3, "\"We are at war with you!\"", 0, "", BG_HEAD);
        say(23, "B: go on", 0, "", BG_HEAD);
        return;
    }
    if (talk == OFFER) {
        say(3, "\"Let us live in peace.\"", 0, "", BG_HEAD);
        say(12, " Make peace", 0, "", t_say ? BG_HEAD : GOLD);
    } else {
        say(3, "\"Pay us ", t_gold, " gold,", BG_HEAD);
        say(4, " or it is war!\"", 0, "", BG_HEAD);
        say(6, "You have ", gold > 65000 ? 65000 : gold, " gold.", BG_HEAD);
        say(12, " Pay, and have peace", 0, "", t_say ? BG_HEAD : GOLD);
    }
    say(14, " War!", 0, "", t_say ? GOLD : BG_HEAD);
    say(23, "W, X: choose    B: do it", 0, "", BG_HEAD);
}
