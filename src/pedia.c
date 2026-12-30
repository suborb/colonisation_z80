/* The Colonizopedia, and what turns its pages and those of the advisers' reports (reports.c).  The texts are the Amiga's, but for the twelve miscellaneous topics, whose texts its files do not have (tools/pedia.py);
   the figures beside them are those the game plays by.  Nothing here changes the game.  In code bank N (bank 6). */
#include "plat.h"
#include "game.h"

uint8_t leaf;

#pragma codeseg BANK_6
#pragma constseg BANK_6
#pragma bssseg BANK_6
#include "atlas.h"
#include "art_ids.h"
#include "saves.h"
#include "pedia_tab.h"
#include "leaf.h"

#define NONE 255
#define NO 99                           /* in grows */

static const char *const kind_name[5] = { "Trade", "Exploration", "Military", "Political", "Religious" };
enum { CARGO, UNIT, TERRAIN, SKILL, BUILDING, FATHER, TOPIC };
static const char *const cat_title[7] = { "Cargo Types", "Unit Types", "Terrain Types", "Colonist Skills", "Colony Buildings", "Founding Fathers", "Miscellaneous" };
static const char *const cat_word[7] = { "Cargo Type", "Unit Type", "Terrain Type", "Colonist Skill", "Colony Building", "Founding Father", "Game Concept" };

uint8_t leaf_page, pages, list_n, list_pick;
static uint8_t list_rows, list_wide, list_high;
static uint8_t cat, item, opened;       /* what of the Colonizopedia; one of the list is open (or one line of the labor report) */

/* ---- the page ---- */
static uint8_t pen_col, pen_row, pen_ink, pen_paper;

void sheet(const char *title)
{
    pen_ink = BLACK;
    pen_paper = BG_HEAD;
    para_width = 62;
    planks();
    small_letters = 1;                                              /* (tables, and long texts) */
    heading(0, title);
}

void pen(uint8_t col, uint8_t row)
{
    pen_col = col;
    pen_row = row;
}

void pen_to(uint8_t col) { pen_col = col; }

void say(const char *text)
{
    while (*text)
        wood_letter(pen_col++, pen_row, *text++, pen_ink, pen_paper);
}

void say_num(uint16_t n)
{
    static char digits[7];

    digits[put_num(digits, 0, n)] = 0;
    say(digits);
}

void say_town(uint8_t k)
{
    static char name[33];

    name[put_colony_name(name, 0, k)] = 0;
    say(name);
}

void heading(uint8_t row, const char *text)
{
    pen_ink = HOT;
    pen(1, row);
    say(text);
    pen_ink = BLACK;
}

const char *expert_of(uint8_t job) { return expert_name[job < NO_SPECIALTY ? job : JOB_IDLE]; }

char expert_letter(uint8_t job, uint8_t n) __banked { return expert_of(job)[n]; }        /* for other banks */

void say_right(uint8_t col, int32_t n)
{
    static uint8_t minus, thousands, wide;
    static uint16_t k;

    minus = n < 0;
    if (minus)
        n = -n;
    thousands = n >= 10000;
    if (thousands)
        n /= 1000;
    k = n;
    wide = 1 + minus + thousands;
    while (n >= 10) {
        n /= 10;
        wide++;
    }
    pen_col = col - wide;
    if (minus)
        say("-");
    say_num(k);
    if (thousands)
        say("K");
}

/* ---- a text ---- */
static uint8_t w_row, w_col, w_n, w_ink;
static uint8_t word[32], word_ink[32];

static void put_word(void)
{
    static uint8_t i;

    if (!w_n)
        return;
    if (w_col > 1 && w_col + w_n > (uint8_t)(para_width + 1)) {
        w_col = 1;
        w_row++;
    }
    for (i = 0; i < w_n; i++)
        wood_letter(w_col++, w_row, word[i], word_ink[i], BG_HEAD);
    w_col++;
    w_n = 0;
}

