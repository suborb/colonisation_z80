/* Pioneers: clearing forest, plowing and building roads.  The rules and where they come from are in tools/pioneers.py: tools/play_check.py compares this with it.
   In code bank F (bank 34).  The map itself is in bank 5; what a square turns into and whose land it is are in REGION_PAGE. */
#pragma codeseg BANK_34
#pragma constseg BANK_34
#pragma bssseg BANK_34
#include "game.h"
#include "sounds.h"
#include "combat.h"
#include "pioneer_tab.h"
#include "texts.h"

#define NONE 255
#define SOLDIER 1
#define MISSIONARY 3
#define DRAGOON 4
#define SCOUT 5
#define EXPERT 20
#define JESUIT 24
#define B_LUMBER_MILL 36
#define MINUIT 2                        /* a father */
#define JOBS 5                          /* with 100 tools */

static uint8_t w_x, w_y, w_town;
static uint16_t w_at;

static void set_bit(uint8_t *map, uint16_t at) { map[at >> 3] |= 1 << (at & 7); }

static uint8_t prime(uint16_t at) { return at & 1 ? resource_map[at >> 1] >> 4 : resource_map[at >> 1] & 15; }

static uint8_t land_byte(uint16_t off)
{
    uint8_t b;

    plat_peek(REGION_PAGE, off, &b, 1);
    return b;
}

static uint8_t dist(uint8_t x, uint8_t y)               /* from the pioneer's square */
{
    x = x > w_x ? x - w_x : w_x - x;
    y = y > w_y ? y - w_y : w_y - y;
    return x > y ? x + (y >> 1) : y + (x >> 1);
}

static uint8_t row_at(uint16_t at)                      /* the rows of work_turns */
{
    uint8_t k = terrain_map[at] & 31, f = terrain_map[at] >> 5;

    if (k >= 24)
        return k == 24 ? 16 : k == 25 ? 17 : 18;
    return f == 5 ? 19 : f == 1 || f == 3 ? 20 : k & 15;
}

static void lumber(uint8_t row, uint8_t expert)         /* for the player's nearest town within 3 squares */
{
    static uint8_t k, d, best, n;
    static uint16_t cap;

    best = 3;
    w_town = NONE;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER && (d = dist(cx[k], cy[k])) <= best) {
            best = d;
            w_town = k;
        }
    if (w_town == NONE)
        return;
    load_colony(w_town);
    n = has_building(B_LUMBER_MILL) ? wood[row - 8] : 20;
    if (expert)
        n += n;
    cap = 100 + 100 * (uint16_t)rec[R_WAREHOUSES];
    cap = cap > stock(G_LUMBER) ? cap - stock(G_LUMBER) : 0;
    if (n > cap)
        n = cap;
    if (n) {
        add_stock(G_LUMBER, n);
        save_colony();
    } else
        w_town = NONE;
}

static uint8_t o_village, o_dist;       /* the owner whose_land found */

static uint8_t whose_land(uint8_t x, uint8_t y)         /* 1 if it is the land of a village */
{
    static uint8_t v, d, here;

    w_x = x;
    w_y = y;
    if (has_father(MINUIT) || x >= MAP_W || y >= MAP_H)
        return 0;
    w_at = (uint16_t)y * MAP_W + x;
    if (is_water_sq(terrain_map[w_at]) || (land_byte(BOUGHT_AT + (w_at >> 3)) >> (w_at & 7)) & 1)
        return 0;
    o_dist = 3;
    o_village = NONE;
    here = land_byte(w_at) & 15;
    for (v = 0; v < nv; v++)
        if (wx[v] != NONE && (d = dist(wx[v], wy[v])) <= o_dist && (land_byte((uint16_t)wy[v] * MAP_W + wx[v]) & 15) == here) {
            o_dist = d;
            o_village = v;
        }
    return o_village != NONE && o_dist <= reach_of[tribe_rank[wtribe[o_village]]];
}

static void trespass(uint8_t base)                      /* angers the owners of the land, if it has any */
{
    if (whose_land(w_x, w_y))
        offend(wtribe[o_village], o_dist <= 1 ? base * 3 : o_dist == 2 ? base * 2 : base);
}

