/* Colonisation prototype: a scrollable view of the New World: terrain with its forests, hills, mountains and rivers, and what stands on it
   (colonies, native villages, units).  Platform independent: see plat.h.  The pictures are the atlas of tools/terrain.py, whose numbers
   atlas.h (made by tools/mkdata.py) gives. */
#include "game.h"
#include "saves.h"
#include "sounds.h"
#include "texts.h"
#include "combat.h"
#pragma constseg BANK_5
#include "atlas.h"
#include "rules.h"
#include "art.h"

const uint8_t *art_size(uint8_t id) { return art_tab + 5 * id + 3; }             /* a picture's width and height */


uint8_t nu, nc, nv;
uint8_t nc0;                      /* how many colonies the scenario started with (the later ones are named by number) */
#ifdef AQPLUS
uint8_t c_army[MAXU], o_list[MAXC + 2]; /* of anger.c and orders.c, whose banks are full */
#endif
uint8_t units_full;
uint8_t ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU], uspec[MAXU];
uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC];            /* the colonies; the rest of what they are is in their records (game.h) */
uint8_t wx[MAXV], wy[MAXV];              /* the native villages */
uint8_t wpic[MAXV], wflag[MAXV];

/* ---- the game: state ---- */
#define MAX_COLONISTS 32
uint16_t turn = 1;
uint8_t sel = 255;                /* the selected unit, or 255 */
uint8_t curx = 28, cury = 13;     /* the map cursor, used when no unit is selected (starts at the middle of the first view) */
uint8_t open_col = 255;           /* the colony whose screen is open, or 255 */
uint8_t outsider = 255;
uint8_t csel;                            /* the colonist selected there */
uint8_t news;                     /* show what the last turn brought (ev_kind ...) until the next key */
uint8_t umoves[MAXU];             /* movement points left, in thirds of a point */
uint8_t uboard[MAXU];             /* 0, or 1 + the ship a land unit is aboard */
uint8_t uhx[MAXU] = { 0 }, uhy[MAXU] = { 0 };           /* where a unit started: the computer's land units wander near it (given values, so that on the Next they are above $8000, where there is room) */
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

static uint8_t own_ship_at(uint8_t x, uint8_t y, uint8_t who)  /* one of the player's ships with room for him (only the player's land units board) */
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        if (ux[i] == x && uy[i] == y && unation[i] == PLAYER && is_ship(utype[i]) && takes(i, who))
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
            aboard = unation[i] == PLAYER ? own_ship_at(x, y, i) : 255;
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
            if (uflag[j] & SENTRY && ux[j] == ux[i] && uy[j] == uy[i] && utype[j] < 12 && takes(i, j))
                uboard[j] = i + 1;
    if (options)
        show_step(i, x, y);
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
    if (t == 12 && !unation[i] && colony_at(x, y) != 255)
        noise = SND_WAGON;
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
    for (v = 0; v < 8; v++)                             /* TABLE (@TOONEAR): nor next to a town */
        if (colony_at(ux[i] + DX[v], uy[i] + DY[v]) != 255)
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
    if (uflag[i] & HURT && is_ship(utype[i]))           /* (under repair) */
        return 0;
    return unation[i] == DEAD || ux[i] >= OFF_MAP ? 0 : (unit_moves[utype[i]] + (unation[i] == PLAYER && is_ship(utype[i]) && has_father(MAGELLAN))) * 3;
}

uint8_t free_slot(void)                         /* where a new unit goes: the first slot of the dead (a brave's is kept for his village's next: raise_braves), or a new one */
{
    uint8_t i;

    for (i = 0; i < nu && !(unation[i] == DEAD && utype[i] < 19); i++)
        ;
    return i;
}

uint8_t no_room(void)                           /* for another unit of the player's: he is told (tale_due) */
{
    if (free_slot() < MAXU)
        return 0;
    units_full = 1;
    return 1;
}

