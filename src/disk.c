/* Saving and loading.  A saved game is a header (DISK_HEAD bytes: "COLN", SAVE_VERSION, the turn, SCENARIO_SIG), the state in the order of the list below, and a check sum.  The list names the
   variables, so a saved game outlives a new build of the program; whoever changes the list, or the size of anything in it, must raise SAVE_VERSION.  (Is everything in the list?  tools/play_check.py saves in one
   copy of the game, loads in a new one and plays on.)  Games are saved from the map only, so no question is ever open.
   In code bank F (bank 34); what reaches the other banks, and the variables, are in the main memory. */
#include <string.h>
#include "game.h"
#include "saves.h"

uint8_t disk, disk_pick, disk_said, slot_turn[SLOTS];
static uint8_t head[DISK_HEAD];

extern uint8_t v_flags[], v_size[], v_mission[], v_growth[], v_refused[], v_sold[], v_bought[], t_met[], t_count[];     /* natives.c, in bank D */
extern int16_t v_anger[], t_muskets[], t_herds[], t_horses[], t_drift[], t_calm[], t_anger[];

#pragma codeseg BANK_34
#pragma constseg BANK_34
#pragma bssseg BANK_34

#define IN_MAIN 0                       /* where a block is */
#define IN_D 1
#define IN_RECS 2                       /* `at` is an offset in the page */
#define IN_LAND 3
#define IN_J 4
struct block { void *at; uint16_t len; uint8_t where; };

static const struct block list[] = {
    { &turn, 1, IN_MAIN }, { &rng, 2, IN_MAIN }, { &nu, 1, IN_MAIN }, { &nc, 1, IN_MAIN }, { &nv, 1, IN_MAIN }, { &nc0, 1, IN_MAIN },
    { &sel, 1, IN_MAIN }, { &curx, 1, IN_MAIN }, { &cury, 1, IN_MAIN }, { &vx, 1, IN_MAIN }, { &vy, 1, IN_MAIN },
    { ux, MAXU, IN_MAIN }, { uy, MAXU, IN_MAIN }, { utype, MAXU, IN_MAIN }, { unation, MAXU, IN_MAIN }, { uspec, MAXU, IN_MAIN }, { umoves, MAXU, IN_MAIN }, { uboard, MAXU, IN_MAIN },
    { uhx, MAXU, IN_MAIN }, { uhy, MAXU, IN_MAIN }, { uflag, MAXU, IN_MAIN }, { uwork, MAXU, IN_MAIN },
    { cx, MAXC, IN_MAIN }, { cy, MAXC, IN_MAIN }, { cnation, MAXC, IN_MAIN }, { cpop, MAXC, IN_MAIN },
    { wx, MAXV, IN_MAIN }, { wy, MAXV, IN_MAIN }, { wpic, MAXV, IN_MAIN }, { wflag, MAXV, IN_MAIN },
    { &gold, 4, IN_MAIN }, { &crosses, 2, IN_MAIN }, { &need, 2, IN_MAIN }, { &tax, 1, IN_MAIN }, { &rebels, 1, IN_MAIN }, { &boycott, 2, IN_MAIN },
    { &nhold, 1, IN_MAIN }, { hold_ship, MAX_HOLDS, IN_MAIN }, { hold_good, MAX_HOLDS, IN_MAIN }, { hold_tons, MAX_HOLDS, IN_MAIN }, { &cur_ship, 1, IN_MAIN }, { &cur_good, 1, IN_MAIN },
    { price, 16, IN_MAIN }, { drift, 32, IN_MAIN }, { sold, 64, IN_MAIN }, { base, 32, IN_MAIN }, { recruit, 3, IN_MAIN }, { &recruits, 1, IN_MAIN }, { &artillery, 1, IN_MAIN }, { &unrest, 1, IN_MAIN },
    { &port_x, 1, IN_MAIN }, { &port_y, 1, IN_MAIN }, { &entry, 1, IN_MAIN },
    { father_bits, 4, IN_MAIN }, { &liberty, 2, IN_MAIN }, { &freedom, 2, IN_MAIN }, { &next_father, 1, IN_MAIN }, { &joined, 1, IN_MAIN },
    { pilgrims, 8, IN_MAIN }, { pact, 6, IN_MAIN }, { pact_until, 12, IN_MAIN },
    { v_flags, MAXV, IN_D }, { v_size, MAXV, IN_D }, { v_mission, MAXV, IN_D }, { v_growth, MAXV, IN_D }, { v_refused, MAXV, IN_D }, { v_sold, MAXV, IN_D }, { v_bought, MAXV, IN_D },
    { v_anger, 2 * MAXV, IN_D }, { t_muskets, 16, IN_D }, { t_herds, 16, IN_D }, { t_horses, 16, IN_D }, { t_drift, 256, IN_D }, { t_calm, 16, IN_D }, { t_anger, 16, IN_D }, { t_met, 8, IN_D }, { t_count, 8, IN_D },
    { terrain_map, MAP_W * MAP_H, IN_MAIN }, { resource_map, MAP_W * MAP_H / 2, IN_MAIN }, { road_bits, BITS, IN_MAIN }, { plow_bits, BITS, IN_MAIN },
    { 0, MAXC * REC_SIZE, IN_RECS }, { (void *)LAND_AT, LAND_LEN, IN_LAND },
    { purse, 8, IN_MAIN }, { cause, CAUSE, IN_MAIN }, { &burned, 1, IN_MAIN }, { seen_bits, BITS, IN_MAIN }, { tribe_foe, 9, IN_MAIN }, { book, BOOK, IN_J }, { setup, SETUP, IN_MAIN }, { crown, 5, IN_MAIN }, { &cuts_seen, 2, IN_MAIN }, { income, 64, IN_MAIN },                      /* (since version 2, as the next one since version 3 one since 4 and so on, cuts_seen since 9, income since 10: new ones go at the end, and an old game is read without them) */
};
#define NBLOCKS (sizeof(list) / sizeof(list[0]))
#define CHUNK REC_SIZE                  /* pieces go by way of rec: no colony is open */

