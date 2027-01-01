/* The colony economy: what the colonists make, the warehouse, construction, growth and liberty.  tools/economy.py is the reference, with where each rule comes from;
   tools/economy_check.py compares the two.  Portable C.  On the Next it is in the code bank (bank 25, $C000-$FFFF), like the colony screen. */
#pragma constseg BANK_25
#include "game.h"
#include "menu.h"
#include "econ.h"
#include <string.h>

#define NOBODY 255
#define NOTHING 255
#define CONVERT 27
#define ROW_ARCTIC 16
#define ROW_MOUNTAINS 19

#define B_ARMORY 3
#define B_DOCKS 6
#define B_DRYDOCK 7
#define B_SHIPYARD 8
#define B_WAREHOUSE 15
#define B_EXPANSION 16
#define B_STABLE 17
#define B_PRESS 19
#define B_NEWSPAPER 20
#define B_MILL 36
#define B_CHURCH 37
#define B_CATHEDRAL 38

uint8_t rec[REC_SIZE];
uint8_t rec_col;

/* ---- the record: in the main code, for both code banks ---- */
uint16_t get16(uint8_t at) { return rec[at] | (uint16_t)rec[at + 1] << 8; }

void put16(uint8_t at, uint16_t v)
{
    rec[at] = v;
    rec[at + 1] = v >> 8;
}

uint16_t stock(uint8_t good) { return get16(R_GOODS + 2 * good); }

void add_stock(uint8_t good, int16_t n) { put16(R_GOODS + 2 * good, stock(good) + n); }

uint8_t has_building(uint8_t b) { return (rec[b >> 3] >> (b & 7)) & 1; }

void load_colony(uint8_t k)
{
    rec_col = k;
    plat_peek(REC_PAGE, (uint16_t)k * REC_SIZE, rec, REC_SIZE);
}

void save_colony(void)
{
    plat_poke(REC_PAGE, (uint16_t)rec_col * REC_SIZE, rec, REC_SIZE);
    cpop[rec_col] = rec[R_POP];
}

uint8_t cs_yield[32], cs_good[32], cs_sons, cs_short, cs_farm, cs_crop, cs_kind;
int16_t cs_net[19];
uint8_t cs_used[16];
uint16_t cs_hammers, cs_tools;

#pragma codeseg BANK_25

static uint8_t father(uint8_t f) { return cnation[rec_col] == PLAYER && has_father(f); }

uint8_t ev_kind, ev_col, ev_arg, ev_count;

static int16_t prod[19], used[16], shrt[16];    /* made (as if no raw material ran short), wanted, and wanted but not there */
static int8_t morale;                           /* what the Sons of Liberty and the Tories add to each worker's output */

