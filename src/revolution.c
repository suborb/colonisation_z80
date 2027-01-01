/* The War of Independence: the King's army, the declaration, his landings, help from another power, and how it ends.  The rules and where they come from are in tools/revolution.py: tools/play_check.py compares this with it.
   In code bank G (bank 35).  Its variables are in the main memory, as the other banks ask about them. */
#include <string.h>
#include "game.h"
#include "texts.h"

uint8_t cause[CAUSE], aid[AID], declaring;

void cause_start(void)                                  /* also for a saved game from before there was a war */
{
    rebellion = NOT_YET;
    going = 1;
    levy = 0;
    crown[0] = crown[1] = crown[2] = crown[3] = crown[4] = 0;
    force[0] = FORCE_0;
    force[1] = FORCE_1;
    force[2] = FORCE_2;
    force[3] = FORCE_3;
}

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#include "war_tab.h"

#define MAN_O_WAR 18
#define PATROL 4                        /* so many men-o-war stay here */
#define NONE 255

uint8_t w_pick;

static uint8_t port(uint8_t k) { return cnation[k] == PLAYER && coastal(cx[k], cy[k]); }

static uint8_t biggest_port(void)                       /* the first of equals; NONE when there is none */
{
    static uint8_t k, best;

    best = NONE;
    for (k = 0; k < nc; k++)
        if (port(k) && (best == NONE || cpop[k] > cpop[best]))
            best = k;
    return best;
}

static uint8_t to_land(void) { return force[0] + force[1] + force[2]; }

uint8_t ready(void) __banked { return !rebellion && rebels >= MAJORITY && biggest_port() != NONE; }

/* ---- the declaration ---- */
static void declare(void)
{
    static uint8_t i;

    rebellion = AT_WAR;
    levy = 0;                                           /* (rally.c sets it on the first turn) */
    tax = 0;
    boycott = 0;
    liberty = 0;
    next_father = HELP;
    find_allies();
    tell_tale(TALE_CONSIDER, ALLY, 255);
    for (i = 0; i < 3; i++) {                           /* (the pairs of powers with the player) */
        pact[i] = PEACE;
        pact_until[i] = NEVER;
    }
    for (i = 0; i < nu; i++)
        if (unation[i] && unation[i] < 4)               /* the other powers' people go home: they stay out of it */
            lose_unit(i);
        else if (unation[i] == PLAYER && ux[i] >= OFF_MAP)
            lose_unit(i);
}

uint8_t declare_key(uint16_t keys) __banked                      /* 1: it is war, and the turn ends */
{
    if (keys & (DIR_N | DIR_S))
        w_pick ^= 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        declaring = 0;
        if (w_pick) {
            cut(CUT_FREEDOM);
            declare();
            return 1;
        }
    }
    return 0;
}

void ask_liberty(void) __banked
{
    declaring = 1;
    w_pick = 0;
}

/* ---- a turn of the war ---- */
static void word_of(uint8_t kind, uint8_t k)
{
    ev_count++;
    if (kind > ev_kind) {
        ev_kind = kind;
        ev_col = k;
    }
}

static uint8_t arrive(uint8_t kind, uint8_t x, uint8_t y)
{
    static uint8_t i;

    i = new_unit(kind, x, y, NO_SPECIALTY) - 1;
    unation[i] = KING;
    umoves[i] = 0;
    return i;
}

static uint8_t invade(uint8_t k)                        /* a wave near town k: 0 when there is no place for it */
{
    static uint8_t at, landed, tries, x, y, kind;

    at = rnd() % 25;
    landed = 0;
    for (tries = 0; landed < 6 && tries < 25 && to_land() && free_slot() < WAR_ROOM; tries++) {
        if (++at == 25)
            at = 0;
        x = cx[k] - 2 + at % 5;
        y = cy[k] - 2 + at / 5;
        if (x < 1 || x > MAP_W - 2 || y < 1 || y > MAP_H - 2 || is_water_sq(terrain_map[(uint16_t)y * MAP_W + x]) || !coastal(x, y) || blocked_for(KING, x, y))
            continue;
        kind = war_wave[landed];
        while (!force[kind])
            if (++kind == 3)
                kind = 0;
        force[kind]--;
        arrive(war_force[kind], x, y);
        landed++;
        tries = 255;                                    /* (0 again, when the loop has counted it) */
    }
    if (!landed)
        return 0;
    for (at = 0; at < 8 && free_slot() < MAXU; at++) {
        x = cx[k] + DX[at];
        y = cy[k] + DY[at];
        if (bit(ocean_bits, (uint16_t)y * MAP_W + x) && !blocked_for(KING, x, y)) {
            force[3]--;
            fort_fire(arrive(MAN_O_WAR, x, y));
            break;
        }
    }
    word_of(EV_INVASION, k);
    return 1;
}

