/* Standing orders: go to, sentry and trade routes.  The rules are in tools/orders.py: tools/play_check.py compares this with it.  In code bank J (bank 38), with the map of the way; the first part, which also reaches the
   other banks, is in the main code. */
#include <string.h>
#include "game.h"
#include "texts.h"

uint8_t orders, aim = 255, at_order = 255, end_order;
uint16_t r_out, r_load;

#pragma codeseg BANK_38
#pragma constseg BANK_38
#pragma bssseg BANK_38

#define NONE 255
#define NEW 100
#define EUROPE 100                      /* among the towns */
#define NROUTES 12
#define STOPS 4
#define MOST 6                          /* goods at a stop */
#define LAND 1
#define SEA 2
#define WAGON 12
#define FIRST_SHIP 13

enum { MENU_S = 1, TOWNS_S, ROUTES_S, FIRST_S, EDIT_S, DEST_S, CARGO_S, DUMP_S, SURE_S };       /* the screens */
static uint8_t o_found;
#define GO 0                            /* an order: to (uhx, uhy), */
#define GO_EUROPE 1
#define ON_ROUTE 16                     /* and 4 * route + stop */

uint8_t book[BOOK];                     /* saved as it is: */
#define order book                      /* what each unit with ROUTED has been told */
#define r_kind (book + 160)
#define r_town (book + 172)             /* 4 a route: town + 1, EUROPE, or 0 */
#define r_goods ((uint16_t *)(book + 220))              /* 4 a route: what to unload; and 48 on, what to load */

/* ---- the way ---- */
#define UNKNOWN 255
#define BLOCKED 254
#define HARBOUR 253                     /* a ship may go in, but not through */
#define FAR 252
#define SIZE (MAP_W * MAP_H)
#define QUEUE 1024

static uint8_t dist[SIZE];
static uint16_t todo[QUEUE], lane;
static const int16_t step_to[8] = { -MAP_W, 1 - MAP_W, 1, MAP_W + 1, MAP_W, MAP_W - 1, -1, -MAP_W - 1 };

#define TO_LANE 0xFFFE                  /* flood(): stop at the nearest square of the sea lane */
#define EVERYWHERE 0xFFFF

static uint16_t square(uint8_t x, uint8_t y) { return (uint16_t)y * MAP_W + x; }

static uint8_t flood(uint16_t start, uint8_t ship, uint16_t goal)       /* dist: how many squares it is from there; 1 when it came to the goal */
{
    static uint16_t head, tail, at, to;
    static uint8_t i, d, n;

    memset(dist, UNKNOWN, SIZE);
    memset(dist, BLOCKED, MAP_W);
    memset(dist + SIZE - MAP_W, BLOCKED, MAP_W);
    for (at = MAP_W; at < SIZE; at += MAP_W)
        dist[at] = dist[at - 1] = BLOCKED;
    for (i = 0; i < nc; i++)
        if (cx[i] < MAP_W && (cnation[i] != PLAYER || ship)) {
            n = BLOCKED;
            if (cnation[i] == PLAYER && coastal(cx[i], cy[i]))
                n = HARBOUR;
            dist[square(cx[i], cy[i])] = n;
        }
    for (i = 0; i < nv; i++)
        if (wx[i] < MAP_W)
            dist[square(wx[i], wy[i])] = BLOCKED;
    for (i = 0; i < nu; i++)
        if (unation[i] != PLAYER && unation[i] != DEAD && ux[i] < MAP_W)
            dist[square(ux[i], uy[i])] = BLOCKED;
    if (goal < SIZE)
        dist[goal] = HARBOUR;
    dist[start] = 0;
    todo[0] = start;
    head = 0;
    tail = 1;
    while (head != tail) {
        at = todo[head];
        head = (head + 1) & (QUEUE - 1);
        if (goal == TO_LANE && (terrain_map[at] & 31) == 26) {
            lane = at;
            return 1;
        }
        n = dist[at];
        if (n >= FAR)
            continue;
        n++;
        for (d = 0; d < 8; d++) {
            to = at + step_to[d];
            if (to >= SIZE)
                continue;
            i = dist[to];
            if (i == HARBOUR) {
                dist[to] = n;
                if (to == goal)
                    return 1;
            } else if (i == UNKNOWN) {
                if (ship) {
                    if (!bit(ocean_bits, to))
                        continue;
                } else {
                    i = terrain_map[to] & 31;
                    if (i == 25 || i == 26)
                        continue;
                }
                dist[to] = n;
                todo[tail] = to;
                tail = (tail + 1) & (QUEUE - 1);
            }
        }
    }
    return 0;
}

