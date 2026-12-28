/* What the natives ask of the player, his missionaries in their villages, the other powers' missions, and the tribes' quarrels with those powers.  The rules are in tools/tribes.py: tools/play_check.py
   compares this with it.  In code bank H (bank 36): call it through IN_CODE_H.  The first part is in the main code and memory: the villages' variables are in bank D. */
#include "game.h"
#include "tribes.h"

uint8_t plea, p_unit, p_town, p_village, p_say, p_first, p_lost, tribe_foe[9];
int8_t p_delta;                         /* what temper() (natives.c) shall do to the tribe */

/* natives.c, in bank D */
extern uint8_t v_mission[], v_size[], t_met[], t_count[];
extern int16_t t_anger[];

static uint8_t h_get(const uint8_t *p)
{
    uint8_t n;

    plat_code(3);
    n = *p;
    plat_code(7);
    return n;
}

static uint8_t h_anger(uint8_t t)
{
    uint8_t n;

    plat_code(3);
    n = t_anger[t];
    plat_code(7);
    return n;
}

static void h_put(uint8_t *p, uint8_t n)
{
    plat_code(3);
    *p = n;
    plat_code(7);
}

#pragma codeseg BANK_36
#pragma constseg BANK_36
#pragma bssseg BANK_36
#include "combat_tab.h"
#include "tribe_text.h"

#define NONE 255
#define EXPERT 16
#define JESUIT 24
#define BREBEUF 22                      /* a father */
#define REACH 8

enum { NOT_LISTEN, AT_IT, TOO_FAR, NO_GOLD, WARPATH, CONVERTED, SCORCHED };         /* p_say, for ANSWER */

uint8_t p_pick, p_good, p_who, p_foe;
uint16_t p_sum;

const char *const tribe_word[8] = { TRIBE_WORDS };
static const uint8_t lines_of[16] = { 1, 3, 4, 2, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1 };

uint8_t town_near(uint8_t power, uint8_t v)
{
    static uint8_t k, x, y;

    x = wx[v] + REACH;                                  /* (at most 16 away from this) */
    y = wy[v] + REACH;
    for (k = 0; k < nc; k++)
        if (cnation[k] == power && (uint8_t)(x - cx[k]) <= 2 * REACH && (uint8_t)(y - cy[k]) <= 2 * REACH)
            return 1;
    return 0;
}

static uint8_t expert(void) { return uspec[p_unit] == JESUIT || has_father(BREBEUF); }

/* ---- the end of a turn ---- */
void rival_missions(void)                               /* before the braves move */
{
    static uint8_t m, t, j, start, won;

    p_delta = 0;
    if (rnd() & 7)
        return;
    p_who = 1 + rnd() % 3;
    p_village = rnd() % nv;
    if (wx[p_village] == 255 || !town_near(p_who, p_village))
        return;
    p_pick = 0;
    m = h_get(v_mission + p_village);
    t = v_tribe[p_village];
    if (m == NONE) {
        j = p_who;
        if (!(rnd() & 3))
            j += EXPERT;
        h_put(v_mission + p_village, j);
    } else if ((m & 15) != p_who) {
        won = (rnd() & 15) < (m & EXPERT ? 4 : 8);
        if (won)
            h_put(v_mission + p_village, p_who);
        if (!(m & 15)) {
            plea = HERESY;
            p_say = won;
        }
    } else {
        start = rnd();
        for (j = 0; j < 4; j++) {
            p_foe = (start + j) & 3;
            if (p_foe == p_who || pact_of(p_who, p_foe) != WAR || !town_near(p_foe, p_village))
                continue;
            if (p_foe)
                tribe_foe[t] = p_foe + 4 * LASTS;
            else
                p_delta = 8;
            if (h_get(t_met + t) & 1)
                plea = COUNCIL;
            return;
        }
    }
}

