/* Combat: the player's attacks, raids by angry braves, and what becomes of whoever loses.  The rules and where they come from are in tools/combat.py: tools/play_check.py compares
   this with it.  All of it, with its variables, is in code bank E (bank 33), but for the first lines.
   The natives' variables are in bank D: they are read and written with d_get() and the like, in natives.c.  Many variables are static: that makes much smaller code on the Z80. */
#include "game.h"

/* the natives' variables (bank D): a __banked call takes 7 bytes where a plain one takes 3, and there are many in this bank, which is nearly full */
static uint8_t e_get(const uint8_t *p) { return d_get(p); }
static int16_t e_get16(const int16_t *p) { return d_get16(p); }
static void e_put(uint8_t *p, uint8_t n) { d_put(p, n); }
static void e_put16(int16_t *p, int16_t n) { d_put16(p, n); }
static void d_add(int16_t *p, int16_t n) { d_put16(p, d_get16(p) + n); }

#pragma codeseg BANK_33
#pragma constseg BANK_33
#pragma bssseg BANK_33
#include "combat.h"
#include "tribes.h"
#include "combat_tab.h"

#define NONE 255
#define EXPERT 16
#define SOLDIER 1
#define MISSIONARY 3
#define DRAGOON 4
#define REGULAR 6                        /* the War of Independence */
#define CONT_CAVALRY 7
#define CAVALRY 8
#define CONT_ARMY 9
#define SCOUT 5
#define TREASURE 10
#define ARTILLERY 11
#define WAGON 12
#define GALLEON 15
#define PRIVATEER 16
#define FRIGATE 17
#define BRAVE 19
#define VETERAN 21
#define JESUIT 24
#define SERVANT 25
#define CRIMINAL 26
#define CONVERT 27
#define FREE 28
#define LACKS_BRAVE 1                   /* v_flags */
#define CAPITAL 4
#define DRYDOCK 7
#define REACH 5
#define FAR_REACH 8                     /* for a quarrel with another power */
#define MARCH 12
#define EASE (4 - DIFFICULTY)
#define JOB_NONE 19
#define B_CHURCH 37
#define B_WAREHOUSE 15

/* natives.c */
extern uint8_t v_flags[], v_size[], v_mission[], v_growth[], t_count[], t_met[];
extern int16_t v_anger[], t_muskets[], t_herds[], t_horses[], t_anger[];

static uint8_t o_town, o_village, o_forts, o_who, o_ambush, best;       /* odds() */

static int16_t range(int16_t a, int16_t b)              /* a to b, both included */
{
    uint16_t n = b - a + 1, r = rnd();

    if (n > 256)
        r = r << 8 | rnd();
    return a + r % n;
}

static const uint8_t toward[9] = { 7, 0, 1, 6, 0, 2, 5, 4, 3 };         /* the direction, by where it is: north-west, north ... south-east */

static uint8_t gap(uint8_t a, uint8_t b) { return a > b ? a - b : b - a; }


static void news_of(uint8_t kind, uint8_t k, uint8_t arg)
{
    ev_count++;
    if (kind > ev_kind) {
        ev_kind = kind;
        ev_col = k;
        ev_arg = arg;
    }
}

static uint8_t village_at(uint8_t x, uint8_t y)
{
    uint8_t n;

    for (n = 0; n < nv; n++)
        if (wx[n] == x && wy[n] == y)
            return n;
    return NONE;
}

static uint8_t water_at(uint8_t x, uint8_t y) { return is_water_sq(terrain_map[(uint16_t)y * MAP_W + x]); }

static uint8_t count_forts(void) { return has_building(0) + has_building(1) + has_building(2); }

/* ---- strengths ---- */
static uint8_t used_holds(uint8_t i) { return hold_count[utype[i]] - free_holds(i); }

static int16_t strength(uint8_t i, const uint8_t *table)
{
    static uint8_t t;
    static int16_t s;

    t = utype[i];
    s = table[t];
    if (t == ARTILLERY && uflag[i] & HURT)
        s -= 2;
    s *= 8;
    if (((t == SOLDIER || t == DRAGOON) && uspec[i] == VETERAN) || (t == PRIVATEER && unation[i] == PLAYER && has_father(DRAKE)))
        s += s >> 1;
    if (is_ship(t))
        s -= used_holds(i);
    return s;
}

/* what the place adds to the defender, in quarters; and to the attacker: o_ambush.  (odds() has looked the place up) */
static uint8_t o_sly;                                   /* the attacker knows the land: a brave, or in the War of Independence the player outside a town */

static uint8_t cover(uint8_t x, uint8_t y, uint8_t native, uint8_t fort)
{
    static uint8_t bonus, v, f;

    o_ambush = 0;
    if (o_village != NONE) {
        bonus = tribe_level[wtribe[o_village]] >= 2 ? 4 : 2;
        if (e_get(v_flags + o_village) & CAPITAL)
            bonus += bonus;
    } else if (o_town != NONE)
        bonus = 2 + 2 * o_forts;
    else {
        v = terrain_map[(uint16_t)y * MAP_W + x];
        f = v >> 5;
        v &= 31;
        bonus = v >= 24 ? 0 : f == 5 ? COVER_MOUNTAINS : f == 1 || f == 3 ? COVER_HILLS : cover_tab[v];
        if (o_sly && !native) {                         /* an ambush: the land helps him */
            o_ambush = bonus;
            bonus = 0;
        }
    }
    if (fort && bonus < 5)
        bonus += 2;
    return bonus;
}