static uint8_t toil(uint8_t i)                          /* a turn's work: 255, or what is finished */
{
    static uint8_t row, need, expert, done, old, *p;

    w_x = ux[i];
    w_y = uy[i];
    w_at = (uint16_t)w_y * MAP_W + w_x;
    row = row_at(w_at);
    expert = uspec[i] == EXPERT;
    umoves[i] = 0;
    uwork[i]++;
    need = work_turns[row];
    if (uflag[i] & PLOWING)
        need += 2;
    if (expert)
        need >>= 1;
    if ((uwork[i] & 15) < need)
        return NONE;
    uwork[i] = (uwork[i] & 0xF0) + 16;
    w_town = NONE;
    if (uflag[i] & ROADWORK) {
        set_bit(road_bits, w_at);
        done = LAND_ROAD;
    } else if (row >= 8 && row < 16) {
        lumber(row, expert);
        terrain_map[w_at] -= 8;                         /* the open land under the trees, with its own prime resource */
        p = resource_map + (w_at >> 1);
        old = land_byte(CLEARED_AT + (w_at >> 1));
        *p = w_at & 1 ? (*p & 0x0F) | (old & 0xF0) : (*p & 0xF0) | (old & 0x0F);
        done = LAND_CLEARED;
    } else {
        set_bit(plow_bits, w_at);
        done = LAND_PLOWED;
    }
    uflag[i] = 0;
    if (uwork[i] >> 4 == JOBS) {                        /* no tools left */
        utype[i] = uspec[i] == JESUIT ? MISSIONARY : 0;
        uwork[i] = 0;
    }
    if (done != LAND_PLOWED)
        trespass(done == LAND_CLEARED ? DIFFICULTY + 5 : DIFFICULTY + 3);
    return done;
}

/* what the chosen pioneer could do to his square: ROADWORK there is no road, PLOWING it can be cleared or plowed */
static uint8_t land_jobs(uint8_t i)
{
    static uint8_t row, jobs;

    if (i == NONE || utype[i] != PIONEER || unation[i] != PLAYER || uboard[i] || !umoves[i] || colony_at(ux[i], uy[i]) != NONE)
        return 0;
    w_at = (uint16_t)uy[i] * MAP_W + ux[i];
    row = row_at(w_at);
    jobs = bit(road_bits, w_at) ? 0 : ROADWORK;
    if ((row >= 8 && row < 16) || !bit(plow_bits, w_at))
        jobs |= PLOWING;
    return jobs;
}

/* ---- the natives' land: the rules are in tools/land.py ---- */
static uint8_t c_village, c_dist, c_x, c_y;

uint8_t claimed(uint8_t x, uint8_t y) __banked                   /* do its owners, whom we have met, still hold it? */
{
    if (!whose_land(x, y))
        return 0;
    tribe_facts(wtribe[o_village], o_village);
    return o_met & 1;
}

static uint16_t land_price(void)                        /* of the square claimed() looked at */
{
    static uint8_t i;
    static int16_t n;
    static uint16_t people, price;

    people = 0;
    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER)
            people += cpop[i];
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && utype[i] < 6)
            people++;
    n = tribe_rank[wtribe[o_village]] + 2 * DIFFICULTY + 6 - o_dist + (o_met >> 1);
    if (people < 10)
        n -= (10 - people) >> 1;
    if (prime(w_at))
        n += n;
    if (n < 1)
        n = 1;
    price = (uint16_t)n * 65;
    i = o_anger < 25 ? 1 : o_anger < 50 ? 2 : o_anger < 75 ? 3 : 4;
    return o_capital ? (uint16_t)(((uint32_t)price * i * 3 >> 1) >> 1) : (uint16_t)((uint32_t)price * i >> 1);
}