void smite(void)                                        /* a power at war with a tribe strikes back; p_lost: the village that burns */
{
    static uint8_t t, b, v, size, att;
    static uint16_t n;

    p_lost = 255;
    t = turn & 7;
    if (!tribe_foe[t])
        return;
    b = tribe_foe[t] & 3;
    for (v = 0; v < nv; v++)
        if (v_tribe[v] == t && wx[v] != 255 && town_near(b, v))
            break;
    if (v == nv)
        return;
    n = muster(b);
    att = n > 60 ? 60 : n;
    if (!att)
        return;
    size = h_get(v_size + v);
    if (rnd() % (uint8_t)(att + 2 * size + 2 * tribe_level[t] + 2) >= att)
        return;
    if (size > 1) {
        h_put(v_size + v, size - 1);
        return;
    }
    p_lost = v;
    if (!plea) {
        plea = SMOTE;
        p_village = v;
        p_who = b;
        p_pick = 0;
    }
}

static void what_they_want(uint8_t begs)
{
    static uint8_t g, most;
    static uint16_t n;

    if (cnation[p_town] != PLAYER)
        return;
    load_colony(p_town);
    n = stock(0);
    if (begs) {
        if (n < 50)
            return;
        plea = BEG_FOOD;
        p_sum = n / 4;
        if (p_sum > 100)
            p_sum = 100;
        if (p_sum < 25)
            p_sum = 25;
        return;
    }
    most = 0;
    for (g = 1; g < 16; g++)
        if (stock(g) > n) {
            n = stock(g);
            most = g;
        }
    if (n >= 20) {
        plea = WANT_GOODS;
        p_good = most;
        p_sum = n / 2;
        if (p_sum > 50)
            p_sum = 50;
    } else if (gold >= 100) {
        plea = WANT_GOLD;
        p_sum = 25 * (DIFFICULTY + 1) * (tribe_level[v_tribe[p_village]] + 1);
        if (gold / 4 < p_sum)
            p_sum = gold / 4;
    } else
        plea = COMPLAIN;
}

void natives_ask(void)                                  /* after the braves have moved: what is it that they ask for?  And who declares war? */
{
    static uint8_t t, angry, b;

    p_pick = 0;
    for (t = 0; t < 8; t++)
        tribe_foe[t] = tribe_foe[t] >= 8 ? tribe_foe[t] - 4 : 0;
    if (plea == ASKS || plea == BEGS) {
        t = plea;
        plea = 0;
        what_they_want(t == BEGS);
    }
    angry = 0;
    for (t = 0, b = 1; t < 8; t++, b <<= 1)
        if (h_get(t_met + t) & 1 && h_anger(t) >= 75 && h_get(t_count + t))
            angry |= b;
    tribe_foe[MAD] &= angry;
    angry &= ~tribe_foe[MAD];
    if (plea || !angry)
        return;
    for (t = 0, b = 1; !(angry & b); t++)
        b <<= 1;
    tribe_foe[MAD] |= b;
    plea = VENGEANCE;
    for (p_village = 0; v_tribe[p_village] != t; p_village++)
        ;
}

/* ---- the answers ---- */
static void answer(uint8_t what)
{
    plea = ANSWER;
    p_say = what;
}

static uint8_t speak(uint8_t pick)                      /* a missionary: 1 to found a mission */
{
    static uint8_t m, chance;

    if (pick == 1) {
        if (h_anger(v_tribe[p_village]) >= 75)
            answer(NOT_LISTEN);
        else
            plea = WHOM_TO;
    }
    if (pick)
        return 0;
    m = h_get(v_mission + p_village);
    if (m == NONE || !(m & 15))
        return 1;
    chance = expert() ? 12 : 8;
    if (m & EXPERT)
        chance -= 4;
    p_who = m & 15;
    m = (rnd() & 15) < chance;
    if (m)
        h_put(v_mission + p_village, expert() ? EXPERT : 0);
    remove_unit(p_unit);
    answer(m ? CONVERTED : SCORCHED);
    return 0;
}

static void ask_price(void)
{
    static uint8_t t, v;

    t = v_tribe[p_village];
    if ((tribe_foe[t] & 3) == p_foe) {
        answer(AT_IT);
        return;
    }
    for (v = 0; v < nv; v++)
        if (v_tribe[v] == t && wx[v] != 255 && town_near(p_foe, v))
            break;
    if (v == nv) {
        answer(TOO_FAR);
        return;
    }
    p_sum = 100 * (DIFFICULTY + 1) * (tribe_level[t] + 1) + 10 * h_anger(t);
    if (expert())
        p_sum >>= 1;
    plea = FOR_GOLD;
}