static int16_t defence(uint8_t i)
{
    uint8_t b = cover(ux[i], uy[i], unation[i] == NATIVE, uflag[i] & FORT && !is_ship(utype[i]));

    return (b + 4) * strength(i, defence_of) >> 2;
}

static uint8_t defender(uint8_t x, uint8_t y, uint8_t nation)           /* the best defender of a square, the last of equals; NONE when nobody there can fight */
{
    static uint8_t i, sea;
    static int16_t d, s, top, tops;

    best = NONE;
    sea = water_at(x, y);
    for (i = 0; i < nu; i++) {
        if (ux[i] != x || uy[i] != y || unation[i] == nation || unation[i] == DEAD || is_ship(utype[i]) != sea || (o_town != NONE && !attack_of[utype[i]]))
            continue;
        d = defence(i);
        if (utype[i] == ARTILLERY) {
            if (o_town != NONE) {
                if (nation == NATIVE)
                    d += d;
            } else if (!(uflag[i] & FORT))
                d >>= 3;
        }
        s = strength(i, defence_of);
        if (best == NONE || d > top || (d == top && s <= tops)) {
            top = d;
            tops = s;
            best = i;
        }
    }
    return best;
}

static void odds(uint8_t i, uint8_t x, uint8_t y)       /* f_att, f_def, and the defending unit: o_who (NONE: the people of the town or village) */
{
    static uint8_t native, weak, mine, kind, k, s, n;
    static uint16_t all;

    native = unation[i] == NATIVE;
    o_town = colony_at(x, y);
    o_village = village_at(x, y);
    if (o_town != NONE) {
        load_colony(o_town);
        o_forts = count_forts();
    }
    o_sly = native || (rebellion && unation[i] == PLAYER && colony_at(ux[i], uy[i]) == NONE);
    o_who = defender(x, y, unation[i]);
    kind = NONE;
    if (o_who != NONE) {
        f_def = defence(o_who);
        kind = utype[o_who];
        weak = defence_of[kind] < 2;
        mine = unation[o_who] == PLAYER;
    } else {
        if (o_village != NONE) {
            n = wtribe[o_village];
            s = defence_of[BRAVE + (e_get16(t_muskets + n) > 0) + (e_get16(t_horses + n) >= 25 ? 2 : 0)];
            mine = 0;
        } else {
            mine = cnation[o_town] == PLAYER;
            s = 1 + (mine && has_father(REVERE) && stock(G_MUSKETS) >= 50);
        }
        weak = s < 2;
        f_def = (cover(x, y, o_village != NONE, 0) + 4) * (int16_t)s * 2;
    }
    f_att = (o_ambush + 4) * strength(i, attack_of) >> 2;
    f_att = f_att * 3 >> 1;
    if (unation[i] == PLAYER) {
        if (o_village != NONE && REALM == SPAIN)
            f_att = f_att * 3 >> 1;
        f_att += EASE;
    }
    if (mine)
        f_def += EASE;
    if (umoves[i] < 3)
        f_att = f_att * umoves[i] / 3;
    if (weak && !is_ship(utype[i]) && attack_of[utype[i]] > 1)
        f_def >>= 1;
    if (o_town == NONE && o_village == NONE) {
        if (utype[i] == ARTILLERY && !(o_who != NONE && uflag[o_who] & FORT))
            f_att >>= 2;
        if (kind == ARTILLERY && !(uflag[o_who] & FORT))
            f_def >>= 2;
    } else if (kind == ARTILLERY && native)
        f_def += f_def;
    if (o_town != NONE) {
        all = n = 0;
        for (k = 0; k < nc; k++)
            if (cnation[k] == cnation[o_town]) {
                n++;
                all += cpop[k];
            }
        if (unation[i] != PLAYER && unation[i] != KING && n == 1)
            f_att = 0;                                  /* (the last town cannot fall) */
        if (mine && cpop[o_town] >= all >> 1)
            f_def += EASE * 4;
        if (rebellion) {                                /* bombardment, and whoever in the town is on his side */
            s = rebels_in(o_town);
            if (unation[i] == KING)
                f_att += f_att * (150 - s) / 100;
            else if (unation[i] == PLAYER)
                f_att += f_att * ((next_father == HELP ? 0 : 50) + s) / 100;
        }
    }
}

static uint8_t wins(void) { return range(1, f_att + f_def > 1 ? f_att + f_def : 1) <= f_att; }

/* ---- casualties ---- */
static void empty_holds(uint8_t i)
{
    uint8_t g;

    while (take_hold(i, 0, &g))
        ;
}

static void empty(uint8_t i)                            /* what he carries is lost, and who is aboard */
{
    static uint8_t j;

    for (j = 0; j < nu; j++)
        if (uboard[j] == i + 1) {
            empty_holds(j);
            remove_unit(j);
        }
    empty_holds(i);
}

uint8_t armed(uint8_t i) __banked { return attack_of[utype[i]]; }

static void gone(uint8_t i)
{
    uint8_t *f;

    empty(i);
    if (unation[i] == NATIVE) {
        f = v_flags + uspec[i];
        e_put(f, e_get(f) | LACKS_BRAVE);
    }
    remove_unit(i);
}

void lose_unit(uint8_t i) __banked { gone(i); }

