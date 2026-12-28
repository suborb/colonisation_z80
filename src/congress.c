/* The Continental Congress: liberty bells elect founding fathers.  The rules and where they come from are in tools/congress.py: tools/play_check.py compares this with it.
   The first part is in the main code, the rest in code bank C (bank 23): call it through IN_CODE_C, and call nothing in the other two banks from here. */
#pragma constseg BANK_23
#include "game.h"
#include "congress.h"

uint8_t father_bits[4];
int16_t liberty;
uint16_t freedom;
uint8_t next_father, joined, choosing, pick, in_congress;
static uint8_t cand[NCAT], ncand;                       /* who can be chosen now */

uint8_t has_father(uint8_t f) { return father_bits[f >> 3] >> (f & 7) & 1; }

/* a father's name, for the status line: only from code bank B, which is put back */
uint8_t put_father(char *line, uint8_t pos, uint8_t f)
{
    plat_code(2);
    pos = put_str(line, pos, father_name[f]);
    plat_code(1);
    return pos;
}

#pragma codeseg BANK_23

void congress_start(void)
{
    uint8_t i;

    for (i = 0; i < 4; i++)
        father_bits[i] = fathers0[i];
    liberty = LIBERTY0;
    next_father = NEXT_FATHER0;
    joined = NO_FATHER;
}

void freedom_level(void)                                /* the bells the next father costs */
{
    uint8_t f, n = 0;
    uint16_t v = (DIFFICULTY * 2 + 6) * 8;

    if (turn >= 108)                                    /* from 1600 */
        v += v / 2;
    if (rebellion) {                                    /* (those that bring help: tools/revolution.py) */
        freedom = next_father == HELP ? v * HELP_BELLS : MOST_BELLS;          /* (once it has come, they are counted for the score) */
        return;
    }
    for (f = 0; f < NFATHERS; f++)
        n += has_father(f);
    freedom = (n + 1) * v + 1;
    if (!n)
        freedom /= 2;
}

static uint8_t weight(uint8_t f) { return father_weight[2 * f + (turn >= 108)]; }

/* one father from each category that has anybody left for these times */
static void find_candidates(void)
{
    uint8_t cat, f, total;
    int8_t roll;

    ncand = 0;
    for (cat = 0; cat < NCAT; cat++) {
        total = 0;
        for (f = 0; f < NFATHERS; f++)
            if (father_cat[f] == cat && !has_father(f))
                total += weight(f);
        if (!total)
            continue;
        roll = rnd() % total + 1;
        for (f = 0; f < NFATHERS; f++)
            if (father_cat[f] == cat && !has_father(f)) {
                roll -= weight(f);
                if (roll <= 0) {
                    cand[ncand++] = f;
                    break;
                }
            }
    }
}

static void join(uint8_t f)
{
    uint8_t i, k;

    father_bits[f >> 3] |= 1 << (f & 7);
    note(EV_FATHER, f);
    if (f == CORONADO)
        for (k = 0; k < nc; k++)
            see(cx[k], cy[k], 1, SEE_ALL);
    if (f == FUGGER)
        boycott = 0;
    else if (f == JONES)
        new_unit(17, TO_AMERICA, 1, NO_SPECIALTY);
    else if (f == BOLIVAR)
        rebels = rebels > 80 ? 100 : rebels + 20;
    else if (f == BREWSTER) {
        for (i = 0; i < 3; i++)
            if (recruit[i] == 25 || recruit[i] == 26)
                recruit[i] = NO_SPECIALTY;
    } else if (f == LAS_CASAS) {
        for (i = 0; i < nu; i++)
            if (unation[i] == PLAYER && utype[i] == 0 && uspec[i] == 27)
                uspec[i] = NO_SPECIALTY;
    }
    if (f != LA_SALLE && f != LAS_CASAS)
        return;
    for (k = 0; k < nc; k++) {
        if (cnation[k] != PLAYER)
            continue;
        load_colony(k);
        if (f == LA_SALLE) {
            if (rec[R_POP] >= 3)
                rec[R_BLD] |= 1;                        /* the stockade */
        } else
            for (i = 0; i < rec[R_POP]; i++)
                if (rec[R_FOLK + 1 + 2 * i] == 27)
                    rec[R_FOLK + 1 + 2 * i] = NO_SPECIALTY;
        save_colony();
    }
}

