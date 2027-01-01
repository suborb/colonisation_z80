/* The lost cities: what the player's people find in one.  The rules are in tools/cities.py: tools/play_check.py compares this with it.
   In code bank Q (bank 12).  Only `rumor` (which screen it is), `fountain` and `rumours` are in the main memory. */
#include "game.h"

uint8_t rumor, fountain, rumours;

#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#include "city_tab.h"
#include "texts.h"
#include "tribe_text.h"

#define DE_SOTO 7                       /* a father */
#define PIONEER 2
#define SCOUT 5
#define TREASURE 10
#define SEASONED 22
#define NONE 255

extern uint8_t t_met[];                 /* natives.c, in bank D */

uint8_t r_unit, r_pick, r_tribe;
uint16_t r_sum;
static uint8_t level, good, roll, angry, away, whose;             /* good: with de Soto a scout meets with nothing bad */

static void near_tribe(void)                            /* the nearest village: how far, and whose; the last of equals */
{
    static uint8_t v, d, e;

    away = 255;
    whose = NONE;
    for (v = 0; v < nv; v++) {
        if (wx[v] == NONE)
            continue;
        d = wx[v] > ux[r_unit] ? wx[v] - ux[r_unit] : ux[r_unit] - wx[v];
        e = wy[v] > uy[r_unit] ? wy[v] - uy[r_unit] : uy[r_unit] - wy[v];
        d = d > e ? d + (e >> 1) : e + (d >> 1);
        if (d <= away) {
            away = d;
            whose = wtribe[v];
        }
    }
}

static uint8_t dice(uint8_t n, uint8_t most)
{
    static uint8_t sum;

    for (sum = 0; n; n--)
        sum += range(1, most);
    return sum;
}

static uint8_t bad_luck(void) { return roll <= 10 ? VANISHED : NOTHING; }

static uint8_t few(void)                                /* there are too few of us for anybody to vanish */
{
    static uint8_t k, towns;
    static uint16_t people;

    people = towns = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER) {
            towns++;
            people += cpop[k];
        }
    if (people <= 4 && towns <= 2)
        return 1;
    return utype[r_unit] == PIONEER && people <= 8 && range(0, 1);
}

static const uint8_t drawn[] = { 0, FOUNTAIN, CIBOLA, RUINS, MOUNDS, VANISHED, NOTHING, GIFT, SHRINES, SURVIVORS };

static uint8_t come_upon(void)
{
    static uint8_t v, high, kind, least, what;
    static int8_t delta;

    v = terrain_map[(uint16_t)uy[r_unit] * MAP_W + ux[r_unit]];
    high = v & 32;
    kind = (v & 31) < 24 ? v & 7 : 0;
    near_tribe();
    least = 0;
    for (;;) {
        if (least < 3)
            least++;
        v = range(1, 9);
        if (v < least)
            v = least;
        what = drawn[v];
        roll = range(1, 100) + 10 * level;
        if ((what == VANISHED || what == SHRINES) && range(0, level)) {
            if (good)
                continue;
            what = NOTHING;
        }
        if (what == FOUNTAIN) {
            if (rebellion)
                what = CIBOLA;
            else if (!good && (high || kind < 4 || (rumours & 7) < WARM))
                what = bad_luck();
        }
        if (what == CIBOLA) {
            v = high || kind == 1;
            if (good && !range(0, 2))
                v = 1;
            if (v && (rumours & 56) < 8 * SEVEN && free_slot() < MAXU) {
                rumours += 8;
                r_sum = 100 * (uint16_t)(20 + 10 * level + range(1, 20));
            } else
                what = roll > 10 && roll < 25 ? SHRINES : bad_luck();
        }
        if (what == SHRINES) {
            if (good)
                continue;
            if (away > 2)
                what = NOTHING;
            else {
                r_tribe = whose;
                delta = range(1, 6) + 5 * ((int8_t)DIFFICULTY - (int8_t)level) + 5;
                if (delta > 0 && d_get(t_met + whose))
                    offend(whose, delta);
            }
        }
        if (what == GIFT)
            r_sum = 2 * dice(4, 10);
        if (what == VANISHED) {
            if (!(rumours & SPARED)) {                  /* (the first time it is burial mounds) */
                rumours |= SPARED;
                what = MOUNDS;
            } else if (few())
                what = NOTHING;
        }
        if (good && (what == VANISHED || what == NOTHING))
            continue;
        if (what == RUINS)
            r_sum = 5 * dice(3, 8) * (level + 2);
        if (what == SURVIVORS && free_slot() >= MAXU) {
            what = RUINS;
            r_sum = 10 * dice(3, 8);
        }
        return what;
    }
}

