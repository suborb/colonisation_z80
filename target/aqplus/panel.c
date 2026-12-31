/* The Aquarius+ only: its screen is 320 pixels wide and the map 256, and what is told under the map on the Next is beside it here, with a little map of the world and what the chosen unit carries.
   While the panel is there the map is at the screen's left edge and a row higher; what has the screen to itself (plat_panel(0)) is in the middle, without it.
   Rows of the panel: 0-8 the world, a pixel a square; 10-14 the date and the treasury, or the news; 15-18 the chosen unit and its holds; 19-23 what is said of it.
   In the page that is always there (bank 5). */
#pragma codeseg BANK_5
#pragma constseg BANK_5
#pragma bssseg BANK_5
#include <string.h>
#include "plat.h"
#include "game.h"
#include "art_ids.h"

#define CELL_PAGE 95                    /* where SPARE_ROW's cell is */
#define WORLD_LEFT 3                    /* pixels: 58 of the 64 */
#define WORLD_ROWS 9
#define UNIT_ROW 15
#define SEA 11                          /* world_line()'s colour */
#define NOTHING_TILE 128                /* tiles.asm: what a square of the world is where there is no tile for it */
#define SEA_TILE 130
#define LAND_TILE 131
extern uint8_t panel_kind[8 * WORLD_ROWS];
#define LETTERS 15                      /* in a line */

extern void world_start(uint16_t at) __z88dk_fastcall;                  /* target/aqplus/panel.asm */
extern void world_line(uint8_t *to) __z88dk_fastcall;

extern uint8_t square_new[768];          /* tiles.asm */
extern uint8_t panel_coarse;             /* some of the world has only those */
uint8_t anew[(VIEW_W + 4) * (VIEW_H + 4)];                             /* view.c's */
static uint8_t line[64], unit_shown, turning;
static uint16_t holds_shown;
static uint8_t text_end;                                                /* the row after what is said */

static void world(uint8_t row)                          /* eight lines of the world, with the towns that are known in them */
{
    static uint8_t i, y;
    static uint16_t at;

    world_start((uint16_t)row * (8 * MAP_W));
    for (i = 0; i < WORLD_LEFT; i++)
        line[i] = line[63 - i] = BLACK;
    for (i = 0; i < 8; i++) {
        world_line(line + WORLD_LEFT);
        plat_poke(CELL_PAGE, (uint16_t)i << 8, line, 64);
        if (i == 4)
            for (y = 0; y < 8; y++) {
                at = line[(y << 3) + 4];
                panel_kind[(row << 3) + y] = at == BLACK ? NOTHING_TILE : at == SEA ? SEA_TILE : LAND_TILE;
            }
    }
    for (i = 0; i < nc; i++) {
        y = cy[i];
        if (y >> 3 != row || cx[i] >= MAP_W)
            continue;
        at = (uint16_t)y * MAP_W + cx[i];
        if (bit(seen_bits, at)) {
            line[0] = FLAG_COLOUR_0 + power_of(cnation[i]);
            plat_poke(CELL_PAGE, ((uint16_t)(y & 7) << 8) + WORLD_LEFT + cx[i], line, 1);
        }
    }
    plat_panel_row(row, 0);
}

static uint8_t strip[5];                /* ART_WOOD's descriptor, but only 8 lines */

static void wood(void)                                  /* 64 x 32 of it, in the cell: all that there is room for */
{
    memcpy(strip, art_size(ART_WOOD) - 3, 5);
    strip[4] = 8;
    plat_aside(1);
    plat_blit(0, ASIDE_Y, art_size(ART_WOOD) - 3);
    plat_blit(32, ASIDE_Y, art_size(ART_WOOD) - 3);
    plat_blit(0, ASIDE_Y + 24, strip);
    plat_blit(32, ASIDE_Y + 24, strip);
}

static void boards(uint8_t row)                         /* three rows of the panel */
{
    static uint8_t i;

    plat_aside(0);
    for (i = 0; i < 24; i += 8)
        plat_panel_row(row++, i);
}

void wood_again(uint8_t x, uint8_t row, uint8_t end, uint8_t w)         /* wood.c's: much faster than drawing it */
{
    if (row < end)
        plat_make();
    while (row < end)
        plat_again(x, row++, w);
}

void all_wood(void)                                     /* the whole picture */
{
    static uint8_t x;

    x = 0;
    do {
        plat_blit(x, 0, art_size(ART_WOOD) - 3);
        x += 32;
    } while (x);
    wood_again(0, 3, 24, 0);
}

static uint8_t box_at, box_top;

static void hold(uint8_t inside)                        /* the next of them, light or dark */
{
    plat_fill(box_at, box_top, 14, 15, BLACK);
    if (inside)
        plat_fill(box_at + 1, box_top + 1, 12, 13, BG_HEAD);
}

