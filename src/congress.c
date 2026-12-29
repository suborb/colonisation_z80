/* The Continental Congress: liberty bells elect founding fathers.  The rules and where they come from are in tools/congress.py: tools/play_check.py compares this with it.
   The first part is in the main code, the rest in code bank C (bank 23). */
#pragma constseg BANK_23
#include "game.h"
#include "congress.h"
#include "texts.h"

uint8_t father_bits[4];
int16_t liberty;
uint16_t freedom;
uint8_t next_father, joined, choosing, pick, in_congress;
static uint8_t cand[NCAT], ncand;                       /* who can be chosen now */

uint8_t has_father(uint8_t f) { return father_bits[f >> 3] >> (f & 7) & 1; }

#pragma codeseg BANK_23

void congress_start(void) __banked
{
    uint8_t i;

    for (i = 0; i < 4; i++)
        father_bits[i] = fathers0[i];
    liberty = LIBERTY0;
    next_father = NEXT_FATHER0;
    joined = NO_FATHER;
}

void freedom_level(void) __banked                                /* the bells the next father costs */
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

void congress_turn(void) __banked                                /* after the colonies' turn */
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
static uint8_t second(uint8_t n)                       /* the father who is 16 after the n-th in the Congress */
{
    uint8_t i;

    n += 16;
    for (i = 0; i < NFATHERS; i++)
        if (has_father(i) && !n--)
            return i;
    return NO_FATHER;
}

static void draw_emigrants(void)
{
    uint8_t i, row;

    box();
    speaker(fountain ? SCOUT_MAN : PRIEST);
    para_text(0, fountain ? "Fountain of Youth" : "Unrest at home");
    told_s[0] = home_port;
    told_s[1] = country_of(PLAYER);
    tell(3, fountain ? T_LOSTCITY0 : T_RECRUITCHOOSE);
    for (i = 0; i < 3; i++) {
        row = 13 + 3 * i;
        small_line(row, "", i == pick ? GOLD : BG_HEAD);
        para_to(4);
        para_add(recruit[i] == NO_SPECIALTY ? "Colonist" : job_name[recruit[i]]);
        small_end();
        art_person(20, ((para_row - 1) << 3) - 4, recruit[i]);
    }
    para_text(23, choose_hint);
}

void draw_congress(void) __banked
{
    uint8_t i, row, n, paper;
    const char *p;

    if (choosing == CHOOSE_EMIGRANT) {
        draw_emigrants();
        return;
    }
    planks();
    small_letters = 1;
    para_text(0, "The Continental Congress");
    freedom_level();
    para(1);
    para_add("Liberty bells: ");
    para_num(liberty);
    para_add(" of ");
    para_num(freedom);
    para_end();
    if (choosing) {
        speaker(FATHERS + cand[pick]);
        para_text(3, "Who shall join next?");
        for (i = 0; i < ncand; i++) {
            row = 5 + 3 * i;
            paper = i == pick ? GOLD : BG_HEAD;
            small_line(row, father_name[cand[i]], paper);
            para_to(24);
            para_add(cat_name[father_cat[cand[i]]]);
            small_end();
            p = father_effect[cand[i]];                 /* ('*' first: there is nothing for him to change in this game yet) */
            small_line(row + 1, *p == '*' ? "(nothing to do here yet)" : p, paper);
            small_end();
        }
        para_text(23, choose_hint);
        return;
    }
    n = 0;
    for (i = 0; i < NFATHERS; i++)
        n += has_father(i);
    if (next_father < NFATHERS) {
        if (n <= 16)                                    /* (else the list needs his place) */
            speaker(FATHERS + next_father);
        para(2);
        para_add("Next: ");
        para_add(father_name[next_father]);
        para_end();
    }
    para_width = 62;
    if (!n)
        para_text(5, "Nobody has joined yet.");
    n = 0;
    for (i = 0; i < NFATHERS; i++)                      /* in a second column when there are many */
        if (has_father(i)) {
            if (n < 16) {
                para(5 + n);
                para_add(father_name[i]);
                if (n + 16 < 25) {
                    row = second(n);
                    if (row != NO_FATHER) {
                        para_to(30);
                        para_add(father_name[row]);
                    }
                }
                para_end();
            }
            n++;
        }
}

/* a key while there is a question: returns the emigrant chosen (0-2; the caller sends for him), else 255 */
uint8_t congress_key(uint16_t keys) __banked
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

/* a father's name, for the status line */
uint8_t put_father(char *line, uint8_t pos, uint8_t f) __banked
{
    return put_str(line, pos, father_name[f]);
}