void congress_turn(void)                                /* after the colonies' turn */
{
    if (rebellion)
        return;
    if (joined != NO_FATHER) {
        join(joined);
        joined = NO_FATHER;
    }
    if (next_father == NO_FATHER) {
        find_candidates();
        if (ncand) {
            choosing |= CHOOSE_FATHER;
            pick = 0;
        }
    }
}

/* ---- the Congress screen: a question (choosing), or a look at who sits there ---- */
void line_of(uint8_t row, const char *text, uint8_t at, uint8_t paper)
{
    char line[32];

    blank(line, 32);
    put_str(line, at, text);
    show_on(0, row, line, 32, BLACK, paper);
}

/* what a father does; '*' first: there is nothing for him to change in this game yet */
static void effect(uint8_t row, uint8_t f, uint8_t paper)
{
    const char *p = father_effect[f];

    if (*p == '*')
        line_of(row, "(nothing to do here yet)", 3, paper);
    else
        line_of(row, p, 1, paper);
}

void draw_congress(void)
{
    char line[32];
    uint8_t i, p, row, paper;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    if (choosing == CHOOSE_EMIGRANT) {
        line_of(1, fountain ? "Fountain of Youth: who comes?" : "Unrest at home: who emigrates?", 1, BG_HEAD);
        for (i = 0; i < 3; i++) {
            art_person(8, 32 + 24 * i, recruit[i]);
            blank(line, 32);
            put_str(line, 1, recruit[i] == NO_SPECIALTY ? "Colonist" : job_name[recruit[i]]);
            show_on(3, 5 + 3 * i, line, 29, BLACK, i == pick ? GOLD : BG_HEAD);
        }
        return;
    }
    line_of(0, "The Continental Congress", 1, BG_HEAD);
    freedom_level();
    blank(line, 32);
    p = put_str(line, 1, "Liberty bells ");
    p = put_num(line, p, liberty);
    p = put_str(line, p, " of ");
    put_num(line, p, freedom);
    show_on(0, 1, line, 32, BLACK, BG_HEAD);
    if (choosing) {
        line_of(3, "Who shall join next?", 1, BG_HEAD);
        for (i = 0; i < ncand; i++) {
            row = 5 + 3 * i;
            paper = i == pick ? GOLD : BG_HEAD;
            blank(line, 32);
            put_str(line, 1, father_name[cand[i]]);
            put_str(line, 23, cat_name[father_cat[cand[i]]]);
            show_on(0, row, line, 32, BLACK, paper);
            effect(row + 1, cand[i], paper);
        }
        line_of(22, "W, X: choose    B: appoint", 1, BG_HEAD);
        return;
    }
    if (next_father != NO_FATHER) {
        blank(line, 32);
        p = put_str(line, 1, "Next: ");
        put_str(line, p, father_name[next_father]);
        show_on(0, 2, line, 32, BLACK, BG_HEAD);
    }
    row = 4;
    for (i = 0; i < NFATHERS && row < 24; i++)
        if (has_father(i))
            line_of(row++, father_name[i], 1, BG_HEAD);
    if (row == 4)
        line_of(row, "Nobody has joined yet", 1, BG_HEAD);
}

/* a key while there is a question: returns the emigrant chosen (0-2; the caller sends for him), else 255 */
uint8_t congress_key(uint16_t keys)
{
    uint8_t n = choosing & CHOOSE_FATHER ? ncand : 3, i = 255;

    if (keys & DIR_S)
        pick = pick == n - 1 ? 0 : pick + 1;
    else if (keys & DIR_N)
        pick = pick ? pick - 1 : n - 1;
    else if (keys & (KEY_BUILD | KEY_OPEN)) {
        if (choosing & CHOOSE_FATHER) {
            next_father = cand[pick];
            choosing &= CHOOSE_EMIGRANT;
        } else {
            i = pick;
            choosing = 0;
        }
        pick = 0;
    }
    return i;
}