uint8_t plea_key(uint16_t keys)                         /* 1: a missionary founds a mission; p_delta: how the tribe takes the answer */
{
    static uint8_t was, last, pick;

    p_delta = 0;
    last = lines_of[plea] - 1;
    if (keys & DIR_S)
        p_pick = p_pick >= last ? 0 : p_pick + 1;
    else if (keys & DIR_N)
        p_pick = p_pick ? p_pick - 1 : last;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        was = plea;
        pick = p_pick;
        plea = p_pick = 0;
        if (was == MISSIONS)
            return speak(pick);
        if (was == WHOM_TO) {
            if (pick < 3) {
                p_foe = pick + 1;
                ask_price();
            }
        } else if (was == FOR_GOLD) {
            if (pick)
                return 0;
            if (gold < p_sum)
                answer(NO_GOLD);
            else {
                gold -= p_sum;
                tribe_foe[v_tribe[p_village]] = p_foe + 4 * LASTS;
                answer(WARPATH);
            }
        } else if (was == WANT_GOODS || was == WANT_GOLD) {
            p_delta = 2 * (DIFFICULTY + 1);
            if (pick) {
                p_delta = -4;
                if (was == WANT_GOLD)
                    gold -= p_sum;
            }
        } else if (was == BEG_FOOD) {
            p_delta = pick ? -6 : DIFFICULTY + 1;
            p_good = 0;
        }
        if (pick && (was == WANT_GOODS || was == BEG_FOOD)) {
            load_colony(p_town);
            add_stock(p_good, -(int16_t)p_sum);
            save_colony();
        }
    }
    return 0;
}

/* ---- the screens ---- */
static uint8_t row;

static void text(const char *a, const char *b, const char *c)
{
    char line[32];
    uint8_t p;

    blank(line, 32);
    p = put_str(line, 1, a);
    p = put_str(line, p, b);
    put_str(line, p, c);
    show_on(0, row++, line, 32, BLACK, BG_HEAD);
}

static void amount(const char *a, uint16_t n, const char *b, const char *c)
{
    char line[32];
    uint8_t p;

    blank(line, 32);
    p = put_str(line, 1, a);
    p = put_num(line, p, n);
    p = put_str(line, p, b);
    put_str(line, p, c);
    show_on(0, row++, line, 32, BLACK, BG_HEAD);
}

static void choice(uint8_t i, const char *a, const char *b)
{
    char line[32];
    uint8_t p;

    blank(line, 32);
    p = put_str(line, 2, a);
    put_str(line, p, b);
    show_on(0, 12 + 2 * i, line, 32, BLACK, i == p_pick ? GOLD : BG_HEAD);
}

static void draw_answer(const char *tribe)
{
    if (p_say == NOT_LISTEN)
        text("They are too angry to listen.", "", "");
    else if (p_say == AT_IT)
        text("\"We are at war with them now.\"", "", "");
    else if (p_say == TOO_FAR)
        text("\"They live too far from us.\"", "", "");
    else if (p_say == NO_GOLD)
        text("You do not have so much gold.", "", "");
    else if (p_say == WARPATH) {
        text(tribe, " braves go on the", "");
        text("warpath against ", nation_name[p_foe], "!");
    } else {
        text("You denounce the mission of", "", "");
        text(nation_name[p_who], ".", "");
        row++;
        if (p_say == CONVERTED) {
            text("Its converts burn it, and", "", "");
            text("erect an English one!", "", "");
        } else {
            text("Its loyal converts burn your", "", "");
            text("missionary at the stake!", "", "");
        }
    }
}