uint8_t object(uint8_t kind, uint8_t x, uint8_t y, uint8_t d) __banked          /* they come to us about it: 0 when it is not their land */
{
    if (!claimed(x, y))
        return 0;
    c_price = land_price();
    claim = kind;
    c_village = o_village;
    c_dist = o_dist;
    c_x = x;
    c_y = y;
    c_dir = d;
    c_say = C_LEAVE;
    return 1;
}

static void begin(uint8_t i, uint8_t job)
{
    uflag[i] = job;
    uwork[i] &= 0xF0;
    toil(i);
}

void claim_key(uint16_t keys) __banked                           /* claim becomes 0 when it is answered; a field is left to the colony screen */
{
    static uint8_t kind, base;
    uint8_t b;                                          /* (on the stack, for plat_poke) */
    static uint16_t off;

    if (keys & (DIR_N | DIR_S)) {
        base = keys & DIR_S ? 1 : 2;
        c_say = (c_say + base) % 3;
        if (c_say == C_PAY && gold < c_price)
            c_say = (c_say + base) % 3;
        return;
    }
    if (!(keys & (KEY_BUILD | KEY_OPEN)))
        return;
    kind = claim;
    claim = 0;
    w_at = (uint16_t)c_y * MAP_W + c_x;
    if (c_say == C_PAY) {
        gold -= c_price;
        land_sold(wtribe[c_village]);
    } else if (c_say == C_TAKE && kind == CLAIM_FIELD) {
        base = DIFFICULTY + 5;
        base = c_dist <= 1 ? base * 3 : c_dist == 2 ? base * 2 : base;
        offend(wtribe[c_village], prime(w_at) ? base * 2 : base);
    }
    if (c_say == C_PAY || (c_say == C_TAKE && kind == CLAIM_FIELD)) {
        off = BOUGHT_AT + (w_at >> 3);
        b = land_byte(off) | 1 << (w_at & 7);
        plat_poke(REGION_PAGE, off, &b, 1);
    }
    if (kind == CLAIM_FIELD)
        return;
    if (c_say == C_LEAVE)
        umoves[sel] = 0;
    else
        begin(sel, kind == CLAIM_ROAD ? ROADWORK : PLOWING);
}

/* (not inside the function: in a bank z88dk would put them between its name and its code) */
static const char *const tribes[8] = { TRIBE_WORDS };
static const uint8_t protest[3] = { T_INDIANLAND, T_INDIANFOREST, T_INDIANROAD };        /* by claim: a field, a wood, a road */
extern int16_t t_anger[];                               /* natives.c, in bank D */

void draw_claim(void) __banked
{
    static uint8_t t, text, i, row, paper;

    t = wtribe[c_village];
    text = protest[claim - 1];
    box();
    para(0);
    para_add("Word from the ");
    para_add(tribes[t]);
    para_end();
    speaker(2 * t + ((uint8_t)d_get16(t_anger + t) >= 50));
    told_s[0] = tribes[t];
    told_n[1] = c_price;
    row = tell(3, text) + 1;
    purse_note(row);
    for (i = 0; i < 3; i++) {
        paper = c_say == i ? GOLD : BG_HEAD;
        row = 16 + 2 * i;
        if (i == C_PAY && gold < c_price) {
            small_line(row, "(They want ", paper);
            para_num(c_price);
            para_add(" gold.)");
            small_end();
        } else
            tell_line(row, text, i + 1, paper);
    }
    para_text(23, choose_hint);
}

/* ---- orders ---- */
uint8_t order_work(uint8_t i, uint8_t job) __banked              /* 1 when he has begun, or the natives object (claim) */
{
    if (!(land_jobs(i) & job))
        return 0;
    if ((job == ROADWORK || (row_at(w_at) >= 8 && row_at(w_at) < 16)) && object(job == ROADWORK ? CLAIM_ROAD : CLAIM_FOREST, ux[i], uy[i], 0))
        return 1;
    begin(i, job);
    return 1;
}