static uint8_t walk(uint8_t i, uint8_t gx, uint8_t gy)  /* towards (gx, gy) as far as the moves go: 1 when it got there */
{
    static uint8_t left, d, any, x, y, ship;
    static uint16_t at;

    if (ux[i] == gx && uy[i] == gy)
        return 1;
    if (!umoves[i])
        return 0;
    ship = is_ship(utype[i]);
    flood(square(gx, gy), ship, square(ux[i], uy[i]));
    while (umoves[i]) {
        left = dist[square(ux[i], uy[i])];
        if (left >= HARBOUR) {
            uflag[i] &= ~ROUTED;
            return 0;
        }
        for (any = 0; any < 2; any++) {                 /* along a road, or any way */
            for (d = 0; d < 8; d++) {
                x = ux[i] + DX[d];
                y = uy[i] + DY[d];
                if (x >= MAP_W || y >= MAP_H)
                    continue;
                at = square(x, y);
                if ((uint8_t)(dist[at] + 1) != left || (!any && !bit(road_bits, at)))
                    continue;
                if (try_move(i, d))
                    break;
            }
            if (d < 8)
                break;
        }
        if (any == 2) {
            if (left == 1 && order[i] < ON_ROUTE)       /* (the place itself is closed: near enough) */
                uflag[i] &= ~ROUTED;
            return 0;
        }
        look();
        if (ship && fort_fire(i))
            return 0;
        if (treasure_home(i))
            return 0;
        if (!ship) {
            explore(i);
            if (rumor || plea)
                return 0;
        }
        if (ux[i] == gx && uy[i] == gy)
            return 1;
    }
    return 0;
}

/* ---- trade ---- */
static uint8_t is_stop(uint8_t n)                       /* 4 * route + stop */
{
    uint8_t t = r_town[n];

    if (t == EUROPE)
        return !rebellion;
    return t && cnation[t - 1] == PLAYER;
}

static uint8_t next_stop(uint8_t i)
{
    static uint8_t n, s, k;

    n = order[i] - ON_ROUTE;
    for (k = 1; k < STOPS; k++) {
        s = (n & ~3) + ((n + k) & 3);
        if (is_stop(s)) {
            order[i] = ON_ROUTE + s;
            return 1;
        }
    }
    uflag[i] &= ~ROUTED;
    return 0;
}

static void call_at(uint8_t i, uint8_t k)               /* the warehouse: unload r_out, load r_load */
{
    static uint8_t g, n, more;

    load_colony(k);
    while ((n = take_hold(i, ~r_out, &g)) != 0)
        add_stock(g, n);
    do {
        more = 0;
        for (g = 0; g < 16; g++) {
            if (!(r_load >> g & 1))
                continue;
            n = hold_room(i, g);
            if (n > 100)
                n = 100;
            if (n > stock(g))
                n = stock(g);
            if (n) {
                stow(i, g, n);
                add_stock(g, -(int16_t)n);
                more = 1;
            }
        }
    } while (more);
    save_colony();
}