static uint8_t dig(void)                                /* the burial mounds; whose they were is told afterwards */
{
    near_tribe();
    if (away > 26)
        away = 26;
    angry = whose != NONE && range(1, (away + 5) << level) <= 3 && d_get(t_met + whose);
    if (angry)
        r_tribe = whose;
    if (roll < 25)
        return EMPTY;
    if (roll < 50 || (roll < 65 && !angry) || free_slot() >= MAXU) {
        r_sum = 10 * dice(3, 8);
        return TRINKETS;
    }
    r_sum = 100 * (uint16_t)(20 + 2 * (range(1, 8) + 2 * level));
    return HOARD;
}

static void show(uint8_t what)
{
    static uint8_t x, y;

    x = ux[r_unit];
    y = uy[r_unit];
    rumor = what;
    if (what == FOUNTAIN)
        cut(CUT_FOUNTAIN);
    else if (what == GIFT || what == RUINS || what == TRINKETS)
        gold += r_sum;
    else if (what == CIBOLA || what == HOARD)
        new_unit(TREASURE, x, y, r_sum / 100);
    else if (what == SURVIVORS)
        new_unit(0, x, y, NO_SPECIALTY);
    else if (what == VANISHED)
        lose_unit(r_unit);
    else if (what == SACRED)
        offend(r_tribe, GRAVE_ANGER);
}

void explore(uint8_t i) __banked                                 /* the player's unit i has just moved: into a lost city, or next to strangers? */
{
    if (utype[i] == TREASURE || !raze_city((uint16_t)uy[i] * MAP_W + ux[i])) {
        meet_near(i);
        return;
    }
    r_unit = i;
    r_pick = angry = 0;
    r_sum = 0;
    r_tribe = NONE;
    level = utype[i] != SCOUT ? 0 : uspec[i] == SEASONED ? 2 : 1;
    good = level && has_father(DE_SOTO);
    if (good)
        level++;
    if ((rumours & 7) < WARM)
        rumours++;
    show(come_upon());
}

void rumor_key(uint16_t keys) __banked
{
    if (rumor == MOUNDS && (keys & (DIR_N | DIR_S)))
        r_pick ^= 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (rumor == MOUNDS && !r_pick) {
            show(dig());
            return;
        }
        if (angry) {
            angry = 0;
            show(SACRED);
            return;
        }
        if (rumor == FOUNTAIN) {                        /* one after the other, on the screen of the docks */
            fountain = YOUTH;
            choosing = CHOOSE_EMIGRANT;
            pick = 0;
        }
        rumor = 0;
    }
}

static const char *const their_name[8] = { TRIBE_WORDS };
static const uint8_t found_text[HOARD + 1] = {          /* by rumor */
    0, T_LOSTCITY6, T_LOSTCITY5, T_LOSTCITY8, T_LOSTCITY4, T_LOSTCITY9, T_LOSTCITY7, T_LOSTCITY3, T_LOSTCITY2, T_LOSTCITY1, T_SCREWED, T_BURIAL1, T_BURIAL2, T_BURIAL3
};

void draw_rumor(void) __banked
{
    box();
    para_text(0, "A lost city!");
    speaker(SCOUT_MAN);
    told_s[0] = rumor == SURVIVORS ? country_of(PLAYER) : r_tribe != NONE ? their_name[r_tribe] : "";
    told_n[0] = told_n[1] = r_sum;
    tell(3, found_text[rumor]);
    if (rumor == MOUNDS) {
        para_width = 62;                                /* (below the portrait) */
        tell_line(12, T_LOSTCITY4, 1, r_pick ? BG_HEAD : GOLD);
        tell_line(14, T_LOSTCITY4, 2, r_pick ? GOLD : BG_HEAD);
    }
    para_text(23, rumor == MOUNDS ? choose_hint : go_hint);
}