void revolution_turn(void) __banked                              /* after the rivals' ships */
{
    static uint8_t i, k, here;

    if (!rebellion)                                     /* (his army before the war: army.c) */
        return;
    if (joined == HELP) {
        joined = NONE;
        tell_tale(TALE_JOINS, ALLY, biggest_port());
    }
    help_lands();
    here = 0;                                           /* men-o-war go back: those not needed here, and one when all are here and there are more men to bring */
    for (i = 0; i < nu; i++)
        if (unation[i] == KING && utype[i] == MAN_O_WAR && (++here > PATROL || (!force[3] && to_land()))) {
            lose_unit(i);
            force[3]++;
        }
    if (TICK & 1 && force[3] && to_land()) {
        k = rnd() % nc;
        for (i = 0; i < nc; i++) {
            if (port(k) && invade(k))
                break;
            if (++k == nc)
                k = 0;
        }
    }
}

static uint8_t count_king(uint8_t ships)
{
    static uint8_t i, n;

    n = 0;
    for (i = 0; i < nu; i++)
        if (unation[i] == KING && (utype[i] == MAN_O_WAR) == ships)
            n++;
    return n;
}

void tide(void) __banked                                         /* how the war stands, when everybody has moved */
{
    static uint8_t k;
    static uint16_t ours, his, left;

    if (rebellion != AT_WAR)
        return;
    ours = his = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER)
            ours += cpop[k];
        else if (cnation[k] == KING)
            his += cpop[k];
    left = count_king(0);
    if (force[3] || count_king(1))
        left += to_land();
    if (biggest_port() == NONE || his >= 9 * ours || turn >= WAR_ENDS)
        rebellion = DEFEAT;
    else if (!his && 2 * left < levy)
        rebellion = VICTORY;
    else
        return;
    going = 0;
}

/* ---- the screens ---- */
static uint8_t line;

static void piece(const char *a, uint16_t n, const char *b)             /* words, a number and words */
{
    para_add(a);
    if (n)
        para_num(n);
    else
        para_add("no");
    para_add(b);
}

static void next(void) { line = para_end() + 1; para(line); }

void draw_cause(void) __banked                                   /* on the Congress screen, in peace */
{
    para(4);
    para_add("Rebel Sentiment: ");
    para_num(rebels);
    para_add("%   Tory Sentiment: ");
    para_num(100 - rebels);
    para_add("%");
    para_end();
    if (ready()) {
        para_width = 38;                                /* (beside the father) */
        small_line(22, "T: declare independence", GOLD);
        small_end();
        return;
    }
    para(5);
    piece("Independence requires ", MAJORITY, "% Rebel Sentiment and a port.");
    para_end();
}

void draw_war(void) __banked                                     /* in its place, at war */
{
    planks();
    para_text(0, "The War of Independence");
    speaker(TROOPER);
    line = 3;
    para(line);
    piece("The King's army: ", count_king(0), " units in America, ");
    piece("", to_land(), " still to come, and ");
    piece("", force[3] + count_king(1), " men-o-war.");
    next();
    piece("He gives up when he holds no town and fewer than ", (levy + 1) >> 1, " of his units are left.");
    next();
    piece("We lose if he takes all our ports, or nine tenths of our people, or if there is no end to the war by ", 1850, ".");
    next();
    if (next_father == HELP) {
        para_add(nation_name[ALLY]);
        piece(" may join us, for more liberty bells: ", liberty, " so far");
        piece(" of ", freedom, ".");
    } else {
        para_add(nation_name[ALLY]);
        piece(" is on our side, with ", AID_SHIPS, " more ships to come.");
    }
    next();
    para_add("Ships cannot sail to Europe.  Custom houses sell to smugglers.");
    para_end();
}

void draw_declare(void) __banked
{
    box();
    speaker(TROOPER);
    told_s[0] = country_of(PLAYER);
    para_text(tell(3, T_DECLARE) + 1, "(Ships and people at sea or in Europe will be lost.)");
    para_width = 62;                                    /* (below the portrait) */
    tell_line(13, T_DECLARE, 1, w_pick ? BG_HEAD : GOLD);
    tell_line(15, T_DECLARE, 2, w_pick ? GOLD : BG_HEAD);
    para_text(23, choose_hint);
}

void draw_end(void) __banked
{
    planks();
    speaker(rebellion != 0 ? TROOPER : GENTLEMAN);
    told_s[0] = home_port;
    para(tell(3, rebellion == VICTORY ? T_WINNING : rebellion != 0 ? turn > WAR_ENDS ? T_RETIRING2 : T_LOSING1 : going != 0 ? T_RETIRING : T_LOSENOCOLONIES) + 1);
    para_date(turn);
    para_end();
    para_text(23, "Press Enter for your score");
}