static void send_home(uint8_t i, uint8_t by)            /* a damaged ship: to the nearest town with a drydock, else to Europe for repairs (`by`: the winner's defence) */
{
    static uint8_t k, where, dx, dy, n, least;

    if (unation[i] != PLAYER) {
        gone(i);
        return;
    }
    empty(i);
    where = NONE;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER) {
            load_colony(k);
            if (!has_building(DRYDOCK))
                continue;
            dx = gap(cx[k], ux[i]);
            dy = gap(cy[k], uy[i]);
            n = dx > dy ? dx + dy / 2 : dy + dx / 2;
            if (n && (where == NONE || n <= least)) {
                least = n;
                where = k;
            }
        }
    umoves[i] = 0;
    if (where != NONE) {
        ux[i] = cx[where];
        uy[i] = cy[where];
    } else if (rebellion)
        gone(i);                                   /* (Europe is closed) */
    else {
        n = utype[i] == FRIGATE ? 4 : 1;
        k = defence_of[utype[i]];
        if (k > by && k - by > n)
            n = k - by;
        ux[i] = TO_EUROPE;
        uy[i] = n;
    }
}

static const uint8_t less[23] = { NONE, 0, NONE, NONE, SOLDIER, NONE, NONE, CONT_ARMY, REGULAR, 0, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE };

static uint8_t hurt(uint8_t i)                          /* soldiers lose their horses or muskets, a gun is damaged: 255 when that is not what happens */
{
    static uint8_t t;

    t = less[utype[i]];
    if (t != NONE) {
        if (utype[i] == SOLDIER && uspec[i] == JESUIT)
            t = MISSIONARY;
        utype[i] = t;
        if (umoves[i] > full_moves(i))
            umoves[i] = full_moves(i);
        return DEMOTED;
    }
    if (utype[i] == ARTILLERY && !(uflag[i] & HURT)) {
        uflag[i] |= HURT;
        return DAMAGED;
    }
    return NONE;
}

static uint8_t ship_speed(uint8_t i);

static void patrol(uint8_t i)                           /* ship i has just moved: a stronger enemy beside her slows her, unless she slips past */
{
    static uint8_t j, a;

    for (j = 0; j < nu; j++) {
        if ((uint8_t)(ux[j] - ux[i] + 1) > 2 || (uint8_t)(uy[j] - uy[i] + 1) > 2 || !is_ship(utype[j]) || attack_of[utype[j]] <= attack_of[utype[i]] || !hunts(j, i) || colony_at(ux[j], uy[j]) != NONE)
            continue;
        a = ship_speed(i);
        if (range(1, a + ship_speed(j)) > a) {
            umoves[i] = umoves[i] > 3 ? umoves[i] - 3 : 0;
            if (unation[i] == PLAYER) {
                ev_kind = EV_NONE;
                ev_count = 0;
                news_of(EV_SLOWED, NONE, utype[j]);
                news = 1;
            }
        }
        return;
    }
}

uint8_t fort_fire(uint8_t i) __banked                            /* ship i has just moved: the forts beside her open fire if they are an enemy's.  1 when she is gone from there */
{
    static uint8_t k, j, said, x, y, mine;
    static uint8_t guns;

    x = ux[i];
    y = uy[i];
    mine = unation[i] == PLAYER;
    if (!is_ship(utype[i]) || colony_at(x, y) != NONE)
        return 0;
    patrol(i);
    for (k = 0; k < nc; k++) {
        if ((uint8_t)(cx[k] - x + 1) > 2 || (uint8_t)(cy[k] - y + 1) > 2 || pact_of(unation[i], cnation[k]) != WAR)
            continue;
        load_colony(k);
        guns = count_forts();
        if (guns < 2)
            continue;
        guns = (guns - 1) * 8;
        for (j = 0; j < nu; j++)
            if (ux[j] == cx[k] && uy[j] == cy[k] && utype[j] == ARTILLERY && unation[j] == cnation[k] && guns < 200)
                guns += 7;
        umoves[i] = umoves[i] > 3 ? umoves[i] - 3 : 0;
        said = FORT_MISSED;
        if (range(1, guns + defence_of[utype[i]]) <= guns) {
            if (range(1, guns + hull_of[utype[i]]) > hull_of[utype[i]])
                gone(i);
            else
                send_home(i, guns);
            said = unation[i] == DEAD ? FORT_SUNK : FORT_HIT;
        }
        if (mine) {
            ev_kind = EV_NONE;
            ev_count = 0;
            news_of(EV_FORT, k, said);
            news = 1;
        } else if (said != FORT_MISSED && cnation[k] == PLAYER)
            news_of(EV_SHIP_HIT, k, OUR_GUNS);
        if (said != FORT_MISSED)
            return 1;
    }
    return 0;
}

static uint8_t casualty(uint8_t i, uint8_t by, uint8_t spent)           /* unit i has lost to unit `by`: what becomes of it */
{
    static uint8_t t, w, h, n, sea;

    t = utype[i];
    w = utype[by];
    sea = is_ship(w);
    if (unation[i] == NATIVE) {
        if (spent || range(0, 1)) {                     /* his gun and horse go back to the tribe */
            n = wtribe[uspec[i]];
            if (t == 20 || t == 22)
                d_add(t_muskets + n, 1);
            if (t >= 21)
                d_add(t_horses + n, 25);
        }
    } else if (is_ship(t)) {
        if (sea) {
            for (h = 0; h < nhold; h++)                 /* the cargo that there is room for */
                if (hold_ship[h] == i) {
                    n = hold_room(by, hold_good[h]);
                    if (n > hold_tons[h])
                        n = hold_tons[h];
                    if (n)
                        stow(by, hold_good[h], n);
                }
            if (range(1, guns_of[w] + hull_of[t]) > hull_of[t]) {
                gone(i);
                return GONE;
            }
        }
        send_home(i, sea ? defence_of[w] : defence_of[w] * 2);
        return rebellion && unation[i] == DEAD ? GONE : DAMAGED;
    } else if (!sea) {
        if ((t == 0 || t == TREASURE || t == WAGON) && unation[by] == PLAYER) {
            ux[i] = ux[by];
            uy[i] = uy[by];
            unation[i] = PLAYER;
            umoves[i] = uflag[i] = 0;
            if (t == 0 && uspec[i] == VETERAN)
                uspec[i] = FREE;
            return CAPTURED;
        }
        n = hurt(i);
        if (n != NONE)
            return n;
    }
    gone(i);
    return GONE;
}

