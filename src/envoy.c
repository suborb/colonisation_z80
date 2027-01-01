/* The player's scouts at the towns of the other powers, and the Foreign Affairs report.  The rules are in tools/envoys.py: tools/play_check.py compares this with it.
   In code bank H (bank 36).  What the main code asks about is in the main memory; no conversation can be saved half way. */
#include "game.h"
#include "texts.h"

uint8_t envoy, e_unit, e_town, e_dir;

#pragma codeseg BANK_36
#pragma constseg BANK_36
#pragma bssseg BANK_36
#define SOME
#define USES_TRIBE_LEVEL
#define USES_ATTACK_OF
#define USES_HOLD_COUNT
#include "combat_tab.h"
#include "tribes.h"
#include "tribe_text.h"
static const char *const tribe_word[8] = { TRIBE_WORDS };

#define SCOUT 5
#define SEASONED 22
#define DE_WITT 4                       /* a father */

uint8_t e_pick, e_say, e_enemy;
uint16_t e_sum;
int16_t e_table[7][4];                  /* the report: towns, people, average town, military, naval, merchant, rebels */

uint8_t e_list[8], e_n;           /* the tribes they could fight */
static const uint8_t lines_of[10] = { 1, 4, 1, 4, 4, 2, 3, 1, 1, 1 };

uint16_t muster(uint8_t n) __banked /* the attack of a power's soldiers and guns */
{
    static uint8_t i, t;
    static uint16_t sum;

    sum = 0;
    for (i = 0; i < nu; i++) {
        t = utype[i];
        if (unation[i] == n && t < 13 && attack_of[t] > 1)
            sum += attack_of[t];
    }
    return sum;
}

uint8_t at_gates(uint8_t i, uint8_t d) __banked                  /* does a step that way take a scout to a foreign town? */
{
    e_town = colony_at(ux[i] + DX[d], uy[i] + DY[d]);
    if (rebellion || utype[i] != SCOUT || !umoves[i] || e_town == 255 || !cnation[e_town] || cnation[e_town] > 3)
        return 0;
    e_unit = i;
    e_dir = d;
    e_pick = 0;
    envoy = GATES;
    return 1;
}

static uint8_t besiegers(uint8_t n, uint8_t home)       /* how many of their soldiers and guns stand beside our towns; `home`: they go to the nearest of theirs */
{
    static uint8_t i, k, count, away, best, dx, dy, x, y;

    count = 0;
    for (i = 0; i < nu; i++) {
        if (unation[i] != n || utype[i] >= 13 || attack_of[utype[i]] < 2 || uboard[i] || ux[i] >= OFF_MAP || colony_at(ux[i], uy[i]) != 255)
            continue;
        x = ux[i];
        y = uy[i];
        for (k = 0; k < nc; k++)
            if (cnation[k] == PLAYER && (uint8_t)(cx[k] - x + 1) < 3 && (uint8_t)(cy[k] - y + 1) < 3)
                break;
        if (k == nc)
            continue;
        count++;
        if (!home)
            continue;
        best = 255;
        for (k = 0; k < nc; k++) {
            if (cnation[k] != n)
                continue;
            dx = cx[k] > x ? cx[k] - x : x - cx[k];
            dy = cy[k] > y ? cy[k] - y : y - cy[k];
            away = dx > dy ? dx : dy;
            if (away < best) {
                best = away;
                ux[i] = uhx[i] = cx[k];
                uy[i] = uhy[i] = cy[k];
            }
        }
    }
    return count;
}

static void reply(uint8_t what)
{
    e_say = what;
    envoy = REPLY;
}

static void provoke(void)
{
    set_pact(PLAYER, cnation[e_town], WAR);
    reply(PROVOKED);
}

static uint8_t spend(void)
{
    if (gold < e_sum) {
        reply(TOO_POOR);
        return 0;
    }
    gold -= e_sum;
    pay_in(cnation[e_town], e_sum);
    return 1;
}