static const int8_t dirx[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };      /* N NE E SE S SW W NW */
static const int8_t diry[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
static const uint8_t job_building[10] = { 27, 24, 21, 32, 35, 39, 3, 37, 9, 12 };                 /* jobs 9-18 */
#define JOB_TEACHER 18
#define B_SCHOOL 12
#define SERVANT 25
#define CRIMINAL 26
uint8_t sure;
static const uint8_t input[19] = { 255, 255, 255, 255, 255, 255, 255, 255, 8, 1, 2, 3, 4, 255, 6, 14, 5, 255, 255 };      /* what is short when a good is not made */

static uint16_t warehouse(void) { return 100 + 100 * (uint16_t)rec[R_WAREHOUSES]; }

static uint8_t level(uint8_t first) { return has_building(first) + has_building(first + 1) + has_building(first + 2); }

uint8_t sons(void)
{
    uint16_t cap = get16(R_BELLS_CAP);
    uint32_t n;

    n = cap ? (uint32_t)get16(R_BELLS) * 100 / cap : 0;
    if (father(BOLIVAR))
        n += 20;
    return n > 100 ? 100 : (uint8_t)n;
}

uint8_t town_sons(void) __banked { return sons(); }              /* the open town's, for liberty.c */

uint8_t rebels_in(uint8_t k) __banked                            /* town k's Sons of Liberty: per cent */
{
    load_colony(k);
    return sons();
}

static void find_morale(void)
{
    uint8_t st = rec[R_STATUS];

    morale = (st & 1) + ((st >> 1) & 1);
    if (cnation[rec_col] == PLAYER)
        morale -= ((uint16_t)rec[R_POP] * (100 - sons()) + 50) / 100 / (uint8_t)(10 - DIFFICULTY);
}

/* ---- what is made ---- */
static uint8_t terrain_row(uint8_t v)
{
    uint8_t k = v & 31, f = v >> 5;

    if (k >= 24)
        return k == 24 ? ROW_ARCTIC : k == 25 ? 17 : 18;
    if (f == 5)
        return ROW_MOUNTAINS;
    if (f == 1 || f == 3)
        return ROW_MOUNTAINS + 1;
    return k & 15;
}

static uint8_t resource_at(uint16_t at)
{
    uint8_t r = resource_map[at >> 1];

    return (at & 1) ? r >> 4 : r & 15;
}

static uint8_t is_sea(uint8_t x, uint8_t y)
{
    uint8_t k;

    if (x >= MAP_W || y >= MAP_H)
        return 0;
    k = terrain_map[(uint16_t)y * MAP_W + x] & 31;
    return k == 25 || k == 26;
}

/* what a colonist of this specialty makes at field job `job` on the square in direction d (needs find_morale) */
static uint8_t field_yield(uint8_t d, uint8_t job, uint8_t spec)
{
    uint8_t x = cx[rec_col] + dirx[d], y = cy[rec_col] + diry[d];
    uint16_t at = (uint16_t)y * MAP_W + x;
    uint8_t v = terrain_map[at], res = resource_at(at), road, river, major, expert, food, poor, i, step;
    int8_t n, b;

    n = yield_tab[(uint16_t)terrain_row(v) * 9 + job];
    road = (road_bits[at >> 3] >> (at & 7)) & 1;
    river = (v >> 6) & 1;
    major = (v >> 6) == 3;
    expert = spec == job;
    food = job == 0 || job == JOB_FISHERMAN;
    if (n) {
        if (job == JOB_FISHERMAN) {                     /* the open sea is poorer than the shore */
            step = 0;
            for (i = 0; i < 8; i++)
                step += is_sea(x + dirx[i], y + diry[i]);
            if (step == 8)
                n -= 2;
            else if (step >= 6)
                n--;
            else
                n++;
            if (n < 0)
                n = 0;
        } else if (job == 4)
            n += road + river + major;
    }
    if (n && morale > 0)
        n += morale;
    if (n && expert) {
        if (food) {
            n += 2;
            if (morale > 0)
                n += morale;
        } else
            n += n;
    }
    b = res_bonus[res * 9 + job];
    if (b < 0)
        n += n;
    else if (job != JOB_FISHERMAN || n)
        n += expert ? b + b : b;
    poor = job == 7 && res == 0;
    if (poor && n)                                      /* silver off a deposit: 1, and only with a road or an expert */
        n = road || expert;
    if (job == G_LUMBER)
        n += n;
    if (n && !poor) {
        step = job == G_LUMBER || (expert && !food) ? 2 : 1;
        i = job == 0 ? step : 0;
        if (job > 3 ? road : bit(plow_bits, at))
            i += step;
        if (river) {
            i += step;
            if (major && i == step)
                i += step;
        }
        n += i;
    }
    if (job == JOB_FISHERMAN && !has_building(B_DOCKS))
        n = 0;
    if (job == 4 && father(HUDSON))
        n += n;
    if (n && spec == CONVERT && (job < G_LUMBER || job == JOB_FISHERMAN))
        n++;
    if (n && morale < 0) {
        n += morale;
        if (n < 0)
            n = 0;
    }
    return n;
}

/* what a colonist makes at an indoor job, before any shortage of its raw material (needs find_morale) */
static uint8_t indoor_yield(uint8_t job, uint8_t spec)
{
    int8_t n, rate = 3;
    uint8_t expert = spec == job, lv;

    if (job < 9 || job > JOB_STATESMAN)
        return 0;
    if (spec == 26 || spec == CONVERT)                  /* petty criminals and converts */
        rate = 1;
    else if (spec == 25)                                /* indentured servants */
        rate = 2;
    if (job == JOB_CARPENTER || job == JOB_PREACHER) {
        n = (expert ? 6 : rate) + morale;
        if (has_building(job == JOB_CARPENTER ? B_MILL : B_CATHEDRAL))
            n += n;
        if (job == JOB_PREACHER && n > 0 && father(PENN))
            n += n / 2;
    } else {
        n = rate + morale;
        if (job != JOB_STATESMAN) {
            lv = level(job_building[job - 9]);
            if (lv > 1)
                n += rate;
            if (lv > 2 && n > 0)
                n += n / 2;
        }
        if (expert)
            n += n;
    }
    return n < 0 ? 0 : n;
}

uint8_t worker_yield(uint8_t i, uint8_t *good)
{
    uint8_t job = rec[R_FOLK + 2 * i], spec = rec[R_FOLK + 1 + 2 * i], d;

    if (job <= JOB_FISHERMAN) {
        *good = job == JOB_FISHERMAN ? G_FOOD : job;
        for (d = 0; d < 8; d++)
            if (rec[R_FIELD + d] == i)
                return field_yield(d, job, spec);
        return 0;
    }
    *good = job == JOB_CARPENTER ? G_HAMMERS : job == JOB_PREACHER ? G_CROSSES : job == JOB_STATESMAN ? G_BELLS : job < JOB_PREACHER ? job : G_FOOD;
    return indoor_yield(job, spec);
}

/* `n` of a raw material is wanted this turn */
static void use(uint8_t raw, int16_t n)
{
    int16_t have = prod[raw] + stock(raw);

    if (raw == G_TOOLS)
        have -= shrt[G_ORE];
    used[raw] = n;
    shrt[raw] = n > have ? n - have : 0;
}

static void factory(uint8_t raw, uint8_t good, uint8_t first)      /* a factory makes half as much again from the same raw material */
{
    use(raw, level(first) > 2 ? prod[good] * 2 / 3 : prod[good]);
}

void compute_colony(void)
{
    uint16_t at = (uint16_t)cy[rec_col] * MAP_W + cx[rec_col];
    uint8_t v = terrain_map[at], res = resource_at(at), row = terrain_row(v), town, i, n, good, best = 0, kind = 0;
    int16_t eat, breed, feed, spare, horses, room;
    int8_t b;

    find_morale();
    for (i = 0; i < 19; i++)
        prod[i] = 0;
    for (i = 0; i < 16; i++)
        used[i] = shrt[i] = 0;

    /* the town's own square works itself: food, and the best of the other goods except lumber; more of both at the easy levels */
    town = (rec[R_STATUS] & 1) + ((rec[R_STATUS] >> 1) & 1);
    if (row == ROW_ARCTIC)
        n = 0;
    else if (row == 1 || row == 9)
        n = 1;
    else
        n = row >= 8 ? 2 : 3;
    if (res == RES_OASIS || res == RES_WHEAT || res == RES_GAME)
        n += 2;
    if (DIFFICULTY < 2)
        n += 2 - DIFFICULTY;
    prod[G_FOOD] = cs_farm = n + town + bit(plow_bits, at);
    for (i = 1; i < 8; i++) {
        if (i == G_LUMBER)
            continue;
        n = yield_tab[(uint16_t)row * 9 + i];
        b = res_bonus[res * 9 + i];
        n = b < 0 ? n + n : n + b;
        if (n > best) {
            best = n;
            kind = i;
        }
    }
    if (best && !DIFFICULTY)
        best++;
    if (best)
        prod[kind] = best += ((v >> 6) & 1) + ((v >> 6) == 3) + town;
    cs_crop = best;
    cs_kind = kind;

    for (i = 0; i < rec[R_POP]; i++) {
        n = worker_yield(i, &good);
        prod[good] += n;
    }
    prod[G_CROSSES] += 1 + has_building(B_CHURCH) + has_building(B_CATHEDRAL);
    prod[G_BELLS]++;
    if (father(JEFFERSON))
        prod[G_BELLS] += prod[G_BELLS] / 2;
    if (father(PAINE))
        prod[G_BELLS] += prod[G_BELLS] * tax / 100;
    if (has_building(B_NEWSPAPER))
        prod[G_BELLS] += prod[G_BELLS];
    else if (has_building(B_PRESS))
        prod[G_BELLS] += prod[G_BELLS] / 2;

    /* horses breed on half the spare food */
    horses = stock(G_HORSES);
    eat = 2 * (int16_t)rec[R_POP];
    breed = 0;
    if (horses >= 2) {
        n = has_building(B_STABLE) ? 25 : 50;
        breed = (horses + n - 1) / n * 2;
    }
    spare = prod[G_FOOD] > eat ? prod[G_FOOD] - eat : 0;
    feed = (spare + 1) / 2;
    if (feed > breed)
        feed = breed;
    room = warehouse() - horses;
    if (room < 0)
        room = 0;
    if (feed > room)
        feed = room;
    prod[G_HORSES] += breed;
    shrt[G_HORSES] = breed - feed;

    use(G_FOOD, eat + feed);
    use(G_LUMBER, prod[G_HAMMERS]);
    factory(G_ORE, G_TOOLS, 39);
    factory(2, 10, 24);                                 /* tobacco: cigars */
    factory(3, 11, 21);                                 /* cotton: cloth */
    factory(4, 12, 32);                                 /* furs: coats */
    factory(1, 9, 27);                                  /* sugar: rum */
    use(G_TOOLS, prod[G_MUSKETS]);
}

int16_t colony_net(uint8_t good)
{
    int16_t n = prod[good];

    if (good < 16)
        n -= used[good];
    if (input[good] != 255)
        n -= shrt[input[good]];
    return n;
}

uint8_t short_of(uint8_t good)
{
    uint8_t raw = input[good];

    return raw != 255 && shrt[raw] ? raw : 255;
}

/* what the colony screen (another bank) shows of the loaded colony; `who` is the selected colonist */
static uint8_t teaching(uint8_t i);

void colony_facts(uint8_t who) __banked
{
    uint8_t i;

    compute_colony();
    for (i = 0; i < rec[R_POP]; i++)
    {
        cs_yield[i] = worker_yield(i, cs_good + i);
        if (rec[R_FOLK + 2 * i] == JOB_TEACHER)         /* the turns until his next pupil is ready */
            cs_yield[i] = 2 + 2 * teach_level[rec[R_FOLK + 1 + 2 * i]] - rec[R_TEACH + teaching(i)];
    }
    for (i = 0; i < 19; i++)
        cs_net[i] = colony_net(i);
    for (i = 0; i < 16; i++)
        cs_used[i] = used[i] > 255 ? 255 : used[i];
    cs_sons = sons();
    cs_short = short_of(cs_good[who]);
    if (rec[R_ITEM] < NITEMS)
        cs_hammers = item_cost(rec[R_ITEM], &cs_tools);
}

/* ---- construction ---- */
uint16_t item_cost(uint8_t item, uint16_t *tools)
{
    *tools = (uint16_t)item_tools[item] * 10;
    return item_hammers[item];
}

static uint8_t eligible(uint8_t item)                  /* may the colony start on this? */
{
    if (item == UNIT_ITEM)
        return has_building(B_ARMORY);
    if (item == UNIT_ITEM + 1)
        return 1;                                       /* a wagon train */
    if (item > UNIT_ITEM)
        return has_building(B_SHIPYARD);
    if (has_building(item) || build_pop[item] == 255 || rec[R_POP] < build_pop[item])
        return 0;
    if (build_prev[item] != NOTHING && !has_building(build_prev[item]))
        return 0;
    if (item == B_CUSTOM_HOUSE && !father(STUYVESANT))
        return 0;
    if ((item == 5 || item == 23 || item == 26 || item == 29 || item == 34 || item == 41) && !father(SMITH))        /* the arsenal, the factories, the iron works */
        return 0;
    if (item == B_DOCKS || item == B_DRYDOCK)
        return coastal(cx[rec_col], cy[rec_col]);
    return 1;
}

/* ---- people ---- */
static uint8_t teaching(uint8_t i)                      /* which of the teachers he is */
{
    uint8_t j, n = 0;

    for (j = 0; j < i; j++)
        if (rec[R_FOLK + 2 * j] == JOB_TEACHER)
            n++;
    return n;
}

static void leave_field(uint8_t i)
{
    uint8_t d;

    if (rec[R_FOLK + 2 * i] == JOB_TEACHER) {           /* his turns are lost, and those of the teachers after him move up */
        for (d = teaching(i); d < 3; d++)
            rec[R_TEACH + d] = d == 2 ? 0 : rec[R_TEACH + 1 + d];
        rec[R_FOLK + 2 * i] = JOB_IDLE;
    }

    for (d = 0; d < 8; d++)
        if (rec[R_FIELD + d] == i)
            rec[R_FIELD + d] = NOBODY;
}

static uint8_t count(uint8_t job)
{
    uint8_t i, n = 0;

    for (i = 0; i < rec[R_POP]; i++)
        n += rec[R_FOLK + 2 * i] == job;
    return n;
}

static uint8_t near(uint8_t a, uint8_t b, uint8_t by)  /* are a and b at most `by` apart? */
{
    return a > b ? a - b <= by : b - a <= by;
}

/* may the colony send somebody to the square in direction d: on the map, not a town or a village, not worked by another colony? */
static uint8_t square_free(uint8_t d)
{
    uint8_t x = cx[rec_col] + dirx[d], y = cy[rec_col] + diry[d], i, e;
    uint8_t field[8];

    if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2 || colony_at(x, y) != 255)
        return 0;
    for (i = 0; i < nv; i++)
        if (wx[i] == x && wy[i] == y)
            return 0;
    for (i = 0; i < nc; i++) {
        if (i == rec_col || !near(cx[i], x, 1) || !near(cy[i], y, 1))
            continue;
        plat_peek(REC_PAGE, (uint16_t)i * REC_SIZE + R_FIELD, field, 8);
        for (e = 0; e < 8; e++)
            if (field[e] != NOBODY && (uint8_t)(cx[i] + dirx[e]) == x && (uint8_t)(cy[i] + diry[e]) == y)
                return 0;
    }
    return 1;
}