static uint16_t sum_a, sum_b;

static void add_up(const uint8_t *p, uint16_t n)
{
    while (n--) {
        sum_a += *p++;
        sum_b += sum_a;
    }
}

#define SAVE 0
#define CHECK 1                         /* read it all, change nothing */
#define TAKE 2

static uint8_t pass(uint8_t what)       /* the blocks and the check sum: 0 when something is wrong */
{
    static uint8_t k, n, blocks;
    static uint16_t off, left;
    static uint8_t *p;
    const struct block *b;

    sum_a = sum_b = 0;
    add_up(head, DISK_HEAD);
    blocks = NBLOCKS - (SAVE_VERSION - head[4]);        /* (each version added one) */
    for (k = 0; k < blocks; k++) {
        b = list + k;
        off = (uint16_t)b->at;
        p = b->at;
        for (left = b->len; left; left -= n) {
            n = left > CHUNK ? CHUNK : left;
            if (what == SAVE) {
                if (b->where == IN_MAIN || b->where == IN_D || b->where == IN_J)
                    if (b->where == IN_J)
                        j_copy(rec, p, n);
                    else
                        d_copy(rec, p, n);
                else
                    plat_peek(b->where == IN_RECS ? REC_PAGE : REGION_PAGE, off, rec, n);
                add_up(rec, n);
                if (!plat_file_write(rec, n))
                    return 0;
            } else {
                if (!plat_file_read(rec, n))
                    return 0;
                add_up(rec, n);
                if (what == TAKE) {
                    if (b->where == IN_MAIN || b->where == IN_D || b->where == IN_J)
                        if (b->where == IN_J)
                            j_copy(p, rec, n);
                        else
                            d_copy(p, rec, n);
                    else
                        plat_poke(b->where == IN_RECS ? REC_PAGE : REGION_PAGE, off, rec, n);
                }
            }
            p += n;
            off += n;
        }
    }
    rec[0] = sum_a;
    rec[1] = sum_a >> 8;
    rec[2] = sum_b;
    rec[3] = sum_b >> 8;
    if (what == SAVE)
        return plat_file_write(rec, 4);
    return plat_file_read(rec + 4, 4) && rec[0] == rec[4] && rec[1] == rec[5] && rec[2] == rec[6] && rec[3] == rec[7];
}

static uint8_t open_slot(uint8_t slot)                  /* to read, as far as the state: 0 when there is no game of this version and map */
{
    if (!plat_file_open(slot, 0))
        return 0;
    if (plat_file_read(head, DISK_HEAD) && head[0] == 'C' && head[1] == 'O' && head[2] == 'L' && head[3] == 'N' && head[4] && head[4] <= SAVE_VERSION && head[6] == (SCENARIO_SIG & 255) && head[7] == SCENARIO_SIG >> 8)
        return 1;
    plat_file_close(0);
    return 0;
}