static uint8_t other(uint8_t line)                      /* the powers but England and the mayor's */
{
    line++;
    return line >= cnation[e_town] ? line + 1 : line;
}

void received(void) __banked                                     /* the mayor's door, after powers.c parley(): is there peace? */
{
    e_pick = 0;
    envoy = MAYOR;
    if (!talk && pact_of(PLAYER, cnation[e_town]) != PEACE)
        reply(BE_GONE);
}

static uint8_t at_the_gates(void)                       /* what the main code must do */
{
    if (e_pick == 0) {
        umoves[e_unit] = 0;
        return GO_MEET;
    }
    if (e_pick == 1) {
        umoves[e_unit] = 0;
        if ((rnd() & 15) >= (uspec[e_unit] == SEASONED ? 2 : 5))
            return GO_LOOK;
        remove_unit(e_unit);
        load_colony(e_town);
        add_stock(G_HORSES, 50);
        save_colony();
        envoy = CAUGHT;
    }
    return e_pick == 2 ? GO_FIGHT : 0;
}

static void ask_mayor(void)
{
    static uint8_t them, n;
    static uint16_t mine, theirs;

    if (!e_pick)
        return;
    if (e_pick == 3) {
        envoy = WHOM;
        return;
    }
    them = cnation[e_town];
    mine = muster(PLAYER);
    theirs = muster(them);
    if (e_pick == 1) {
        n = besiegers(them, 0);
        if (!n)
            reply(NOTHING_THERE);
        else if (mine > 2 * theirs) {
            besiegers(them, 1);
            reply(WITHDRAWN);
        } else if (2 * mine > theirs) {
            e_sum = (n > 100 ? 100 : n) * (uint16_t)(50 * (DIFFICULTY + 1));
            envoy = COST;
        } else
            reply(NOT_WITHDRAWN);
        return;
    }
    e_sum = purse[them] >> 2;
    if (e_sum > 1000)
        e_sum = 1000;
    e_sum -= e_sum % 50;
    if (e_sum && turn >= pact_until[them - 1] && mine > 2 * theirs) {
        purse[them] -= e_sum;
        gold += e_sum;
        set_pact(PLAYER, them, PEACE);
        reply(GIFT);
        return;
    }
    if (theirs > mine)
        if (!(rnd() & 3)) {
            provoke();
            return;
        }
    reply(LAUGHED);
}

static void which_tribe(void)
{
    static uint8_t t, v;

    e_n = 0;
    for (t = 0; t < 8; t++)
        for (v = 0; v < nv; v++)
            if (wtribe[v] == t && wx[v] != 255 && town_near(cnation[e_town], v)) {
                e_list[e_n++] = t;
                break;
            }
    if (e_n)
        envoy = TRIBE;
    else
        reply(NO_TRIBES);
}

static void against_tribe(uint8_t t)
{
    e_enemy = t + 4;
    if (tribe_foe[t] && (tribe_foe[t] & 3) == cnation[e_town]) {
        reply(ALREADY);
        return;
    }
    e_sum = 100 * (DIFFICULTY + 1) * (tribe_level[t] + 1);
    envoy = PRICE;
}

static void against(void)                               /* what would a war on e_enemy cost? */
{
    static uint8_t pact_now;
    static uint16_t mine, theirs;

    pact_now = pact_of(cnation[e_town], e_enemy);
    if (pact_now != PEACE) {
        reply(pact_now == WAR ? ALREADY : NO_CONTACT);
        return;
    }
    mine = muster(cnation[e_town]);
    theirs = muster(e_enemy);
    e_sum = theirs > mine ? theirs - mine : 0;
    if (e_sum > 400)
        e_sum = 400;
    e_sum = e_sum * 50 + 250 * (DIFFICULTY + 1);
    envoy = PRICE;
}