static void obey(uint8_t i)
{
    static uint8_t n, o, s, to, legs;

    if (ux[i] == TO_EUROPE || ux[i] == TO_AMERICA || uboard[i])
        return;
    for (legs = 0; legs < 2 * STOPS; legs++) {
        o = order[i];
        if (o < ON_ROUTE && ux[i] == IN_PORT) {
            uflag[i] &= ~ROUTED;
            return;
        }
        if (o == GO) {
            if (walk(i, uhx[i], uhy[i]))
                uflag[i] &= ~ROUTED;
            return;
        }
        s = o - ON_ROUTE;
        if (o == GO_EUROPE)
            to = EUROPE;
        else {
            if (!is_stop(s)) {
                if (!next_stop(i))
                    return;
                continue;
            }
            to = r_town[s];
        }
        r_out = r_load = 0;
        if (o >= ON_ROUTE) {
            r_out = r_goods[s];
            r_load = r_goods[s + NROUTES * STOPS];
        }
        if (to == EUROPE) {
            if (ux[i] == IN_PORT) {
                if (next_stop(i))
                    port_call(i);
                return;
            }
            if (rebellion) {
                uflag[i] &= ~ROUTED;
                return;
            }
            if (!can_sail(i)) {
                if (!umoves[i])
                    return;
                if (!flood(square(ux[i], uy[i]), 1, TO_LANE)) {
                    uflag[i] &= ~ROUTED;
                    return;
                }
                n = lane / MAP_W;
                if (!walk(i, lane - (uint16_t)n * MAP_W, n))
                    return;
            }
            if (o == GO_EUROPE)
                uflag[i] &= ~ROUTED;
            sail_to_europe(i);
            return;
        }
        if (ux[i] == IN_PORT) {                         /* (its stop is on this side) */
            r_out = r_load = 0;
            port_call(i);
            return;
        }
        to--;
        if (!walk(i, cx[to], cy[to]) || !next_stop(i))
            return;
        call_at(i, to);
    }
}

static uint8_t wake_sentries(void)                      /* somebody else's unit is next to them */
{
    static uint8_t i, j, woke;

    woke = 0;
    for (i = 0; i < nu; i++) {
        if (!(uflag[i] & SENTRY))
            continue;
        for (j = 0; j < nu; j++)
            if (unation[j] != PLAYER && unation[j] != DEAD && (uint8_t)(ux[j] - ux[i] + 1) < 3 && (uint8_t)(uy[j] - uy[i] + 1) < 3) {
                uflag[i] &= ~SENTRY;
                woke = 1;
                break;
            }
    }
    return woke;
}

uint8_t carry_on(void) __banked                                  /* what is still to be done, until there is a question: 1 when something was */
{
    static uint8_t did;

    did = 0;
    if (!at_order && end_order > 1)
        did = wake_sentries();
    for (; at_order < end_order; at_order++) {
        if (at_order >= nu)
            break;
        if (unation[at_order] != PLAYER || !(uflag[at_order] & ROUTED))
            continue;
        did = 1;
        obey(at_order);
        if (rumor | plea)
            sel = at_order;
        if (rumor | plea | fight)
            return 1;
    }
    at_order = NONE;
    return did;
}

/* ---- no more of it ---- */
static uint8_t can_pillage(uint8_t i)
{
    static uint8_t k, n;
    static uint16_t at;

    if (is_ship(utype[i]) || uboard[i] || !umoves[i] || colony_at(ux[i], uy[i]) != NONE || !armed(i))
        return 0;
    for (k = 0; k < nc; k++) {
        n = cnation[k];
        if (n && n < 4 && (uint8_t)(cx[k] - ux[i] + 1) < 3 && (uint8_t)(cy[k] - uy[i] + 1) < 3 && pact_of(PLAYER, n) == PEACE)
            return 0;
    }
    at = square(ux[i], uy[i]);
    return bit(plow_bits, at) || bit(road_bits, at);
}

static void pillage(uint8_t i)                          /* the field, or else the road */
{
    static uint16_t at;
    static uint8_t *map;

    at = square(ux[i], uy[i]);
    map = road_bits;
    if (bit(plow_bits, at))
        map = plow_bits;
    map[at >> 3] &= ~(1 << (at & 7));
    umoves[i] = 0;
}

