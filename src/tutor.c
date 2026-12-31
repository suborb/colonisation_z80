/* The Amiga's hints for beginners, @TUTORIAL4 to 19, each told once in a game (the first three are in hints.c), in a box over the map, a town or Europe.  Nothing here changes the game.
   When, in the Amiga's program: hunk 15 +$166 to +$78A as a unit is chosen (8 to 11, 13 to 15, 19), hunk 93 +$1C90 (6), hunk 95 +$750A (4 and 12), +$3224 (16) and +$3904 (7), hunk 96 +$5C8E (17), +$2362 (18) and
   +$6748 (5).  PORT: in a town one is told as it is opened or something changes, not all at once; 18 when gold for 100 tons is lacking, once; none during the War of Independence.
   In code bank P (bank 30; on the Aquarius+ 43). */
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
#include "menu.h"

#define PIONEER 2
#define SOLDIER 1
#define SERVANT 25
#define CONVERT 27
#define FIRST 4                         /* @TUTORIAL4 is bit 0 of tutored */
#define JOB_FISHERMAN 8
#define NOBODY 255

extern uint8_t t_met[];                 /* natives.c, in bank D */
extern int16_t t_anger[];

uint8_t tutor_says, tutor_town;         /* the one that is told; the town that was looked at (not static for tools/text_check.py) */
static uint8_t fresh, news_town, news_arg;               /* what the turn brought */
static uint8_t was_people;
static int16_t was_food;
static char town[33];

static uint8_t once(uint8_t n)
{
    static uint16_t b;

    b = (uint16_t)1 << (n - FIRST);
    if (tutored & b)
        return 0;
    tutored |= b;
    tutor_says = n;
    return TUTOR;
}

static void name_town(uint8_t k) { town[put_colony_name(town, 0, k)] = 0; }

static uint8_t trader(uint8_t i) { return utype[i] >= 13 && utype[i] <= 18; }       /* a ship */

/* ---- what the turn brought ---- */
void tutor_note(uint8_t kind, uint8_t k, uint8_t arg) __banked          /* (tell_later()) */
{
    if (kind == EV_EMIGRANT)
        fresh = 1;
    else if (coastal(cx[k], cy[k]))
        fresh = 2;
    else
        return;
    news_town = k;
    news_arg = arg;
}

uint8_t tutor_news(void) __banked
{
    static uint8_t what;

    what = fresh;
    fresh = 0;
    if (!what || options & NO_HINTS || rebellion)
        return 0;
    if (what == 1)
        return once(5);
    return colony_at(cx[news_town], cy[news_town]) == news_town && cnation[news_town] == PLAYER && once(6);
}

/* ---- a unit is chosen ---- */
static uint8_t empty(void)                              /* the ship has nobody and nothing aboard */
{
    static uint8_t i;

    for (i = 0; i < nu; i++)
        if (uboard[i] == sel + 1)
            return 0;
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == sel)
            return 0;
    return 1;
}

static uint8_t ground(uint16_t at)                      /* 1 fields may be made of it, 2 a forest, 3 hills or mountains, 0 anything else */
{
    static uint8_t v;

    v = terrain_map[at];
    if (is_water_sq(v))
        return 0;
    if (v & 0x20)
        return 3;
    v &= 31;
    if (v >= 8 && v < 24)
        return 2;
    return v > 1 && v < 6;
}

static uint8_t pioneer_there(uint8_t x, uint8_t y)      /* beside a town of ours: a road, a field? */
{
    static uint8_t d, k, g, woods, open;
    static uint16_t at;

    for (d = 0; d < 8; d++) {
        k = colony_at(x + DX[d], y + DY[d]);
        if (k != 255)
            break;
    }
    if (d == 8 || cnation[k] != PLAYER)
        return 0;
    at = (uint16_t)y * MAP_W + x;
    g = ground(at);
    if (g > 1 && !bit(road_bits, at) && once(9))
        return 1;
    if (!g || g == 3 || bit(plow_bits, at))
        return 0;
    if (g == 2) {                                       /* clear it, if the town has woods enough and no fields */
        k = terrain_map[at] & 7;
        if (turn <= 16 || k < 2 || k > 5)
            return 0;
        x += DX[d];
        y += DY[d];
        woods = open = 0;
        for (d = 0; d < 8; d++) {
            k = ground((uint16_t)(uint8_t)(y + DY[d]) * MAP_W + (uint8_t)(x + DX[d]));
            woods += k == 2;
            open |= k == 1;
        }
        if (open || woods < 2)
            return 0;
    }
    return once(10);
}