uint8_t envoy_key(uint16_t keys) __banked                        /* returns what the main code must do: GO_... or 0 */
{
    static uint8_t was, last, go;

    last = envoy == TRIBE ? e_n : lines_of[envoy] - 1;
    if (keys & DIR_S)
        e_pick = e_pick >= last ? 0 : e_pick + 1;
    else if (keys & DIR_N)
        e_pick = e_pick ? e_pick - 1 : last;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        was = envoy;
        envoy = go = 0;
        if (was == GATES)
            go = at_the_gates();
        else if (was == MAYOR)
            ask_mayor();
        else if (was == WHOM) {
            if (e_pick == 3)
                envoy = MAYOR;
            else if (e_pick == 2)
                which_tribe();
            else {
                e_enemy = other(e_pick);
                against();
            }
        } else if (was == PRICE) {
            if (e_pick)
                envoy = MAYOR;
            else if (spend()) {
                if (e_enemy < 4)
                    set_pact(cnation[e_town], e_enemy, WAR);
                else
                    incite(cnation[e_town], e_enemy - 4);
                reply(SMITTEN);
            }
        } else if (was == TRIBE) {
            if (e_pick == e_n)
                envoy = MAYOR;
            else
                against_tribe(e_list[e_pick]);
        } else if (was == COST) {
            if (e_pick == 2)
                envoy = MAYOR;
            else if (e_pick == 1 && muster(PLAYER) <= muster(cnation[e_town]))
                provoke();
            else if (e_pick == 1 || spend()) {
                besiegers(cnation[e_town], 1);
                reply(WITHDRAWN);
            }
        }
        e_pick = 0;
        return go;
    }
    return 0;
}

/* ---- the screens ---- */
static const char *const pact_name[3] = { "strangers", "peace", "war" };
static const char *const row_name[8] = { "Towns", "People", "Average", "Military", "Naval", "Merchant", "Rebels", "Tories" };
static const uint8_t pair_a[6] = { 0, 0, 0, 1, 1, 2 }, pair_b[6] = { 1, 2, 3, 2, 3, 3 };

void count_powers(void)                                 /* the report's figures */
{
    static uint8_t i, n, t;

    for (n = 0; n < 4; n++) {
        for (i = 0; i < 7; i++)
            e_table[i][n] = 0;
        e_table[3][n] = muster(n);
    }
    for (i = 0; i < nc; i++) {
        n = cnation[i];
        if (n < 4) {
            e_table[0][n]++;
            e_table[1][n] += cpop[i];
        }
    }
    for (n = 0; n < 4; n++) {
        if (e_table[0][n])
            e_table[2][n] = e_table[1][n] / e_table[0][n];
        e_table[6][n] = rebels_of(n);
    }
    for (i = 0; i < nu; i++) {
        n = unation[i];
        t = utype[i];
        if (n < 4 && t >= 13 && t < 19) {
            e_table[4][n] += attack_of[t];
            if (t < 16)
                e_table[5][n] += hold_count[t];
        }
    }
}

static void says(uint8_t row, uint8_t n)                /* a sentence that is with those of the War, where there is room */
{
    para(row);
    tell_part(T_OURWAR, n);
    para_end();
}

static void draw_report(void)
{
    static uint8_t i, n, row;

    para_text(0, "Foreign Affairs");
    speaker(TROOPER);
    for (i = 0; i < 6; i++) {
        para(3 + i);
        para_add(nation_name[pair_a[i]]);
        para_to(12);
        para_add(nation_name[pair_b[i]]);
        para_to(26);
        para_add(pact_name[i < 3 && secret(i + 1) ? PEACE : pact[i]]);
        para_end();
    }
    row = 15;
    i = 0;
    if (!has_father(DE_WITT)) {
        says(11, 14);
        i = 6;                                          /* (the last two are known to all) */
    }
    count_powers();
    para_width = 62;                                    /* (below the portrait) */
    para(13);
    for (n = 0; n < 4; n++) {
        para_to(11 + 12 * n);
        para_add(nation_name[n]);
    }
    para_end();
    for (; i < 8; i++) {
        para(row++);
        para_add(row_name[i]);
        for (n = 0; n < 4; n++) {
            if (i > 5 && FREED >> n & 1)                /* (a free power has neither) */
                continue;
            para_to(11 + 12 * n);
            para_num(i == 7 ? e_table[1][n] - e_table[6][n] : e_table[i][n]);
        }
        para_end();
    }
}