static void prose(uint8_t row, uint8_t n)                           /* text n, from that row on: { and } go round what stands out.  rec is the buffer: no town is open */
{
    static uint16_t at;
    static uint8_t i, c;

    if (quiet)
        return;
    at = text_at[n];
    i = at >> 12;
    at &= 0x0FFF;
    plat_unpack(piece_page[i], piece_at[i], SCRATCH_PAGE);
    w_row = row;
    w_col = 1;
    w_n = 0;
    w_ink = BLACK;
    for (;;) {
        plat_peek(SCRATCH_PAGE, at, rec, 64);
        at += 64;
        for (i = 0; i < 64; i++) {
            c = rec[i];
            if (c > ' ' && c != '{' && c != '}') {
                word[w_n] = c;
                word_ink[w_n++] = w_ink;
                if (w_n == 32)
                    put_word();
                continue;
            }
            if (c == '{')
                w_ink = HOT;
            else if (c == '}')
                w_ink = BLACK;
            else {
                put_word();
                if (!c)
                    return;
                if (c == '\n') {
                    w_row++;
                    w_col = 1;
                }
            }
        }
    }
}

/* ---- names ---- */
static void land_name(uint8_t n)
{
    if (n < 8)
        say(open_name[n]);
    else if (n < 16) {
        say(forest_name[n - 8]);
        say(" Forest");
    } else
        say(other_name[n - 16]);
}

static void item_title(uint8_t n)
{
    switch (cat) {
    case CARGO: say(good_name[n]); return;
    case UNIT: say(unit_name[n]); return;
    case TERRAIN: land_name(n); return;
    case SKILL: say(n == JOB_IDLE ? "Free Colonist" : job_name[n]); return;
    case BUILDING: say(build_name[n]); return;
    case FATHER: say(who_name[n]); return;
    }
    say(topic_name[n]);
}

/* ---- lists ---- */
void list_shape(uint8_t n, uint8_t rows, uint8_t wide, uint8_t high)
{
    list_n = n;
    list_rows = rows;
    list_wide = wide;
    list_high = high;
    if (list_pick >= n)
        list_pick = 0;
}

static void draw_line(uint8_t i)
{
    static uint8_t col, row;

    col = i / list_rows;
    row = 2 + (i - col * list_rows) * list_high;
    col *= list_wide;
    pen_paper = i == list_pick ? GOLD : BG_HEAD;
    wood_line(col, row, list_wide, list_high, pen_paper);
    pen(col + (list_high > 1 ? 4 : 1), row);
    if (leaf == LEAF_LABOR)
        labor_line(i);
    else
        item_title(list_id[list_first[cat] + i]);
    pen_paper = BG_HEAD;
    if (leaf == LEAF_LABOR)
        labor_picture(i, col * 4 + 5, ROW_PIXELS(row) + 1);
}

void draw_list(void)
{
    static uint8_t i;

    for (i = 0; i < list_n; i++)
        draw_line(i);
}

static void pick_line(uint8_t i)
{
    static uint8_t was;

    was = list_pick;
    list_pick = i;
    draw_line(was);
    draw_line(i);
}

static uint8_t line_at(void)                                        /* the line of the list under the pointer, or NONE */
{
    static uint8_t row, i;

    row = (uint8_t)(py - BAR) >> 3;
    if (py < BAR || row < 2)
        return NONE;
    row = (row - 2) / list_high;
    if (row >= list_rows)
        return NONE;
    i = (px >> 2) / list_wide * list_rows + row;
    return i < list_n ? i : NONE;
}

/* ---- the kinds of pages: each gives the row its text begins at ---- */
static const uint8_t made[16][6] = {                                /* what a cargo goes by way of: up to three goods, and the jobs that make them */
    { 0, 0, 0, 8, NONE, NONE }, { 1, 1, 9, 9, NONE, NONE }, { 2, 2, 10, 10, NONE, NONE }, { 3, 3, 11, 11, NONE, NONE }, { 4, 4, 12, 12, NONE, NONE }, { 5, 5, 16, 13, NONE, NONE },
    { 6, 6, 14, 14, 15, 15 }, { 7, 7, NONE, NONE, NONE, NONE }, { NONE, NONE, NONE, NONE, NONE, NONE }, { 1, 1, 9, 9, NONE, NONE }, { 2, 2, 10, 10, NONE, NONE }, { 3, 3, 11, 11, NONE, NONE },
    { 4, 4, 12, 12, NONE, NONE }, { NONE, NONE, NONE, NONE, NONE, NONE }, { 6, 6, 14, 14, 15, 15 }, { 6, 6, 14, 14, 15, 15 }
};
static const uint8_t place_of[29] = { NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, 6, 27, 24, 21, 32, 35, 39, 3, 37, 9, 12, NONE, NONE, NONE, NONE, NONE, 37, NONE, NONE, NONE, NONE };       /* the first building for a job */