uint8_t tutor_map(void) __banked
{
    static uint8_t t, x, y, k, s;

    tutor_town = NOBODY;
    x = ux[sel];
    y = uy[sel];
    if (uboard[sel] || x >= MAP_W)
        return 0;
    t = utype[sel];
    s = uspec[sel];
    if (trader(sel))
        return turn <= 20 && empty() && once(11);
    k = colony_at(x, y);
    if (turn <= 20) {
        if (t == PIONEER && no_town() && once(13))
            return 1;
        if (t == SOLDIER && once(14))
            return 1;
    }
    if (t == PIONEER)
        return k == NOBODY && pioneer_there(x, y);
    if (t)
        return 0;
    if (turn <= 40 && k != NOBODY && once(15)) {
        news_town = k;
        return 1;
    }
    if (s == NO_SPECIALTY || s == SERVANT)
        for (k = 0; k < 8; k++)
            if (d_get(t_met + k) & 1 && d_get16(t_anger + k) < GRUDGE)
                return once(8);
    return s == CONVERT && once(19);
}

/* ---- a town is open, or Europe ---- */
static uint8_t other_job(void)                          /* of the first colonist, on his square: 255 if there is none */
{
    static uint8_t j, own, n;

    own = rec[R_FOLK];
    n = NOBODY;
    if (own <= JOB_FISHERMAN)
        for (j = 0; j < JOB_FISHERMAN; j++)
            if (j != own && job_yield(0, j, JOB_HERE))
                n = j;
    return n;
}

uint8_t tutor_here(uint8_t europe) __banked             /* asked once a frame: TUTOR or 0 */
{
    static uint8_t i;

    if (options & NO_HINTS || rebellion)
        return 0;
    if (europe) {
        if (!once(17) && (!cut_short || !once(18)))
            return 0;
        box_up = TOWN_UP;                               /* (the box stands over what is there) */
        return TUTOR;
    }
    if (open_col == tutor_town && rec[R_POP] == was_people && cs_net[G_FOOD] == was_food)
        return 0;
    tutor_town = open_col;
    was_people = rec[R_POP];
    was_food = cs_net[G_FOOD];
    if (!(tutored & 1)) {
        i = other_job();
        if (i != NOBODY) {
            news_arg = i;
            return once(4);
        }
    }
    if (was_food < 0 && once(16))
        return TUTOR;
    if (was_people >= 3 && !has_building(0) && once(7))
        return TUTOR;
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && trader(i) && ux[i] == cx[open_col] && uy[i] == cy[open_col])
            return once(12);
    return 0;
}

/* ---- the words ---- */
static const uint8_t said_by[] = { GENTLEMAN, SAILOR, SAILOR, GENTLEMAN, SCOUT_MAN, SCOUT_MAN, SCOUT_MAN, SAILOR, SAILOR, SCOUT_MAN, SCOUT_MAN, GENTLEMAN, GENTLEMAN, SAILOR, SAILOR, GENTLEMAN };

void draw_tutor(void) __banked
{
    speaker(said_by[tutor_says - FIRST]);
    told_s[0] = town;
    if (tutor_says == 4) {
        told_s[0] = good_name[rec[R_FOLK] == JOB_FISHERMAN ? G_FOOD : rec[R_FOLK]];
        told_s[1] = good_name[news_arg];
    } else if (tutor_says == 5) {
        told_s[0] = home_port;
        told_s[1] = news_arg < NO_SPECIALTY ? job_name[news_arg] : "Colonist";
    } else if (tutor_says == 6) {
        name_town(news_town);
        load_colony(news_town);
        told_n[0] = stock(news_arg);
        told_s[0] = good_name[news_arg];
        told_s[1] = town;
        told_s[2] = home_port;
    } else if (tutor_says == 7 || tutor_says == 12)
        name_town(open_col);
    else if (tutor_says == 15)
        name_town(news_town);
    else if (tutor_says == 11) {
        told_s[0] = unit_name[utype[sel]];
        told_s[1] = home_port;
    } else if (tutor_says == 17) {
        told_s[0] = home_port;
        told_s[1] = country_of(PLAYER);
    } else if (tutor_says == 18) {
        told_s[0] = good_name[cut_short - 1];
        told_n[0] = asking_price(cut_short - 1);
    }
    tell(3, T_TUTORIAL4 + tutor_says - FIRST);
}
