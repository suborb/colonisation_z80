/* What the natives ask of the player, his missionaries in their villages, the other powers' missions, and the tribes' quarrels with those powers.  The rules are in tools/tribes.py: tools/play_check.py
   compares this with it.  In code bank Q (bank 12).  The first part is in the main code and memory: the villages' variables are in bank D. */
#include "game.h"
#include "tribes.h"

uint8_t plea, p_unit, p_town, p_village, p_say, p_first, p_lost, tribe_foe[9];
int8_t p_delta;                         /* what temper() (natives.c) shall do to the tribe */

/* natives.c, in bank D */
extern uint8_t v_mission[], v_size[], t_met[], t_count[];
extern int16_t t_anger[], v_anger[];

#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#include "combat_tab.h"
#include "tribe_text.h"
#include "texts.h"

#define NONE 255
#define EXPERT 16
#define JESUIT 24
#define BREBEUF 22                      /* a father */
#define REACH 8

enum { NOT_LISTEN, AT_IT, TOO_FAR, NO_GOLD, WARPATH, CONVERTED, SCORCHED };         /* p_say, for ANSWER */

uint8_t p_pick, p_good, p_who, p_foe, stop_x, stop_y;           /* (stop_x, stop_y: where the wagon train is that they have stopped) */
uint16_t p_sum;

static const char *const tribe_word[8] = { TRIBE_WORDS };
static const uint8_t lines_of[17] = { 1, 3, 4, 2, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 2 };

uint8_t town_near(uint8_t power, uint8_t v) __banked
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
void rival_missions(void) __banked                               /* before the braves move */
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
    m = d_get(v_mission + p_village);
    t = wtribe[p_village];
    if (m == NONE) {
        j = p_who;
        if (!(rnd() & 3))
            j += EXPERT;
        d_put(v_mission + p_village, j);
    } else if ((m & 15) != p_who) {
        won = (rnd() & 15) < (m & EXPERT ? 4 : 8);
        if (won)
            d_put(v_mission + p_village, p_who);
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
            if (d_get(t_met + t) & 1)
                plea = COUNCIL;
            return;
        }
    }
}

void smite(void) __banked                                        /* a power at war with a tribe strikes back; p_lost: the village that burns */
{
    static uint8_t t, b, v, size, att;
    static uint16_t n;

    p_lost = 255;
    t = TICK & 7;
    if (!tribe_foe[t])
        return;
    b = tribe_foe[t] & 3;
    for (v = 0; v < nv; v++)
        if (wtribe[v] == t && wx[v] != 255 && town_near(b, v))
            break;
    if (v == nv)
        return;
    n = muster(b);
    att = n > 60 ? 60 : n;
    if (!att)
        return;
    size = d_get(v_size + v);
    if (rnd() % (uint8_t)(att + 2 * size + 2 * tribe_level[t] + 2) >= att)
        return;
    if (size > 1) {
        d_put(v_size + v, size - 1);
        return;
    }
    p_lost = v;
    rival_loots(b, v, tribe_level[t]);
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
        p_sum = 25 * (DIFFICULTY + 1) * (tribe_level[wtribe[p_village]] + 1);
        if (gold / 4 < p_sum)
            p_sum = gold / 4;
    } else
        plea = COMPLAIN;
}

void natives_ask(void) __banked                                  /* after the braves have moved: what is it that they ask for?  And who declares war? */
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
        if (d_get(t_met + t) & 1 && (uint8_t)d_get16(t_anger + t) >= 75 && d_get(t_count + t))
            angry |= b;
    tribe_foe[MAD] &= angry;
    angry &= ~tribe_foe[MAD];
    if (plea || !angry)
        return;
    for (t = 0, b = 1; !(angry & b); t++)
        b <<= 1;
    tribe_foe[MAD] |= b;
    plea = VENGEANCE;
    for (p_village = 0; wtribe[p_village] != t; p_village++)
        ;
}

/* ---- a brave meets a wagon train ---- */
static uint8_t wagon_at(void)                           /* the player's at stop_x, stop_y: its first hold, or NONE */
{
    static uint8_t i, h;

    for (i = 0; i < nu; i++)
        if (utype[i] == 12 && unation[i] == PLAYER && ux[i] == stop_x && uy[i] == stop_y)
            for (h = 0; h < nhold; h++)
                if (hold_ship[h] == i)
                    return h;
    return NONE;
}