static uint8_t improve(uint8_t i, int16_t base, int16_t bonus)          /* the winner may be promoted */
{
    static uint8_t s, mine, hardens;

    s = uspec[i];
    mine = unation[i] == PLAYER;
    hardens = s == VETERAN && mine && rebellion;        /* into the Continental Army */
    if ((utype[i] != SOLDIER && utype[i] != DRAGOON) || (s != JOB_NONE && s != SERVANT && s != CRIMINAL && s != FREE && !hardens))
        return 0;
    base += bonus;
    base += mine ? DIFFICULTY : -DIFFICULTY;
    if (s == CRIMINAL)
        base -= 10;
    if (s == SERVANT)
        base -= 5;
    if (!(mine && has_father(WASHINGTON)) && range(1, base > 1 ? base : 1) > bonus)
        return 0;
    if (hardens) {
        utype[i] = utype[i] == SOLDIER ? CONT_ARMY : CONT_CAVALRY;
        return 1;
    }
    uspec[i] = s == CRIMINAL ? SERVANT : s == SERVANT ? FREE : VETERAN;
    return 1;
}

static uint8_t ship_speed(uint8_t i)
{
    int16_t n = full_moves(i) + 3;

    if (utype[i] == PRIVATEER)
        n += n;
    if (utype[i] == GALLEON)
        n += 3;
    n -= 4 * used_holds(i);
    return n < 1 ? 1 : n;
}

/* ---- the player attacks ---- */
static uint8_t foreign_at(uint8_t x, uint8_t y)         /* one of the other three powers: nobody attacks them during the War of Independence */
{
    static uint8_t i;

    i = colony_at(x, y);
    if (i != NONE && cnation[i] && cnation[i] < 4)
        return 1;
    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y && unation[i] && unation[i] < 4)
            return 1;
    return 0;
}

uint8_t can_attack(uint8_t i, uint8_t d) __banked                /* does a step that way mean a fight?  (a scout goes into a village to talk) */
{
    uint8_t x = ux[i] + DX[d], y = uy[i] + DY[d], ship = is_ship(utype[i]);

    if (!attack_of[utype[i]] || !umoves[i] || uboard[i] || x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2 || !blocked_for(unation[i], x, y))
        return 0;
    if (rebellion && foreign_at(x, y))
        return 0;
    return water_at(x, y) == ship && !(utype[i] == SCOUT && village_at(x, y) != NONE);
}

static uint8_t foe(void) { return o_who != NONE ? unation[o_who] : o_town != NONE ? cnation[o_town] : NATIVE; }        /* whom odds() was about */

void ask_fight(uint8_t i, uint8_t d) __banked
{
    f_unit = i;
    f_kind = utype[i];
    f_x = ux[i] + DX[d];
    f_y = uy[i] + DY[d];
    f_pick = 0;
    odds(i, f_x, f_y);
    f_who = o_who != NONE ? utype[o_who] : o_village != NONE ? VILLAGERS : TOWNSMEN;
    f_breaks = f_kind != PRIVATEER && f_who != PRIVATEER && pact_of(PLAYER, foe()) == PEACE;
    f_lines = 2;
    if (o_village != NONE && f_kind != ARTILLERY)
        f_lines = 3;
    fight = ASK;
}

void lose_village(uint8_t n, uint8_t ours) __banked
{
    static uint8_t i, t, left;

    for (i = 0; i < nu; i++)
        if (unation[i] == NATIVE && uspec[i] == n)
            remove_unit(i);
    wx[n] = wy[n] = 255;
    e_put(v_mission + n, NONE);
    if (ours && burned != 255)
        burned++;
    t = wtribe[n];
    left = e_get(t_count + t) - 1;
    e_put(t_count + t, left);
    if (left) {
        left++;
        d_add(t_herds + t, -(e_get16(t_herds + t) / left));
        d_add(t_horses + t, -(e_get16(t_horses + t) / left));
    }
}

static uint8_t loot(uint8_t level, uint8_t capital)     /* in hundreds of gold */
{
    static uint8_t n, cortes;

    cortes = has_father(CORTES);
    if (level < 2) {
        n = 0;
        if (range(0, level ? 2 : 6) == 0 || capital || cortes)
            n = level ? range(3, 8) : range(2, 4);
        if (capital)
            n += n;
        return cortes ? n + (n >> 1) : n;
    }
    if (level == 2) {
        n = capital ? range(4, 10) : range(2, 6);
        return (cortes ? n + 6 : n) * 10;
    }
    n = capital ? 25 : 16;
    if (cortes)
        n += 10;
    return n * (uint8_t)(range(0, 4) + 2);
}