static void building_picture(uint8_t x, uint8_t y, uint8_t b)       /* its foot at y */
{
    b = b == 16 ? 47 : b == 17 ? 46 : b;                            /* (out of order in Building.ss: colony.c) */
    art(x, y - art_size(b)[1], b);
}

static uint8_t cargo_page(void)
{
    static uint8_t i, y, row, good, job;

    row = 3;
    for (i = 0; i < 6; i += 2) {
        good = made[item][i];
        job = made[item][i + 1];
        if (good == NONE)
            break;
        pen(6, row);
        say(job == JOB_FISHERMAN ? "Fish" : good_name[good]);
        pen_to(20);
        say(expert_of(job));
        if (place_of[job] != NONE) {
            pen(21, row + 1);
            say(job == JOB_FISHERMAN ? "with " : "in ");
            say(build_name[place_of[job]]);
        }
        y = ROW_PIXELS(row);
        if (good < 16)
            art_good(5, y - 1, good);
        art_person(66, y - 2, job);
        if (place_of[job] != NONE)
            building_picture(172, y + 18, place_of[job]);
        row += 3;
    }
    if (item == G_HORSES) {
        pen(6, 3);
        say("They breed by themselves in a town with two or more,");
        pen(6, 4);
        say("on the food that is left over; faster with a Stable.");
        art_good(5, 23, item);
        building_picture(12, 72, 17);
        row = 9;
    }
    if (item == 13) {
        pen(6, 3);
        say("Nobody makes them here. Europe sells them.");
        art_good(5, 23, item);
        row = 5;
    }
    pen(1, row);
    say("In Europe now: they pay ");
    say_num(bid(item));
    say(" gold a ton.");
    return row + 2;
}

static uint8_t unit_page(void)
{
    pen(7, 2);
    say("Combat: ");
    say_num(u_defence[item]);
    if (u_attack[item] > u_defence[item]) {
        say("  (Attack: +");
        say_num(u_attack[item] - u_defence[item]);
        say(")");
    }
    if (item == 1 || item == 4) {
        say("  (Veteran: ");
        say_num(u_attack[item] * 3 >> 1);
        say(")");
    }
    if (item == 11)
        say("  Damaged: -2");
    pen(7, 3);
    say("Moves: ");
    say_num(u_moves[item]);
    if (u_holds[item]) {
        pen(7, 4);
        say("Cargo Holds: ");
        say_num(u_holds[item]);
    }
    plat_sprite(0, 1, PIC_UNIT(item));
    return 6;
}

static void sample(void)                                            /* a little country of it, 3 squares by 3 */
{
    static uint8_t x, y, m;

    for (y = 0; y < 3; y++)
        for (x = 0; x < 3; x++) {
            m = (x < 2) + (x ? 2 : 0) + (y < 2 ? 4 : 0) + (y ? 8 : 0);          /* (its neighbours of the same kind: terrain.py) */
            plat_tile(x, y + 1, item == 9 ? 8 : item < 16 ? item & 7 : item < 19 ? item - 7 : 4);
            if (item == 19)
                plat_sprite(x, y + 1, PIC_MOUNTAIN + m);
            else if (item == 20)
                plat_sprite(x, y + 1, PIC_HILLS + m);
            else if (item >= 8 && item < 16 && item != 9)
                plat_sprite(x, y + 1, PIC_FOREST + m);
        }
}

static const uint8_t *g_row;

static void yield_to(uint8_t col, uint8_t k, const char *before)
{
    static uint8_t n;

    n = g_row[k];
    if (n == NO)
        return;
    pen_to(col);
    say(before);
    say_num(n);
}

