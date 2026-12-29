/* Colonisation prototype: a scrollable view of the New World: terrain with its forests, hills, mountains and rivers, and what stands on it
   (colonies, native villages, units).  Platform independent: see plat.h.  The pictures are the atlas of tools/terrain.py, whose numbers
   atlas.h (made by tools/mkdata.py) gives. */
#include "game.h"
#include "texts.h"
#include "combat.h"
#pragma constseg BANK_5
#include "atlas.h"
#include "rules.h"
#include "art.h"

const uint8_t *art_size(uint8_t id) { return art_tab + 5 * id + 3; }             /* a picture's width and height */


uint8_t nu, nc, nv;
uint8_t nc0;                      /* how many colonies the scenario started with (the later ones are named by number) */
uint8_t ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU], uspec[MAXU];
uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC];            /* the colonies; the rest of what they are is in their records (game.h) */
uint8_t wx[MAXV], wy[MAXV];              /* the native villages */
uint8_t wpic[MAXV], wflag[MAXV];

/* ---- the game: state ---- */
#define MAX_COLONISTS 32
uint8_t turn = 1;
uint8_t sel = 255;                /* the selected unit, or 255 */
uint8_t curx = 28, cury = 13;     /* the map cursor, used when no unit is selected (starts at the middle of the first view) */
uint8_t open_col = 255;           /* the colony whose screen is open, or 255 */
uint8_t csel;                            /* the colonist selected there */
uint8_t news;                     /* show what the last turn brought (ev_kind ...) until the next key */
uint8_t umoves[MAXU];             /* movement points left, in thirds of a point */
uint8_t uboard[MAXU];             /* 0, or 1 + the ship a land unit is aboard */
uint8_t uhx[MAXU], uhy[MAXU];      /* where a unit started: the computer's land units wander near it */
uint16_t rng = 0xACE1;                   /* 16 bit xorshift (7, 9, 8): the same generator in tools/game_ref.py, so a game can be replayed */

uint8_t is_ship(uint8_t t) { return t >= 13 && t <= 18; }

uint8_t rnd(void)
{
    rng ^= rng << 7;
    rng ^= rng >> 9;
    rng ^= rng << 8;
    return rng >> 8;
}
uint8_t bit(const uint8_t *map, uint16_t at) { return (map[at >> 3] >> (at & 7)) & 1; }

const int8_t DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };      /* N NE E SE S SW W NW */
const int8_t DY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

uint8_t is_water_sq(uint8_t v) { v &= 31; return v == 25 || v == 26; }

/* whole points to enter a square with terrain byte v: the game's table (rules.h) */
static uint8_t terr_cost(uint8_t v)
{
    uint8_t k = v & 31, f = v >> 5;

    if (k >= 24)
        return k == 24 ? COST_ARCTIC : 1;
    if (f == 5)
        return COST_MOUNTAINS;
    if (f == 1 || f == 3)
        return COST_HILLS;
    return (k & 8) ? forest_cost[k & 7] : open_cost[k & 7];
}

static uint8_t has_river(uint8_t v) { v >>= 5; return v == 2 || v == 3 || v == 6; }

uint8_t colony_at(uint8_t x, uint8_t y)
{
    uint8_t i;

    for (i = 0; (i = plat_find(cx, x, i, nc)) != 255; i++)
        if (cy[i] == y)
            return i;
    return 255;
}

/* is the square closed to a unit of this nation: a colony of another power, a native village (to anyone but the natives), a unit of another nation? */
uint8_t blocked_for(uint8_t nation, uint8_t x, uint8_t y)       /* (asked hundreds of times a turn: hence plat_find) */
{
    uint8_t i;

    for (i = 0; (i = plat_find(cx, x, i, nc)) != 255; i++)
        if (cy[i] == y && cnation[i] != nation)
            return 1;
    if (nation != NATIVE)
        for (i = 0; (i = plat_find(wx, x, i, nv)) != 255; i++)
            if (wy[i] == y)
                return 1;
    for (i = 0; (i = plat_find(ux, x, i, nu)) != 255; i++)
        if (uy[i] == y && unation[i] != nation && unation[i] != DEAD)
            return 1;
    return 0;
}