static uint8_t save_game(uint8_t slot)
{
    static uint8_t ok;

    head[0] = 'C';
    head[1] = 'O';
    head[2] = 'L';
    head[3] = 'N';
    head[4] = SAVE_VERSION;
    head[5] = turn;
    head[6] = SCENARIO_SIG & 255;
    head[7] = SCENARIO_SIG >> 8;
    if (!plat_file_open(slot, 1))
        return FAILED;
    ok = plat_file_write(head, DISK_HEAD) && pass(SAVE);
    return plat_file_close(ok) && ok ? SAVED : FAILED;  /* (the old game in the slot goes only when the new one is complete) */
}

static uint8_t load_game(uint8_t slot)
{
    static uint8_t ok;

    if (!open_slot(slot))
        return NO_GAME;
    ok = pass(CHECK);
    plat_file_close(0);
    if (!ok || !open_slot(slot))
        return DAMAGED_GAME;
    for (ok = 1; ok < 4; ok++)                          /* (what a game of version 1 does not say) */
        purse[ok] = 0;
    cause_start();                                      /* (nor one of version 2, */
    burned = 0;                                         /* nor of version 3, */
    if (head[4] < 5)                                    /* nor of version 4, where all could be seen) */
        memset(seen_bits, 255, BITS);
    memset(tribe_foe, 0, 9);                            /* (nor one of version 5) */
    no_orders();                                        /* (nor of 6) */
    no_setup();                                         /* (nor of 7) */
    cuts_seen = SCENARIO_CUTS;                          /* (nor of 9) */
    memset(income, 0, 64);                              /* (nor of 10) */
    sailing = 0;
    ok = pass(TAKE);
    plat_file_close(0);
    if (head[4] < 8)                                    /* (its first towns are the scenario's) */
        for (head[0] = 0; head[0] < nc0; head[0]++)
            town_name[head[0]] = head[0];
    name_nations();
    title = 0;
    uncharted = 1;
    return ok ? 0 : BROKEN;                             /* (it was whole a moment ago: the card is failing) */
}

void open_disk(void) __banked
{
    uint8_t s;

    for (s = 0; s < SLOTS; s++) {
        slot_turn[s] = 0;
        if (open_slot(s)) {
            slot_turn[s] = head[5];
            plat_file_close(0);
        }
    }
    disk = MENU;
    disk_pick = 0;
}

void disk_key(uint16_t keys) __banked
{
    if (disk == MESSAGE) {
        if (keys & (KEY_BUILD | KEY_OPEN) && disk_said != BROKEN)
            disk = 0;
        return;
    }
    if (keys & (DIR_S | DIR_N))
        do {
            if (keys & DIR_S)
                disk_pick = disk_pick == 2 * SLOTS ? 0 : disk_pick + 1;
            else
                disk_pick = disk_pick ? disk_pick - 1 : 2 * SLOTS;
        } while (title && disk_pick && disk_pick <= SLOTS);         /* (at the title there is nothing to save) */
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        disk_said = !disk_pick ? 0 : disk_pick <= SLOTS ? save_game(disk_pick - 1) : load_game(disk_pick - 1 - SLOTS);
        disk = disk_said ? MESSAGE : 0;
        news = 0;
    }
}

static void slot_line(uint8_t row, const char *a, uint8_t slot, uint8_t paper)
{
    small_line(row, a, paper);
    para_num(slot);
    if (slot_turn[slot - 1]) {
        para_add(": turn ");
        para_num(slot_turn[slot - 1]);
    } else
        para_add(": empty");
    small_end();
}

void disk_hint(void) __banked { para_text(23, "S:save B:score G:powers Esc:back"); }

static const char *const said_word[5] = { "The game is saved.", "The card cannot be written.", "Nothing is saved there.", "That saved game is damaged.", "The card failed: start again." };

void draw_disk(void) __banked
{
    uint8_t i;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    para_text(0, "Save and load");
    if (disk == MESSAGE) {
        para(4);
        para_add(said_word[disk_said - 1]);
        if (disk_said == FAILED) {
            para_add("  (Error ");
            para_num(file_error);
            para_add(")");
        }
        para_end();
        if (disk_said != BROKEN)
            para_text(23, go_hint);
        return;
    }
    small_line(3, title ? "Back" : "Back to the map", disk_pick ? BG_HEAD : GOLD);
    small_end();
    for (i = 1; i <= SLOTS; i++) {
        if (!title)
            slot_line(5 + 2 * i, "Save in ", i, disk_pick == i ? GOLD : BG_HEAD);
        slot_line(6 + 2 * SLOTS + 2 * i, "Load ", i, disk_pick == i + SLOTS ? GOLD : BG_HEAD);
    }
    para_text(23, choose_hint);
}