uint8_t brave_at(uint8_t i, uint8_t x, uint8_t y) __banked      /* brave i would step there: 1 when he has stopped a wagon train, and asks for what is in it */
{
    static uint8_t v, t, h, mood;
    static int16_t anger;

    if (plea)
        return 0;
    stop_x = x;
    stop_y = y;
    h = wagon_at();
    if (h == NONE)
        return 0;
    v = uspec[i];
    t = wtribe[v];
    mood = d_get16(t_anger + t);
    if (!(d_get(t_met + t) & 1) || mood >= 75)
        return 0;
    anger = d_get16(v_anger + v);
    if (anger >= 128) {
        if (anger - 128 > range(1, 128))
            return 0;
    } else {
        if (mood > 25)
            anger += (mood - 25) * 4;
        if (anger <= range(1, 328))
            return 0;
    }
    plea = WANT_WAGON;
    p_village = v;
    p_good = hold_good[h];
    p_sum = hold_tons[h];
    umoves[i] = 0;
    return 1;
}

static void wagon_robbed(void)                          /* PORT: by the price in Europe, at least a little */
{
    static uint8_t h;

    p_delta = -1;
    h = wagon_at();
    if (h == NONE || hold_good[h] != p_good)
        return;
    p_delta = -1 - (int8_t)((uint16_t)bid(p_good) * hold_tons[h] / 25);
    drop_hold(h);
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
        if ((uint8_t)d_get16(t_anger + wtribe[p_village]) >= 75)
            answer(NOT_LISTEN);
        else
            plea = WHOM_TO;
    }
    if (pick)
        return 0;
    m = d_get(v_mission + p_village);
    if (m == NONE || !(m & 15))
        return 1;
    chance = expert() ? 12 : 8;
    if (m & EXPERT)
        chance -= 4;
    p_who = m & 15;
    m = (rnd() & 15) < chance;
    if (m)
        d_put(v_mission + p_village, expert() ? EXPERT : 0);
    remove_unit(p_unit);
    answer(m ? CONVERTED : SCORCHED);
    return 0;
}

static void ask_price(void)
{
    static uint8_t t, v;

    t = wtribe[p_village];
    if ((tribe_foe[t] & 3) == p_foe) {
        answer(AT_IT);
        return;
    }
    for (v = 0; v < nv; v++)
        if (wtribe[v] == t && wx[v] != 255 && town_near(p_foe, v))
            break;
    if (v == nv) {
        answer(TOO_FAR);
        return;
    }
    p_sum = 100 * (DIFFICULTY + 1) * (tribe_level[t] + 1) + 10 * (uint8_t)d_get16(t_anger + t);
    if (expert())
        p_sum >>= 1;
    plea = FOR_GOLD;
}

