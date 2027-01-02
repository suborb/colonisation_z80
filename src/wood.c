/* The wood behind the menus and the messages, and the Amiga game's own letters on it (tools/letters.py makes both from its files).  TABLE (the Amiga's program): WoodTile, 32 x 24, is laid over the whole
   screen behind the start and the score (its hunks 54 and 76) and fills every box that asks or tells (hunk 14), whose text is in the font "fontintr", or in a smaller one when it is too tall for the screen.
   What asks or tells in the middle of the game is in such a box over the map (or the town), as high as its text and its portrait; the rest has the screen to itself.
   PORT: a box is always 224 pixels wide; the letters are white with a shadow; the small ones are our own; the last line says which keys there are.
   A paragraph (game.c: para() and para_add()) is laid out here: on the wood by the letters' widths, elsewhere (the map's last lines, a town, Europe, the woodcuts) by columns of four pixels.
   In code bank G (bank 35), after target/zxn/letters.asm. */
#include "plat.h"
#include "game.h"
#include "art_ids.h"
#include "atlas.h"
#include "combat.h"

uint8_t wooden, picking, small_letters, boxed, box_bare, box_up, box_x, box_y, box_rows;

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35
#include "letters.h"
#include "leaf.h"

#define TAB 1                           /* in para_line: the next byte is the column to go on at, + 128 */
#define TILE_W 32                       /* and three rows of characters high */

#define STRESS '{'                      /* in a text: what stands out begins, or ends */
static uint8_t bright;
static uint16_t line_w;                 /* on the wood: how wide the line is until now */

#ifndef AQPLUS
static void boards(uint8_t y, const uint8_t *tile)       /* a row of tiles */
{
    static uint8_t x;

    x = 0;
    do {
        plat_blit(x, y, tile);
        x += TILE_W;
    } while (x);
}
#endif

void planks(void) __banked                              /* a new screen, all wood */
{
    static uint8_t y;

    wooden = 1;
    small_letters = box_up = 0;
    if (picking)
        return;
    plat_panel(0);
#ifdef AQPLUS
    all_wood();
#else
    for (y = 0; y < 192; y += 24)
        boards(y, art_size(ART_WOOD) - 3);
#endif
}

void full_picture(uint8_t n) __banked
{
    wooden = 1;
    small_letters = 0;
    plat_panel(0);
    if (!plat_screen(n))
        planks();
}

static uint8_t tile[5];                 /* ART_WOOD's descriptor, for a part of it (plat_blit() reads it while this bank is there) */
static uint16_t tile_at;

static void piece(uint8_t x, uint8_t y, uint8_t from, uint8_t w)         /* w pixels of a row's wood, from pixel `from` of its tile on */
{
    static uint8_t i;
    static uint16_t at;

    at = tile_at + from;
    tile[3] = w;
    tile[4] = w == TILE_W ? 8 : 1;                      /* (a narrower one is a line at a time) */
    for (i = 0; i < 8; i += tile[4]) {
        tile[1] = at;
        tile[2] = at >> 8;
        plat_blit(x, y + i, tile);
        at += TILE_W;
    }
}

static void board(uint8_t left, uint8_t x, uint8_t row, uint8_t wide)         /* the wood of one row of characters, `wide` pixels (0: 256) from x on; the tiles begin at `left` */
{
    static uint8_t i, w, from;
    static const uint8_t *p;

    p = art_size(ART_WOOD) - 3;
    tile[0] = p[0];
    tile_at = (p[1] | (uint16_t)p[2] << 8) + ((uint16_t)(row % 3) << 8);        /* (8 lines of 32) */
    i = 0;
    plat_unwrite(x, row, wide);                                                 /* (a narrow piece is a line at a time, which leaves the letters) */
    do {
        from = (uint8_t)(x + i - left) & (TILE_W - 1);
        w = TILE_W - from;
        if (wide && w > (uint8_t)(wide - i))
            w = wide - i;
        piece(x + i, row << 3, from, w);
        i += w;
    } while (i != wide);
}

/* ---- the same page again, when only the choice on it has moved (picking): the wood stays, and so does a line that is the same as before; without this the page flickers ---- */
static uint16_t row_sum[24];            /* what each row says */