static uint8_t may_disband(uint8_t i)                   /* not a ship at sea that carries units (in port everybody is ashore) */
{
    static uint8_t j;

    for (j = 0; j < nu; j++)
        if (uboard[j] == i + 1)
            return 0;
    return 1;
}

static void disband(uint8_t i)
{
    static uint8_t g;

    while (take_hold(i, 0, &g))
        ;
    if (crown[3] == i + 1)
        crown[3] = 0;
    remove_unit(i);
}

/* ---- the screens ---- */
uint8_t o_pick, o_edit, o_route, o_stop, o_what, o_n, o_list[MAXC + 2];
#define THE_STOP (o_route * STOPS + o_stop)

static void add(uint8_t what) { o_list[o_n++] = what; }

static uint8_t route_kind(void) { return !o_edit && utype[sel] == WAGON ? LAND : SEA; }      /* of a new one, and of those the chosen unit can follow */

static void list_of(uint8_t screen)
{
    static uint8_t i, n, k, kind;

    i = sel;
    o_pick = o_n = 0;
    orders = screen;
    if (screen == MENU_S) {
        if (utype[i] == PIONEER && can_found(i))        /* (the rest do it with B) */
            add(DO_FOUND);
        if (!uboard[i]) {
            add(DO_TOWN);
            add(DO_PLACE);
            if (is_ship(utype[i]) && !rebellion)
                add(DO_EUROPE);
        }
        add(DO_SENTRY);
        if (is_ship(utype[i]) || utype[i] == WAGON)
            add(DO_ROUTE);
        add(DO_EDIT);
        if (can_pillage(i))
            add(DO_PILLAGE);
        if (is_ship(utype[i]))
            for (n = 0; n < nhold; n++)
                if (hold_ship[n] == i) {
                    add(DO_DUMP);
                    break;
                }
        add(DO_DISBAND);
    } else if (screen == DUMP_S) {
        for (n = 0; n < nhold; n++)
            if (hold_ship[n] == i)
                add(n);
    } else if (screen == SURE_S) {
        if (may_disband(i)) {
            add(0);
            o_pick = 1;                                 /* (No) */
        }
    } else if (screen == TOWNS_S) {
        flood(square(ux[i], uy[i]), is_ship(utype[i]), EVERYWHERE);
        for (n = 0; n < nc; n++) {
            if (cnation[n] != PLAYER)
                continue;
            k = dist[square(cx[n], cy[n])];
            if (k && k < HARBOUR)
                add(n);
        }
        if (is_ship(utype[i]) && !rebellion)
            add(EUROPE);
    } else if (screen == ROUTES_S) {
        k = 0;
        for (n = 0; n < NROUTES; n++)
            if (r_kind[n]) {
                k++;
                if (o_edit || r_kind[n] == route_kind())
                    add(n);
            }
        if (k < NROUTES)
            add(NEW);
    } else if (screen == FIRST_S) {
        for (n = 0; n < STOPS; n++)
            if (is_stop(o_route * STOPS + n))
                add(n);
    } else if (screen == DEST_S) {
        kind = r_kind[o_route];
        for (n = 0; n < nc; n++)
            if (cnation[n] == PLAYER && (kind == LAND || coastal(cx[n], cy[n])))
                add(n);
        if (kind == SEA && !rebellion)
            add(EUROPE);
    }
    add(NONE);
}

void open_orders(void) __banked
{
    o_edit = sel == NONE;
    list_of(sel == NONE ? ROUTES_S : MENU_S);
}

void go_to(void) __banked                                        /* G with a ship or wagon train */
{
    o_edit = 0;
    list_of(TOWNS_S);
}

uint8_t order_now(uint8_t what) __banked
{
    static uint8_t i;

    if (sel == NONE)
        return 0;
    o_edit = 0;
    list_of(MENU_S);
    for (i = 0; i < o_n; i++)
        if (o_list[i] == what) {
            o_pick = i;
            return 1;
        }
    orders = 0;
    return 0;
}