/* colonist i takes the free square with the most food, else a seat in the town hall, else idles */
static void place(uint8_t i)
{
    uint8_t d, n, job, best = 0, where = 255, todo = JOB_IDLE, spec = rec[R_FOLK + 1 + 2 * i];

    find_morale();
    leave_field(i);
    for (d = 0; d < 8; d++) {
        if (rec[R_FIELD + d] != NOBODY || !square_free(d) || (cnation[rec_col] == PLAYER && claimed(cx[rec_col] + dirx[d], cy[rec_col] + diry[d])))
            continue;
        for (job = 0; job <= JOB_FISHERMAN; job += JOB_FISHERMAN) {
            n = field_yield(d, job, spec);
            if (n > best) {
                best = n;
                where = d;
                todo = job;
            }
        }
    }
    rec[R_FOLK + 2 * i] = JOB_IDLE;
    if (where != 255)
        rec[R_FIELD + where] = i;
    else if (count(JOB_STATESMAN) < MAX_IN_BUILDING)
        todo = JOB_STATESMAN;
    rec[R_FOLK + 2 * i] = todo;
}

static void add_colonist(uint8_t spec)
{
    uint8_t i = rec[R_POP]++;

    rec[R_FOLK + 2 * i] = JOB_IDLE;
    rec[R_FOLK + 1 + 2 * i] = spec;
    put16(R_BELLS_CAP, get16(R_BELLS_CAP) + 100);
    place(i);
}

