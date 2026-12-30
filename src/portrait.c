/* The faces of those who speak (code bank L): a chief at the bottom right of the screen, a mayor or a messenger at the top right.  The text and the answers keep to the left of them.
   tools/portraits.py makes the pictures and tells where it is known from who speaks when. */
#include "plat.h"
#include "game.h"
#include "portraits.h"
#include "atlas.h"
#include "faces.h"

#pragma codeseg BANK_40
#pragma constseg BANK_40

/* a founding father in the place of another, when only the choice has moved: a row at a time, each on its wood, so that he is not seen to go */
#define FATHER_LEFT 144
static void next_father_here(uint8_t who)
{
    static uint8_t n, x, y, end, row, k, what[5];

    n = face_tab[4 * who + 2];
    x = 0 - face_tab[4 * who];
    y = 192 - face_tab[4 * who + 1];
    what[0] = SCRATCH_PAGE;
    what[3] = face_tab[4 * who];
    for (row = 0; row < y >> 3; row++)
        wood_line(FATHER_LEFT / 4, row, (256 - FATHER_LEFT) / 4, 1, BG_HEAD);
    end = y;                                            /* (of the strip that is unpacked) */
    for (; row < 24; row++) {
        wood_line(FATHER_LEFT / 4, row, (256 - FATHER_LEFT) / 4, 1, BG_HEAD);
        do {
            if (y == end) {
                plat_unpack(strip_page[n], strip_at[n], SCRATCH_PAGE);
                what[1] = what[2] = 0;
                end += strip_rows[n++];
            }
            k = (row << 3) + 8 - y;
            if ((uint8_t)(end - y) < k)
                k = end - y;
            what[4] = k;
            plat_blit(x, y, what);
            y += k;
            *(uint16_t *)(what + 1) += (uint16_t)k * what[3];
        } while (y & 7);
    }
}

void draw_face(uint8_t who, uint8_t x, uint8_t y) __banked       /* one of the pictures, its corner at (x, y) */
{
    static uint8_t n, left, what[5];

    if (quiet)
        return;
    n = face_tab[4 * who + 2];
    what[0] = SCRATCH_PAGE;
    what[1] = what[2] = 0;
    what[3] = face_tab[4 * who];
    for (left = face_tab[4 * who + 3]; left; left--) {
        plat_unpack(strip_page[n], strip_at[n], SCRATCH_PAGE);
        what[4] = strip_rows[n];
        if (boxed && (uint8_t)(y + what[4]) > BOX_FLOOR)
            what[4] = y < BOX_FLOOR ? BOX_FLOOR - y : 0;
        plat_blit(x, y, what);
        y += what[4];
        n++;
    }
}

void harbour(void) __banked                             /* of the Europe screen: down to the warehouse */
{
    draw_face(HARBOUR, 0, 104);
    draw_face(HARBOUR + 1, 128, 104);
}

uint8_t face_seen = 255;                                /* for the music */

void speaker(uint8_t who) __banked
{
    static uint8_t w, h, up;                            /* up: the one who is on the screen */

    face_seen = who;
    w = face_tab[4 * who];
    h = face_tab[4 * who + 1];
    para_width = who >= FATHERS ? 34 : 62 - ((uint8_t)(w + 3) >> 2);         /* (the fathers take turns beside one list) */
    if (boxed) {
        box_face(w, h);
        para_width--;                                   /* (the frame) */
        if (!picking || up != who)
            draw_face(who, box_x, box_y);
    } else if (!picking)
        draw_face(who, 0 - w, who < MAYORS || who >= FATHERS ? 192 - h : h > 80 ? 8 : 16);
    else if (up != who && !quiet)
        next_father_here(who);
    if (!quiet)
        up = who;
}

void purse_note(uint8_t row) __banked
{
    para(row);
    para_add("(You have ");
    para_gold();
    para_add(" gold.)");
    para_end();
}

void para_town(uint8_t k) __banked
{
    char name[33];

    name[put_colony_name(name, 0, k)] = 0;
    para_add(name);
}

void status(uint8_t row) __banked
{
    plat_fill(0, row * 8, 0, 8, PAPER);
    para_ink = INK;
    para_paper = PAPER;
    para_width = 62;
    para(row);
}

void status_end(void) __banked
{
    para_end();
    para_ink = BLACK;
    para_paper = BG_HEAD;
}