uint8_t plea_key(uint16_t keys) __banked                         /* 1: a missionary founds a mission; p_delta: how the tribe takes the answer */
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
                tribe_foe[wtribe[p_village]] = p_foe + 4 * LASTS;
                answer(WARPATH);
            }
        } else if (was == WANT_GOODS || was == WANT_GOLD) {
            p_delta = 2 * (DIFFICULTY + 1);
            if (pick) {
                p_delta = -4;
                if (was == WANT_GOLD)
                    gold -= p_sum;
            }
        } else if (was == WANT_WAGON) {
            if (pick)
                p_delta = DEFIED;
            else
                wagon_robbed();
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
static const uint8_t plea_text[17] = {                  /* by plea: the Amiga's text; NONE: in draw_plea() */
    NONE, NONE, T_INDIANWARPATH, T_INDIANWARPATH2, NONE, T_INDIANCITY, T_INDIANGOLD, T_INDIANBEGFOOD, T_INDIANCOMMENT, T_INDIANWAR, NONE, NONE, T_INDIANWARFARE, NONE, NONE, NONE, T_INDIANWAGONS
};

static uint8_t beside(uint8_t i)                        /* a line to choose, beside the chief: each has room for two rows */
{
    return 22 + 2 * i - 2 * lines_of[plea];
}

static uint8_t under(uint8_t i) { return i == p_pick ? GOLD : BG_HEAD; }

static void choice(uint8_t i, const char *a, const char *b, const char *c)
{
    small_line(beside(i), a, under(i));
    para_add(b);
    para_add(c);
    small_end();
}

static void draw_answer(void)
{
    if (p_say == NOT_LISTEN)
        para_text(3, "They are too angry to listen.");
    else if (p_say == WARPATH) {
        para(3);
        para_add(told_s[0]);
        para_add(" braves go on the warpath against the ");
        para_add(people_of(p_foe));
        para_add("!");
        para_end();
    } else {
        told_s[0] = people_of(p_foe);
        tell(3, p_say == AT_IT ? T_ALREADYSMITE : p_say == TOO_FAR ? T_NOCONTACT : T_UNFORTUNATE);
    }
}

static void heresy(uint8_t of, uint8_t against)         /* p_say: did they win */
{
    told_s[2] = told_s[0];
    told_s[0] = people_of(of);
    told_s[1] = people_of(against);
    tell(3, plea == ANSWER ? (p_say == CONVERTED ? T_HERESY0 : T_HERESY1) : p_say ? T_HERESY0 : T_HERESY1);
}

void draw_plea(void) __banked
{
    char name[33];
    static const char *tribe;
    static uint8_t m, i, t, who, text;

    box();
    t = wtribe[p_village];
    tribe = tribe_word[t];
    who = 2 * t;
    if ((uint8_t)d_get16(t_anger + t) >= 50)
        who++;
    if (plea == HERESY || (plea == ANSWER && p_say >= CONVERTED))
        who = PRIEST;
    else if (plea == SPIES || plea == SMOTE)
        who = SCOUT_MAN;
    else if (plea == COUNCIL)
        who = TROOPER;
    speaker(who);
    para_text(0, tribe);
    if (plea >= WANT_GOODS && plea <= COMPLAIN) {
        name[put_colony_name(name, 0, p_town)] = 0;
        para(1);
        para_add("at ");
        para_add(name);
        para_end();
    }
    m = d_get(v_mission + p_village);
    if (plea == MISSIONS && m != NONE) {
        para(1);
        para_add("a mission of ");
        para_add(country_of(m & 15));
        para_end();
    }
    told_s[0] = tribe;
    told_s[1] = people_of(PLAYER);
    told_n[0] = p_sum;
    if (plea == MISSIONS) {
        i = 3;
        if (p_first)
            i = tell(3, T_INDIANPEACE) + 1;
        para_text(i, "What shall your missionary do?");
        if (m != NONE && m & 15)
            choice(0, "Denounce Heresy of ", people_of(m & 15), " Mission");
        else
            choice(0, "Establish Mission", "", "");
        choice(1, "Incite Indians", "", "");
        choice(2, "Leave", "", "");
    } else if (plea == ANSWER) {
        if (p_say >= CONVERTED)
            heresy(PLAYER, p_who);
        else
            draw_answer();
    } else if (plea == HERESY)
        heresy(p_who, PLAYER);
    else if (plea == SPIES) {
        name[put_colony_name(name, 0, p_town)] = 0;
        told_s[1] = told_s[3] = people_of(p_first);
        if (p_say == RAZED)
            told_s[3] = name;
        else
            told_s[1] = name;
        tell(3, p_say == RAZED ? T_INDIANBURNCOLONY2 : T_RAIDWREAK);
    } else if (plea == SMOTE) {
        para(3);
        para_add("Spies report: soldiers of ");
        para_add(country_of(p_who));
        para_add(" burn one of the ");
        para_add(tribe);
        para_add(" villages.");
        para_end();
    } else {
        text = plea_text[plea];
        if (plea == FOR_GOLD)
            told_s[0] = people_of(p_foe);
        else if (plea == WANT_GOODS || plea == WANT_WAGON) {
            told_s[0] = told_s[1];
            told_s[1] = tribe;
            told_s[2] = good_name[p_good];
            told_s[3] = name;
        } else if (plea == BEG_FOOD) {
            load_colony(p_town);
            told_s[1] = name;
            told_n[1] = stock(0);
        } else if (plea == COUNCIL) {
            told_s[1] = people_of(p_who);
            told_s[2] = tribe;
            told_s[3] = people_of(p_foe);
        }
        i = tell(3, text) + 1;
        if (plea == FOR_GOLD || plea == WANT_GOLD) {
            purse_note(i);
        }
        if (plea == WHOM_TO) {
            for (i = 0; i < 3; i++)
                choice(i, "The ", people_of(i + 1), "");
            choice(3, "Never mind.", "", "");
        } else if (lines_of[plea] > 1)
            for (i = 0; i < 2; i++)
                tell_line(beside(i), text, i + 1, under(i));
    }
    para_text(23, lines_of[plea] > 1 ? choose_hint : go_hint);
}