static void plunder(uint8_t k, uint8_t winner)          /* town k is about to change hands */
{
    static uint8_t j, loser;
    static uint16_t people, n;

    loser = cnation[k];
    if (loser == KING)                                  /* (he keeps none here) */
        return;
    people = 1;
    for (j = 0; j < nc; j++)
        if (cnation[j] == loser)
            people += cpop[j];
    n = loser == PLAYER ? (gold > FULL_PURSE ? FULL_PURSE : gold) : purse[loser];
    n = (uint32_t)n * cpop[k] / people;
    if (loser == PLAYER)
        gold -= n;
    else
        purse[loser] -= n;
    if (winner == PLAYER)
        gold += n;
    else if (winner != KING)
        pay_in(winner, n);
}

static void take_town(uint8_t i)                        /* o_town, where unit i now is */
{
    static uint8_t j, me;

    me = unation[i];
    for (j = 0; j < nu; j++)
        if (ux[j] == ux[i] && uy[j] == uy[i] && unation[j] != me)
            casualty(j, i, 0);
    load_colony(o_town);
    plunder(o_town, me);
    cnation[o_town] = me;
    put16(R_BELLS, (uint32_t)get16(R_BELLS) * 2 / 3);
    save_colony();
}

static uint8_t slips_off(uint8_t i)                     /* does the weaker ship o_who get away from ship i? */
{
    static uint8_t e;

    if (!is_ship(utype[i]) || o_who == NONE || attack_of[utype[i]] <= attack_of[utype[o_who]])
        return 0;
    e = ship_speed(o_who);
    return range(1, ship_speed(i) + e) <= e;
}

static void attack(uint8_t i, uint8_t x, uint8_t y)
{
    static uint8_t n, j, tribe, flags, mission, won;
    static int16_t t;

    f_end = LOST;
    f_fate = GONE;
    f_town = NO_TOWN;
    f_extra = 0;
    f_sum = 0;
    odds(i, x, y);
    n = o_village;
    if (n != NONE || (o_who != NONE && unation[o_who] == NATIVE)) {
        j = n != NONE ? n : uspec[o_who];
        tribe = wtribe[j];
        flags = e_get(v_flags + j);
        e_put(t_met + tribe, e_get(t_met + tribe) | 1);
        t = DIFFICULTY + 5;
        if (n != NONE) {
            d_add(v_anger + n, 256);
            t *= flags & CAPITAL ? 6 : 2;
        }
        offend(tribe, t);
    }
    won = wins();
    if (foe() < 4 && !(o_who != NONE && utype[o_who] == PRIVATEER) && (utype[i] != PRIVATEER || !(rnd() & 7)))         /* (privateers fly no flag, but rumors travel) */
        set_pact(PLAYER, foe(), WAR);
    umoves[i] = 0;
    if (slips_off(i)) {
        f_end = EVADED;
        return;
    }
    if (!won) {
        if (o_who != NONE) {
            improve(o_who, f_def, f_att);
            f_fate = casualty(i, o_who, 0);
        } else {                                        /* by the people of the place, who capture nobody */
            f_fate = hurt(i);
            if (f_fate == NONE) {
                gone(i);
                f_fate = GONE;
            }
        }
        return;
    }
    f_end = WON;
    if (o_who != NONE) {
        f_fate = casualty(o_who, i, 0);
        if (improve(i, f_att, f_def))
            f_extra = PROMOTED;
        return;
    }
    if (o_town != NONE) {                               /* nobody left to fight: the town is ours */
        f_town = TAKEN;
        ux[i] = x;
        uy[i] = y;
        take_town(i);
        return;
    }
    mission = e_get(v_mission + n);
    j = e_get(v_size + n);
    if (j > 1) {
        f_town = SMALLER;
        e_put(v_size + n, j - 1);
    } else {
        f_town = BURNT;
        lose_village(n, 1);
    }
    if (improve(i, f_att, f_def))
        f_extra |= PROMOTED;
    if (!(mission & 15)) {                              /* (ours) */
        t = 4;
        if (mission & EXPERT)
            t += 4;
        if (has_father(SEPULVEDA))
            t += 4;
        if (has_father(LAS_CASAS))
            t -= 4;
        if (range(0, 12) < t && new_unit(0, ux[i], uy[i], CONVERT))
            f_extra |= JOINED;
    }
    if (f_town != BURNT)
        return;
    if (!(mission & 15))
        new_unit(MISSIONARY, x, y, mission & EXPERT ? JESUIT : FREE);
    f_sum = loot(tribe_level[tribe], flags & CAPITAL);
    if (f_sum && !new_unit(TREASURE, x, y, f_sum))
        f_sum = 0;
    if (flags & CAPITAL) {
        t = e_get16(t_anger + tribe);
        if (t > 15)
            offend(tribe, 15 - t);
        for (j = 0; j < nv; j++)
            if (wtribe[j] == tribe)
                e_put16(v_anger + j, 0);
        f_extra |= BOWED;
    }
}

void fight_key(uint16_t keys) __banked
{
    if (keys & (DIR_N | DIR_S)) {
        if (fight == ASK)
            f_pick = keys & DIR_S ? (f_pick == f_lines - 1 ? 0 : f_pick + 1) : (f_pick ? f_pick - 1 : f_lines - 1);
    } else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (fight == ASK && f_pick == 2)
            fight = TRIBUTE;
        else if (fight == ASK && f_pick) {
            fight = RESULT;
            attack(f_unit, f_x, f_y);
        } else
            fight = 0;
    }
}