static void next_hold(void)
{
    box_at += 15;
    if (box_at > 50) {
        box_at = 18;
        box_top += 16;
    }
}

static void unit_and_holds(void)                        /* and what is in each: goods, or who is aboard */
{
    static uint8_t i, x;
    static uint16_t sum;

    x = sel == 255 ? 0 : picture(sel) + 1;
    sum = 0;
    if (x) {
        sum = free_holds(sel);
        for (i = 0; i < nhold; i++)
            if (hold_ship[i] == sel)
                sum = sum * 17 + hold_good[i] + 1;
        for (i = 0; i < nu; i++)
            if (uboard[i] == sel + 1)
                sum = sum * 17 + picture(i) + 20;
    }
    if (!panel_lost && x == unit_shown && sum == holds_shown)
        return;
    unit_shown = x;
    holds_shown = sum;
    wood();
    if (x) {
        unit_at(1, ASIDE_Y + 8, sel);
        box_at = 18;
        box_top = ASIDE_Y;
        for (i = 0; i < nu; i++)
            if (uboard[i] == sel + 1 && box_top < ASIDE_Y + 32) {
                hold(1);
                unit_at(box_at - 1, box_top, i);
                next_hold();
            }
        for (i = 0; i < nhold; i++)
            if (hold_ship[i] == sel && box_top < ASIDE_Y + 32) {
                hold(1);
                art_good(box_at + 1, box_top + 2, hold_good[i]);
                next_hold();
            }
        for (i = free_holds(sel); i && box_top < ASIDE_Y + 32; i--) {
            hold(0);
            next_hold();
        }
    }
    plat_aside(0);
    for (i = 0; i < 4; i++)
        plat_panel_row(UNIT_ROW + i, i << 3);
}

static void strip_below(void)                           /* the wood below the map, where the hints of the boxes are */
{
    static uint8_t i;

    for (i = 0; !panel_lost && i < 64 && !(square_new[704 + i] & 0x80); i++)     /* (is nothing over it?) */
        ;
    if (i == 64)
        return;
    plat_mark = 1;
    wood_line(0, 2 * VIEW_H, 64, 2, BG_HEAD);
    plat_mark = 0x81;
}

void show_panel(void)                                   /* the map is drawn */
{
    static uint8_t i, y;

    if (quiet || !panel_on)
        return;
    strip_below();
    y = sel == 255 ? cury : uy[sel];
    if (panel_lost) {
        for (i = 0; i < WORLD_ROWS; i++)
            world(i);
        wood();
        boards(9);
        boards(12);
        boards(18);                                                 /* (its first row is the unit's, just after) */
        boards(21);
    } else {                                            /* what may have been found since: round the unit, and one row more each time */
        world((uint8_t)(y - 2) < MAP_H ? (y - 2) >> 3 : 0);
        world(y + 2 < MAP_H ? (y + 2) >> 3 : WORLD_ROWS - 1);
        i = panel_coarse ? 3 : 1;                                   /* (tiles were short: there may be some again) */
        panel_coarse = 0;
        while (i--) {
            if (++turning >= WORLD_ROWS)
                turning = 0;
            world(turning);
        }
    }
    unit_and_holds();
    panel_lost = 0;
    plat_panel_view(vx, vy);
}

void panel_text(uint8_t row, uint8_t end)               /* what para_add() says from now on is in these rows of the panel */
{
    text_end = end;
    para_ink = INK;
    para_paper = PAPER;
    para_in = IN_PANEL;
    para_width = IN_PANEL + LETTERS;
    para(row);
}

void panel_line(uint8_t n)                              /* wood.c: a line of it */
{
    static uint8_t c;

    if (para_row < text_end && !quiet)
        for (c = 0; c < LETTERS; c++)
            plat_sign(IN_PANEL + 2 + c, para_row, c < n ? para_line[c] : ' ', para_ink);
    para_row++;
}

void panel_next(const char *words)                      /* a new line */
{
    para_end();
    para(para_row);
    if (*words >= 'a')
        para_char(*words++ - 32);
    para_add(words);
}

void panel_text_end(void)
{
    para_end();
    while (para_row < text_end)
        panel_line(0);
    para_in = 0;
    para_ink = BLACK;
    para_paper = BG_HEAD;
}

uint8_t panel_square(uint8_t *x, uint8_t *y)            /* the square of the world that the pointer is on */
{
    if (!mouse_out || !panel_on || py < BAR || py >= BAR + 8 * WORLD_ROWS)
        return 0;
    *x = mouse_out - 1 - WORLD_LEFT;
    *y = py - BAR;
    return *x < MAP_W;
}
