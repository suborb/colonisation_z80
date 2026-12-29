/* Pioneers: clearing forest, plowing and building roads.  The rules and where they come from are in tools/pioneers.py: tools/play_check.py compares this with it.
   In code bank F (bank 34).  The map itself is in bank 5; what a square turns into and whose land it is are in REGION_PAGE. */
#pragma codeseg BANK_34
#pragma constseg BANK_34
#pragma bssseg BANK_34
#include "game.h"
#include "combat.h"
#include "pioneer_tab.h"

#define NONE 255
#define MISSIONARY 3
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

static void words(uint8_t row, const char *a, const char *b, const char *c, uint8_t paper)
{
    char line[32];
    uint8_t p;

    blank(line, 32);
    p = put_str(line, 1, a);
    p = put_str(line, p, b);
    put_str(line, p, c);
    show_on(0, row, line, 32, BLACK, paper);
}

/* (not inside the function: in a bank z88dk would put them between its name and its code) */
static const char *const tribes[8] = { TRIBE_WORDS };
static const char *const protest[3][3] = {
    { "\"You are trespassing on", " land. We ask", "that you leave at once.\"" },
    { "\"This forest sustains the", " way of life.", "Please do not destroy it.\"" },
    { "\"A road here would disrupt the", " way of life.", "Please stop.\"" } };
static const char *const leave[3] = { "We shall respect your wishes.", "Let these trees stand, friend.", "Then we shall not build it." };
static const char *const take[3] = { "This is OUR land now!", "Timmmmmbeeeeerrrrrr!", "Sorry, this road is necessary." };

void draw_claim(void) __banked
{
    char number[6], have[11];
    uint8_t k = claim - 1;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    words(0, "Word from the ", tribes[wtribe[c_village]], "", BG_HEAD);
    words(3, protest[k][0], "", "", BG_HEAD);
    words(4, tribes[wtribe[c_village]], protest[k][1], "", BG_HEAD);
    words(5, protest[k][2], "", "", BG_HEAD);
    number[put_num(number, 0, c_price)] = 0;
    have[put_num(have, 0, gold > 65000 ? 65000 : gold)] = 0;
    words(8, "You have ", have, " gold.", BG_HEAD);
    words(12, leave[k], "", "", c_say == C_LEAVE ? GOLD : BG_HEAD);
    if (gold < c_price)
        words(14, "(They want ", number, " gold.)", BG_HEAD);
    else
        words(14, "We offer ", number, k ? " gold for it." : " gold for this land.", c_say == C_PAY ? GOLD : BG_HEAD);
    words(16, take[k], "", "", c_say == C_TAKE ? GOLD : BG_HEAD);
    words(23, choose_hint, "", "", BG_HEAD);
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
        if (!is_ship(utype[sel]) && !uboard[sel])
            uflag[sel] |= FORT;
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

void gear(void) __banked                                         /* G: the chosen person in one of the player's towns takes up the next trade there is gear for */
{
    static uint8_t i, k, at, g, ok;
    static const uint8_t *p;

    i = sel;
    if (i == NONE || utype[i] > 5 || uboard[i])
        return;
    k = colony_at(ux[i], uy[i]);
    if (k == NONE || cnation[k] != PLAYER)
        return;
    load_colony(k);
    p = gear_kit + 3 * utype[i];
    for (g = 0; g < 3; g++)
        add_stock(gear_good[g], p[g]);
    add_stock(G_TOOLS, -20 * (int16_t)(uwork[i] >> 4));  /* (what a pioneer has used) */
    uwork[i] = 0;
    for (at = 0; gear_order[at] != utype[i]; at++)
        ;
    do {
        if (++at == 6)
            at = 0;
        k = gear_order[at];
        p = gear_kit + 3 * k;
        ok = k != MISSIONARY || has_building(37);
        for (g = 0; g < 3; g++)
            if (stock(gear_good[g]) < p[g])
                ok = 0;
    } while (!ok);                                      /* (a colonist needs nothing) */
    for (g = 0; g < 3; g++)
        add_stock(gear_good[g], -(int16_t)p[g]);
    save_colony();
    utype[i] = k;
    if (umoves[i] > full_moves(i))
        umoves[i] = full_moves(i);
}
