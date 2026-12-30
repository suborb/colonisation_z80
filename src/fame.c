/* Names that the player gives (himself, the land, his towns), and the end of a game: the picture of a won war, the hall of fame, retiring.  They come up over whatever is on the screen, one after the
   other, when their bit of `naming` is set (game.h); ui.c gives them the keys.  In code bank M (bank 41), with score.c. */
#include <string.h>
#include "game.h"
#include "saves.h"
#include "texts.h"

char name_line[24];                                                 /* (plat_peek() cannot write into this bank) */

#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41

extern const char *const land_name[4], *const leader_name[4];                            /* score_tab.h, in score.c */
extern uint16_t s_total, s_rating;
void count_score(void);

/* ---- names ---- */
static uint8_t what, fresh, long_, at_row, edited;                  /* which bit; the first letter takes the old name's place */

void forget_names(void) __banked
{
    static uint16_t at;

    memset(name_line, 0, 24);
    for (at = 0; at < NAMES_LEN; at += 8)
        plat_poke(REGION_PAGE, NAMES_AT + at, (uint8_t *)name_line, 8);
}

static void get_name(uint8_t which)                                 /* into name_line */
{
    if (which == N_TOWN) {
        name_line[put_colony_name(name_line, 0, name_col)] = 0;
        return;
    }
    plat_peek(REGION_PAGE, which == N_LEADER ? LEADER_AT : COUNTRY_AT, (uint8_t *)name_line, 24);
    if (!name_line[0])
        strcpy(name_line, which == N_LEADER ? leader_name[REALM] : land_name[REALM]);
}

static void ask(void)
{
    static uint8_t row;

    box();
    if (what == N_LEADER) {
        para(1);
        para_add("What is your name, Your Excellency?");
        row = para_end();
    } else
        row = tell(1, what == N_LAND ? T_LANDHO : open_col == 255 ? T_COLONY : T_RENAMECOLONY);
    small_line(row + 1, name_line, GOLD);
    small_end();
    para_text(23, "Type a name, then press Enter");
}

static void show_name(void)
{
    static uint8_t x, i;

    wood_line(7, at_row, 45, 1, GOLD);
    x = 28;
    for (i = 0; name_line[i]; i++)
        x = wood_put(x, at_row, name_line[i], BLACK);
    plat_fill(x, (at_row << 3) + 7, 5, 1, BLACK);
}

static void begin_name(void)
{
    get_name(what);
    long_ = what == N_TOWN ? TOWN_LONG - 1 : 23;
    fresh = 1;
    edited = 0;
    gold_top = 255;
    box_begin();
    do
        ask();
    while (box_again());
    ask();
    box_done();
    at_row = gold_top;
    show_name();
}

static uint8_t type(uint8_t key)
{
    static uint8_t n;

    n = strlen(name_line);
    if (key == K_ENTER || key == K_ESC) {
        while (n && name_line[n - 1] == ' ')
            name_line[--n] = 0;
        if (edited && n && key == K_ENTER)
            plat_poke(REGION_PAGE, what == N_LEADER ? LEADER_AT : what == N_LAND ? COUNTRY_AT : TOWN_NAMES + TOWN_LONG * name_col, (uint8_t *)name_line, long_ + 1);
        return 1;
    }
    if (key == K_DELETE || key == K_LEFT) {
        if (n)
            name_line[n - 1] = 0;
    } else {
        if (key == (SYM | '7'))                                     /* (the apostrophe, the full stop and the hyphen of the keyboard) */
            key = '\'';
        if (key == (SYM | 'm'))
            key = '.';
        if (key == (SYM | 'j'))
            key = '-';
        if (key < ' ' || key > 'z')
            return 0;
        if (fresh)
            n = 0;
        if (n >= long_)
            return 0;
        if (key >= 'a' && (!n || name_line[n - 1] == ' '))          /* a capital begins each word */
            key -= 32;
        name_line[n] = key;
        name_line[n + 1] = 0;
    }
    fresh = 0;
    edited = 1;
    show_name();
    return 0;
}

/* ---- the hall of fame: a file beside the saved games.  A line with "HALL", then the best ones: the name, his nation, the difficulty, what he became, the score, the rating, the turn ---- */
#define FAMOUS 5
#define ENTRY HALL_ENTRY
#define E_NATION 24
#define E_LEVEL 25
#define E_RANK 26                       /* (above it the turn's high byte) */
#define E_SCORE 27
#define E_RATING 29
#define E_TURN 31
static uint8_t mine;                                                /* his place, or 255 */