void remove_colonist(uint8_t i) __banked
{
    uint8_t j, d, at, last = rec[R_POP] - 1;
    uint16_t cap = get16(R_BELLS_CAP);

    leave_field(i);
    for (j = i; j < last; j++) {
        at = R_FOLK + 2 * j;
        rec[at] = rec[at + 2];
        rec[at + 1] = rec[at + 3];
    }
    rec[R_FOLK + 2 * last] = rec[R_FOLK + 1 + 2 * last] = 0;
    for (d = R_FIELD; d < R_FIELD + 8; d++)
        if (rec[d] != NOBODY) {
            if (rec[d] == i)
                rec[d] = NOBODY;
            else if (rec[d] > i)
                rec[d]--;
        }
    rec[R_POP] = last;
    put16(R_BELLS_CAP, cap > 100 ? cap - 100 : 0);
}

/* (x, y) can no longer be worked: whoever did, for any colony, finds something else to do */
static void clear_square(uint8_t x, uint8_t y)
{
    uint8_t k, d, i;

    for (k = 0; k < nc; k++) {
        if (!near(cx[k], x, 1) || !near(cy[k], y, 1) || (cx[k] == x && cy[k] == y))
            continue;
        load_colony(k);
        for (d = 0; d < 8; d++) {
            i = rec[R_FIELD + d];
            if (i != NOBODY && (uint8_t)(cx[k] + dirx[d]) == x && (uint8_t)(cy[k] + diry[d]) == y) {
                place(i);
                save_colony();
                break;
            }
        }
    }
}

void new_colony(uint8_t k, uint8_t spec) __banked
{
    uint8_t i;

    rec_col = k;
    for (i = 0; i < REC_SIZE; i++)
        rec[i] = 0;
    for (i = 0; i < 6; i++)
        rec[R_BLD + i] = start_bld[i];
    rec[R_ITEM] = coastal(cx[k], cy[k]) ? B_DOCKS : B_WAREHOUSE;
    for (i = 0; i < 8; i++)
        rec[R_FIELD + i] = NOBODY;
    put16(R_BELLS_CAP, 100);
    put16(R_CUSTOM, CUSTOM_GOODS);
    save_colony();                                      /* (before clear_square: square_free looks at every colony's record) */
    clear_square(cx[k], cy[k]);
    load_colony(k);
    add_colonist(spec);
    save_colony();
}

void hand_in(uint8_t type) __banked                              /* what a unit of this type carries goes to the loaded colony's store */
{
    const uint8_t *p = kit + 3 * type;

    put16(R_GOODS + 2 * G_MUSKETS, stock(G_MUSKETS) + p[0]);
    put16(R_GOODS + 2 * G_HORSES, stock(G_HORSES) + p[1]);
    put16(R_GOODS + 2 * G_TOOLS, stock(G_TOOLS) + p[2]);
}

void join_colony(uint8_t k, uint8_t type, uint8_t spec) __banked
{
    load_colony(k);
    hand_in(type);
    add_colonist(spec);
    if (rec[R_POP] >= 3 && father(LA_SALLE))
        rec[R_BLD] |= 1;                                /* the stockade */
    save_colony();
}

/* ---- the player's orders on the colony screen ---- */
void order_field(uint8_t i, uint8_t d, uint8_t sure) __banked                 /* to the square in direction d; if he is there already, on to the next crop that grows there */
{
    uint8_t job = rec[R_FOLK + 2 * i], spec = rec[R_FOLK + 1 + 2 * i], j, n, best = 0, at = 0;

    find_morale();
    if (rec[R_FIELD + d] == i) {
        for (n = 1; n < 9; n++) {
            job = job == JOB_FISHERMAN ? 0 : job + 1;
            if (field_yield(d, job, spec)) {
                rec[R_FOLK + 2 * i] = job;
                return;
            }
        }
        return;
    }
    if (rec[R_FIELD + d] != NOBODY || !square_free(d))
        return;
    for (j = 0; j <= JOB_FISHERMAN; j++) {
        n = field_yield(d, j, spec);
        if (n > best) {
            best = n;
            at = j;
        }
    }
    if (!best)
        return;
    if (!sure && object(CLAIM_FIELD, cx[rec_col] + dirx[d], cy[rec_col] + diry[d], d))
        return;                                         /* (the natives' land: he goes there when they have been answered) */
    if (job > JOB_FISHERMAN || !field_yield(d, job, spec))
        job = at;                                       /* (he keeps his trade if there is work for it) */
    leave_field(i);
    rec[R_FIELD + d] = i;
    rec[R_FOLK + 2 * i] = job;
}