static void give(uint8_t i, uint8_t what)
{
    order[i] = what;
    uflag[i] |= ROUTED;
    at_order = i;
    end_order = i + 1;
    orders = 0;
}

void aim_here(void) __banked
{
    uhx[aim] = curx;
    uhy[aim] = cury;
    give(aim, GO);
    aim = NONE;
}

static void back(void)
{
    if (orders == DEST_S || orders == CARGO_S) {
        o_pick = 1 + 3 * o_stop;
        if (orders == CARGO_S)
            o_pick += 1 + o_what;
        orders = EDIT_S;
    } else if (orders == EDIT_S)
        list_of(ROUTES_S);
    else
        orders = 0;
}

static void clear_route(uint8_t r)
{
    static uint8_t s;

    for (s = r * STOPS; s < r * STOPS + STOPS; s++) {
        r_town[s] = 0;
        r_goods[s] = r_goods[s + NROUTES * STOPS] = 0;
    }
}

static void edit(void)                                  /* a line of the route's screen */
{
    static uint8_t i, n;

    n = o_pick ? o_pick - 1 : 0;
    o_stop = n / 3;
    if (!o_pick) {
        r_kind[o_route] = SEA + LAND - r_kind[o_route];
        clear_route(o_route);
    } else if (n >= 3 * STOPS) {
        if (n == 3 * STOPS) {
            r_kind[o_route] = 0;
            for (i = 0; i < nu; i++)
                if (uflag[i] & ROUTED && order[i] >= ON_ROUTE && (uint8_t)(order[i] - ON_ROUTE) >> 2 == o_route)
                    uflag[i] &= ~ROUTED;
        }
        list_of(ROUTES_S);
    } else if (n % 3 == 0)
        list_of(DEST_S);
    else if (r_town[THE_STOP]) {
        o_what = n % 3 - 1;
        o_pick = 0;
        orders = CARGO_S;
    }
}

static void toggle(void)
{
    static uint16_t *side, now;
    static uint8_t g, n;

    side = r_goods + THE_STOP;
    if (o_what)
        side += NROUTES * STOPS;
    now = *side ^ (uint16_t)1 << o_pick;
    n = 0;
    for (g = 0; g < 16; g++)
        n += now >> g & 1;
    if (n <= MOST)
        *side = now;
}

static void choose(void)
{
    static uint8_t what, i;

    i = sel;
    what = o_list[o_pick];
    if (orders == EDIT_S)
        edit();
    else if (orders == CARGO_S) {
        if (o_pick == 16)
            back();
        else
            toggle();
    } else if (orders == DEST_S) {
        if (what == NONE) {
            r_town[THE_STOP] = 0;
            r_goods[THE_STOP] = r_goods[THE_STOP + NROUTES * STOPS] = 0;
        } else
            r_town[THE_STOP] = what == EUROPE ? EUROPE : what + 1;
        back();
    } else if (what == NONE)
        back();
    else if (orders == DUMP_S) {
        drop_hold(what);
        list_of(DUMP_S);
        if (o_n == 1)
            orders = 0;
    } else if (orders == SURE_S) {
        disband(i);
        orders = 0;
    } else if (orders == TOWNS_S && what == EUROPE)
        give(i, GO_EUROPE);
    else if (orders == TOWNS_S) {
        uhx[i] = cx[what];
        uhy[i] = cy[what];
        give(i, GO);
    } else if (orders == FIRST_S)
        give(i, ON_ROUTE + o_route * STOPS + what);
    else if (orders == ROUTES_S) {
        if (what == NEW) {
            for (what = 0; r_kind[what]; what++)
                ;
            r_kind[what] = route_kind();
            clear_route(what);
        }
        o_route = what;
        list_of(FIRST_S);
        if (o_edit || o_n < 3) {                        /* (with fewer than two stops it is not finished) */
            orders = EDIT_S;
            o_pick = 0;
        }
    } else if (what == DO_TOWN)
        list_of(TOWNS_S);
    else if (what == DO_PLACE) {
        aim = i;
        curx = ux[i];
        cury = uy[i];
        sel = NONE;
        orders = 0;
    } else if (what == DO_FOUND) {
        orders = 0;
        o_found = 1;
    } else if (what == DO_EUROPE)
        give(i, GO_EUROPE);
    else if (what == DO_SENTRY) {
        uflag[i] |= SENTRY;
        orders = 0;
    } else if (what == DO_PILLAGE) {
        pillage(i);
        orders = 0;
    } else if (what == DO_DUMP)
        list_of(DUMP_S);
    else if (what == DO_DISBAND)
        list_of(SURE_S);
    else {
        o_edit = what == DO_EDIT;
        list_of(ROUTES_S);
    }
}