void draw_plea(void)
{
    char line[32];
    static const char *tribe;
    static uint8_t m, i;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    tribe = tribe_word[v_tribe[p_village]];
    row = 0;
    text(tribe, "", "");
    if ((plea >= WANT_GOODS && plea <= COMPLAIN) || plea == SPIES) {
        blank(line, 32);
        put_colony_name(line, put_str(line, 1, "at "), p_town);
        show_on(0, 1, line, 32, BLACK, BG_HEAD);
    }
    row = 3;
    if (plea == MISSIONS) {
        m = h_get(v_mission + p_village);
        if (m != NONE) {
            row = 1;
            text("with a mission of ", nation_name[m & 15], "");
            row = 3;
        }
        if (p_first)
            text("They offer you peace.", "", "");
        row = 5;
        text("What shall your missionary do?", "", "");
        if (m != NONE && m & 15)
            choice(0, "Denounce their mission", "");
        else
            choice(0, "Found a mission", "");
        choice(1, "Incite the tribe", "");
        choice(2, "Leave", "");
    } else if (plea == WHOM_TO) {
        text("\"We are ready for the warpath.", "", "");
        text("Whom shall we attack?\"", "", "");
        for (i = 0; i < 3; i++)
            choice(i, nation_name[i + 1], "");
        choice(3, "Never mind", "");
    } else if (plea == FOR_GOLD) {
        text("\"We will gladly drive", "", "");
        text(nation_name[p_foe], " from our lands", "");
        amount("for ", p_sum, " gold.\"", "");
        row++;
        amount("You have ", gold > 65000 ? 65000 : gold, " gold.", "");
        choice(0, "Pay", "");
        choice(1, "Never mind", "");
    } else if (plea == ANSWER)
        draw_answer(tribe);
    else if (plea == WANT_GOODS || plea == WANT_GOLD) {
        text("\"Your settlers have destroyed", "", "");
        text("our lands.  We demand", "", "");
        if (plea == WANT_GOODS) {
            amount("", p_sum, " ", good_name[p_good]);
            text("from the stores of the town.\"", "", "");
            choice(0, "Man the stockade", "");
            choice(1, "Hand them over", "");
        } else {
            amount("", p_sum, " gold", "");
            text("for it.\"", "", "");
            choice(0, "Never shall we pay!", "");
            choice(1, "We shall gladly pay", "");
        }
    } else if (plea == BEG_FOOD) {
        load_colony(p_town);
        text("\"We do not have enough food", "", "");
        text("this season.  Will you share", "", "");
        text("your harvest with us?\"", "", "");
        row++;
        amount("The town has ", stock(0), " food.", "");
        choice(0, "We are sorry, but no", "");
        blank(line, 32);
        i = put_str(line, 2, "We offer you ");
        i = put_num(line, i, p_sum);
        put_str(line, i, " of it");
        show_on(0, 14, line, 32, BLACK, p_pick ? GOLD : BG_HEAD);
    } else if (plea == COMPLAIN) {
        text("\"We are glad that you do well,", "", "");
        text("but your people use too much", "", "");
        text("of the land near our homes.\"", "", "");
    } else if (plea == VENGEANCE) {
        text("\"We have tried to live in", "", "");
        text("peace with you, but your", "", "");
        text("crimes cry out for vengeance.", "", "");
        text("Prepare for WAR!\"", "", "");
    } else if (plea == SPIES) {
        text("Spies report: their braves", "", "");
        text(p_say == RAZED ? "burn this town of " : "wreak havoc in this town of ", "", "");
        text(nation_name[p_first], p_say == RAZED ? " to the ground!" : "!", "");
    } else if (plea == SMOTE) {
        text("Spies report: soldiers of", "", "");
        text(nation_name[p_who], " burn one of", "");
        text("their villages.", "", "");
    } else if (plea == HERESY) {
        text("Missionaries of ", nation_name[p_who], "");
        text("denounce your mission here.", "", "");
        row++;
        if (p_say) {
            text("The converts burn it, and", "", "");
            text("erect one of ", nation_name[p_who], "!");
        } else {
            text("Your loyal converts burn", "", "");
            text("them at the stake!", "", "");
        }
    } else {
        text("They hold a council of war!", "", "");
        text("Missionaries of ", nation_name[p_who], "");
        text("incite them to make war on", "", "");
        text(nation_name[p_foe], "!", "");
    }
    row = 23;
    text(lines_of[plea] > 1 ? "W, X: choose    B: do it" : "B: go on", "", "");
}