/* ---- braves ---- */
void raise_braves(void) __banked                                 /* a village that has lost a brave brings up another */
{
    static uint8_t n, i, f, g, t, kind;

    for (n = 0; n < nv; n++) {
        f = e_get(v_flags + n);
        if (wx[n] == 255 || !(f & LACKS_BRAVE))
            continue;
        g = e_get(v_growth + n) + e_get(v_size + n);
        if (g < 20) {
            e_put(v_growth + n, g);
            continue;
        }
        e_put(v_growth + n, 0);
        e_put(v_flags + n, f & ~LACKS_BRAVE);
        for (i = 0; i < nu && !(unation[i] == DEAD && utype[i] >= BRAVE && uspec[i] == n); i++)
            ;
        if (i == nu)
            continue;
        t = wtribe[n];
        kind = BRAVE;
        if (e_get16(t_muskets + t) > 0) {
            if (range(0, DIFFICULTY) == 0)
                d_add(t_muskets + t, -1);
            kind++;
        }
        if (e_get16(t_horses + t) >= 50) {
            d_add(t_horses + t, -50);
            kind += 2;
        }
        ux[i] = wx[n];
        uy[i] = wy[n];
        utype[i] = kind;
        unation[i] = NATIVE;
        umoves[i] = full_moves(i);
    }
}

static void burn(uint8_t b)
{
    uint8_t j, job = b == 3 ? 15 : b == 12 ? 18 : b == B_CHURCH ? 16 : NONE;

    if (building_base[b] == B_WAREHOUSE) {
        if (rec[R_WAREHOUSES])
            rec[R_WAREHOUSES]--;
        b = rec[R_WAREHOUSES] != 0 ? B_WAREHOUSE + 1 : B_WAREHOUSE;
        rec[(B_WAREHOUSE + 1) >> 3] &= ~(1 << ((B_WAREHOUSE + 1) & 7));
    }
    rec[b >> 3] &= ~(1 << (b & 7));
    for (j = 0; j < rec[R_POP]; j++)
        if (job != NONE && rec[R_FOLK + 2 * j] == job)
            rec[R_FOLK + 2 * j] = JOB_NONE;
}

static int8_t sack(uint8_t k, uint8_t t, uint8_t forced)                /* what a raid that was beaten off still does to the town: how much better the tribe feels */
{
    static uint8_t what, n, g, b, i;
    static uint16_t s, most;
    static uint32_t rich;

    load_colony(k);
    what = 0;
    if (range(0, 12) - 1 >= 1 + 3 * count_forts() || forced) {
        what = range(1, 4);
        if (what == 2 && (range(0, 8) > DIFFICULTY + 2 || has_building(1)))
            what = 1;
        if (what == 4 && has_building(0))
            what = 1;
        if (what == 3 && has_building(2))
            what = 0;
        if (what == 1 && has_building(0) && range(0, 8) > DIFFICULTY)
            what = 0;
    }
    if (what == 1) {
        for (n = 0; n < 100; n++) {
            g = range(0, 15);
            if (n == 0 && e_get16(t_herds + t) == 0 && stock(g) > 52 && range(0, 1) == 0)
                g = G_HORSES;
            s = stock(g);
            if (s >= 10) {
                most = s >> 1;
                s = range(most < 10 ? most : 10, most);
                add_stock(g, -(int16_t)s);
                save_colony();
                if (g == G_HORSES) {
                    d_add(t_herds + t, 1);
                    d_add(t_horses + t, 25);
                }
                if (g == G_MUSKETS)
                    d_add(t_muskets + t, s >= 50 ? 2 : 1);
                news_of(EV_STOLEN, k, g);
                return -4;
            }
        }
    } else if (what == 2) {
        for (n = 0; n < 100; n++) {
            b = range(0, 41);
            if (has_building(b) && raiders_burn[b] && !(rec[R_ITEM] < 42 && building_base[b] == building_base[rec[R_ITEM]])) {
                while (b < 41 && building_base[b + 1] == building_base[b] && has_building(b + 1))
                    b++;
                burn(b);
                save_colony();
                news_of(EV_BURNT, k, b);
                return -12;
            }
        }
    } else if (what == 3) {
        for (i = 0; i < nu; i++)
            if (unation[i] == PLAYER && is_ship(utype[i]) && ux[i] == cx[k] && uy[i] == cy[k]) {
                news_of(EV_SHIP_HIT, k, utype[i]);
                send_home(i, 16);
                return -16;
            }
    } else if (what == 4) {
        s = 1;
        for (i = 0; i < nc; i++)
            if (cnation[i] == PLAYER)
                s += cpop[i];
        rich = gold > 32767 ? 32767 : gold;
        rich = rich * rec[R_POP] / s + 10;
        most = rich > 32767 ? 32767 : (uint16_t)rich;
        if (most >= 50) {
            s = range(50, most);
            if (gold >= s) {
                gold -= s;
                news_of(EV_LOOTED, k, 0);
                return -8;
            }
        }
    }
    news_of(EV_BEATEN, k, TOWNSMEN);
    return 0;
}

static void tell_raid(uint8_t foe, uint8_t v, uint8_t k, uint8_t what)           /* a town has lost people, or is gone: the player's, or spies report it */
{
    if (!foe)
        news_of(what == RAZED ? EV_DESTROYED : EV_KILLED, k, 0);
    else if (!plea) {
        plea = SPIES;
        p_village = v;
        p_town = k;
        p_say = what;
        p_first = foe;                                  /* (whose it was) */
    }
}