void clear_trade(uint8_t i) __banked                             /* he is a free colonist again */
{
    uint8_t *spec = rec + R_FOLK + 1 + 2 * i;

    if (*spec < SERVANT && *spec != JOB_IDLE) {
        if (rec[R_FOLK + 2 * i] == JOB_TEACHER)
            leave_field(i);
        *spec = NO_SPECIALTY;
    }
}

static uint8_t may_work(uint8_t i, uint8_t job)         /* is there room for him at this indoor job?  For a teacher the school decides who, and how many */
{
    uint8_t n;

    if (job != JOB_TEACHER)
        return has_building(job_building[job - 9]) && count(job) < MAX_IN_BUILDING;
    n = level(B_SCHOOL);
    return teach_level[rec[R_FOLK + 1 + 2 * i]] <= n && count(JOB_TEACHER) < n;
}

uint8_t can_do(uint8_t job) __banked { return may_work(csel, job); }

uint8_t job_yield(uint8_t i, uint8_t job, uint8_t what) __banked        /* for the menu of jobs (menu.h) */
{
    static uint8_t d, n, best, at, spec;

    spec = i == NOBODY ? uspec[outsider] : rec[R_FOLK + 1 + 2 * i];
    if (what == JOB_OPEN)
        return i == NOBODY && job == JOB_TEACHER ? 0 : may_work(i, job);
    find_morale();
    if (job > JOB_FISHERMAN)
        return indoor_yield(job, spec);
    best = at = 0;
    for (d = 0; d < 8; d++) {
        n = rec[R_FIELD + d];
        if (n == i && i != NOBODY) {
            if (what == JOB_HERE)
                return field_yield(d, job, spec);
        } else if (n != NOBODY || !square_free(d))
            continue;
        n = field_yield(d, job, spec);
        if (n > best) {
            best = n;
            at = d;
        }
    }
    return what == JOB_HERE ? NOBODY : what == JOB_BEST ? best : at;
}

void order_indoors(uint8_t i) __banked                          /* to the next indoor job that has its building and a place */
{
    uint8_t was = rec[R_FOLK + 2 * i], job = was < JOB_FISHERMAN ? JOB_FISHERMAN : was, n;

    for (n = 9; n <= JOB_TEACHER; n++) {
        job = job < JOB_TEACHER ? job + 1 : 9;
        if (job != was && may_work(i, job)) {
            leave_field(i);
            if (job == JOB_TEACHER) {                   /* (he begins; the teachers after him move down) */
                n = teaching(i);
                for (was = 2; was > n; was--)
                    rec[R_TEACH + was] = rec[R_TEACH - 1 + was];
                rec[R_TEACH + n] = 0;
            }
            rec[R_FOLK + 2 * i] = job;
            return;
        }
    }
}

void order_build(void) __banked
{
    uint8_t item = rec[R_ITEM], n;

    if (item >= NITEMS)
        item = NITEMS - 1;
    for (n = 0; n < NITEMS; n++) {
        if (++item == NITEMS)
            item = 0;
        if (eligible(item)) {
            rec[R_ITEM] = item;
            return;
        }
    }
}

uint8_t next_item(uint8_t i) __banked
{
    order_build();
    return rec[R_ITEM];
}

/* ---- a turn ---- */
static void event(uint8_t kind, uint8_t arg)
{
    if (cnation[rec_col] != PLAYER)
        return;
    ev_count++;
    if (kind > ev_kind) {
        ev_kind = kind;
        ev_col = rec_col;
        ev_arg = arg;
    }
    tell_later(kind, rec_col, arg, 0);
}

static void shortages(uint8_t had_food)                /* TABLE (hunk 93 +$13BA to +$1728): what is told of them */
{
    static uint8_t g;
    static int16_t n;

    if (shrt[G_FOOD]) {
        if (had_food || rec[R_POP] == 1)                /* (else somebody starves) */
            tell_later(EV_NO_FOOD, rec_col, 0, 0);
    } else {
        n = -colony_net(G_FOOD);
        if (n > 0 && stock(G_FOOD) < (uint16_t)n * 4)
            tell_later(EV_LOW_FOOD, rec_col, 0, stock(G_FOOD));      /* (32 people eat 64, so it is less than 256) */
    }
    for (g = 1; g < 16; g++)
        if (g != G_HORSES && shrt[g] && shrt[g] >= used[g])     /* none at all (of horses: foals without food) */
            tell_later(EV_OUT_OF, rec_col, g, 0);
}

static void construct(void)
{
    uint8_t item = rec[R_ITEM];
    uint16_t hammers, tools;
    int16_t made = colony_net(G_HAMMERS);

    if (made > 0)
        put16(R_HAMMERS, get16(R_HAMMERS) + made);
    if (item >= NITEMS)
        return;
    hammers = item_cost(item, &tools);
    if (get16(R_HAMMERS) < hammers)
        return;
    if (item < UNIT_ITEM && has_building(item)) {
        rec[R_ITEM] = NOTHING;
        return;
    }
    if (stock(G_TOOLS) < tools) {
        if (cnation[rec_col] != PLAYER)                 /* the computer's towns are given them */
            put16(R_GOODS + 2 * G_TOOLS, tools);
        else {
            event(EV_TOOLS, item);
            return;
        }
    }
    if (enough_wagons())
        return;
    if (item >= UNIT_ITEM && !new_unit(item - UNIT_ITEM + 11, cx[rec_col], cy[rec_col], NO_SPECIALTY))
        return;
    put16(R_GOODS + 2 * G_TOOLS, stock(G_TOOLS) - tools);
    put16(R_HAMMERS, 0);
    if (item < UNIT_ITEM) {
        rec[item >> 3] |= 1 << (item & 7);
        if (item == B_WAREHOUSE || item == B_EXPANSION)
            rec[R_WAREHOUSES]++;
        rec[R_ITEM] = NOTHING;
    }
    event(EV_BUILT, item);
}

