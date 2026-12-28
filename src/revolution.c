/* The War of Independence: the King's army, the declaration, his landings, help from France, and how it ends.  The rules and where they come from are in tools/revolution.py: tools/play_check.py compares this with it.
   In code bank G (bank 35): call it through IN_CODE_G.  Its variables are in the main memory, as the other banks ask about them. */
#include "game.h"

uint8_t cause[CAUSE], declaring;

void cause_start(void)                                  /* also for a saved game from before there was a war */
{
    rebellion = NOT_YET;
    last_turn = PEACE_ENDS;
    levy = 0;
    force[0] = FORCE_0;
    force[1] = FORCE_1;
    force[2] = FORCE_2;
    force[3] = FORCE_3;
}

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#include "war_tab.h"

#define SOLDIER 1
#define DRAGOON 4
#define CONT_CAVALRY 7
#define CONT_ARMY 9
#define MAN_O_WAR 18
#define VETERAN 21
#define NONE 255

uint8_t w_pick;

void words(uint8_t row, const char *a, uint16_t n, const char *b, const char *c, uint8_t paper);        /* merchant.c, in the same bank */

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

uint8_t ready(void) { return !rebellion && rebels >= MAJORITY && biggest_port() != NONE; }

/* ---- the declaration ---- */
static void declare(void)
{
    static uint8_t i;

    rebellion = AT_WAR;
    last_turn = WAR_ENDS;
    levy = to_land();
    tax = 0;
    boycott = 0;
    liberty = 0;
    next_father = HELP;
    for (i = 0; i < 3; i++) {                           /* (the pairs of powers with the player) */
        pact[i] = PEACE;
        pact_until[i] = 255;
    }
    for (i = 0; i < nu; i++)
        if (unation[i] && unation[i] < 4)               /* the other powers' people go home: they stay out of it */
            sink(i);
        else if (unation[i] == PLAYER) {
            if (ux[i] >= OFF_MAP)
                sink(i);
            else if (uspec[i] == VETERAN && colony_at(ux[i], uy[i]) != NONE) {
                if (utype[i] == SOLDIER)
                    utype[i] = CONT_ARMY;
                else if (utype[i] == DRAGOON)
                    utype[i] = CONT_CAVALRY;
            }
        }
}

uint8_t declare_key(uint16_t keys)                      /* 1: it is war, and the turn ends */
{
    if (keys & (DIR_N | DIR_S))
        w_pick ^= 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        declaring = 0;
        if (w_pick) {
            declare();
            return 1;
        }
    }
    return 0;
}

void ask_liberty(void)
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

static void arrive(uint8_t kind, uint8_t x, uint8_t y)
{
    static uint8_t i;

    i = new_unit(kind, x, y, NO_SPECIALTY) - 1;
    unation[i] = KING;
    umoves[i] = 0;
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
            arrive(MAN_O_WAR, x, y);
            break;
        }
    }
    word_of(EV_INVASION, k);
    return 1;
}

void revolution_turn(void)                              /* after the rivals' ships */
{
    static uint8_t i, k;

    if (!rebellion) {
        if ((turn & 15) == 0)
            force[(turn >> 4) & 3]++;
        return;
    }
    if (joined == HELP) {
        joined = NONE;
        k = biggest_port();
        if (k != NONE) {
            for (i = 0; i < sizeof(war_friends); i++)
                new_unit(war_friends[i], cx[k], cy[k], NO_SPECIALTY);
            word_of(EV_FRIENDS, k);
        }
    }
    for (i = 0; i < nu; i++)                            /* the men-o-war go back for more */
        if (unation[i] == KING && utype[i] == MAN_O_WAR) {
            sink(i);
            force[3]++;
        }
    if (turn & 1 && force[3] && to_land()) {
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

void tide(void)                                         /* how the war stands, when everybody has moved */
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
    last_turn = 0;
}

/* ---- the screens ---- */
static void line(uint8_t row, const char *a) { words(row, a, 0, "", "", BG_HEAD); }

static void count_line(uint8_t row, const char *a, uint16_t n, const char *b)
{
    if (n)
        words(row, a, n, b, "", BG_HEAD);
    else
        words(row, a, 0, "no", b, BG_HEAD);
}

void draw_cause(void)                                   /* on the Congress screen, in peace */
{
    count_line(3, "Independence is for ", rebels, "% of us");
    if (ready())
        words(22, "T: declare our independence!", 0, "", "", GOLD);
    else
        count_line(22, "It needs ", MAJORITY, "%, and a port.");
}

void draw_war(void)                                     /* in its place, at war */
{
    plat_fill(0, 0, 0, 192, BG_HEAD);
    line(0, "The War of Independence");
    line(2, "The King's army:");
    count_line(3, " ", count_king(0), " units in America");
    count_line(4, " ", to_land(), " still to come");
    count_line(5, " ", force[3] + count_king(1), " men-o-war");
    line(7, "He gives up when he holds no");
    count_line(8, "town and fewer than ", (levy + 1) >> 1, " are");
    line(9, "left.  We lose if he takes all");
    line(10, "our ports, or nine tenths of");
    count_line(11, "our people, or by turn ", WAR_ENDS, ".");
    if (next_father == HELP) {
        line(13, "France may join us, for more");
        count_line(14, "liberty bells: ", liberty, " so far");
        count_line(15, "of ", freedom, ".");
    } else
        line(13, "France is on our side.");
    line(17, "Ships cannot sail to Europe.");
    line(18, "Custom houses sell to smugglers");
}

void draw_declare(void)
{
    plat_fill(0, 0, 0, 192, BG_HEAD);
    line(1, "Shall we declare our");
    words(2, "independence from ", 0, nation_name[PLAYER], "?", BG_HEAD);
    line(4, "This ends our turn, and puts us");
    line(5, "at war with our King!  Ships");
    line(6, "and people at sea or in Europe");
    line(7, "will be lost.");
    words(10, " Never!  That would be treason!", 0, "", "", w_pick ? BG_HEAD : GOLD);
    line(11, " God save the King!");
    words(13, " Yes!  Give me liberty or give", 0, "", "", w_pick ? GOLD : BG_HEAD);
    line(14, " me death!");
    line(23, "W, X: choose    B: do it");
}

void draw_end(void)
{
    static uint8_t k;
    static uint16_t pop;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    if (rebellion == VICTORY) {
        line(2, "We have won our independence!");
        line(5, "The King's army surrenders in a");
        line(6, "brief ceremony, and Parliament");
        line(7, "votes to accept it.");
        line(9, "The Continental Congress names");
        line(10, "you the first President of the");
        line(11, "United States of America!");
    } else {
        line(2, "The war is lost.");
        line(5, "The Continental Congress takes");
        line(6, "the King's terms.  His army");
        line(7, "occupies the colonies, and you");
        line(8, "escape into exile.");
    }
    pop = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER)
            pop += cpop[k];
    count_line(14, "Your people: ", pop, "");
    count_line(15, "The year: ", turn <= 108 ? 1491 + turn : 1600 + (turn - 109) / 2, "");
}
