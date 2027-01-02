/* What is told in a box of its own on the map, in the Amiga's words, one box after another; and what is said about a place for a town.  hints.c asks for them (hint TALE_BOX).
   When, in the Amiga's program: @WELLSEASONED hunk 89 +$414E, @REFIT hunk 79 +$2DA, @KINGVICTORY hunk 96 +$6422, @EXTINCT hunk 89 +$27E, @USEDUPTOOLS hunk 62 +$1E0, @REBELUP, @REBELUP50 and @REBELDOWN hunk 70
   +$2328, @LOOTFOREIGN hunk 83 +$47BA, @CARGOCAPTURE hunk 86 +$85A, the places for towns hunk 15 +$17F4.
   @WARN1, @WARN2 and @WARN3 hunk 79 +$5FA (army.c warn()),
   @INDIANGIVEFOOD, @INDIANGIVESTUFF hunk 94 from +$ABE, @NOMOREWAGONS hunk 93 +$1F8, @KINGBUY hunk 70 +$1B34, @SNEAK hunk 47 +$538, @CONSIDER hunk 49 +$B54, @INTERVENTION and @INTERVENE
   hunk 70 +$16BE and +$1230, @INDIANGRUDGE hunk 89 +$1AE8, @INDIANSURPRISE before a brave attacks (hunk 89), @INVASION and @TORYUPRISING hunk 70 +$F40 and +$A5C;
   TALE_WAR: @INDEPENDENCE, @SEIZURESEA (for +$234's @SEIZURE too) and @SEIZURELAND hunk 70 +$1AA8, +$63C and +$648, @AMBUSHHINT hunk 49 +$BA2, @HOWTOWIN hunk 86 +$3144.  In code bank Q (bank 12). */
#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#include <string.h>
#include "game.h"
#include "texts.h"
#include "tribe_text.h"

#define NONE 255
#define PIONEER 2
#define CONVERT 27
#define MOST 8
#define UNTOLD 255
#define KIND 31                         /* t_kind: and for TALE_CARGO which ship has it, from bit 5 on */

static uint8_t n_tales, t_kind[4 * MOST];           /* (t_good: for gifts, and whose: the good, and the tribe in the upper half) */
static uint8_t tens;                    /* how many tens of percent for independence he has been told of */
static uint8_t t_pick;                  /* a question: 0 no, 1 yes */

#define t_arg (t_kind + MOST)            /* (one after another, so that they move together) */
#define t_town (t_kind + 2 * MOST)
#define t_good (t_kind + 3 * MOST)

/* ---- the list ---- */
void tales_forget(void) __banked
{
    n_tales = units_full = 0;
    tens = UNTOLD;
}

static uint8_t at_once(uint8_t kind) { return (uint8_t)(kind - TALE_SURPRISE) <= TALE_SNEAK - TALE_SURPRISE; }                /* the first to be told, before the turn's battles: an attack, or who has landed */

void tell_tale(uint8_t kind, uint8_t arg, uint8_t town) __banked
{
    static uint8_t i, first;

    if (kind == TALE_CONSIDER)                          /* (the war has just begun) */
        tell_tale(TALE_WAR, WAR_BEGINS, NONE);
    if ((kind < TALE_INVASION && options & NO_REPORTS) || n_tales >= MOST)
        return;
    first = at_once(kind);
    if (first)
        memmove(t_kind + 1, t_kind, 4 * MOST - 1);
    i = first ? 0 : n_tales;
    n_tales++;
    t_kind[i] = kind;
    t_arg[i] = arg;
    t_town[i] = town;
}

void tell_gift(uint8_t good, uint8_t tons, uint8_t town, uint8_t tribe) __banked          /* braves have brought something */
{
    t_good[n_tales & (MOST - 1)] = tribe << 4 | good;
    tell_tale(good ? TALE_GIFT : TALE_FOOD, tons, town);
}

static uint8_t towns_of(uint8_t nation)
{
    static uint8_t i, n;

    for (i = n = 0; i < nc; i++)
        if (cnation[i] == nation)
            n++;
    return n;
}

