/* What raids do to a town, how a tribe replaces its braves and loses a village, and what a town's new owner takes: the parts of tools/combat.py that need nothing of combat.c's own variables; and buying what a town builds.
   In code bank M (bank 41). */
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "game.h"
#include "combat.h"
#include "tribes.h"
#include "raid_tab.h"

extern uint8_t v_flags[], v_size[], v_mission[], v_growth[], t_count[];
extern int16_t t_muskets[], t_herds[], t_horses[]; /* natives.c, bank D: by d_get() and the like */

#define NONE 255
#define BRAVE 19
#define LACKS_BRAVE 1                   /* v_flags */
#define JOB_NONE 19
#define SOLDIER 1
#define DRAGOON 4
#define CONT_CAVALRY 7
#define CONT_ARMY 9
#define VETERAN 21
#define SERVANT 25
#define CRIMINAL 26
#define FREE 28
#define B_CHURCH 37
#define B_WAREHOUSE 15

void raise_braves(void) __banked                                 /* a village that has lost a brave brings up another */
{
    static uint8_t n, i, f, g, t, kind;

    for (n = 0; n < nv; n++) {
        f = d_get(v_flags + n);
        if (wx[n] == 255 || !(f & LACKS_BRAVE))
            continue;
        g = d_get(v_growth + n) + d_get(v_size + n);
        if (g < 20) {
            d_put(v_growth + n, g);
            continue;
        }
        d_put(v_growth + n, 0);
        d_put(v_flags + n, f & ~LACKS_BRAVE);
        for (i = 0; i < nu && !(unation[i] == DEAD && utype[i] >= BRAVE && uspec[i] == n); i++)
            ;
        if (i == nu)
            continue;
        t = wtribe[n];
        kind = BRAVE;
        if (d_get16(t_muskets + t) > 0) {
            if (range(0, DIFFICULTY) == 0)
                d_add(t_muskets + t, -1);
            kind++;
        }
        if (d_get16(t_horses + t) >= 50) {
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

void lose_village(uint8_t n, uint8_t ours) __banked
{
    static uint8_t i, t, left;

    for (i = 0; i < nu; i++)
        if (unation[i] == NATIVE && uspec[i] == n)
            remove_unit(i);
    wx[n] = wy[n] = 255;
    d_put(v_mission + n, NONE);
    if (ours && burned != 255)
        burned++;
    t = wtribe[n];
    left = d_get(t_count + t) - 1;
    d_put(t_count + t, left);
    if (left) {
        left++;
        d_add(t_herds + t, -(d_get16(t_herds + t) / left));
        d_add(t_horses + t, -(d_get16(t_horses + t) / left));
    }
}

void plunder(uint8_t k, uint8_t winner) __banked          /* town k is about to change hands */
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

int8_t sack(uint8_t k, uint8_t t, uint8_t forced) __banked                /* what a raid that was beaten off still does to the town: how much better the tribe feels */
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
            if (n == 0 && d_get16(t_herds + t) == 0 && stock(g) > 52 && range(0, 1) == 0)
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
                f_sum = s;
                news_of(EV_LOOTED, k, 0);
                return -8;
            }
        }
    }
    news_of(EV_BEATEN, k, TOWNSMEN);
    return 0;
}

/* ---- and two things for fights that need nothing of combat.c's ---- */
uint8_t improve(uint8_t i, int16_t base, int16_t bonus) __banked          /* the winner may be promoted */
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

uint8_t loot(uint8_t level, uint8_t capital) __banked     /* in hundreds of gold */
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

/* MANUAL: gold completes what is being built, at the end of the turn.  PORT, as no file gives the price: 10 gold and 2 more a level of difficulty for a hammer that is missing, twice that when there is
   none yet, and for a ton of tools that is missing its price in Europe */
uint8_t buy_item(uint8_t pay) __banked
{
    static uint16_t n;

    if (rec[R_ITEM] >= NITEMS || (rec[R_ITEM] < UNIT_ITEM && has_building(rec[R_ITEM])))
        return 0;
    n = get16(R_HAMMERS);
    buy_cost = n < cs_hammers ? (cs_hammers - n) * (10 + 2 * DIFFICULTY) : 0;
    if (!n)
        buy_cost *= 2;
    if (stock(G_TOOLS) < cs_tools)
        buy_cost += (cs_tools - stock(G_TOOLS)) * price[G_TOOLS];
    if (!buy_cost)
        return 0;
    if (pay) {
        if (gold < buy_cost)
            return 0;
        gold -= buy_cost;
        if (n < cs_hammers)
            put16(R_HAMMERS, cs_hammers);
        if (stock(G_TOOLS) < cs_tools)
            put16(R_GOODS + 2 * G_TOOLS, cs_tools);
        save_colony();
    }
    return 1;
}

/* ---- over the menu of jobs: "Select Profession (Master Distiller)" ---- */
static uint8_t title_x;

static void to_title(const char *s)
{
    while (*s)
        title_x = wood_put(title_x, 1, *s++, WHITE);
}

void job_title(uint8_t x, uint8_t spec) __banked
{
    static char name[28];
    static uint8_t n;

    for (n = 0; n < 24; n++) {
        name[n] = expert_letter(spec, n);
        if (!name[n])
            break;
    }
    name[n] = 0;
    if (name[n - 1] == 'n')                                         /* the table has them all, and one: statesmen, fishermen */
        name[n - 2] = 'a';
    else if (name[n - 1] == 's') {
        name[n - 1] = 0;
        if (name[n - 2] == 'e' && name[n - 3] == 'i') {             /* missionaries */
            name[n - 3] = 'y';
            name[n - 2] = 0;
        }
    }
    title_x = x;
    to_title("Select Profession (");
    to_title(name);
    to_title(")");
}