void pioneers_turn(void) __banked
{
    static uint8_t i, done;

    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && uflag[i] & (PLOWING | ROADWORK)) {
            done = toil(i);
            if (done == NONE)
                continue;
            minor_news(EV_LAND, w_town, done);
        } else if (unation[i] == PLAYER && !utype[i] && uspec[i] == 27 && ++uwork[i] >= 8) {    /* a convert without work goes back to his tribe */
            remove_unit(i);
            minor_news(EV_FAITH, 255, 0);
            tell_later(EV_FAITH, 255, 0, 0);
        }
}

/* ---- orders on the map ---- */
uint8_t treasure_home(uint8_t i) __banked                        /* treasure in a port: the King's galleon takes it to Europe, for his share */
{
    static uint16_t n, pct;

    if (utype[i] != 10 || rebellion || colony_at(ux[i], uy[i]) == NONE || !coastal(ux[i], uy[i]))
        return 0;
    pct = tax;
    if (!has_father(CORTES)) {
        pct += pct;
        if (pct < 60)
            pct = 60;
    }
    if (pct > 90)
        pct = 90;
    n = uspec[i] * (100 - pct);                         /* (hundreds of gold, and hundredths) */
    gold += n;
    lose_unit(i);
    fight = RESULT;
    f_end = CASHED;
    f_sum = n;
    f_who = pct;
    return 1;
}

void dig_in(void) __banked                                       /* U: the chosen soldier digs in, and is passed over until he is woken: U again with the cursor on him */
{
    uint8_t i;

    if (sel != NONE) {
        if (!is_ship(utype[sel]) && !uboard[sel]) {
            uflag[sel] |= FORT;
            noise = SND_DIG_IN;
        }
        return;
    }
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && ux[i] == curx && uy[i] == cury && uflag[i] & (PASSED | PLOWING | ROADWORK)) {
            uflag[i] &= ~(PASSED | PLOWING | ROADWORK);
            sel = i;
            return;
        }
}

static const uint8_t gear_order[6] = { 0, 1, 4, 5, 2, MISSIONARY };
static const uint8_t gear_good[3] = { G_MUSKETS, G_HORSES, G_TOOLS };
static const uint8_t gear_kit[18] = { 0, 0, 0,  50, 0, 0,  0, 0, 100,  0, 0, 0,  50, 50, 0,  0, 50, 0 };        /* muskets, horses, tools of unit types 0-5 */

/* unit i, in the open town, hands in what he has and takes what a unit of type `to` carries: 0, and nothing happens, when that is not there */
static uint8_t change_gear(uint8_t i, uint8_t to)
{
    static uint8_t g, ok;
    static const uint8_t *has, *wants;
    static int16_t left[3];

    if (to == MISSIONARY && !has_building(37))
        return 0;
    has = gear_kit + 3 * utype[i];
    wants = gear_kit + 3 * to;
    ok = 1;
    for (g = 0; g < 3; g++) {
        left[g] = has[g];
        left[g] -= wants[g];
    }
    left[2] -= 20 * (uwork[i] >> 4);                    /* (what a pioneer has used) */
    for (g = 0; g < 3; g++)
        if ((int16_t)stock(gear_good[g]) + left[g] < 0)
            ok = 0;
    if (!ok)
        return 0;
    for (g = 0; g < 3; g++)
        add_stock(gear_good[g], left[g]);
    if (left[1] < 0)
        noise = SND_HORSES;
    uwork[i] = 0;
    utype[i] = to;
    if (umoves[i] > full_moves(i))
        umoves[i] = full_moves(i);
    return 1;
}

void gear(void) __banked                                         /* G: the chosen person in one of the player's towns takes up the next trade there is gear for, and hands in what he had */
{
    static uint8_t i, k, at;

    i = sel;
    if (i == NONE || utype[i] > 5 || uboard[i])
        return;
    k = colony_at(ux[i], uy[i]);
    if (k == NONE || cnation[k] != PLAYER)
        return;
    load_colony(k);
    for (at = 0; gear_order[at] != utype[i]; at++)
        ;
    do {
        if (++at == 6)
            at = 0;
    } while (!change_gear(i, gear_order[at]));          /* (a colonist needs nothing) */
    save_colony();
}

