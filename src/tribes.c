/* What the natives ask of the player, his missionaries in their villages, the other powers' missions, and the tribes' quarrels with those powers.  The rules are in tools/tribes.py: tools/play_check.py
   compares this with it.  In code bank Q (bank 12).  The first part is in the main code and memory: the villages' variables are in bank D. */
#include "game.h"
#include "tribes.h"

uint8_t plea, p_unit, p_town, p_village, p_say, p_first, p_lost, tribe_foe[9];
uint8_t p_good, p_brave, p_worth, might_there, stop_x, stop_y;
uint16_t p_sum;
int8_t p_delta;                         /* what temper() (natives.c) shall do to the tribe */

/* natives.c, in bank D */
extern uint8_t v_mission[], v_size[], t_met[], t_count[];
extern uint8_t v_flags[];
extern int16_t t_anger[], v_anger[], t_muskets[], t_herds[], t_horses[];

#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#define SOME
#define USES_TRIBE_LEVEL
#include "combat_tab.h"
#include "tribe_text.h"
#include "texts.h"

#define NONE 255
#define EXPERT 16
#define CAPITAL 4
#define BRAVE 19                        /* and armed, mounted, both */
#define JESUIT 24
#define BREBEUF 22                      /* a father */
#define REACH 8

enum { AT_IT, TOO_FAR, NO_GOLD, WARPATH, CONVERTED, SCORCHED };         /* p_say, for ANSWER */

uint8_t p_pick, p_who, p_foe;

static const char *const tribe_word[8] = { TRIBE_WORDS };
static const uint8_t lines_of[17] = { 1, 3, 4, 2, 1, 2, 2, 1, 1, 1, 1, 1, 1, 2, 2, 1, 1 };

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

/* ---- what a tribe thinks of the powers ---- */
uint8_t anger_at(uint8_t t, uint8_t power) __banked     /* PORT: with the other powers it is war or not */
{
    if (!power)
        return d_get16(t_anger + t);
    return tribe_foe[t] && (tribe_foe[t] & 3) == power ? 75 : 0;
}

void incite(uint8_t power, uint8_t t) __banked          /* for as long as 100 points take to wear off */
{
    static uint8_t n;

    n = d_get(t_count + t);
    n = n ? 80 / n : 80;
    if (n < 5)
        n = 5;
    if (n > 60)
        n = 60;
    tribe_foe[t] = power + 4 * n;
}

static uint16_t price_of_war(uint8_t power, uint8_t sly)        /* what the tribe of p_village wants to attack somebody */
{
    static uint8_t t, v, m;
    static int16_t n;
    static int32_t sum;

    t = wtribe[p_village];
    n = d_get16(t_muskets + t);
    if (n < 0)
        n = 0;
    n += d_get16(t_herds + t) + (might_of(NATIVE + t, 0) >> 3);
    n += n + 6 * d_get(t_count + t);
    sum = (int32_t)(75 + anger_at(t, power)) * n;
    if (home_of(power) == FRANCE)
        sum = sum * 2 / 3;
    for (v = 0; v < nv; v++) {
        m = d_get(v_mission + v);
        if (wtribe[v] != t || wx[v] == 255 || m == NONE || (m & 15) != power)
            continue;
        n = m & EXPERT ? 1000 : 250;
        if (d_get(v_flags + v) & CAPITAL)
            n += n;
        sum -= n;
    }
    if (sly)
        sum -= 1500;
    if (d_get(v_flags + p_village) & CAPITAL)
        sum -= 500;
    return sum < 500 ? 500 : sum > 60000 ? 60000 : sum;
}