static uint8_t own_ship_at(uint8_t x, uint8_t y)               /* one of the player's ships with a hold free (only the player's land units board) */
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y && unation[i] == PLAYER && is_ship(utype[i]) && free_holds(i))
            return i;
    return 255;
}

uint8_t coastal(uint8_t x, uint8_t y)
{
    uint8_t d, nx, ny;

    for (d = 0; d < 8; d++) {
        nx = x + DX[d];
        ny = y + DY[d];
        if (nx < MAP_W && ny < MAP_H && bit(ocean_bits, (uint16_t)ny * MAP_W + nx))
            return 1;
    }
    return 0;
}

/* Move unit i one square in direction d (0-7).  The rules of tools/movement.py: a step may be diagonal; ships sail only on the navigable ocean (or into a coastal
   colony); land units walk on land, or step onto a square of water where one of the player's ships is (boarding it); another power's or the natives' squares are
   closed; a step costs a ship one point, a land unit the terrain's cost (a third of a point along a road or river, or into a colony); a unit with any points left may
   make the step, and uses up what it has.  Returns 1 if the unit moved. */
uint8_t try_move(uint8_t i, uint8_t d)
{
    uint8_t x = ux[i] + DX[d], y = uy[i] + DY[d];
    uint8_t t = utype[i], ship = is_ship(t), v, cost, j, aboard = 255;
    uint16_t at, from;

    if (umoves[i] == 0 || x >= MAP_W || y >= MAP_H)
        return 0;
    at = (uint16_t)y * MAP_W + x;
    from = (uint16_t)uy[i] * MAP_W + ux[i];
    v = terrain_map[at];
    if (ship) {
        if (!bit(ocean_bits, at) && !(colony_at(x, y) != 255 && coastal(x, y)))
            return 0;
    } else {
        if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2)
            return 0;
        if (is_water_sq(v)) {
            aboard = unation[i] == PLAYER ? own_ship_at(x, y) : 255;
            if (aboard == 255)
                return 0;
        }
    }
    if (blocked_for(unation[i], x, y))
        return 0;
    if (ship)
        cost = 3;
    else if (colony_at(x, y) != 255)
        cost = 1;
    else if ((bit(road_bits, at) && (bit(road_bits, from) || colony_at(ux[i], uy[i]) != 255)) || (has_river(terrain_map[from]) && has_river(v)))
        cost = 1;
    else
        cost = terr_cost(v) * 3;
    if (ship && unation[i] == PLAYER && colony_at(ux[i], uy[i]) != 255)
        for (j = 0; j < nu; j++)                    /* the sentries of the town come aboard */
            if (uflag[j] & SENTRY && ux[j] == ux[i] && uy[j] == uy[i] && utype[j] < 12 && free_holds(i))
                uboard[j] = i + 1;
    umoves[i] = umoves[i] > cost ? umoves[i] - cost : 0;
    ux[i] = x;
    uy[i] = y;
    if (ship) {
        aboard = colony_at(x, y);
        for (j = 0; j < nu; j++)                    /* whoever is aboard sails with the ship */
            if (uboard[j] == i + 1) {
                ux[j] = x;
                uy[j] = y;
                if (aboard != 255) {
                    uboard[j] = 0;              /* in port everybody goes ashore */
                    uflag[j] &= ~SENTRY;
                }
            }
    } else
        uboard[i] = aboard == 255 ? 0 : aboard + 1;
    return 1;
}

uint8_t vx = 20, vy = 8;                 /* the map square at the view's top left */

/* a colonist, soldier, pioneer, missionary, dragoon or scout, but no convert, founds a colony where he stands: not aboard a ship, not at sea, on mountains or arctic, nor on a colony or village */
uint8_t can_found(uint8_t i)
{
    uint8_t v;

    if (utype[i] > 5 || uspec[i] == 27 || unation[i] != PLAYER || uboard[i] || nc >= MAXC || rebellion)
        return 0;
    v = terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]];
    if (is_water_sq(v) || (v >> 5) == 5 || (v & 31) == 24 || colony_at(ux[i], uy[i]) != 255)
        return 0;
    for (v = 0; v < nv; v++)
        if (wx[v] == ux[i] && wy[v] == uy[i])
            return 0;
    return 1;
}