/* ---- the same by hand, on the town's screen (MANUAL: what is brought to somebody he takes up; the town's record is loaded) ---- */
static uint8_t with_good(uint8_t type, uint8_t good)    /* what a unit of this type becomes with it, or 255 */
{
    if (good == G_TOOLS)
        return PIONEER;
    if (good == G_MUSKETS)
        return type == SCOUT || type == DRAGOON ? DRAGOON : SOLDIER;
    if (good == G_HORSES)
        return type == SOLDIER || type == DRAGOON ? DRAGOON : SCOUT;
    return NONE;
}

uint8_t take_gear(uint8_t i, uint8_t good) __banked
{
    static uint8_t to;

    sure = 0;
    if (utype[i] > 5)
        return 0;
    to = with_good(utype[i], good);
    if (to == NONE || !change_gear(i, to))
        return 0;
    save_colony();
    return 1;
}

uint8_t equip(uint8_t i, uint8_t good) __banked
{
    static uint8_t to, u;

    sure = 0;
    to = with_good(0, good);
    if (to == NONE || rec[R_POP] <= (has_building(0) ? 3 : 1) || stock(good) < (to == PIONEER ? 100 : 50))
        return 0;
    u = new_unit(0, cx[open_col], cy[open_col], rec[R_FOLK + 1 + 2 * i]);
    if (!u)
        return 0;
    remove_colonist(i);
    if (csel >= rec[R_POP])
        csel = 0;
    change_gear(u - 1, to);
    save_colony();
    return u;
}

void hand_back(uint8_t i) __banked
{
    sure = 0;
    if (utype[i] > 5)
        return;
    change_gear(i, 0);
    save_colony();
}

uint8_t bless(uint8_t i) __banked
{
    sure = 0;
    if (utype[i] > 5 || !change_gear(i, MISSIONARY))
        return 0;
    save_colony();
    return 1;
}

uint8_t go_inside(uint8_t i) __banked
{
    sure = 0;
    if (!can_join(i))
        return 0;
    join_colony(open_col, utype[i], uspec[i]);
    add_stock(G_TOOLS, -20 * (int16_t)(uwork[i] >> 4));
    save_colony();
    remove_unit(i);
    if (sel == i)
        sel = NONE;
    return rec[R_POP];
}

void wait_for_ship(uint8_t i) __banked
{
    sure = 0;
    uflag[i] ^= SENTRY;
}

void empty_hold(uint8_t n) __banked
{
    sure = 0;
    add_stock(hold_good[n], hold_tons[n]);
    drop_hold(n);
    save_colony();
}

/* ---- the Amiga's hint (hints.c): is this a good place for the first town?  The good it is good for + 1, or 0 ---- */
/* what a prime resource makes a place good for (good + 1), in the order of the resource map; WEAK: only if there is nothing better */
#define WEAK 0x80
static const uint8_t good_for[16] = { 0, 0, 0, WEAK | 1, 4, 3, 2, 7, 5, WEAK | 6, 8, 7, 0, 5, 0, 0 };

uint8_t good_place(uint8_t x, uint8_t y) __banked         /* level ground by the sea, no town next to it, a prime resource, and five squares where food grows */
{
    static uint8_t d, n, r, v, a, b, what_good;
    static uint16_t at;

    v = terrain_map[(uint16_t)y * MAP_W + x];
    if (is_water_sq(v) || v & 0x20 || !coastal(x, y))
        return 0;
    n = 1;
    what_good = 0;
    for (d = 0; d < 9; d++) {
        a = x;
        b = y;
        if (d < 8) {
            a += DX[d];
            b += DY[d];
        }
        if (colony_at(a, b) != 255)
            return 0;
        at = (uint16_t)b * MAP_W + a;
        v = terrain_map[at];
        if (!is_water_sq(v) && (v & 31) != 24 && (v & 0xA0) != 0xA0)
            n++;
        r = resource_map[at >> 1];
        if (at & 1)
            r >>= 4;
        r = good_for[r & 15];
        if (!r || (r & WEAK && what_good))
            continue;
        what_good = r & 15;
    }
    return n > 4 ? what_good : 0;
}