static void raid(uint8_t i, uint8_t x, uint8_t y)       /* a brave attacks the people of a power at (x, y) */
{
    static uint8_t v, tribe, k, d, won, forced, kind, j, over, foe;
    static int8_t less;

    v = uspec[i];
    tribe = wtribe[v];
    odds(i, x, y);
    k = o_town;
    d = o_who;
    won = wins();
    kind = d != NONE ? utype[d] : TOWNSMEN;
    forced = utype[i] == BRAVE && kind == ARTILLERY;
    if (forced)
        won = 0;
    umoves[i] = 0;
    foe = d != NONE ? unation[d] : cnation[k];
    if (!foe)
        e_put16(v_anger + v, 0);
    less = 0;
    over = k == NONE;                                   /* a brave who fights his way into a town does not come back */
    if (won && d != NONE) {
        casualty(d, i, 0);
        if (!foe)
            news_of(EV_LOST, 255, kind);
        less = DIFFICULTY / 2 - 5;
        if (over) {
            if ((kind == DRAGOON || kind == SCOUT) && utype[i] <= 20) {
                utype[i] += 2;
                d_add(t_herds + tribe, 1);
            } else if (kind == SOLDIER && (utype[i] == 19 || utype[i] == 21))
                utype[i]++;
        }
    } else if (won) {
        if (rec[R_POP] > 1) {
            remove_colonist(range(0, rec[R_POP] - 1));
            save_colony();
            tell_raid(foe, v, k, HAVOC);
            less = DIFFICULTY - 10;
        } else {
            for (j = 0; j < nu; j++)
                if (ux[j] == x && uy[j] == y)
                    casualty(j, i, 0);
            load_colony(k);
            if (stock(G_HORSES))
                d_add(t_herds + tribe, 1);
            if (stock(G_MUSKETS))
                d_add(t_muskets + tribe, 1);
            cx[k] = cy[k] = 255;
            cnation[k] = DEAD;
            tell_raid(foe, v, k, RAZED);
            less = -50;
            over = 1;
        }
    }
    if (!won || !over) {
        if (!won) {
            if (d != NONE)
                improve(d, f_def, f_att);
            if (k == NONE && !foe)
                news_of(EV_BEATEN, 255, kind);
        }
        casualty(i, d != NONE ? d : i, won);
        if (!won && k != NONE && !foe)
            less = sack(k, tribe, forced);
    }
    if (less && !foe)
        offend(tribe, less);
}

static uint8_t goal, least, gx, gy;                     /* where a unit is going, 0: nowhere */

static void towards(uint8_t i, uint8_t k)               /* to town k, if it is the nearest so far */
{
    static uint8_t n, d;

    n = gap(cx[k], ux[i]);
    d = gap(cy[k], uy[i]);
    if (d > n)
        n = d;
    if (!goal || n < least) {
        goal = 1;
        least = n;
        gx = cx[k];
        gy = cy[k];
    }
}

static void march(uint8_t i)
{
    static uint8_t n, x, y, k, d;

    for (n = 0; n < 3; n++) {
        x = ux[i];
        y = uy[i];
        if (!umoves[i] || (gap(gx, x) < 2 && gap(gy, y) < 2))
            break;
        d = toward[(gy > y ? 6 : gy == y ? 3 : 0) + (gx > x ? 2 : gx == x ? 1 : 0)];
        k = rnd() & 3;
        if (k == 1)
            d++;
        if (k == 2)
            d--;
        try_move(i, d & 7);
    }
}

uint8_t brave_turn(uint8_t i) __banked                           /* a brave whose people are at war, or whose village is: 1 when that decided his turn */
{
    static uint8_t v, t, n, d, x, y, k, start, foe, reach;

    v = uspec[i];
    t = wtribe[v];
    goal = 0;
    foe = NONE;
    if (e_get(t_met + t) && (e_get16(t_anger + t) >= 75 || e_get16(v_anger + v) >= 128)) {
        foe = PLAYER;
        reach = REACH;
    } else if (tribe_foe[t]) {                          /* incited against another power: tribes.c */
        foe = tribe_foe[t] & 3;
        reach = FAR_REACH;
    }
    if (foe != NONE) {
        if (umoves[i] >= 3) {
            start = rnd();
            for (n = 0; n < 8; n++) {
                d = (start + n) & 7;
                x = ux[i] + DX[d];
                y = uy[i] + DY[d];
                if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2 || water_at(x, y))
                    continue;
                for (k = 0; k < nu && !(ux[k] == x && uy[k] == y && unation[k] == foe); k++)
                    ;
                if (k == nu) {
                    k = colony_at(x, y);
                    if (k == NONE || cnation[k] != foe)
                        continue;
                }
                raid(i, x, y);
                return 1;
            }
        }
        for (k = 0; k < nc; k++)
            if (cnation[k] == foe && gap(cx[k], uhx[i]) <= reach && gap(cy[k], uhy[i]) <= reach)
                towards(i, k);
    } else if (gap(ux[i], uhx[i]) > 2 || gap(uy[i], uhy[i]) > 2) {
        goal = 1;
        gx = uhx[i];
        gy = uhy[i];
    }
    if (!goal)
        return 0;
    march(i);
    return 1;
}

/* ---- the other powers' soldiers ---- */
static uint8_t foes[9];                                 /* the squares round a unit, row by row: has an enemy a town or a unit there? */