static uint8_t terrain_page(void)
{
    static uint8_t i, row;

    row = 3;
    i = grows_from[item];
    if (i != grows_from[item + 1]) {
        pen_ink = HOT;
        if (item != 17 && item != 18) {
            pen(32, 2);
            say("Plow/Road");
        }
        if (item < 16 || item == 20) {
            pen(42, 2);
            say("River");
        }
        if (prime_of[item]) {
            pen(49, 2);
            say("Prime");
        }
        pen(56, 2);
        say("Expert");
        pen_ink = BLACK;
        for (; i < grows_from[item + 1]; i++) {
            g_row = grows[i];
            pen(14, row++);
            say(job_name[g_row[0]]);
            pen_to(30);
            say_num(g_row[1]);
            yield_to(35, 2, "+");
            yield_to(43, 3, "+");
            if (g_row[4] != NO && g_row[4] != g_row[3])
                yield_to(45, 4, "/");                               /* (a major river) */
            yield_to(51, 6, "");
            yield_to(58, 5, "");
        }
    }
    row = row < 9 ? 9 : row + 1;
    pen(1, row);
    if (prime_of[item]) {
        pen_to(5);
        say("Prime resource: ");
        say(prime_name[prime_of[item]]);
    }
    pen(prime_of[item] ? 5 : 1, row + 1);
    say("Move cost: ");
    say_num(land_cost[item]);
    if (land_cover[item]) {
        say("   Defense or ambush bonus: +");
        say_num(land_cover[item] * 25);
        say("%");
    }
    sample();
    if (prime_of[item])
        plat_piece(0, row >> 1, PIECE_RESOURCE + prime_of[item] - 1);
    return row + 4;
}

static uint8_t skill_page(void)
{
    static uint8_t b, n;
    static const char *p;

    b = place_of[item];
    pen(6, 3);
    say(expert_of(item));
    pen(6, 4);
    if (item == JOB_FISHERMAN)
        p = "At sea, from a town with docks";
    else if (item < JOB_FISHERMAN)
        p = "In the fields";
    else if (b != NONE)
        p = build_name[b];
    else
        p = "";
    if (*p) {
        say("Works: ");
        say(p);
        pen(6, 5);
    }
    n = school_of[item];
    if (n < 4) {
        say("Taught in: ");
        say(build_name[11 + n]);
    } else
        say("Taught in no school");
    art_person(6, 23, item);
    n = item < 16 && item != JOB_FISHERMAN && item != JOB_CARPENTER ? item : NONE;
    if (item == JOB_FISHERMAN)
        n = G_FOOD;
    if (n != NONE) {
        pen(6, 7);
        say("Makes: ");
        say(item == JOB_FISHERMAN ? "Fish" : good_name[n]);
        art_good(5, 54, n);
    }
    if (b != NONE)
        building_picture(176, 64, b);
    return 10;
}

static uint8_t building_page(void)
{
    static uint8_t n;

    pen(23, 2);
    say("Cost: ");
    say_num(b_hammers[item]);
    say(" hammers");
    if (b_tools[item]) {
        say(", ");
        say_num(b_tools[item]);
        say(" tools");
    }
    pen(23, 3);
    say("Colonists needed: ");
    say_num(b_people[item]);
    n = b_before[item];
    if (n != NONE) {
        pen(23, 4);
        say("Prerequisite: ");
        say(build_name[n]);
    }
    n = b_father[item];
    if (n != NONE) {
        pen(23, 5);
        say("Needs ");
        say(who_name[n]);
    }
    n = b_job[item];
    if (n != NONE) {
        pen(27, 7);
        say(expert_of(n));
        if (n < 13 || n == 14 || n == 15) {
            say(": ");
            say(good_name[n]);
        }
        art_person(92, 54, n);
    }
    building_picture(6, 70, item);
    return 10;
}