static uint8_t settle(void)                            /* somebody comes to live in a rival's town */
{
    if (rec[R_POP] >= TOWN_LIMIT)
        return 0;
    add_colonist(NO_SPECIALTY);
    return 1;
}

static uint8_t is_free(uint8_t spec) { return spec == NO_SPECIALTY || spec == JOB_IDLE; }

static uint8_t expert(uint8_t job)                      /* is there anywhere, among any of the four powers' people? */
{
    uint8_t k, i, n;
    uint8_t folk[16];

    for (i = 0; i < nu; i++)
        if (unation[i] < 4 && utype[i] <= 5 && uspec[i] == job)
            return 1;
    for (k = 0; k < nc; k++)
        for (i = 0; i < (k == rec_col ? rec[R_POP] : cpop[k]); i += 8) {
            if (k == rec_col)
                memcpy(folk, rec + R_FOLK + 2 * i, 16);
            else
                plat_peek(REC_PAGE, (uint16_t)k * REC_SIZE + R_FOLK + 2 * i, folk, 16);
            for (n = 0; n < 8 && i + n < (k == rec_col ? rec[R_POP] : cpop[k]); n++)
                if (folk[2 * n + 1] == job)
                    return 1;
        }
    return 0;
}

static void learn(void)                                 /* the schools, and what planters and trappers teach themselves */
{
    static uint8_t i, j, n, lv, school, spec, job, *p;

    n = 0;
    school = level(B_SCHOOL);
    for (i = 0; i < rec[R_POP]; i++) {
        if (rec[R_FOLK + 2 * i] != JOB_TEACHER)
            continue;
        spec = rec[R_FOLK + 1 + 2 * i];
        lv = teach_level[spec];
        if (n < school && lv <= school) {
            p = rec + R_TEACH + n;
            if (++*p >= 2 + 2 * lv) {
                *p = 0;
                p = rec + R_FOLK + 1;
                for (j = 0; j < rec[R_POP]; j++, p += 2)
                    if (*p == CRIMINAL || *p == SERVANT || is_free(*p))
                        break;
                if (j == rec[R_POP])
                    event(EV_NO_PUPIL, 0);
                else {
                    if (*p == CRIMINAL)
                        spec = SERVANT;
                    else if (*p == SERVANT)
                        spec = NO_SPECIALTY;
                    *p = spec;
                    event(EV_TAUGHT, spec);
                }
            }
        }
        n++;
    }
    for (i = 0; i < rec[R_POP]; i++) {
        job = rec[R_FOLK + 2 * i];
        spec = rec[R_FOLK + 1 + 2 * i];
        if (job < 1 || job > 4)                         /* (sugar, tobacco, cotton, furs) */
            continue;
        if (is_free(spec)) {
            if (rnd() % 50 != 49)
                continue;
        } else if ((spec != CRIMINAL && spec != SERVANT) || rnd() != 255)
            continue;
        if (expert(job) && (rnd() & 1))
            continue;
        rec[R_FOLK + 1 + 2 * i] = job;
        event(EV_TAUGHT, job);
    }
}

static void dig_out(void)                               /* the deposits that are mined are used up in the end */
{
    static uint8_t d, i, job, res;
    static uint16_t at;

    for (d = 0; d < 8; d++) {
        i = rec[R_FIELD + d];
        if (i == NOBODY)
            continue;
        job = rec[R_FOLK + 2 * i];
        if (job != 6 && job != 7)                       /* (ore, silver) */
            continue;
        at = (uint16_t)(uint8_t)(cy[rec_col] + diry[d]) * MAP_W + (uint8_t)(cx[rec_col] + dirx[d]);
        res = resource_at(at);
        if (res != RES_MINERALS && res != RES_SILVER && res != RES_ORE)
            continue;
        i = rec[R_FOLK + 1 + 2 * i];
        if (rnd() >= field_yield(d, job, i) || rnd() & 1)
            continue;
        i = res == RES_SILVER ? RES_DEPLETED : 0;
        res = resource_map[at >> 1];
        if (at & 1)
            res = (res & 15) | i << 4;
        else
            res = (res & 240) | i;
        resource_map[at >> 1] = res;
        event(EV_DEPLETED, 0);
    }
}

#define FOR_SALE 0x1E9E                 /* the goods that are made to be shipped: sugar, tobacco, cotton, furs, silver, rum, cigars, cloth, coats.  What a town keeps for its own use may well be full */

static void one_turn(void)
{
    static uint8_t had[16];                             /* hundreds */
    uint8_t g, had_food, rival = cnation[rec_col] != PLAYER;
    uint16_t cap, s, was_full = 0;
    int16_t n;

    compute_colony();
    had_food = stock(G_FOOD) != 0;
    cap = warehouse();
    for (g = 0; g < 16; g++) {
        if (stock(g) == cap)
            was_full |= (uint16_t)1 << g;
        had[g] = stock(g) / 100;
        n = stock(g) + colony_net(g);
        if (rival && !g)
            n += DIFFICULTY / 2;
        put16(R_GOODS + 2 * g, n < 0 ? 0 : n);
        if (n >= 100 && !rival && has_building(B_CUSTOM_HOUSE) && (get16(R_CUSTOM) >> g & 1)) {
            earn(g, n - 50);                            /* the custom house sells, down to 50 */
            put16(R_GOODS + 2 * g, 50);
        }
    }
    if (!rival)
        shortages(had_food);
    dig_out();
    sentiment(prod[G_BELLS]);
    if (stock(G_FOOD) >= GROWTH_FOOD && (rival ? settle() : new_unit(0, cx[rec_col], cy[rec_col], NO_SPECIALTY))) {
        put16(R_GOODS, stock(G_FOOD) - GROWTH_FOOD);
        event(EV_COLONIST, 0);
    }
    if (shrt[G_FOOD] > (rival ? 2 : 0) && !had_food && rec[R_POP] > 1) {
        remove_colonist(rnd() % rec[R_POP]);
        event(EV_STARVED, 0);
    }
    if (!rival)
        learn();
    construct();
    cap = warehouse();                                  /* what does not fit is thrown away; food is not limited */
    for (g = 1; g < 16; g++) {
        s = stock(g);
        if (s < cap) {
            if (!rival && FOR_SALE >> g & 1 && s / 100 > had[g])        /* TABLE (hunk 93 +$1BAA), there for every good */
                tell_later(EV_CARGO, rec_col, g, 0);
            continue;
        }
        put16(R_GOODS + 2 * g, cap);
        s -= cap;
        if (!rival && (uint16_t)(FOR_SALE & ~was_full) >> g & 1)            /* (told when it becomes full, not each turn) */
            tell_later(EV_FULL, rec_col, g, s > 255 ? 255 : s);
    }
    if (rival && stock(G_FOOD) > GROWTH_FOOD)
        put16(R_GOODS, GROWTH_FOOD);
}