uint8_t enough_wagons(void) __banked                    /* the open town has made a wagon train, but may there be one more?  As many as there are towns */
{
    static uint8_t i, n, m, k;

    if (rec[R_ITEM] != 43)                              /* (economy.c UNIT_ITEM + 1) */
        return 0;
    k = rec_col;
    m = cnation[k];
    for (i = n = 0; i < nu; i++)
        if (unation[i] == m && utype[i] == 12)
            n++;
    if (n < towns_of(m))
        return 0;
    if (!m && !still(EV_WAGONS, k, 0))
        tell_tale(TALE_WAGONS, n, k);
    return 1;
}

uint8_t sneak_due(void) __banked { return n_tales && at_once(t_kind[0]); }

uint8_t tale_due(void) __banked
{
    if (tens == UNTOLD)
        tens = rebels / 10;
    t_pick = 0;
    if (units_full) {
        units_full = 0;
        tell_tale(TALE_WAR, WAR_FULL, NONE);
    }
    return n_tales;
}

static void told(void)                                  /* the first of them has been read */
{
    if (t_kind[0] == TALE_WAR && !t_arg[0]) {          /* (WAR_BEGINS) */
        t_arg[0] = WAR_AMBUSH;                          /* (and then how to fight it) */
        return;
    }
    n_tales--;                                          /* (the others move up) */
    memcpy(t_kind, t_kind + 1, 4 * MOST - 1);
}

uint8_t tale_does(uint8_t key, uint8_t row) __banked
{
    static uint8_t kind;

    kind = t_kind[0] & KIND;
    if (kind >= TALE_NO_PORT) {
        if (row != 255) {                               /* (each has a row or two) */
            if (row >= gold_top && row <= gold_end)
                ;
            else if ((t_pick && row < gold_top && row + 4 > gold_top) || (!t_pick && row > gold_end && row < gold_end + 4))
                t_pick ^= 1;
            else
                return HINT_STAYS;
        } else if (key == K_UP || key == K_DOWN) {
            t_pick ^= 1;
            return HINT_MOVED;
        } else if (key == K_ESC)
            t_pick = 0;
        else if (key != K_ENTER && key != ' ')
            return HINT_STAYS;
    }
    told();
    return kind >= TALE_NO_PORT && t_pick && good_site(kind + 1) ? HINT_FOUND : HINT_CLOSES;
}

/* ---- the words ---- */
static const char *const tribe_word[8] = { TRIBE_WORDS };
static const char *const beaten[8] = { "the Holy Roman Empire", "the Portuguese", "the Ottoman Turks", "the Barbary Pirates", "Russia", "Prussia", "Sweden", "Denmark" };
static const char *const general[4] = { "British General Cornwallis", "French General Lafayette", "Spanish Generals", "Dutch Admiral de Ruyter" };          /* @FRIEND */
static char town[33];

