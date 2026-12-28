/* The player's scouts at the towns of the other powers, and the Foreign Affairs report.  The rules are in tools/envoys.py: tools/play_check.py compares this with it.
   In code bank H (bank 36): call it through IN_CODE_H.  What the main code asks about is in the main memory; no conversation can be saved half way. */
#include "game.h"

uint8_t envoy, e_unit, e_town, e_dir;

#pragma codeseg BANK_36
#pragma constseg BANK_36
#pragma bssseg BANK_36
#include "combat_tab.h"
#include "tribes.h"

#define SCOUT 5
#define SEASONED 22
#define DE_WITT 4                       /* a father */

uint8_t e_pick, e_say, e_enemy;
uint16_t e_sum;
int16_t e_table[6][4];                  /* the report: towns, people, average town, military, naval, merchant */

uint8_t e_list[8], e_n;           /* the tribes they could fight */
static const uint8_t lines_of[10] = { 1, 4, 1, 4, 4, 2, 3, 1, 1, 1 };

uint16_t muster(uint8_t n)                       /* the attack of a power's soldiers and guns */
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

uint8_t at_gates(uint8_t i, uint8_t d)                  /* does a step that way take a scout to a foreign town? */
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

void received(void)                                     /* the mayor's door, after powers.c parley(): is there peace? */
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
            if (v_tribe[v] == t && wx[v] != 255 && town_near(cnation[e_town], v)) {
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

uint8_t envoy_key(uint16_t keys)                        /* returns what the main code must do: GO_... or 0 */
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
                    tribe_foe[e_enemy - 4] = cnation[e_town] + 4 * LASTS;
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

static void choice(uint8_t i, const char *a, uint16_t n, const char *b)
{
    say(12 + 2 * i, a, n, b, i == e_pick ? GOLD : BG_HEAD);
}

static const char *const pact_name[3] = { "strangers", "peace", "war" };
static const char *const row_name[6] = { "Towns", "People", "Average", "Military", "Naval", "Merchant" };
static const uint8_t pair_a[6] = { 0, 0, 0, 1, 1, 2 }, pair_b[6] = { 1, 2, 3, 2, 3, 3 };

void count_powers(void)                                 /* the report's figures */
{
    static uint8_t i, n, t;

    for (n = 0; n < 4; n++) {
        for (i = 0; i < 6; i++)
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
    for (n = 0; n < 4; n++)
        if (e_table[0][n])
            e_table[2][n] = e_table[1][n] / e_table[0][n];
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

static void draw_report(void)
{
    char line[32];
    uint8_t p, i, n;

    say(0, "Foreign Affairs", 0, "", BG_HEAD);
    for (i = 0; i < 6; i++) {
        blank(line, 32);
        p = put_str(line, 1, nation_name[pair_a[i]]);
        p = put_str(line, p, ", ");
        put_str(line, p, nation_name[pair_b[i]]);
        put_str(line, 23, pact_name[pact[i]]);
        show_on(0, 2 + i, line, 32, BLACK, BG_HEAD);
    }
    if (!has_father(DE_WITT)) {
        say(10, "(Jan de Witt would tell more.)", 0, "", BG_HEAD);
        return;
    }
    count_powers();
    blank(line, 32);
    for (n = 0; n < 4; n++)
        for (i = 0; i < 4; i++)
            line[11 + 5 * n + i] = nation_name[n][i];
    show_on(0, 10, line, 32, BLACK, BG_HEAD);
    for (i = 0; i < 6; i++) {
        blank(line, 32);
        put_str(line, 1, row_name[i]);
        for (n = 0; n < 4; n++)
            put_num(line, 11 + 5 * n, e_table[i][n]);
        show_on(0, 12 + i, line, 32, BLACK, BG_HEAD);
    }
}

static const char *enemy_word(void) { return e_enemy < 4 ? nation_name[e_enemy] : tribe_word[e_enemy - 4]; }

void draw_envoy(void)
{
    char line[32];
    static uint8_t i;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    if (envoy == REPORT) {
        draw_report();
        say(23, "B: go on", 0, "", BG_HEAD);
        return;
    }
    blank(line, 32);
    put_colony_name(line, 1, e_town);
    show_on(0, 0, line, 32, BLACK, BG_HEAD);
    say(1, nation_name[cnation[e_town]], 0, "", BG_HEAD);
    if (envoy == GATES) {
        say(3, "Our scouts are near the town.", 0, "", BG_HEAD);
        say(4, "What shall they do?", 0, "", BG_HEAD);
        choice(0, " Meet with the mayor", 0, "");
        choice(1, " Infiltrate the town", 0, "");
        choice(2, " Attack the town", 0, "");
        choice(3, " Nothing", 0, "");
    } else if (envoy == CAUGHT) {
        say(3, "Our scouts have been captured!", 0, "", BG_HEAD);
        say(4, "Their horses stay in the town.", 0, "", BG_HEAD);
    } else if (envoy == MAYOR) {
        say(3, "\"We welcome our friends from", 0, "", BG_HEAD);
        say(4, nation_name[PLAYER], 0, ".\"", BG_HEAD);
        choice(0, " Go in peace", 0, "");
        choice(1, " Withdraw your forces!", 0, "");
        choice(2, " What are your lives worth?", 0, "");
        choice(3, " We suggest an alliance", 0, "");
    } else if (envoy == WHOM) {
        say(3, "Whom shall they attack?", 0, "", BG_HEAD);
        choice(0, " ", 0, nation_name[other(0)]);
        choice(1, " ", 0, nation_name[other(1)]);
        choice(2, " A native tribe", 0, "");
        choice(3, " Never mind", 0, "");
    } else if (envoy == TRIBE) {
        say(3, "Which tribe shall they attack?", 0, "", BG_HEAD);
        for (i = 0; i <= e_n; i++)
            say(12 + i, i == e_n ? " Never mind" : " ", 0, i == e_n ? "" : tribe_word[e_list[i]], i == e_pick ? GOLD : BG_HEAD);
    } else if (envoy == PRICE || envoy == COST) {
        if (envoy == PRICE) {
            say(3, "\"We shall make war on", 0, "", BG_HEAD);
            say(4, "", 0, enemy_word(), BG_HEAD);
        } else {
            say(3, "\"Our forces protect our", 0, "", BG_HEAD);
            say(4, "interests.  They will go", 0, "", BG_HEAD);
        }
        say(5, "for ", e_sum, " gold.\"", BG_HEAD);
        say(7, "You have ", gold > 65000 ? 65000 : gold, " gold.", BG_HEAD);
        choice(0, " Pay", 0, "");
        choice(1, envoy == PRICE ? " Never mind" : " Withdraw or perish!", 0, "");
        if (envoy == COST)
            choice(2, " Never mind", 0, "");
    } else if (e_say == WITHDRAWN)
        say(3, "\"We shall withdraw our forces.\"", 0, "", BG_HEAD);
    else if (e_say == NOT_WITHDRAWN)
        say(3, "\"Our forces shall not be moved.\"", 0, "", BG_HEAD);
    else if (e_say == NOTHING_THERE) {
        say(3, "\"We have no forces beside", 0, "", BG_HEAD);
        say(4, "your towns.\"", 0, "", BG_HEAD);
    } else if (e_say == LAUGHED)
        say(3, "\"We laugh at your threats.\"", 0, "", BG_HEAD);
    else if (e_say == GIFT) {
        say(3, "\"Take this gift of ", e_sum, "", BG_HEAD);
        say(4, "gold, and leave us alone.\"", 0, "", BG_HEAD);
    } else if (e_say == ALREADY)
        say(3, "\"We are at war with them now.\"", 0, "", BG_HEAD);
    else if (e_say == NO_CONTACT)
        say(3, "\"We have not met them.\"", 0, "", BG_HEAD);
    else if (e_say == TOO_POOR) {
        say(3, "\"You promise more gold than", 0, "", BG_HEAD);
        say(4, "you have.\"", 0, "", BG_HEAD);
    } else if (e_say == PROVOKED)
        say(3, "\"Enough! Prepare for war!\"", 0, "", BG_HEAD);
    else if (e_say == SMITTEN) {
        say(3, "They declare war on", 0, "", BG_HEAD);
        say(4, "", 0, enemy_word(), BG_HEAD);
    } else if (e_say == NO_TRIBES)
        say(3, "\"No natives live near us.\"", 0, "", BG_HEAD);
    else
        say(3, "\"Leave, or be driven out!\"", 0, "", BG_HEAD);
    say(23, envoy == TRIBE || lines_of[envoy] > 1 ? "W, X: choose    B: do it" : "B: go on", 0, "", BG_HEAD);
}