static void one_key(uint16_t keys)
{
    static uint8_t n;

    n = orders == EDIT_S ? 3 + 3 * STOPS : orders == CARGO_S ? 17 : o_n;
    if (keys & DIR_S) {
        if (++o_pick == n)
            o_pick = 0;
    } else if (keys & DIR_N)
        o_pick = o_pick ? o_pick - 1 : n - 1;
    else if (keys & KEY_OPEN)
        back();
    else if (keys & KEY_BUILD)
        choose();
}

uint8_t orders_key(uint16_t keys) __banked
{
    o_found = 0;
    one_key(keys);
    return o_found;
}

static void begin(uint8_t row, uint8_t chosen) { small_line(row, "", chosen ? GOLD : BG_HEAD); }

static void put_town(uint8_t t)                         /* as in r_town */
{
    if (!t || t == EUROPE)
        para_add(t ? "Europe" : "-");
    else
        para_town(t - 1);
}

static void put_route(uint8_t r)                        /* its number and its stops, as far as there is room */
{
    static uint8_t s, any;

    para_num(r + 1);
    para_add(r_kind[r] == SEA ? " Sea: " : " Land: ");
    any = 0;
    for (s = r * STOPS; s < r * STOPS + STOPS; s++)
        if (r_town[s]) {
            if (any)
                para_add(", ");
            any = 1;
            if (para_at > 32) {
                para_add("...");
                return;
            }
            put_town(r_town[s]);
        }
}

static const char *const do_word[10] = { "Go to a town", "Go to a place on the map", "Sail to Europe", "Sentry", "Trade route", "Change the trade routes", "Found a town here", "Pillage", "Throw cargo overboard", "Disband" };
static const char *const heading[10] = { "", "Orders for the ", "Go to which town?", "Select a trade route:", "Which stop first?", "", "Where does it stop?", "", "", "" };

static void draw_edit(void)
{
    static uint8_t s, g, w, row;
    static uint16_t mask;

    para(0);
    para_add("Trade route ");
    para_num(o_route + 1);
    para_end();
    begin(2, !o_pick);
    para_add(r_kind[o_route] == SEA ? "By sea" : "By land");
    small_end();
    row = 4;
    for (s = 0; s < STOPS; s++) {
        begin(row++, o_pick == 1 + 3 * s);
        para_num(s + 1);
        para_add(" ");
        put_town(r_town[o_route * STOPS + s]);
        small_end();
        for (w = 0; w < 2; w++) {
            begin(row++, o_pick == 2 + 3 * s + w);
            para_add(w ? "  load " : "  unload ");
            mask = r_goods[o_route * STOPS + s + (w ? NROUTES * STOPS : 0)];
            for (g = 0; g < 16; g++)
                if (mask >> g & 1) {
                    if (para_at > 44) {
                        para_add("...");
                        break;
                    }
                    para_add(good_name[g]);
                    para_add(" ");
                }
            small_end();
        }
    }
    begin(17, o_pick == 1 + 3 * STOPS);
    para_add("Delete this route");
    small_end();
    begin(19, o_pick == 2 + 3 * STOPS);
    para_add("Done");
    small_end();
}