void draw_tale(void) __banked
{
    static uint8_t kind, arg, k, row;

    kind = t_kind[0] & KIND;
    arg = t_arg[0];
    k = t_town[0];
    if (kind == TALE_FOOD || kind == TALE_GIFT)
        speaker(t_good[0] >> 4 << 1);
    else if (kind >= TALE_SNEAK && kind <= TALE_JOINS)
        speaker(MAYORS + home_of(arg));
    else if (kind == TALE_GRUDGE || kind == TALE_SURPRISE)
        speaker(arg << 1 | 1);
    else if (kind != TALE_KING)
        speaker(kind == TALE_REFIT || kind == TALE_SEA ? SAILOR : kind == TALE_REBELS || kind == TALE_TORIES || kind == TALE_EXTINCT || kind == TALE_ARMY ? GENTLEMAN : kind >= TALE_INVASION && kind <= TALE_WAR ? TROOPER : SCOUT_MAN);
    told_s[0] = country_of(PLAYER);
    told_s[1] = home_port;
    told_s[2] = beaten[HIS_FOE];
    told_n[0] = arg;
    told_n[1] = kind == TALE_TOWNS ? arg : tax;
    told_n[2] = arg;
    if (kind == TALE_FLEET) {                           /* (k: whose) */
        told_s[0] = people_of(k);
        told_s[1] = port_name[home_of(k)];
        told_n[0] = 100 * (uint16_t)arg;
    } else if (kind == TALE_CARGO) {                    /* (k: whose, whose now, and what) */
        told_s[0] = people_of(k >> 6);
        told_s[1] = good_name[k & 15];
        told_s[2] = people_of((k >> 4) & 3);
        told_s[3] = unit_name[13 + (t_kind[0] >> 5)];
    } else if (k != NONE) {
        town[put_colony_name(town, 0, k)] = 0;
        told_s[1] = town;
    }
    if (kind == TALE_FOOD || kind == TALE_GIFT) {
        told_s[0] = tribe_word[t_good[0] >> 4];
        told_s[2] = good_name[t_good[0] & 15];
    } else if (kind == TALE_SNEAK)
        told_s[0] = people_of(arg);
    else if (kind == TALE_CONSIDER) {
        told_s[0] = nation_name[arg];
        told_n[0] = 2000 + 1500 * DIFFICULTY;
    } else if (kind == TALE_JOINS) {
        told_s[3] = k == NONE ? "our shores" : town;
        told_s[0] = nation_name[arg];
        told_s[1] = country_of(PLAYER);
        told_s[2] = general[home_of(arg)];
    } else if (kind == TALE_LANDS || kind == TALE_WAGONS || kind == TALE_NEAR) {
        told_s[0] = town;
        if (kind == TALE_LANDS)
            told_s[1] = people_of(arg);
        else
            told_n[0] = towns_of(PLAYER);
    } else if (kind == TALE_REFIT || kind == TALE_ARMY)
        told_s[0] = unit_name[arg];
    else if (kind == TALE_EXTINCT || kind == TALE_GRUDGE || kind == TALE_SURPRISE) {
        told_s[0] = told_s[2] = tribe_word[arg];
        if (kind == TALE_GRUDGE)
            told_s[1] = told_s[0];
    }
    else if (kind == TALE_WAR)
        told_s[0] = unit_name[k];
    if (kind == TALE_WAR && arg)
        k = T_AMBUSHHINT - 1 + arg + (k < 13);          /* (the last: at sea, or on land; the others have no town: 255) */
    else
        k = T_WELLSEASONED + kind;
    if (kind == TALE_REBELS && arg >= 50)
        k = T_REBELUP50;
    row = tell(3, k);
    if (kind >= TALE_NO_PORT) {
        tell_line(row + 1, k, 1, t_pick ? BG_HEAD : GOLD);
        tell_line(row + 3, k, 2, t_pick ? GOLD : BG_HEAD);
    }
    para_text(23, kind >= TALE_NO_PORT ? choose_hint : go_hint);
}

void wagon_words(uint8_t lost, uint8_t tribe) __banked  /* a visit to an angry tribe (visit.c) */
{
    told_s[0] = tribe_word[tribe];
    tell(3, lost ? T_KILLWAGONS : T_GRUDGEWAGONS);
}

/* ---- the prices in Europe that have changed (hints.c) ---- */
static uint8_t was[16];
static uint16_t rose, fell;

uint8_t prices_due(uint8_t fresh) __banked              /* fresh: another game, whose prices are not news */
{
    static uint8_t g;

    rose = fell = 0;
    for (g = 0; g < 16; g++) {
        if (price[g] > was[g])
            rose |= (uint16_t)1 << g;
        else if (price[g] < was[g])
            fell |= (uint16_t)1 << g;
        was[g] = price[g];
    }
    return !fresh && !rebellion && !(options & NO_REPORTS) && (rose | fell) != 0;
}

void draw_prices(void) __banked
{
    static uint8_t g, row;
    static uint16_t bit_of;

    row = 3;
    bit_of = 1;
    for (g = 0; g < 16; g++) {
        if ((rose | fell) & bit_of) {
            told_s[0] = good_name[g];
            told_s[1] = home_port;
            told_n[0] = price[g] ? price[g] - 1 : 0;
            row = tell(row, rose & bit_of ? T_PRICEUP : T_PRICEDOWN);
        }
        bit_of <<= 1;
    }
}