static uint16_t word(const uint8_t *p) { return p[0] | (uint16_t)p[1] << 8; }

static uint8_t hall[FAMOUS * ENTRY];

static void read_hall(void)                                         /* through rec, for the file's calls are in another bank and cannot reach this one: no town is open */
{
    static uint8_t i;

    memset(hall, 0, FAMOUS * ENTRY);
    if (!hall_file(HALL_OPEN))
        return;
    if (hall_file(HALL_READ) && rec[0] == 'H' && rec[1] == 'A' && rec[2] == 'L' && rec[3] == 'L')
        for (i = 0; i < FAMOUS && hall_file(HALL_READ); i++)
            if (rec[E_NATION] < 4 && (rec[E_RANK] & 15) < 3) {             /* (a damaged file) */
                memcpy(hall + ENTRY * i, rec, ENTRY);
                hall[ENTRY * i + E_NATION - 1] = 0;
            }
    hall_file(HALL_CLOSE);
}

static void enter_hall(void)
{
    static uint8_t *p;
    static uint8_t i, ok;

    count_score();
    get_name(N_LEADER);
    read_hall();
    p = hall;
    for (i = 0; i < FAMOUS && p[0] && word(p + E_RATING) >= s_rating; i++)
        p += ENTRY;
    if (i == FAMOUS)
        return;
    mine = i;
    if (i != FAMOUS - 1)
        memmove(p + ENTRY, p, ENTRY * (FAMOUS - 1 - i));
    memcpy(p, name_line, 24);
    p[E_NATION] = REALM;
    p[E_LEVEL] = DIFFICULTY;
    p[E_RANK] = 0;
    if (rebellion)
        p[E_RANK] = 1;
    if (rebellion == VICTORY)
        p[E_RANK] = 2;
    p[E_SCORE] = s_total;
    p[E_SCORE + 1] = s_total >> 8;
    p[E_RATING] = s_rating;
    p[E_RATING + 1] = s_rating >> 8;
    p[E_TURN] = turn;
    p[E_RANK] |= turn >> 8 << 4;
    if (!hall_file(HALL_CREATE))
        return;
    memset(rec, 0, ENTRY);
    memcpy(rec, "HALL", 4);
    ok = hall_file(HALL_WRITE);
    for (i = 0; i < FAMOUS && ok; i++) {
        memcpy(rec, hall + ENTRY * i, ENTRY);
        ok = hall_file(HALL_WRITE);
    }
    hall_file(ok ? HALL_KEEP : HALL_CLOSE);
}

static const char *const rank_word[3] = { "Leader", "General, Continental Army", "President" };

static void draw_hall(void)
{
    static const uint8_t *p;
    static uint8_t i, row, y;

    planks();
    para_text(0, "COLONIZATION HALL OF FAME");
    p = hall;
    row = 3;
    for (i = 0; i < FAMOUS; i++) {
        if (p[0]) {
            small_line(row, (const char *)p, i == mine ? GOLD : BG_HEAD);
            para_add(",  ");
            para_add(rank_word[p[E_RANK] & 15]);
            small_end();
            para(row + 1);
            para_to(4);
            para_add(power_name[p[E_NATION]]);
            para_add(",  ");
            para_date(p[E_TURN] | (uint16_t)(p[E_RANK] >> 4) << 8);
            para_to(30);
            para_add("Score ");
            para_num(word(p + E_SCORE));
            para_to(46);
            para_add("Rating ");
            para_num(word(p + E_RATING));
            para_add("%");
            para_end();
        }
        p += ENTRY;
        row += 4;
    }
    if (!hall[0])
        para_text(5, "Nobody has won fame in the New World yet.");
    para_text(23, go_hint);
}

/* ---- one after the other ---- */
uint8_t name_key(uint8_t key) __banked
{
    if (!key) {
        for (what = 1; !(naming & what); what += what)
            ;
        if (what & N_NAMES) {
            begin_name();
            return 0;
        }
        mine = 255;
        if (what == N_WON)
            full_picture(1);
        else if (what == N_RETIRES)
            draw_score();
        else {
            if (what == N_OVER)
                enter_hall();
            else
                read_hall();
            draw_hall();
        }
        box_up = 0;
        return 0;
    }
    if (what & N_NAMES) {
        if (key == A_CLICK || !type(key))
            return 0;
    } else if (key != K_ENTER && key != K_ESC && key != ' ' && key != A_CLICK)
        return 0;
    naming &= ~what;
    if (what == N_RETIRES)
        naming = N_OVER;
    return what == N_OVER ? 2 : 1;
}