static const uint8_t answer_text[12] = { T_WITHDRAW, T_NOTWITHDRAW, T_NOTHINGWITHDRAW, T_THREATS, T_GIFTS, T_ALREADYSMITE, T_NOCONTACT, T_UNFORTUNATE, T_PROVOKE, T_MERCENARY, T_RID, 0 };       /* by e_say */

static uint8_t under(uint8_t i) { return i == e_pick ? GOLD : BG_HEAD; }

static void own_choice(uint8_t row, uint8_t i, const char *text)
{
    small_line(row, text, under(i));
    small_end();
}

void draw_envoy(void) __banked
{
    char name[33];
    static const char *enemy, *they;
    static uint8_t i, text;

    if (envoy == REPORT) {
        planks();
        draw_report();
        para_text(23, go_hint);
        return;
    }
    box();
    name[put_colony_name(name, 0, e_town)] = 0;
    para_text(0, name);
    para_text(1, nation_name[cnation[e_town]]);
    they = people_of(cnation[e_town]);
    enemy = e_enemy < 4 ? people_of(e_enemy) : tribe_word[e_enemy - 4];
    speaker(envoy == GATES || envoy == CAUGHT ? SCOUT_MAN : MAYORS + home_of(cnation[e_town]));
    told_n[0] = e_sum;
    told_s[0] = they;
    told_s[1] = name;
    text = 0;
    if (envoy == GATES) {
        told_s[0] = name;
        text = T_SCOUTCOLONY;
    } else if (envoy == CAUGHT) {
        tell(3, T_LOSTOURSCOUTS);
    } else if (envoy == MAYOR) {
        told_s[0] = people_of(PLAYER);
        told_s[1] = they;
        text = muster(cnation[e_town]) > muster(PLAYER) ? T_OLDPEACEMANLY : T_OLDPEACEMEEK;
    } else if (envoy == WHOM) {
        says(3, 15);
        para_width = 62;
        own_choice(12, 0, people_of(other(0)));
        own_choice(14, 1, people_of(other(1)));
        own_choice(16, 2, "A native tribe");
        own_choice(18, 3, "Never mind.");
    } else if (envoy == TRIBE) {
        says(3, 16);
        para_width = 62;
        for (i = 0; i <= e_n; i++)
            own_choice(12 + i, i, i == e_n ? "Never mind." : tribe_word[e_list[i]]);
    } else if (envoy == PRICE || envoy == COST) {
        if (envoy == PRICE)
            told_s[0] = enemy;
        text = envoy == COST ? T_MAYBEWITHDRAW : e_enemy < 4 ? T_SMITEEUROPE : T_SMITEINDIANS;
        purse_note(18);
    } else if (e_say == NO_TRIBES)
        says(3, 17);
    else {
        if (e_say == ALREADY || e_say == NO_CONTACT)
            told_s[0] = enemy;
        else if (e_say == SMITTEN)
            told_s[1] = enemy;
        else if (e_say == BE_GONE) {
            told_s[0] = "our Sovereign";
            told_s[1] = "the New World";
        }
        tell(3, answer_text[e_say]);
    }
    if (text) {
        tell(3, text);
        para_width = 62;                                /* (below the portrait) */
        for (i = 0; i < lines_of[envoy]; i++)
            tell_line(12 + 2 * i, text, i + 1, under(i));
    }
    para_text(23, envoy == TRIBE || lines_of[envoy] > 1 ? choose_hint : go_hint);
}