/* ---- the end of a turn ---- */
void rival_missions(void) __banked                               /* before the braves move */
{
    static uint8_t m, t, j, start, won;
    static uint16_t price;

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
        won = denounce(p_who, 0);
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
                incite(p_foe, t);
            else {
                price = price_of_war(p_who, 0);
                if (!(d_get(t_met + t) & 1) || anger_at(t, PLAYER) >= 75 || purse[p_who] < price)
                    return;
                purse[p_who] -= price;
                offend(t, 100);
            }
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

void natives_ask(void) __banked                                  /* after the braves have moved: what is it that they ask for?  And who declares war? */
{
    static uint8_t t, angry, b;
    static uint16_t n;

    p_pick = 0;
    for (t = 0; t < 8; t++)
        tribe_foe[t] = tribe_foe[t] >= 8 ? tribe_foe[t] - 4 : 0;
    if (plea >= WANT_GOODS && plea <= COMPLAIN) {       /* is there still what they want? */
        load_colony(p_town);
        n = stock(plea == WANT_GOODS ? p_good : 0);
        if (cnation[p_town] != PLAYER || (plea != COMPLAIN && !n))
            plea = 0;
        else if (plea != COMPLAIN && p_sum > n)
            p_sum = n;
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
uint8_t wagon_at(void) __banked                         /* the player's at stop_x, stop_y: its first hold, or NONE */
{
    static uint8_t i, h;

    for (i = 0; i < nu; i++)
        if (utype[i] == 12 && unation[i] == PLAYER && ux[i] == stop_x && uy[i] == stop_y)
            for (h = 0; h < nhold; h++)
                if (hold_ship[h] == i)
                    return h;
    return NONE;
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
    static uint8_t m;

    if (pick == 1)
        plea = WHOM_TO;
    if (pick)
        return 0;
    m = d_get(v_mission + p_village);
    if (m == NONE || !(m & 15))
        return 1;
    p_who = m & 15;
    m = denounce(PLAYER, expert());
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
    p_sum = price_of_war(PLAYER, expert());
    plea = FOR_GOLD;
}

static void hands_over(void)                             /* the goods that they have demanded */
{
    static uint8_t t, unarmed, afoot;

    t = wtribe[p_village];
    d_put16(v_anger + p_village, 0);
    calm_down(t, p_worth);
    load_colony(p_town);
    add_stock(p_good, -(int16_t)p_sum);
    save_colony();
    unarmed = utype[p_brave] == BRAVE || utype[p_brave] == BRAVE + 2;
    afoot = utype[p_brave] == BRAVE || utype[p_brave] == BRAVE + 1;
    if (unation[p_brave] != NATIVE)
        unarmed = afoot = 0;
    if (p_good == G_MUSKETS) {
        if (unarmed)
            utype[p_brave]++;
        else
            d_add(t_muskets + t, 1);
    }
    if (p_good == G_HORSES) {
        d_add(t_herds + t, 1);
        if (afoot)
            utype[p_brave] += 2;
        else
            d_add(t_horses + t, 50);
    }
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
                incite(p_foe, wtribe[p_village]);
                answer(WARPATH);
            }
        } else if (was == WANT_GOODS) {
            if (pick)
                hands_over();
            else
                p_delta = DEFIED;
        } else if (was == WANT_WAGON) {
            if (pick)
                p_delta = DEFIED;
            else
                wagon_robbed();
        } else if (was == BEG_FOOD)
            begged(pick);
        else if (was == WELCOME)
            smoke(pick);
    }
    return 0;
}

/* ---- the screens ---- */
static const uint8_t plea_text[17] = {                  /* by plea: the Amiga's text; NONE: in draw_plea() */
    NONE, NONE, T_INDIANWARPATH, T_INDIANWARPATH2, NONE, T_INDIANCITY, T_INDIANBEGFOOD, T_INDIANCOMMENT, T_INDIANWAR, NONE, NONE, T_INDIANWARFARE, NONE, T_INDIANWAGONS,
    T_INDIANWELCOME, T_INDIANPEACE, T_INDIANSHUN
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
    if (p_say == WARPATH) {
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
        para_text(3, "What shall your missionary do?");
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
        if (plea == WELCOME)
            told_s[1] = t < 2 ? "cities" : t < 5 ? "villages" : "camps";
        i = tell(3, text) + 1;
        if (plea == FOR_GOLD)
            purse_note(i);
        if (plea == PIPE)
            tell(i, T_INDIANCOME);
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