/* ---- the boxes ---- */
#define BOX_LEFT 16                     /* pixels: a square of the map on each side */
#define BOX_COLS 56
#define WIDE_COLS 63                    /* from the screen's left edge */
#define WIDER 2                         /* little: 1 is only small letters */
#define TIGHT 3                         /* and no row between the heading and the words */
#define BOX_MOST 22                     /* rows: the map's */
#define HINT_ROW 23                     /* the row of the hint, whatever the row it is written on: the map's status line */
#define FRAME 24                        /* a light brown and a dark one of the wood's own colours */
#define FRAME_DARK 27

static uint8_t left_x, cols, was_little;
static uint8_t unseen, was_quiet, little, high, top, over_town;     /* unseen: only to see how high it is */
static uint8_t flow, told, begun, face_end, hint_at;                /* the next row in the box, and what the one who writes thinks it is */

static uint8_t box_height(void)
{
    if (face_end > flow)
        flow = face_end;
    return flow + 1;                                                /* (and the row below, with the frame) */
}

void box_begin(void) __banked
{
    boxed = little = 0;
    unseen = 1;
    was_quiet = quiet;
    quiet = 1;
}

void box(void) __banked
{
    static uint8_t row, y;

    wooden = boxed = 1;
    small_letters = little != 0;
    left_x = little >= WIDER ? 0 : BOX_LEFT;
    cols = little >= WIDER ? WIDE_COLS : BOX_COLS;
    para_width = PARA_WIDTH;
    flow = 1;
    told = begun = face_end = 0;
    if (unseen || picking)
        return;
    for (row = 0; row < high; row++) {
#ifdef AQPLUS
        if (row == 3 && left_x) {                                   /* (whole squares: they are like those above) */
            wood_again(BOX_LEFT, top + 3, top + high, BOX_COLS << 2);
            break;
        }
#endif
        board(left_x, left_x, top + row, cols << 2);
    }
    y = top << 3;
    row = high << 3;
    plat_fill(left_x, y, cols << 2, 1, FRAME);
    plat_fill(left_x, y, 1, row, FRAME);
    plat_fill(left_x, y + row - 1, cols << 2, 1, FRAME_DARK);
    plat_fill(left_x + (cols << 2) - 1, y, 1, row, FRAME_DARK);
}

uint8_t box_again(void) __banked
{
    static uint8_t n;

    n = 0;
    if (boxed) {
        boxed = 0;                                                  /* (until box() is called again) */
        n = box_rows = box_height();
        if (n > BOX_MOST) {
            if (little < TIGHT) {
                little++;
                return 1;
            }
            n = BOX_MOST;
        }
    }
    unseen = 0;
    quiet = was_quiet;
    box_bare = 0;
    if (!n)
        return 0;
    if (box_up == TOWN_UP)
        over_town = 1;
    else if (!box_up) {
        over_town = 0;
        box_bare = 1;
    } else if (fight == RESULT)                                       /* (nor the map, between an attack and how it went: whoever has lost is there until that has been read) */
        over_town = 1;
    if (box_up == A_BOX_UP && over_town && n < high)                /* (the town is not drawn again under it) */
        n = high;
    if (n != high || little != was_little) {
        picking = 0;
        if (box_up == A_BOX_UP && !over_town)
            box_bare = 1;
    }
    was_little = little;
    high = n;
    top = (BOX_MOST - n) >> 1;
    return 0;
}

void box_done(void) __banked
{
    if (unseen) {                                                   /* (there was no question) */
        unseen = 0;
        quiet = was_quiet;
    }
    if (boxed && !quiet)
        box_up = A_BOX_UP;
    boxed = box_bare = 0;
}

void box_face(uint8_t w, uint8_t h) __banked
{
    box_x = left_x + (cols << 2) - 1 - w;
    box_y = (top + 1) << 3;
    face_end = 1 + ((uint8_t)(h + 7) >> 3);
    if (face_end >= BOX_MOST - 1) {                     /* (the tallest: from the frame above to the frame below, less his feet) */
        face_end = BOX_MOST - 1;
        box_y = (top << 3) + 1;
    }
}