void colony_turn(void) __banked
{
    uint8_t k;
    uint16_t people = 0;
    uint32_t sum = 0;

    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER) {
            load_colony(k);
            one_turn();
            save_colony();
            crosses += colony_net(G_CROSSES);
            liberty += colony_net(G_BELLS);
            if (liberty >= (int16_t)freedom) {          /* somebody is elected: he joins after this (congress_turn) */
                if (next_father != NO_FATHER) {
                    joined = next_father;
                    next_father = NO_FATHER;
                }
                liberty = freedom == MOST_BELLS ? MOST_BELLS : 0;
            }
            people += rec[R_POP];
            sum += (uint16_t)rec[R_POP] * sons();
        }
    rebels = people ? sum / people : 0;                 /* what the King looks at when he sets the tax */
}

/* ---- the other powers' towns: tools/rivals.py is the reference ---- */
static uint8_t open_land, best_d, best_job;             /* a bit for each square that may be worked; best_square */

static uint8_t choose(uint8_t job)                      /* who is best for it: with that trade, without one, or anybody idle; 255 when all are at work */
{
    static uint8_t i, s, tier, best, who;

    best = 0;
    who = 255;
    for (i = 0; i < rec[R_POP]; i++) {
        if (rec[R_FOLK + 2 * i] != JOB_IDLE)
            continue;
        s = rec[R_FOLK + 1 + 2 * i];
        tier = s == job || (!job && s == JOB_FISHERMAN) ? 3 : s >= JOB_IDLE ? 2 : 1;
        if (tier > best) {
            best = tier;
            who = i;
        }
    }
    return who;
}

/* the free square where colonist i makes most of the field jobs in the bit mask `jobs`; what each ton is worth counts if `priced` */
static uint8_t best_square(uint8_t i, uint16_t jobs, uint8_t priced)
{
    static uint8_t d, j, n, best, spec;

    spec = rec[R_FOLK + 1 + 2 * i];
    best = 0;
    for (d = 0; d < 8; d++) {
        if (!((open_land >> d) & 1) || rec[R_FIELD + d] != NOBODY)
            continue;
        for (j = 0; j <= JOB_FISHERMAN; j++) {
            if (!((jobs >> j) & 1))
                continue;
            n = field_yield(d, j, spec);
            if (priced)
                n *= ton_value[j];
            if (n > best) {
                best = n;
                best_d = d;
                best_job = j;
            }
        }
    }
    return best;
}

static void send(uint8_t i)
{
    rec[R_FIELD + best_d] = i;
    rec[R_FOLK + 2 * i] = best_job;
}

static void plan(void)                                  /* who does what in a rival's town */
{
    static uint8_t i, n, j, best, eat;
    static int16_t made;

    for (i = 0; i < rec[R_POP]; i++)
        rec[R_FOLK + 2 * i] = JOB_IDLE;
    open_land = 0;
    for (i = 0; i < 8; i++) {
        rec[R_FIELD + i] = NOBODY;
        if (square_free(i))
            open_land |= 1 << i;
    }
    compute_colony();
    made = prod[G_FOOD];
    eat = 2 * rec[R_POP];
    while (made < eat + (rec[R_POP] < TOWN_LIMIT ? SPARE_FOOD : 0)) {
        i = choose(0);
        if (i == 255)
            return;
        n = best_square(i, 0x101, 0);
        if (n < 3 && (made >= eat || !n))
            break;
        send(i);
        made += n;
    }
    n = stock(G_LUMBER) > 200 ? 200 : stock(G_LUMBER);
    if (n < LOW_LUMBER) {
        i = choose(G_LUMBER);
        if (i == 255)
            return;
        j = best_square(i, 1 << G_LUMBER, 0);
        if (j) {
            send(i);
            n += j;
        } else if (n < 2) {                             /* no forest: a ship brings some */
            add_stock(G_LUMBER, 100);
            n = 100;
        }
    }
    if (n && rec[R_ITEM] != NOTHING) {
        i = choose(JOB_CARPENTER);
        if (i == 255)
            return;
        rec[R_FOLK + 2 * i] = JOB_CARPENTER;
    }
    for (i = 0; i < rec[R_POP]; i++) {
        if (rec[R_FOLK + 2 * i] != JOB_IDLE)
            continue;
        best = best_square(i, 0xDE, 1);                 /* (not food or lumber) */
        for (j = 9; j <= JOB_STATESMAN; j++) {
            if (j == JOB_CARPENTER || j == JOB_PREACHER || (j != JOB_STATESMAN && stock(input[j]) < RAW_ENOUGH) || !has_building(job_building[j - 9]) || count(j) >= MAX_IN_BUILDING)
                continue;
            n = indoor_yield(j, rec[R_FOLK + 1 + 2 * i]) * (j == JOB_STATESMAN ? BELL_VALUE : ton_value[j]);
            if (n > best) {
                best = n;
                best_job = j;
            }
        }
        if (!best)
            continue;
        if (best_job <= JOB_FISHERMAN)
            send(i);
        else
            rec[R_FOLK + 2 * i] = best_job;
    }
}

