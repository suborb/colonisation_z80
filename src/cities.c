/* The lost cities: what the player's people find in one.  The rules are in tools/cities.py: tools/play_check.py compares this with it.
   In code bank G (bank 35).  Only `rumor` (which screen it is) and `fountain` are in the main memory. */
#include "game.h"

uint8_t rumor, fountain;

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#include "city_tab.h"
#include "texts.h"
#include "tribe_text.h"

#define DE_SOTO 7                       /* a father */
#define SCOUT 5
#define TREASURE 10
#define SEASONED 22
#define NONE 255

uint8_t r_unit, r_pick, r_tribe;
uint16_t r_sum;

static uint8_t draw_lot(const uint8_t *chance, uint8_t bad)     /* one of a list of chances out of 100; the first ones add up to `bad`, and never come with de Soto */
{
    static uint8_t r, k;

    r = has_father(DE_SOTO) ? bad + rnd() % (uint8_t)(100 - bad) : rnd() % 100;
    for (k = 0; r >= chance[k]; k++)
        r -= chance[k];
    return k;
}

static void come_upon(uint8_t what)
{
    static uint8_t x, y, n;

    x = ux[r_unit];
    y = uy[r_unit];
    if (r_tribe == NONE)
        what = what == SHRINES ? NOTHING : what == SACRED ? EMPTY : what;
    if (free_slot() >= MAXU)                            /* no room for more units */
        what = what == SURVIVORS || what == CIBOLA || what == FOUNTAIN ? RUINS : what == HOARD ? TRINKETS : what;
    rumor = what;
    if (what == FOUNTAIN)
        cut(CUT_FOUNTAIN);
    n = sum_most[what];
    if (n) {
        n = sum_least[what] + rnd() % (uint8_t)(n - sum_least[what] + 1);
        if (what == CIBOLA || what == HOARD) {
            r_sum = 100 * (uint16_t)n;
            new_unit(TREASURE, x, y, n);
        } else {
            r_sum = 10 * (uint16_t)n;
            gold += r_sum;
        }
    } else if (what == SURVIVORS)
        new_unit(0, x, y, NO_SPECIALTY);
    else if (what == VANISHED)
        lose_unit(r_unit);
    else if (what == SHRINES)
        offend(r_tribe, SHRINE_ANGER);
    else if (what == SACRED)
        offend(r_tribe, GRAVE_ANGER);
}

void explore(uint8_t i) __banked                                 /* the player's unit i has just moved: into a lost city? */
{
    static uint8_t v, d, e, best;

    if (utype[i] == TREASURE || !raze_city((uint16_t)uy[i] * MAP_W + ux[i]))
        return;
    r_unit = i;
    r_pick = 0;
    r_tribe = NONE;
    best = NEAR + 1;
    for (v = 0; v < nv; v++) {
        if (wx[v] == NONE)
            continue;
        d = wx[v] > ux[i] ? wx[v] - ux[i] : ux[i] - wx[v];
        e = wy[v] > uy[i] ? wy[v] - uy[i] : uy[i] - wy[v];
        if (e > d)
            d = e;
        if (d < best) {
            best = d;
            r_tribe = wtribe[v];
        }
    }
    d = utype[i] != SCOUT ? 0 : uspec[i] == SEASONED ? 2 : 1;
    come_upon(NOTHING + draw_lot(city_chance + 9 * d, city_bad[d]));
}

void rumor_key(uint16_t keys) __banked
{
    if (rumor == MOUNDS && (keys & (DIR_N | DIR_S)))
        r_pick ^= 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (rumor == MOUNDS && !r_pick) {
            come_upon(SACRED + draw_lot(dig_chance, DIG_BAD));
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
    plat_fill(0, 0, 0, 192, BG_HEAD);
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
