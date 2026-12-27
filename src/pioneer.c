/* Pioneers: clearing forest, plowing and building roads.  The rules and where they come from are in tools/pioneers.py: tools/play_check.py compares this with it.
   In code bank E (bank 33), as combat.c is: call it through IN_CODE_E.  The map itself is in bank 5; what a square turns into and whose land it is are in REGION_PAGE. */
#pragma codeseg BANK_33
#pragma constseg BANK_33
#pragma bssseg BANK_33
#include "game.h"
#include "pioneer_tab.h"

#define NONE 255
#define MISSIONARY 3
#define EXPERT 20
#define JESUIT 24
#define B_LUMBER_MILL 36
#define JOBS 5                          /* with 100 tools */

static uint8_t w_x, w_y, w_town;
static uint16_t w_at;

static void set_bit(uint8_t *map, uint16_t at) { map[at >> 3] |= 1 << (at & 7); }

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

static void trespass(uint8_t base)                      /* is it the land of a village? */
{
    static uint8_t v, d, best, whose, here;

    best = 3;
    whose = NONE;
    here = land_byte(w_at) & 15;
    for (v = 0; v < nv; v++)
        if (wx[v] != NONE && (d = dist(wx[v], wy[v])) <= best && (land_byte((uint16_t)wy[v] * MAP_W + wx[v]) & 15) == here) {
            best = d;
            whose = v;
        }
    if (whose == NONE || best > v_reach[whose] || (land_byte(BOUGHT_AT + (w_at >> 3)) >> (w_at & 7)) & 1)
        return;
    anger_tribe(v_people[whose], best <= 1 ? base * 3 : best == 2 ? base * 2 : base);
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

uint8_t order_work(uint8_t i, uint8_t job)              /* 1 when he has begun */
{
    if (!(land_jobs(i) & job))
        return 0;
    uflag[i] = job;
    uwork[i] &= 0xF0;
    toil(i);
    return 1;
}

void pioneers_turn(void)
{
    static uint8_t i, done;

    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && uflag[i] & (PLOWING | ROADWORK)) {
            done = toil(i);
            if (done == NONE)
                continue;
            ev_count++;
            if (ev_kind == EV_NONE) {                   /* (the least important of the news) */
                ev_kind = EV_LAND;
                ev_col = w_town;
                ev_arg = done;
            }
        }
}