/* a colonist, soldier, pioneer, missionary, dragoon or scout (unit types 0-5) in one of the player's colonies can join it */
uint8_t can_join(uint8_t i)
{
    uint8_t k;

    if (utype[i] > 5 || unation[i] != PLAYER || uboard[i])
        return 0;
    k = colony_at(ux[i], uy[i]);
    return k != 255 && cnation[k] == PLAYER && cpop[k] < MAX_COLONISTS;
}

/* a ship on a sea lane square can leave for Europe */
uint8_t can_sail(uint8_t i)
{
    return is_ship(utype[i]) && !rebellion && (terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]] & 31) == 26;
}

void remove_unit(uint8_t i)
{
    ux[i] = uy[i] = 255;
    unation[i] = DEAD;
    umoves[i] = 0;
    uboard[i] = 0;
    uflag[i] = uwork[i] = 0;
}

uint8_t raze_city(uint16_t at)
{
    uint8_t *p = resource_map + (at >> 1);

    if ((at & 1 ? *p >> 4 : *p & 15) != LOST_CITY)     /* (not a comparison in each arm: sccz80 gets that wrong) */
        return 0;
    *p &= at & 1 ? 0x0F : 0xF0;
    return 1;
}

/* the movement points a turn gives unit i: none in Europe or on the ocean */
uint8_t full_moves(uint8_t i)
{
    return unation[i] == DEAD || ux[i] >= OFF_MAP ? 0 : (unit_moves[utype[i]] + (unation[i] == PLAYER && is_ship(utype[i]) && has_father(MAGELLAN))) * 3;
}

uint8_t free_slot(void)                         /* where a new unit goes: the first slot of the dead (a brave's is kept for his village's next: raise_braves), or a new one */
{
    uint8_t i;

    for (i = 0; i < nu && !(unation[i] == DEAD && utype[i] < 19); i++)
        ;
    return i;
}

uint8_t new_unit(uint8_t type, uint8_t x, uint8_t y, uint8_t spec)              /* 0 when there is no room, else its number + 1 */
{
    uint8_t i = free_slot();

    if (i >= MAXU)
        return 0;
    ux[i] = uhx[i] = x;
    uy[i] = uhy[i] = y;
    utype[i] = type;
    unation[i] = PLAYER;
    uspec[i] = spec;
    umoves[i] = full_moves(i);
    uboard[i] = uflag[i] = uwork[i] = 0;
    if (i == nu)
        nu++;
    return i + 1;
}

uint8_t brave_fights(uint8_t i)
{
    i = unation[i] == NATIVE ? brave_turn(i) : rival_turn(i);
    return i;
}

uint8_t claim, c_say, c_dir;                                    /* (here, as the main code reads them: a variable of a bank is only there with its bank) */
uint16_t c_price;
uint8_t o_met, o_capital;
int16_t o_anger;

void minor_news(uint8_t kind, uint8_t k, uint8_t arg)    /* shown only if there is no other */
{
    ev_count++;
    if (ev_kind == EV_NONE) {
        ev_kind = kind;
        ev_col = k;
        ev_arg = arg;
    }
}

static void end_turn(void)
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        umoves[i] = full_moves(i);
    ev_kind = EV_NONE;
    ev_count = 0;
    europe_turn();
    freedom_level();
    colony_turn();
    taxes();
    i = joined;
    congress_turn();
    natives_father(i);                   /* (255: nobody joined) */
    raise_braves();
    natives_turn();
    if (!rebellion) {                               /* (the other powers stay out of the war of independence) */
        rivals_turn();
        voyages_turn();
        rival_missions();
        if (p_delta)
            temper();
        smite();
        if (p_lost != 255)
            lose_village(p_lost, 0);
    }
    rally();
    revolution_turn();
    ai_turn();
    natives_ask();
    tide();
    powers_turn(); king_turn();                       /* (after the raids: what they ask for is still there, and war is declared before it comes) */
    pioneers_turn();
    turn++;
    news = ev_kind != EV_NONE;
    sel = 255;
    select_next();
    at_order = 0;
    end_order = 255;
}

/* ---- the status line: the bottom two rows of characters ---- */

