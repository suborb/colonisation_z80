/* What is told in a box of its own on the map, in the Amiga's words, one box after another; and what is said about a place for a town.  hints.c asks for them (hint TALE_BOX).
   When, in the Amiga's program: @WELLSEASONED hunk 89 +$414E, @REFIT hunk 79 +$2DA, @KINGVICTORY hunk 96 +$6422, @EXTINCT hunk 89 +$27E, @USEDUPTOOLS hunk 62 +$1E0, @REBELUP, @REBELUP50 and @REBELDOWN hunk 70
   +$2328, the places for towns hunk 15 +$17F4.
   On the Next in bank 30, after the towns' records; on the Aquarius+ in bank 43. */
#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_30
#pragma constseg BANK_30
#pragma bssseg BANK_30
#endif
#include "game.h"
#include "texts.h"
#include "tribe_text.h"

#define NONE 255
#define PIONEER 2
#define CONVERT 27
#define MOST 8
#define UNTOLD 255

static uint8_t n_tales, t_kind[MOST], t_arg[MOST], t_town[MOST];
static uint8_t tens;                    /* how many tens of percent for independence he has been told of */
static uint8_t t_pick;                  /* a question: 0 no, 1 yes */

/* ---- the list ---- */
void tales_forget(void) __banked
{
    n_tales = 0;
    tens = UNTOLD;
}

void tell_tale(uint8_t kind, uint8_t arg, uint8_t town) __banked
{
    if ((kind < TALE_SEA && options & NO_REPORTS) || n_tales >= MOST)
        return;
    t_kind[n_tales] = kind;
    t_arg[n_tales] = arg;
    t_town[n_tales++] = town;
}

uint8_t tale_due(void) __banked
{
    if (tens == UNTOLD)
        tens = rebels / 10;
    t_pick = 0;
    return n_tales;
}

static void told(void)                                  /* the first of them has been read */
{
    static uint8_t i;

    n_tales--;
    for (i = 0; i < n_tales; i++) {
        t_kind[i] = t_kind[i + 1];
        t_arg[i] = t_arg[i + 1];
        t_town[i] = t_town[i + 1];
    }
}

uint8_t tale_does(uint8_t key, uint8_t row) __banked
{
    static uint8_t kind;

    kind = t_kind[0];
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
static char town[33];

void draw_tale(void) __banked
{
    static uint8_t kind, arg, k, row;

    kind = t_kind[0];
    arg = t_arg[0];
    k = t_town[0];
    if (kind != TALE_KING)
        speaker(kind == TALE_REFIT || kind == TALE_SEA ? SAILOR : kind == TALE_REBELS || kind == TALE_TORIES || kind == TALE_EXTINCT ? GENTLEMAN : SCOUT_MAN);
    told_s[0] = country_of(PLAYER);
    told_s[1] = home_port;
    told_s[2] = beaten[turn / 15 & 7];
    told_n[0] = arg;
    told_n[1] = tax;
    if (k != NONE) {
        town[put_colony_name(town, 0, k)] = 0;
        told_s[1] = town;
    }
    if (kind == TALE_REFIT)
        told_s[0] = unit_name[arg];
    else if (kind == TALE_EXTINCT)
        told_s[0] = tribe_word[arg];
    else if (kind == TALE_NEAR)
        told_s[0] = town;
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
uint8_t good_site(uint8_t from) __banked                /* the chosen unit is to found one here: 0 when something is said about it first.  from: the questions before that one have been answered */
{
    static uint8_t i, d, x, y, v, n, wood;
    static uint16_t at;

    i = sel;
    if (utype[i] > 5 || uspec[i] == CONVERT || rebellion || colony_at(ux[i], uy[i]) != 255)
        return 1;
    x = ux[i];
    y = uy[i];
    v = terrain_map[(uint16_t)y * MAP_W + x];
    if (uboard[i] || is_water_sq(v)) {
        tell_tale(TALE_SEA, 0, 0);
        return 0;
    }
    for (d = 0; d < 8; d++) {
        n = colony_at(x + DX[d], y + DY[d]);
        if (n != 255) {
            tell_tale(TALE_NEAR, 0, n);
            return 0;
        }
    }
    if (v >> 5 == 5 || (v & 31) == 24) {
        tell_tale(v >> 5 == 5 ? TALE_MOUNTAIN : TALE_ARCTIC, 0, 0);
        return 0;
    }
    if (options & NO_HINTS)                             /* PORT */
        return 1;
    if (from <= TALE_NO_PORT && !coastal(x, y)) {
        tell_tale(TALE_NO_PORT, 0, 0);
        return 0;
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
        tell_tale(TALE_NO_SPACES, 0, 0);
        return 0;
    }
    if (from <= TALE_NO_WOOD && !wood) {
        tell_tale(TALE_NO_WOOD, 0, 0);
        return 0;
    }
    return 1;
}

uint8_t founds_at_once(void) __banked                   /* he joins the town or founds one with B; a pioneer, for whom that is a road, by way of the orders */
{
    return can_join(sel) || (utype[sel] != PIONEER && can_found(sel)) || order_now(DO_FOUND);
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