/* ---- a place for a town ---- */
static uint8_t says(uint8_t kind)
{
    tell_tale(kind, 0, 0);
    return 0;
}

uint8_t good_site(uint8_t from) __banked                /* the chosen unit is to found one here: 0 when something is said about it first.  from: the questions before that one have been answered */
{
    static uint8_t i, d, x, y, v, n, wood;
    static uint16_t at;

    i = sel;
    if (utype[i] > 5 || uspec[i] == CONVERT || colony_at(ux[i], uy[i]) != 255)
        return 1;
    if (rebellion) {
        tell_tale(TALE_WAR, WAR_NO_TOWNS, NONE);
        return 0;
    }
    x = ux[i];
    y = uy[i];
    v = terrain_map[(uint16_t)y * MAP_W + x];
    if (uboard[i] || is_water_sq(v)) {
        return says(TALE_SEA);
    }
    for (d = 0; d < 8; d++) {
        n = colony_at(x + DX[d], y + DY[d]);
        if (n != 255) {
            tell_tale(TALE_NEAR, 0, n);
            return 0;
        }
    }
    if (v >> 5 == 5 || (v & 31) == 24) {
        return says(v >> 5 == 5 ? TALE_MOUNTAIN : TALE_ARCTIC);
    }
    if (options & NO_HINTS)                             /* PORT */
        return 1;
    if (from <= TALE_NO_PORT && !coastal(x, y)) {
        return says(TALE_NO_PORT);
    }
    if (DIFFICULTY > 1)
        return 1;
    n = wood = 0;
    for (d = 0; d < 9; d++) {                           /* this square too */
        at = (uint16_t)y * MAP_W + x;
        if (d < 8)
            at += DX[d] + (int16_t)DY[d] * MAP_W;
        v = terrain_map[at];
        if (is_water_sq(v))
            ;
        else if (v & 0x20)                                   /* hills or mountains */
            n++;
        else {
            v &= 31;
            if (v != 24 && v != 1)                      /* (nor desert) */
                n++;
            if (v >= 8 && v < 24)
                wood = 1;
        }
        v = resource_map[at >> 1];
        if (at & 1)
            v >>= 4;
        v &= 15;
        if (v && v != LOST_CITY)                        /* a prime resource counts as one more, fish too */
            n++;
    }
    if (from <= TALE_NO_SPACES && n < 4) {
        return says(TALE_NO_SPACES);
    }
    if (from <= TALE_NO_WOOD && !wood) {
        return says(TALE_NO_WOOD);
    }
    return 1;
}

/* ---- as a turn ends ---- */
void mend(void) __banked                                /* ships under repair in a town: two turns' work in each (tools/combat.py) */
{
    static uint8_t i;

    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && uflag[i] & HURT && is_ship(utype[i]) && ux[i] < MAP_W) {
            if (uwork[i] > 2)
                uwork[i] -= 2;
            else {
                uwork[i] = 0;
                uflag[i] &= ~HURT;
                tell_tale(TALE_REFIT, utype[i], colony_at(ux[i], uy[i]));
            }
        }
}

static void mood(void)                                  /* what the colonies think of independence, at every ten per cent */
{
    static uint8_t k, n;

    if (tens == UNTOLD)
        tens = rebels / 10;
    n = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER && n < 4)
            n += cpop[k];
    if (rebellion || n < 4)
        return;
    if (rebels / 10 > tens) {
        tens = rebels / 10;
        tell_tale(TALE_REBELS, rebels, 0);
    } else if ((uint8_t)(rebels + 4) / 10 < tens) {
        tens = rebels / 10;
        tell_tale(TALE_TORIES, rebels, 0);
    }
}

void tidings(void) __banked                             /* what the calendar brings.  PORT: he is warned ten years before the end */
{
    mood();
    if (turn == 108 && !(options & NO_HINTS))
        tell_later(EV_FAITH, 255, 1, 0);
    else if (turn == PEACE_ENDS - 20 && !rebellion)
        tell_later(EV_FAITH, 255, 2, 0);
    else if (turn == WAR_ENDS - 20 && rebellion == AT_WAR)
        tell_later(EV_FAITH, 255, 3, 0);
}