static void draw_item(void)
{
    static uint8_t row, i;

    item = list_id[list_first[cat] + list_pick];
    sheet("");
    if (cat == FATHER)
        speaker(FATHERS + item);
    pen_ink = HOT;
    pen(1, 0);
    item_title(item);
    say("  (");
    say(cat == FATHER ? kind_name[item / 5] : cat_word[cat]);
    say(")");
    pen_ink = BLACK;
    row = 3;
    if (cat == CARGO)
        row = cargo_page();
    else if (cat == UNIT)
        row = unit_page();
    else if (cat == TERRAIN)
        row = terrain_page();
    else if (cat == SKILL)
        row = skill_page();
    else if (cat == BUILDING)
        row = building_page();
    prose(row, list_first[cat] + list_pick);
}

/* ---- what ui.c calls ---- */
static void show(void)
{
    pages = 1;
    if (leaf >= LEAF_PEDIA) {
        if (opened)
            draw_item();
        else {
            sheet(cat_title[cat]);
            list_shape(list_first[cat + 1] - list_first[cat], 20, 31, 1);
            draw_list();
        }
    } else if (leaf == LEAF_TERRAIN)
        draw_item();
    else if (leaf == LEAF_LABOR) {
        if (opened)
            draw_job(list_pick);
        else
            draw_labor();
    } else
        draw_report();
}

uint8_t leaf_chooses(void) __banked { return (leaf >= LEAF_PEDIA || leaf == LEAF_LABOR) && !opened; }

uint8_t open_leaf(uint8_t what) __banked                            /* 0: there is nothing to tell */
{
    static uint8_t n;
    static uint16_t at;

    leaf_page = opened = list_pick = 0;
    if (what >= LEAF_PEDIA)
        cat = what - LEAF_PEDIA;
    else if (what == LEAF_TERRAIN) {
        n = sel == 255 || ux[sel] >= MAP_W;
        at = n ? (uint16_t)cury * MAP_W + curx : (uint16_t)uy[sel] * MAP_W + ux[sel];
        if (!bit(seen_bits, at))
            return 0;
        n = terrain_map[at];
        cat = TERRAIN;
        item = n >> 5 == 5 ? 19 : n >> 5 == 1 || n >> 5 == 3 ? 20 : (n & 31) >= 24 ? (n & 31) - 8 : n & 15;
        for (n = list_first[TERRAIN]; list_id[n] != item; n++)
            ;
        list_pick = n - list_first[TERRAIN];
    }
    leaf = what;
    show();
    return 1;
}

static void turn_to(uint8_t back)                                   /* the next page, or the one before; after the last, away */
{
    if (leaf >= LEAF_PEDIA) {                                       /* the next in the alphabet, all the way round */
        if (back)
            list_pick = list_pick ? list_pick - 1 : list_n - 1;
        else
            list_pick = list_pick == list_n - 1 ? 0 : list_pick + 1;
    } else if (back) {
        if (!leaf_page)
            return;
        leaf_page--;
    } else if (++leaf_page >= pages) {
        leaf = 0;
        return;
    }
    show();
}

static void close_it(void)
{
    if (opened) {
        opened = 0;
        show();
    } else
        leaf = 0;
}

void leaf_key(uint8_t key, uint8_t click) __banked                  /* a key, or a click where the pointer is; leaf is 0 when it is over */
{
    static uint8_t i;

    if (key == K_ESC) {
        close_it();
        return;
    }
    if (leaf_chooses()) {
        i = list_pick;
        if (click) {
            i = line_at();
            if (i == NONE)
                return;
            key = K_ENTER;
        } else if (key == K_DOWN)
            i = i == list_n - 1 ? 0 : i + 1;
        else if (key == K_UP)
            i = i ? i - 1 : list_n - 1;
        else if (key == K_RIGHT)
            i = i + list_rows < list_n ? i + list_rows : i;
        else if (key == K_LEFT)
            i = i >= list_rows ? i - list_rows : i;
        if (i != list_pick)
            pick_line(i);
        if (key == K_ENTER) {
            opened = 1;
            show();
        }
        return;
    }
    if (opened && (click || key == K_ENTER))
        close_it();
    else if (key == K_LEFT || key == K_UP)
        turn_to(1);
    else if (leaf == LEAF_TERRAIN || (opened && leaf == LEAF_LABOR))
        close_it();
    else
        turn_to(0);
}