uint16_t purse[4];                                      /* their gold (the player's is `gold`) */
static const uint8_t trade_goods[11] = { 1, 2, 3, 4, 6, 7, 9, 10, 11, 12, G_MUSKETS };

static void sell_surplus(uint8_t n)                     /* what town rec_col has too much of, for power n */
{
    static uint8_t i, g;
    static int16_t over;
    static uint16_t made;

    made = 0;
    for (i = 0; i < 11; i++) {
        g = trade_goods[i];
        over = stock(g) - (g == G_MUSKETS ? 100 : 20);
        if (over > 0) {
            add_stock(g, -over);
            if (price[g])
                made += (uint16_t)over * (price[g] - 1);
        }
    }
    pay_in(n, (uint32_t)made * (turn > 200 ? 25 : 75 - (TICK >> 2)) / 100);
}

int16_t pilgrims[4];                                    /* crosses towards each power's next immigrant */

static void improve_land(uint8_t power)                 /* their pioneers: a field that is worked is plowed, or gets a road, for 20 tools or 100 gold */
{
    static uint8_t d, i, n;
    static uint16_t at;
    static uint8_t *map;

    if (stock(G_TOOLS) < 20 && purse[power] < 1000)
        return;
    for (d = 0; d < 8; d++) {
        i = rec[R_FIELD + d];
        if (i == NOBODY)
            continue;
        i = rec[R_FOLK + 2 * i];
        if (i == JOB_FISHERMAN)
            continue;
        at = (uint16_t)(uint8_t)(cy[rec_col] + diry[d]) * MAP_W + (uint8_t)(cx[rec_col] + dirx[d]);
        map = road_bits;
        if (i < 4) {
            n = terrain_row(terrain_map[at]);
            if (n >= 8 && n < 16)
                continue;
            map = plow_bits;
        }
        if (bit(map, at))
            continue;
        map[at >> 3] |= 1 << (at & 7);
        if (stock(G_TOOLS) >= 20)
            add_stock(G_TOOLS, -20);
        else
            purse[power] -= 100;
        return;
    }
}

uint8_t pays(uint16_t cost) __banked                    /* can the power whose town is open pay that? */
{
    static uint8_t n;

    n = cnation[rec_col];
    if (purse[n] < cost)
        return 0;
    purse[n] -= cost;
    return 1;
}

uint8_t enlist(uint8_t type, uint8_t spec, uint8_t out, uint16_t cost) __banked       /* a unit for the open town, another power's, 255 if there can be none: at war some go out to fight */
{
    static uint8_t i;

    if (free_slot() >= MAXU - 20 || !pays(cost))                 /* (they leave some for the others) */
        return 255;
    i = new_unit(type, cx[rec_col], cy[rec_col], spec) - 1;
    unation[i] = cnation[rec_col];
    uflag[i] = out ? 0 : FORT;
    return i;
}

static void subsidy(uint8_t n, uint8_t much)          /* gold for a power with so many towns */
{
    static uint16_t sum;

    if (turn < 20 || purse[n] >= 10000)
        return;
    sum = much;
    if (turn >= 58)                                     /* (the year less 1500, by 50) */
        sum += (turn + 92) / 100;
    if (turn >= 308)                                    /* 1700 */
        sum += sum;
    sum *= DIFFICULTY;
    if (DIFFICULTY == 3)
        sum += sum >> 1;
    else if (DIFFICULTY == 4)
        sum += sum;
    pay_in(n, 4 * sum);
}

void rivals_turn(void) __banked
{
    static uint8_t k, i, n, hired;
    static int16_t people;

    for (n = 1; n < 4; n++)
        pilgrims[n] += 2;
    for (k = 0; k < nc; k++) {
        n = cnation[k];
        if (!n || n > 3)
            continue;
        load_colony(k);
        if (rec[R_ITEM] >= UNIT_ITEM) {                 /* nothing, or a unit for whoever had the town before */
            for (i = 0; i < NBUILD && !eligible(build_order[i]); i++)
                ;
            rec[R_ITEM] = i < NBUILD ? build_order[i] : NOTHING;
        }
        if (((TICK + k) & 7) == 0) {
            plan();
            improve_land(n);
        }
        one_turn();
        pilgrims[n] += colony_net(G_CROSSES);
        if (((TICK + k) & 15) == 8)
            sell_surplus(n);
        if (rec[R_POP] >= 3)
            arm();
        save_colony();
    }
    for (n = 1; n < 4; n++) {
        people = hired = 0;
        for (k = 0; k < nc; k++)
            if (cnation[k] == n) {
                people += cpop[k];
                hired++;
            }
        if (!people) {
            pilgrims[n] = 0;
            continue;
        }
        subsidy(n, hired);
        for (i = 0; i < nu; i++)
            if (unation[i] == n)
                people++;
        hired = (TICK & (purse[n] >= 4096 ? 3 : 7)) == n && purse[n] >= RICH;
        if (!hired) {
            people = 2 * people + 8;
            if (power_of(n) == ENGLAND)
                people = people * 2 / 3;
            if (pilgrims[n] <= people)
                continue;
            pilgrims[n] = 0;
        }
        k = rnd() % nc;
        for (i = 0; i < nc; i++) {
            if (cnation[k] == n && cpop[k] < TOWN_LIMIT) {
                load_colony(k);
                settle();
                save_colony();
                if (hired)
                    purse[n] -= HIRE;
                break;
            }
            if (++k == nc)
                k = 0;
        }
    }
}

/* ---- for the Congress's screen ---- */
uint16_t bells_a_turn(void) __banked
{
    static uint8_t k;
    static uint16_t n;

    n = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER) {
            load_colony(k);
            compute_colony();
            n += colony_net(G_BELLS);
        }
    if (open_col != 255)
        load_colony(open_col);
    return n;
}