uint8_t put_str(char *line, uint8_t pos, const char *s)
{
    while (*s && pos < 32)
        line[pos++] = *s++;
    return pos;
}

uint8_t put_num(char *line, uint8_t pos, uint16_t n)
{
    char tmp[5];
    uint8_t k = 0;

    do {
        tmp[k++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (k && pos < 32)
        line[pos++] = tmp[--k];
    return pos;
}

void blank(char *line, uint8_t len)
{
    uint8_t c;

    for (c = 0; c < len; c++)
        line[c] = ' ';
}

static void mark_gold(uint8_t row, uint8_t paper)       /* where the line chosen is, for the mouse */
{
    if (paper == GOLD) {
        if (gold_top > row)
            gold_top = row;
        gold_end = row;
    }
}

void show_on(uint8_t col, uint8_t row, const char *text, uint8_t len, uint8_t ink, uint8_t paper)
{
    uint8_t c;

    mark_gold(row, paper);
    for (c = 0; c < len; c++)
        plat_small(col + c, row, text[c], ink, paper);
}

/* ---- a paragraph in the small letters: para(row), then its pieces, then para_end(), which gives the row after it ---- */
#define PARA_WIDTH 62

static char para_line[PARA_WIDTH + 1];
uint8_t para_width = PARA_WIDTH;                         /* less beside a portrait */
uint8_t para_ink = BLACK;
uint8_t para_at, para_paper = BG_HEAD;                  /* how much is written of the line */
static uint8_t para_in, para_row, para_top;

static void para_show(uint8_t n)
{
    uint8_t c;

    if (para_in) {                                      /* a line to choose: as wide as the text may be */
        plat_fill(0, para_row * 8, (para_width + 2) << 2, 8, para_paper);
        mark_gold(para_row, para_paper);
    }
    for (c = 0; c < n; c++)
        plat_small(c + 1 + para_in, para_row, para_line[c], para_ink, para_paper);
    para_row++;
}

void para(uint8_t row)
{
    para_row = para_top = row;
    para_at = 0;
}

static void para_char(char c)
{
    uint8_t n, i;

    if (c == ' ' && !para_at && para_row != para_top)
        return;                                         /* (the line was broken between two spaces) */
    para_line[para_at++] = c;
    if (para_at > para_width - para_in) {                         /* the last word goes to the next line */
        for (n = para_width - para_in; n && para_line[n] != ' '; n--)
            ;
        para_show(n);
        while (n < para_at && para_line[n] == ' ')
            n++;
        for (i = 0; n < para_at; i++, n++)
            para_line[i] = para_line[n];
        para_at = i;
    }
}

void para_add(const char *text)
{
    while (*text)
        para_char(*text++);
}

void para_num(uint16_t n)
{
    char digits[6];

    digits[put_num(digits, 0, n)] = 0;
    para_add(digits);
}

uint8_t para_end(void)
{
    para_show(para_at);
    return para_row;
}

void para_to(uint8_t col)                               /* what follows is at that column of the line: for tables */
{
    while (para_at < col)
        para_line[para_at++] = ' ';
}

void para_text(uint8_t row, const char *text)
{
    para(row);
    para_add(text);
    para_end();
}

/* ---- the Amiga game's texts (tools/texts.py) ---- */
const char *told_s[4];
uint16_t told_n[4];

static uint8_t text_byte(uint16_t at)
{
    uint8_t b;

    plat_peek(TEXT_PAGE + (at >> 13), at & 0x1FFF, &b, 1);
    return b;
}

void tell_part(uint8_t id, uint8_t n)
{
    uint16_t at = text_byte(2 * id) | (uint16_t)text_byte(2 * id + 1) << 8;
    uint8_t c;

    for (;;) {
        c = text_byte(at++);
        if (!c)
            return;
        if (c == 9) {
            if (!n--)
                return;
        } else if (!n) {
            if (c < 5)
                para_add(told_s[c - 1]);
            else if (c < 9)
                para_num(told_n[c - 5]);
            else
                para_char(c);
        }
    }
}

uint8_t tell(uint8_t row, uint8_t id)
{
    if (!quiet)
        told_id = id;
    para(row);
    tell_part(id, 0);
    return para_end();
}

void small_line(uint8_t row, const char *text, uint8_t paper)
{
    para_paper = paper;
    para_in = 2;
    para(row);
    para_add(text);
}

void small_end(void)
{
    para_end();
    para_paper = BG_HEAD;
    para_in = 0;
}

void tell_line(uint8_t row, uint8_t id, uint8_t n, uint8_t paper)
{
    small_line(row, "", paper);
    tell_part(id, n);
    small_end();
}

static const char *const people_name[4] = { "English", "French", "Spanish", "Dutch" };

uint8_t home_of(uint8_t n)
{
    uint8_t p;

    for (p = 3; p && power_name[p] != nation_name[n]; p--)
        ;
    return p;
}

const char *people_of(uint8_t n) { return people_name[home_of(n)]; }

const char *country_of(uint8_t n) { return home_of(n) == 3 ? "the Netherlands" : nation_name[n]; }

void art(uint8_t x, uint8_t y, uint8_t id)
{
    plat_blit(x, y, art_tab + 5 * id);
}

#define NSPEC 28                         /* specialties 0-27; 28 is none, drawn as the ordinary colonist (portrait 19) */
uint8_t portrait(uint8_t spec)
{
    return ART_PORTRAIT + (spec < NSPEC ? spec : 19);
}

void art_good(uint8_t x, uint8_t y, uint8_t good) { art(x, y, ART_GOODS + good); }

void art_person(uint8_t x, uint8_t y, uint8_t spec) { art(x, y, portrait(spec)); }

/* what a construction item is called: 42-48 are unit types 11-17, artillery to frigate */
const char *item_name(uint8_t item)
{
    return item < UNIT_ITEM ? build_name[item] : item < NITEMS ? unit_name[item - UNIT_ITEM + 11] : nothing_name;
}

/* a ship in the view cell at the right edge of its row (y is about pixel line 128), and what is in its holds from pixel (x, y) on, `step` apart */
void draw_ship(uint8_t ship, uint8_t x, uint8_t y, uint8_t step)
{
    uint8_t i;

    if (ship == 255)
        return;
    plat_sprite(15, 8, PIC_UNIT(utype[ship]));
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == ship) {
            art_good(x, y, hold_good[i]);
            x += step;
        }
}

/* a colony's name, or "New colony n" when its founder has run out of them */
uint8_t put_colony_name(char *line, uint8_t pos, uint8_t k)
{
    const char *p = colony_names;
    uint8_t n = town_name[k];

    if (n == NO_NAME) {
        pos = put_str(line, pos, new_colony_name);
        return put_num(line, pos, k - nc0 + 1);
    }
    while (n)
        if (!*p++)
            n--;
    return put_str(line, pos, p);
}

static void show_colony(void)                    /* the open colony, whose record is loaded */
{
    colony_facts(csel);
    draw_colony(open_col);
}

static void draw_all(void)                       /* the map and the status line */
{
    draw_view();
    draw_where();
    draw_status();
}

/* the map, or the question that has come up */
static void draw_map(void)
{
    if (title)
        draw_title();
    else if (scoring || (turn > last_turn && !rebellion))
        draw_score();
    else if (turn > last_turn)
        draw_end();
    else if (tax_rise)
        draw_tax();
    else if (choosing)
        draw_congress();
    else if (declaring)
        draw_declare();
    else if (sailing)
        draw_sail();
    else if (plea)
        draw_plea();
    else if (visit)
        draw_village();
    else if (fight)
        draw_fight();
    else if (talk)
        draw_talk();
    else if (envoy)
        draw_envoy();
    else if (claim)
        draw_claim();
    else if (barter)
        draw_barter();
    else if (rumor)
        draw_rumor();
    else if (orders)
        draw_orders();
    else
        draw_all();
}

static void show_town(uint8_t k)
{
    open_col = k;
    csel = 0;
    cur_ship = 255;
    next_ship(cx[k], cy[k]);
    load_colony(k);
    show_colony();
}

uint16_t waited;                         /* frames at the title: no two games are the same */

static void new_game(void)
{
    rng ^= waited;
    if (!rng)
        rng = 1;
    if (world_kind[0]) {
        small_line(23, "A New World rises from the sea", GOLD);
        small_end();
        make_world();
    }
    discover();
    new_docks();
    select_next();
}

/* act on the keys that have just gone down */
static void act(uint16_t keys)
{
    uint8_t d, k;

    if (title && !disk) {
        d = title_key(keys);
        if (d == DO_NEW)
            new_game();
        else if (d == DO_LOAD) {
            open_disk();
            draw_disk();
            return;
        }
        draw_map();
        return;
    }
    if (turn > last_turn || scoring) {              /* the game is over, or the player looks at the score */
        if (keys & (KEY_BUILD | KEY_OPEN) && (rebellion || scoring)) {
            scoring = !scoring;
            draw_map();
        }
        return;
    }
    if (tax_rise) {                                 /* the King waits for an answer */
        if (keys & KEY_BUILD)
            hold_party();
        else if (!(keys & KEY_OPEN))
            return;
        tax_rise = 0;
        draw_map();
        return;
    }
    if (choosing) {                                 /* who shall join the Congress, or emigrate? */
        d = congress_key(keys);
        if (d != 255) {
            emigrate(d);
            if (fountain && --fountain) {               /* the Fountain of Youth: the next, while there is room */
                if (free_slot() < MAXU)
                    choosing = CHOOSE_EMIGRANT;
                else
                    fountain = 0;
            }
        }
        draw_map();
        return;
    }
    if (declaring) {
        d = declare_key(keys);
        if (d) {
            grudges();
            end_turn();
        }
        draw_map();
        return;
    }
    if (sailing) {
        d = sail_key(keys);
        if (!sailing && d != SAILS)
            goto step;                              /* (sel is not 255) */
        if (!sailing) {
            sail_to_europe(sel);
            select_next();
        }
        draw_map();
        return;
    }
    if (plea) {                                     /* the natives ask for something, or a missionary speaks to them */
        d = plea_key(keys);
        if (d)
            found_mission();
        else if (p_delta)
            temper();
        if (!plea && !visit && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return;
    }
    if (visit) {
        native_key(keys);
        if (!visit)
            select_next();
        draw_map();
        return;
    }
    if (fight) {
        fight_key(keys);
        if (fight == TRIBUTE) {
            fight = 0;
            demand_of(f_unit, f_x, f_y);
        } else if (!fight && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return;
    }
    if (talk) {
        talk_key(keys);
        if (p_delta)
            temper();
        if (sel != 255 && ux[sel] >= OFF_MAP)           /* (withdrawn to Europe) */
            select_next();
        if (!talk && envoy && pact_of(PLAYER, cnation[e_town]) != PEACE) {      /* (it was a mayor's word) */
            envoy = 0;
            select_next();
        }
        draw_map();
        return;
    }
    if (envoy) {                                    /* a scout at a foreign town, or the Foreign Affairs report */
        d = envoy_key(keys);
        if (d == GO_MEET) {
            parley(cnation[e_town]);
            received();
        } else if (d == GO_LOOK) {
            select_next();
            show_town(e_town);
            return;
        } else if (d == GO_FIGHT) {
            d = can_attack(e_unit, e_dir);
            if (d)
                ask_fight(e_unit, e_dir);
        }
        if (!envoy && !fight && (sel == 255 || !umoves[sel]))
            select_next();
        draw_map();
        return;
    }
    if (barter || rumor) {                          /* in a foreign town, or a lost city */
        if (barter)
            barter_key(keys);
        else
            rumor_key(keys);
        if (!barter && !rumor && !umoves[sel])
            select_next();
        draw_map();
        return;
    }
    if (claim) {                                    /* the natives and their land */
        claim_key(keys);
        if (!claim && open_col != 255) {
            load_colony(open_col);
            if (c_say != C_LEAVE) {
                order_field(csel, c_dir, 1);
                save_colony();
            }
            show_colony();
            return;
        }
        if (!claim)
            select_next();
        draw_map();
        return;
    }
    if (disk) {
        disk_key(keys);
        if (uncharted)
            chart();
        uncharted = 0;
        if (disk)
            draw_disk();
        else
            draw_map();
        return;
    }
    if (in_congress) {
        if (keys & KEY_BUILD) {
            in_congress = 0;
            scoring = 1;
            draw_map();
            return;
        }
        if (keys & KEY_GOOD && !rebellion) {            /* G: Foreign Affairs */
            in_congress = 0;
            envoy = REPORT;
            draw_map();
            return;
        }
        if (keys & KEY_ENDTURN) {                       /* T: independence */
            d = ready();
            if (d) {
                in_congress = 0;
                ask_liberty();
                draw_map();
                return;
            }
        }
        if (keys & (KEY_OPEN | KEY_LOAD | KEY_SHIPS)) {
            in_congress = 0;
            if (keys & KEY_SHIPS) {                     /* S: save and load */
                open_disk();
                draw_disk();
            } else
                draw_all();
        }
        return;
    }
    if (open_col != 255) {                          /* a colony screen is open: Enter closes it, the rest are orders */
        sure = 0;
        if (keys & KEY_OPEN) {
            open_col = 255;
            draw_all();
        } else if (cnation[open_col] == PLAYER && colony_key(keys)) {
            save_colony();
            if (claim)
                draw_claim();
            else
                show_colony();
        }
        return;
    }
    if (orders) {
        d = orders_key(keys);
        if (d) {
            found_colony(sel);
            select_next();
        }
        if (!orders && sel != 255 && (uflag[sel] & PASSED || !umoves[sel]))
            select_next();
        draw_map();
        return;
    }
    if (aim != 255) {                               /* choosing a place to go to, with the cursor */
        if (keys & KEY_BUILD) {
            aim_here();
            select_next();
        } else if (keys & KEY_OPEN) {
            sel = aim;
            aim = 255;
        }
        for (d = 0; d < 8; d++)
            if (keys & (1 << d)) {
                move_cursor(d);
                break;
            }
        draw_map();
        return;
    }
    if (in_europe) {
        europe_key(keys);
        if (!in_europe)
            draw_all();
        return;
    }
    news = 0;
    if (keys & KEY_SHIPS) {
        if (!rebellion)
            open_europe();
        else
            draw_all();
        return;
    }
    if (keys & KEY_LOAD) {                          /* L: liberty */
        in_congress = 1;
        if (rebellion)
            draw_war();
        else {
            draw_congress();
            draw_cause();
        }
        disk_hint();
        return;
    }
    if (keys & KEY_BUILD) {
        if (sel != 255 && utype[sel] != PIONEER && can_found(sel)) {        /* (a pioneer builds roads with B: he founds by way of O) */
            found_colony(sel);
            select_next();
        } else if (sel != 255 && can_join(sel)) {
            join_colony(colony_at(ux[sel], uy[sel]), utype[sel], uspec[sel]);
            add_stock(G_TOOLS, -20 * (int16_t)(uwork[sel] >> 4));       /* (what a pioneer has used) */
            save_colony();
            remove_unit(sel);
            select_next();
        } else if (sel != 255 && can_sail(sel)) {
            sail_to_europe(sel);
            select_next();
        } else {                                    /* a pioneer: a road */
            k = order_work(sel, ROADWORK);
            if (k && !claim)
                select_next();
        }
    } else if (keys & KEY_SELECT) {
        if (keys & KEY_ENDTURN && sel != 255)       /* no orders this turn */
            umoves[sel] = 0;
        select_next();
    } else if (keys & KEY_UNLOAD) {                   /* U: dig in */
        dig_in();
        if (sel != 255 && uflag[sel] & FORT)
            select_next();
    } else if (keys & KEY_GOOD) {                   /* G: a pioneer's ground, or gear */
        k = order_work(sel, PLOWING);
        if (!k && sel != 255 && utype[sel] >= 12 && utype[sel] <= 18)
            go_to();                     /* G: a ship or wagon train goes to a town, or to Europe */
        else if (!k)
            gear();
        else if (!claim)
            select_next();
    }
    else if (keys & KEY_ENDTURN)
        end_turn();
    else if (keys & KEY_OPEN) {
        if (sel != 255) {                           /* with a unit selected, Enter lets go of it and returns to the map cursor */
            curx = ux[sel];
            cury = uy[sel];
            sel = 255;
        } else {
            k = colony_at(curx, cury);
            if (k != 255 && cnation[k] == PLAYER) {     /* (a foreign one opens only to a scout: envoy.c) */
                show_town(k);
                return;
            }
        }
    } else {
        for (d = 0; d < 8; d++)
            if (keys & (1 << d))
                break;
        if (d == 8)
            return;
        if (sel != 255) {
            k = at_gates(sel, d);
            if (k) {
                draw_map();
                return;
            }
            k = can_attack(sel, d);
            if (k) {
                ask_fight(sel, d);
                draw_map();
                return;
            }
            for (k = 0; k < nv; k++)
                if (umoves[sel] && wx[k] == (uint8_t)(ux[sel] + DX[d]) && wy[k] == (uint8_t)(uy[sel] + DY[d])) {
                    enter_village(sel, k);
                    draw_map();
                    return;
                }
            k = enter_market(sel, d) || ask_sail(sel, d);
            if (k) {
                draw_map();
                return;
            }
step:
            if (try_move(sel, d)) {
                if (ux[sel] <= vx || ux[sel] >= vx + VIEW_W - 1 || uy[sel] <= vy || uy[sel] >= vy + VIEW_H - 1)
                    center_on(ux[sel], uy[sel]);
                if (is_ship(utype[sel]) && fort_fire(sel)) {
                    select_next();
                    draw_map();
                    return;
                }
                k = treasure_home(sel);
                explore(sel);
                if (!k && !rumor && umoves[sel] == 0)
                    select_next();
            } else if (is_ship(utype[sel]))             /* against the shore: whoever sleeps aboard wakes */
                for (k = 0; k < nu; k++)
                    if (uboard[k] == sel + 1)
                        uflag[k] &= ~SENTRY;
        } else
            move_cursor(d);
    }
    draw_map();
}

static uint8_t busy(void)                               /* is there a question or a screen? */
{
    return title || turn > last_turn || (scoring | tax_rise | choosing | declaring | sailing | plea | visit | fight | talk | envoy | claim | barter | rumor | disk | in_congress | in_europe | orders) || open_col != 255;
}

void game_key(uint16_t keys)
{
    uint8_t d;

    act(keys);
    if (at_order != 255 && !busy()) {
        d = carry_on();
        if (d) {
            if (!busy() && (sel == 255 || !umoves[sel] || uflag[sel] & PASSED))
                select_next();
            draw_map();
        }
    }
    if (!title)
        look();
}

void more_key(uint8_t keys)                             /* on the colony screen: O sends the chosen colonist out of the town, P twice makes him forget his trade */
{
    if (keys & KEY_OUT && aim == 255 && !busy()) {      /* on the map: orders */
        open_orders();
        draw_map();
        return;
    }
    if (open_col == 255 || claim || cnation[open_col] != PLAYER || turn > last_turn)
        return;
    town_key(keys);
    save_colony();
    if (open_col != 255)
        show_colony();
    else                                                /* (nobody lives there any more) */
        draw_map();
    look();
}

/* ---- for the front end (ui.c) ---- */
#pragma constseg BANK_5
const char choose_hint[] = "Arrows: choose  Enter: do it", go_hint[] = "Enter: go on";
uint8_t told_id = 255, music_on = BACKGROUND_MUSIC | EVENT_MUSIC;
uint8_t quiet, px = 128, py = 112, gold_top, gold_end, viewing = 1, spot, shop_top;
uint16_t buy_cost;                                      /* what buy_item() asks */

void press(uint16_t keys)
{
    gold_top = 255;
    para_width = PARA_WIDTH;
    game_key(keys);
}

void press_more(uint8_t keys)
{
    more_key(keys);
}

void redraw(void)
{
    gold_top = 255;
    para_width = PARA_WIDTH;
    draw_map();
}

void redraw_town(void)                                  /* (somebody or something else has been chosen) */
{
    sure = 0;
    show_colony();
}

void main(void)
{
    plat_init();
    plat_pointer_start();
    congress_start();
    start_game();
    natives_start();
    title = TITLE_MENU;
    draw_map();
    for (;;) {
        plat_frame();
        if (title)
            waited++;
        ui_frame();
    }
}