uint8_t new_unit(uint8_t type, uint8_t x, uint8_t y, uint8_t spec)              /* 0 when there is no room, else its number + 1 */
{
    uint8_t i;

    if (no_room())
        return 0;
    i = free_slot();
    ux[i] = uhx[i] = x;
    uy[i] = uhy[i] = y;
    utype[i] = type;
    unation[i] = PLAYER;
    uspec[i] = spec;
    uboard[i] = uflag[i] = uwork[i] = 0;
    umoves[i] = full_moves(i);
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

void mark_gold(uint8_t row, uint8_t paper)       /* where the line chosen is, for the mouse */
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
char para_line[PARA_WIDTH + 3];
uint8_t para_width = PARA_WIDTH;                         /* less beside a portrait */
uint8_t para_ink = BLACK;
uint8_t para_at, para_paper = BG_HEAD;                  /* how much is written of the line */
uint8_t para_in, para_row, para_top;

void para_add(const char *text)                         /* (wood.c has the rest) */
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

void para_text(uint8_t row, const char *text)
{
    para(row);
    para_add(text);
    para_end();
}

/* ---- the Amiga game's texts (tools/texts.py) ---- */
const char *told_s[4];
uint16_t told_n[4];

static uint8_t text_page;                               /* all of a text is in one */

static uint8_t text_byte(uint16_t at)
{
    uint8_t b;

    plat_peek(text_page, at, &b, 1);
    return b;
}

static uint8_t later[PAIRS_DEEP + 1];

void tell_part(uint8_t id, uint8_t n)
{
    uint16_t at, pair, back;
    uint8_t c, deep = 0, run = 0;

    text_page = id >= TEXT_SPLIT2 ? TEXT_PAGE + 2 : id >= TEXT_SPLIT ? TEXT_PAGE + 1 : TEXT_PAGE;
    at = text_byte(2 * id) | (uint16_t)text_byte(2 * id + 1) << 8;
    for (;;) {
        if (deep)
            c = later[--deep];
        else {
            c = text_byte(at++);
            if (c == 31) {                              /* some that are elsewhere */
                back = at + 2;
                pair = text_byte(at) | (uint16_t)text_byte(at + 1) << 8;
                at = pair & 0x3FFF;
                run = (uint8_t)(pair >> 14) + 4;
                continue;
            }
            if (run && !--run)
                at = back;
        }
        if (c > 127 || (c > 9 && c < 32)) {             /* two others, which may be such pairs again */
            if (!n) {                                   /* (no pair has a tab in it) */
                pair = PAIRS_AT + 2 * (uint8_t)(c + 128);
                if (c < 32)
                    pair -= 2 * 10;
                later[deep++] = text_byte(pair + 1);
                later[deep++] = text_byte(pair);
            }
            continue;
        }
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

void art_good(uint8_t x, uint8_t y, uint8_t good) { art(x, y, ART_GOODS + good); }

void art_person(uint8_t x, uint8_t y, uint8_t spec) { picture_at(x > 4 ? x - 4 : 0, y - 2, PIC_TRADE + (spec < 28 ? spec : 19)); }          /* the map's: 6 to 8 pixels wide in the middle of 16, and 14 high.  28 is no specialty: an ordinary colonist */

/* what a construction item is called: 42-48 are unit types 11-17, artillery to frigate */
const char *item_name(uint8_t item)
{
    return item < UNIT_ITEM ? build_name[item] : item < NITEMS ? unit_name[item - UNIT_ITEM + 11] : nothing_name;
}

/* a colony's name, or "New colony n" when its founder has run out of them */
uint8_t put_colony_name(char *line, uint8_t pos, uint8_t k)
{
    const char *p = colony_names;
    uint8_t n = town_name[k], had = pos;
    static uint16_t at;
    static char c;

    for (at = TOWN_NAMES + TOWN_LONG * k; plat_peek(REGION_PAGE, at++, (uint8_t *)&c, 1), c && pos < 32; pos++)
        line[pos] = c;                                                                  /* (the player's own) */
    if (pos != had)
        return pos;
    if (n == NO_NAME) {
        pos = put_str(line, pos, new_colony_name);
        return put_num(line, pos, k - nc0 + 1);
    }
    while (n)
        if (!*p++)
            n--;
    return put_str(line, pos, p);
}

void show_colony(void)                    /* the open colony, whose record is loaded */
{
    colony_facts(csel);
    if (!quiet)                          /* (or the land would be seen each time: only some of what draws asks for it) */
        draw_colony(open_col);
    box_up = TOWN_UP;
}

void draw_all(void)                       /* the map and the status line */
{
    plat_panel(1);
    draw_view();
    show_panel();
    draw_where();
    draw_status();
    if (!quiet)
        view_on = 1;
}

static uint8_t question_up;

void draw_map(void)                       /* the map, and the question over it: once unseen, for the size of its box (wood.c) */
{
    if (cuts_due)                         /* (a woodcut comes first; then all is drawn: ui.c) */
        return;
#ifndef AQPLUS                            /* (there it is in draw_question(): each has room in the one place only) */
    if (sneak_due())                      /* (before any question) */
        hint = TALE_BOX;
#endif
    box_begin();
    do
        if (!draw_question()) {
            box_done();
            question_up = 0;
            draw_all();
            return;
        }
    while (box_again());
    if (box_bare && !quiet)
        draw_all();
    draw_question();
    box_done();
    question_up = 1;
}

void show_town(uint8_t k)
{
    open_col = k;
    csel = 0;
    cur_ship = 255;
    next_ship(cx[k], cy[k]);
    load_colony(k);
    show_colony();
}

uint8_t naming, name_col;
uint8_t slide_pic = 255;
uint16_t waited;                         /* frames at the title: no two games are the same */

void new_game(void)
{
    tutored = 0;
    rumours &= NO_TABLE;
    PLOTS = 0;
    options &= LAND_TOLD - 1;
    rng ^= waited;
    if (!rng)
        rng = 1;
    if (world_kind[0]) {
        small_line(23, "A New World rises from the sea", GOLD);
        small_end();
        make_world();
    }
    discover();
    mark_villages();
    forget_names();
    naming = N_LEADER;
    new_docks();
    select_next();
}

uint8_t ended(void) { return !going || turn > (rebellion != 0 ? WAR_ENDS : PEACE_ENDS); }

void para_date(uint16_t t)
{
    para_add(t <= 108 || t & 1 ? "Spring " : "Autumn ");      /* (@SEASONS) */
    para_num(t <= 108 ? 1491 + t : 1600 + ((t - 109) >> 1));
}

static uint8_t busy(void)                               /* is there a question or a screen? */
{
    return title || ended() || (scoring | tax_rise | choosing | declaring | sailing | plea | visit | fight | talk | envoy | claim | barter | rumor | disk | in_congress | in_europe | orders) || open_col != 255;
}

static uint8_t back;

void game_key(uint16_t keys)
{
    uint8_t d, x, y;

    picking = question_up && !(keys & ~(uint16_t)(DIR_N | DIR_S));
    question_up = 0;
    d = answer_key(keys);
    if (!d)
        orders_on_map(keys);
    picking = 0;
    question_up |= disk;
    d = 0;
    if (at_order != 255) {
        back = 1;                                   /* (a turn has ended: others move, and the view goes with them) */
        if (!busy()) {
            d = carry_on();
            if (d && !busy() && (sel == 255 || !umoves[sel] || uflag[sel] & PASSED))
                select_next();
        }
    }
    if (back && !busy()) {                          /* no more questions: to whose turn it is, or to the cursor */
        back = 0;
        x = vx;
        y = vy;
        look_at(sel);
        if (x != vx || y != vy)
            d = 1;
    }
    if (d)
        draw_map();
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
    if (open_col == 255 || claim || cnation[open_col] != PLAYER || ended())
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
const char choose_hint[] = "Use the arrows, then press Enter", go_hint[] = "Press Enter to continue";
uint8_t told_id = 255, music_on = BACKGROUND_MUSIC | EVENT_MUSIC | SOUND_EFFECTS, noise = 255;
uint8_t won;
uint8_t options = SHOW_INDIANS | SHOW_FOREIGN | SHOW_OWN, hidden = 255, arriving, town_off, cut_short;
uint16_t tutored;
uint8_t town_kept, quiet, px = 128, py = 112, gold_top, gold_end, viewing = 1, spot;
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

/* ---- the town's gate and its port: what the screen says and does about who goes aboard (in the main code: the banks are full) ---- */
static uint8_t was_open = 255;
uint8_t refused;                        /* why the chosen colonist cannot leave: 1 a ship is in port and he is the last, 2 the stockade, 3 a siege */

uint8_t orders_of(uint8_t f)            /* the letter on the flag, as on the Amiga: 1 + its number, or 0 (a trade route is a G too) */
{
    if (f & FORT)
        return 1;
    if (f & SENTRY)
        return 2;
    if (f & ROUTED)
        return 3;
    if (f & PLOWING)
        return 4;
    return f & ROADWORK ? 5 : 0;
}

void town_letter(uint8_t x, uint8_t row, uint8_t i)     /* unit i's, beside its picture at x */
{
    show_letter(x, row, orders_of(uflag[i]));
}

void show_letter(uint8_t x, uint8_t row, uint8_t k)     /* the one with number k, as orders_of() has them */
{
    static uint8_t d;

    d = power_of(PLAYER);
    plat_small((x + 1) >> 2, row, "-FSGPR"[k], d == 2 ? BLACK : WHITE, d + FLAG_COLOUR_0);
}

uint8_t flag_of(uint8_t i)
{
    static uint8_t n, f;

    n = unation[i];
    f = uflag[i];
    if (n == NATIVE)
        return wflag[uspec[i]] & 7;
    if (n != PLAYER)                    /* (what else is there means other things to them) */
        f &= FORT;
    return n + 1 | orders_of(f) << 3;
}

#define LETTERS 6                       /* - F S G P R */

void draw_flag(uint8_t tx, uint8_t ty, uint8_t f)
{
    static uint8_t d;

    if (!(f & 7))                       /* (the Inca and the Aztec have none) */
        return;
    d = power_of((f & 7) - 1);
    plat_flag(tx, ty, (d + FLAG_COLOUR_0) | LARGE_FLAG);
    f >>= 3;
    if (d == 2 || d == 6)               /* (black on the light ones: Spain's yellow, a tribe's white) */
        f += LETTERS;
    plat_piece(tx, ty, PIECE_LETTER + f);
}

void board_next(uint8_t i, uint8_t on)  /* he goes aboard the next ship that leaves, or no longer */
{
    sure = 0;
    if (!on)
        uflag[i] &= ~SENTRY;
    else if (cur_ship != 255 && is_ship(utype[cur_ship]))
        uflag[i] |= SENTRY;
}

void send_out(uint8_t aboard)           /* the chosen colonist leaves the town, to go aboard the next ship or not; or the header says why he cannot */
{
    static uint8_t i;

    refused = must_stay(0);
    if (refused == 1) {
        refused = 0;
        for (i = 0; i < nu; i++)
            if (unation[i] == PLAYER && is_ship(utype[i]) && ux[i] == cx[open_col] && uy[i] == cy[open_col])
                refused = 1;
    } else if (!refused && aboard) {
        outsider = 255;
        go_out_as(0);
        if (outsider != 255)
            board_next(outsider, 1);
    }
    if (refused | aboard)
        redraw_town();
    else
        press_more(KEY_OUT);
}

uint8_t left_town(void)                 /* the player has just come out of a town: the ship there is the next to be asked for orders, or whoever is.  1 when somebody is */
{
    static uint8_t k;

    k = was_open;
    was_open = open_col;
    if (k == 255 || open_col != 255 || sel != 255 || viewing || busy())
        return 0;
    if (cur_ship < nu && unation[cur_ship] == PLAYER && umoves[cur_ship] && !(uflag[cur_ship] & PASSED) && ux[cur_ship] == cx[k] && uy[cur_ship] == cy[k]) {
        sel = cur_ship;
        look_at(sel);
        curx = cx[k];
        cury = cy[k];
    } else
        select_next();
    return sel != 255;
}

void redraw_town(void)                                  /* (somebody or something else has been chosen) */
{
    sure = 0;
    show_colony();
}

#define TOGETHER 5                                                  /* frames: how long an arrow waits for a second one */
static uint8_t last_key, held, new_ones, waits;                     /* the arrows held, those that went down together, and the frames left for another */

uint8_t new_key(uint8_t both)
{
    static uint8_t key, now;

    now = plat_arrows();
    key = plat_key();
    if (key == last_key)                                            /* act once when a key goes down */
        key = 0;
    else
        last_key = key;
    if (key && key <= K_DOWN && (both || (held & 1 << (key - 1))))  /* (held already: one of two was let go) */
        key = 0;
    if (!both) {
        held = now;
        waits = 0;
        return key;
    }
    if (now & ~held) {
        if (!waits) {
            waits = TOGETHER;
            new_ones = 0;
        }
        new_ones |= now;
    }
    held = now;
    if (!waits || key)
        return key;
    waits--;
    if ((new_ones & 3) && (new_ones & 12)) {
        key = new_ones & 4 ? '7' : '1';
        if (new_ones & 2)
            key += 2;
    } else if (waits && now)
        return 0;
    else if (new_ones & 3)                                          /* one alone: when the time is up, or it is let go */
        key = new_ones & 1 ? K_LEFT : K_RIGHT;
    else
        key = new_ones & 4 ? K_UP : K_DOWN;
    waits = 0;
    return key;
}

void main(void)
{
    plat_init();
    plat_pointer_start();
    congress_start();
    start_game();
    natives_start();
    mark_villages();
    title = TITLE_MENU;
    draw_map();
    for (;;) {
        plat_frame();
        if (title)
            waited++;
        ui_frame();
    }
}