/* ---- paragraphs ---- */
#ifdef AQPLUS
#define ON_PAPER 0
#else
#define ON_PAPER hint_at                /* its letters are the status line's */
#endif
#define IN_BOX (boxed && !hint_at)
static uint8_t on_wood(void) { return wooden && !ON_PAPER && (para_paper == BG_HEAD || para_paper == GOLD); }

static uint8_t para_room(void) { return boxed && !hint_at ? para_width - (PARA_WIDTH + 2 - cols) : para_width; }      /* columns */

static uint8_t wide(uint8_t c)
{
    c -= 32;
    return c > 95 ? 0 : letter_w[small_letters ? c + 96 : c];
}

static void measure(void)
{
    static uint8_t i;

    line_w = 0;
    for (i = 0; i < para_at; i++)
        if (para_line[i] == TAB)
            line_w = (uint16_t)(para_line[++i] & 127) << 2;
        else
            line_w += wide(para_line[i]);
}

static void show(uint8_t n)
{
    static uint8_t c, x, left, ink;
    static uint16_t sum;

#ifdef AQPLUS
    if (para_in == IN_PANEL) {
        panel_line(n);
        return;
    }
#endif
    if (para_in && !unseen)
        mark_gold(para_row, para_paper);
    if (!quiet) {
        sum = para_paper + 1;
        for (c = 0; c < n; c++)
            sum = (sum << 5) + sum + (uint8_t)para_line[c];
        if (picking && sum == row_sum[para_row]) {
            for (c = 0; c < n; c++)
                if (para_line[c] == STRESS)
                    bright ^= 1;
            para_row++;
            return;
        }
        row_sum[para_row] = sum;
    }
    if (!unseen && (para_in || picking)) {              /* a line to choose, or one that says something else now: as wide as the text may be */
        x = boxed && !hint_at ? left_x + 2 : 0;
        c = (para_room() + (x ? 1 : 2)) << 2;
        if ((wooden || hint_at) && para_paper != GOLD)
            board(IN_BOX ? left_x : 0, x, para_row, c);
        else
            plat_fill(x, para_row << 3, c, 8, para_paper);
    }
    if (!on_wood())
        for (c = 0; c < n; c++)
#ifndef AQPLUS
            if (para_row > 21 && para_paper == PAPER)               /* below the map: on wood */
                plat_sign(c + 1, para_row, para_line[c], INK);
            else
#endif
                plat_small(c + 1 + para_in, para_row, para_line[c], para_ink, para_paper);
    else {
        left = x = (IN_BOX ? left_x + 4 : 4) + (para_in << 2);
        for (c = 0; c < n; c++)
            if (para_line[c] == TAB)
                x = left + ((para_line[++c] & 127) << 2);
            else if (para_line[c] == STRESS)
                bright ^= 1;
            else {
                ink = bright ? INK : TEXT_INK;
                if (para_paper == GOLD)
                    ink = BLACK;
                plat_letter(x, para_row, para_line[c], ink);
                x += wide(para_line[c]);
            }
    }
    para_row++;
}

void wood_letter(uint8_t col, uint8_t row, char c, uint8_t ink, uint8_t paper) __banked         /* the reports': a small letter, where plat_small() would put it */
{
    small_letters = 1;
    plat_letter(col << 2, row, c, paper == GOLD ? BLACK : ink == BLACK ? INK : ink == HOT ? GOLD : ink);
}

uint8_t wood_put(uint8_t x, uint8_t row, char c, uint8_t ink) __banked         /* the menus': a letter of the Amiga's from pixel x on; where the next one goes */
{
    small_letters = 0;
    plat_letter(x, row, c, ink);
    return x + wide(c);
}

void wood_line(uint8_t col, uint8_t row, uint8_t wide, uint8_t high, uint8_t paper) __banked    /* what is behind a line of a list: GOLD, or the wood again */
{
    if (paper == GOLD) {
        plat_fill(col << 2, row << 3, wide << 2, high << 3, GOLD);
        return;
    }
    while (high--) {
        row_sum[row] = 0;
        board(0, col << 2, row++, wide << 2);
    }
}