static uint8_t foes_near(uint8_t i)                     /* in one pass over them all: 0 if there are none */
{
    static uint8_t k, x, y, dx, dy, any, war[8];

    for (k = 0; k < 8; k++)
        war[k] = pact_of(unation[i], k) == WAR;
    for (k = 0; k < 9; k++)
        foes[k] = 0;
    any = 0;
    x = ux[i] - 1;
    y = uy[i] - 1;
    for (k = 0; k < nu; k++) {
        dx = ux[k] - x;
        if (dx > 2)
            continue;
        dy = uy[k] - y;
        if (dy < 3 && war[unation[k]])
            foes[dy * 3 + dx] = any = 1;
    }
    for (k = 0; k < nc; k++) {
        dx = cx[k] - x;
        if (dx > 2)
            continue;
        dy = cy[k] - y;
        if (dy < 3 && war[cnation[k]])
            foes[dy * 3 + dx] = any = 1;
    }
    return any;
}

static void storm(uint8_t i, uint8_t x, uint8_t y)      /* one of them attacks an enemy at (x, y): odds() has been called */
{
    static uint8_t j, kind, foe, d, k;

    d = o_who;
    k = o_town;
    foe = d != NONE ? unation[d] : cnation[k];
    kind = d != NONE ? utype[d] : TOWNSMEN;
    j = wins();
    umoves[i] = 0;
    if (slips_off(i)) {
        if (foe == PLAYER)
            news_of(EV_EVADED, NONE, kind);
        return;
    }
    if (!j) {
        if (d != NONE)
            improve(d, f_def, f_att);
        if (foe == PLAYER)
            news_of(EV_BEATEN, k, kind);
        if (d != NONE)
            casualty(i, d, 0);
        else if (hurt(i) == NONE)
            gone(i);
        return;
    }
    if (d != NONE) {
        j = casualty(d, i, 0);
        improve(i, f_att, f_def);
        if (foe == PLAYER)
            news_of(is_ship(kind) && j == DAMAGED ? EV_SHIP_HIT : EV_LOST, NONE, kind);
        return;
    }
    ux[i] = uhx[i] = x;                                 /* nobody left to fight: the town is theirs */
    uy[i] = uhy[i] = y;
    uflag[i] |= FORT;
    take_town(i);
    if (foe == PLAYER)
        news_of(EV_TAKEN, k, 0);
}

static uint8_t sea_turn(uint8_t i)                      /* a warship of the computer's chases and attacks: 1 when that decided her turn */
{
    static uint8_t acted, n, d;

    if (attack_of[utype[i]] < 2)
        return 0;
    acted = 0;
    while (umoves[i] >= 3) {
        n = look_out(i);
        if (n > HUNT)
            return acted || n == LIES_OFF;
        gx = p_x;
        gy = p_y;
        if (n < 2) {
            odds(i, gx, gy);
            if (f_att * 2 < f_def)
                break;
            storm(i, gx, gy);
            return 1;
        }
        acted = 1;
        d = toward[(gy > uy[i] ? 6 : gy == uy[i] ? 3 : 0) + (gx > ux[i] ? 2 : gx == ux[i] ? 1 : 0)];
        if (!try_move(i, d) && !try_move(i, (d + 1) & 7) && !try_move(i, (d - 1) & 7))
            umoves[i] = 0;
        else if (fort_fire(i))
            return 1;
    }
    return acted;
}

static uint8_t ply(uint8_t i)                           /* a wagon train or merchant ship goes from town to town, another every 16 turns */
{
    static uint8_t k, n;

    if (!nc)
        return 0;
    k = ((uint8_t)(turn >> 4) + i) % nc;
    for (n = 0; n < nc; n++) {
        if (cnation[k] == unation[i] && (!is_ship(utype[i]) || coastal(cx[k], cy[k]))) {
            gx = cx[k];
            gy = cy[k];
            march(i);
            if (is_ship(utype[i]))
                fort_fire(i);
            return 1;
        }
        if (++k == nc)
            k = 0;
    }
    return 0;
}

uint8_t rival_turn(uint8_t i) __banked                           /* a soldier or gun of a power at war attacks or marches, in peace he goes home: 1 when that decided his turn */
{
    static uint8_t me, n, d, x, y, k, start;

    me = unation[i];
    if (utype[i] >= WAGON && utype[i] < PRIVATEER && uspec[i] != 100 && uspec[i] != 101)        /* (nor on an errand: voyages.c) */
        return ply(i);
    if (is_ship(utype[i]))
        return sea_turn(i);
    if (attack_of[utype[i]] < 2)
        return 0;
    goal = 0;
    if (embattled(me)) {
        if (umoves[i] >= 3) {
            start = rnd();
            for (n = foes_near(i) ? 0 : 8; n < 8; n++) {
                d = (start + n) & 7;
                x = ux[i] + DX[d];
                y = uy[i] + DY[d];
                if (!foes[(uint8_t)(DY[d] + 1) * 3 + (uint8_t)(DX[d] + 1)] || x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2 || water_at(x, y))
                    continue;
                odds(i, x, y);
                if (f_att && f_att * 2 >= f_def) {
                    storm(i, x, y);
                    return 1;
                }
            }
        }
        for (k = 0; k < nc; k++)
            if (pact_of(me, cnation[k]) == WAR && (me == KING || (gap(cx[k], uhx[i]) <= MARCH && gap(cy[k], uhy[i]) <= MARCH)))
                towards(i, k);
    }
    if (!goal && (gap(ux[i], uhx[i]) > 4 || gap(uy[i], uhy[i]) > 4)) {
        goal = 1;
        gx = uhx[i];
        gy = uhy[i];
    }
    if (!goal)
        return 0;
    march(i);
    return 1;
}