static void draw_cargo(void)
{
    char name[33];
    static uint8_t g, t;
    static uint16_t mask;

    t = r_town[THE_STOP];
    told_s[0] = t ? "Europe" : "-";
    if (t && t != EUROPE) {
        name[put_colony_name(name, 0, t - 1)] = 0;
        told_s[0] = name;
    }
    tell(0, o_what ? T_CARGOLOAD : T_CARGOUNLOAD);
    mask = r_goods[THE_STOP + (o_what ? NROUTES * STOPS : 0)];
    for (g = 0; g < 16; g++) {
        begin(3 + g, o_pick == g);
        para_add(mask >> g & 1 ? "* " : "  ");
        para_add(good_name[g]);
        small_end();
    }
    begin(20, o_pick == 16);
    para_add("Done");
    small_end();
}

#define ROWS 17
static void draw_list(void)
{
    static uint8_t i, top, what;

    if (orders == SURE_S) {
        told_s[0] = unit_name[utype[sel]];
        tell(0, o_n == 1 ? T_DISBANDSHIP : T_SUREDISBAND);
    } else if (orders == DUMP_S)
        tell(0, T_OVERBOARD);
    else if (orders == ROUTES_S && !o_edit && o_list[0] >= NROUTES) {
        told_s[0] = route_kind() == SEA ? "sea" : "land";
        tell(0, T_TRADENONE2);
    }
    else {
        para(0);
        para_add(heading[orders]);
        if (orders == MENU_S)
            para_add(unit_name[utype[sel]]);
        para_end();
    }
    top = o_pick < ROWS ? 0 : o_pick - ROWS + 1;
    for (i = top; i < o_n && i < top + ROWS; i++) {
        what = o_list[i];
        begin(3 + i - top, i == o_pick);
        if (what == NONE)
            para_add(orders == DEST_S ? "Nowhere" : orders == SURE_S && o_n > 1 ? "No" : o_edit && orders == ROUTES_S ? "Done" : "Never mind");
        else if (orders == MENU_S)
            para_add(do_word[what]);
        else if (orders == SURE_S)
            para_add("Yes");
        else if (orders == DUMP_S) {
            para_num(hold_tons[what]);
            para_add(" ");
            para_add(good_name[hold_good[what]]);
        }
        else if (orders == ROUTES_S) {
            if (what == NEW)
                para_add("A new route");
            else
                put_route(what);
        } else if (orders == FIRST_S)
            put_town(r_town[o_route * STOPS + what]);
        else if (what == EUROPE && orders == TOWNS_S)
            para_add(home_port);
        else
            put_town(what == EUROPE ? EUROPE : what + 1);
        small_end();
    }
}

uint8_t order_row(uint8_t row) __banked
{
    static uint8_t top;

    if (orders == EDIT_S || orders == CARGO_S)
        return 0;
    top = o_pick < ROWS ? 0 : o_pick - ROWS + 1;
    row = row - gold_top + o_pick;                      /* (a line each) */
    if (row < top || row >= top + ROWS || row >= o_n)
        return 2;
    o_pick = row;
    return 1;
}

void draw_orders(void) __banked
{
    if (orders == EDIT_S || orders == CARGO_S)
        planks();
    else
        box();
    if (orders == EDIT_S)
        draw_edit();
    else if (orders == CARGO_S)
        draw_cargo();
    else
        draw_list();
    para_text(23, choose_hint);
}

/* ---- for disk.c: this bank's variables ---- */
void no_orders(void) __banked { memset(book, 0, BOOK); }

void j_copy(uint8_t *to, const uint8_t *from, uint8_t n) __banked
{
    while (n--)
        *to++ = *from++;
}

/* ---- what can be done with the one who was chosen: a menu, as the Amiga's ---- */
uint8_t dock_lines(void) __banked
{
    static uint8_t i, n;

    n = 0;
    for (i = 0; i < DOCK_NOTHING; i++)
        if (dock_can(outsider, i))
            rec[n++] = i;
    rec[n++] = DOCK_NOTHING;
    return n;
}