void para_char(char c) __banked
{
    static uint8_t n, i, room;

    if (c == STRESS && !on_wood())
        return;
    if (c == ' ' && !para_at && para_row != para_top)
        return;                                         /* (the line was broken between two spaces) */
    if (!para_at)
        line_w = 0;
    para_line[para_at++] = c;
    room = para_room() - para_in;
    if (on_wood()) {
        line_w += wide(c);
        if (line_w <= (uint16_t)room << 2 && para_at <= PARA_WIDTH)
            return;
    } else if (para_at <= room)
        return;
    for (n = para_at - 1; n && para_line[n] != ' '; n--)        /* the last word goes to the next line */
        ;
    if (!n)                                             /* (it is all one word: "Timmmmmmmbeeeeerrrrrrrrrr!") */
        n = para_at - 1;
    show(n);
    while (n < para_at && para_line[n] == ' ')
        n++;
    for (i = 0; n < para_at; i++, n++)
        para_line[i] = para_line[n];
    para_at = i;
    measure();
}

void para(uint8_t row) __banked
{
    para_at = bright = 0;
    if (boxed && row == HINT_ROW) {
        hint_at = 1;
        if (!unseen && !picking)
            board(0, 0, HINT_ROW, 0);
#ifndef AQPLUS
        para_ink = INK;
        para_paper = PAPER;
        para_width = UNDER_MAP;
#else
        para_width = PARA_WIDTH;
#endif
    } else if (boxed) {                                             /* one after the other, with a row between them where there was any */
        if (begun && row != told && (little < TIGHT || flow > 3))
            flow++;
        if (para_width == PARA_WIDTH && flow < face_end)            /* (what is as wide as the box goes below the portrait) */
            flow = face_end + (face_end < BOX_MOST - 2);            /* (a row between, if there is one left) */
        begun = 1;
        told = row;
        row = top + flow;
    }
    para_row = para_top = row;
}

uint8_t para_end(void) __banked
{
    show(para_at);
    if (hint_at) {
        hint_at = 0;
        para_width = PARA_WIDTH;
        para_ink = BLACK;
        para_paper = BG_HEAD;
    } else if (boxed) {
        flow = para_row - top;
        told += para_row - para_top;
        if (para_in && para_row - para_top > 1)                     /* (after an answer of two lines the next needs a gap to be seen as one) */
            told = 255;
        return told;
    }
    return para_row;
}

void para_to(uint8_t col) __banked                      /* what follows is at that column of the line: for tables */
{
    if (on_wood()) {
        if (line_w < (uint16_t)col << 2 || !para_at) {
            para_line[para_at++] = TAB;
            para_line[para_at++] = col | 128;
            line_w = (uint16_t)col << 2;
        } else
            para_char(' ');
    } else
        while (para_at < col)
            para_line[para_at++] = ' ';
}

/* a unit's picture at any pixel, over what is there */
void picture_at(uint8_t x, uint8_t y, uint8_t pic) __banked
{
    static uint8_t what[5];                             /* (as plat_blit() wants it; 32 pictures on a page) */

    what[0] = ATLAS_PAGE + (pic >> 5);
    what[1] = 0;
    what[2] = pic & 31;
    what[3] = what[4] = 16;
    plat_blit(x, y, what);
}

void unit_at(uint8_t x, uint8_t y, uint8_t unit) __banked { picture_at(x, y, picture(unit)); }

/* ---- where the view is: for the front end, whose bank is full ---- */
void center_on(uint8_t x, uint8_t y) __banked
{
    vx = x < VIEW_W / 2 ? 0 : x - VIEW_W / 2;
    if (vx > MAP_W - VIEW_W)
        vx = MAP_W - VIEW_W;
    vy = y < VIEW_H / 2 ? 0 : y - VIEW_H / 2;
    if (vy > MAP_H - VIEW_H)
        vy = MAP_H - VIEW_H;
}

uint8_t wait_next(uint8_t i) __banked
{
    select_next();
    return sel;
}

uint8_t look_at(uint8_t i) __banked
{
    if (i == 255)
        center_on(curx, cury);
    else
        center_on(ux[i], uy[i]);
    return 0;
}
