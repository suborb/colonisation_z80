/* The faces of those who speak (code bank L): a chief at the bottom right of the screen, a mayor or a messenger at the top right.  The text and the answers keep to the left of them.
   tools/portraits.py makes the pictures and tells where it is known from who speaks when. */
#include "plat.h"
#include "game.h"
#include "portraits.h"

#pragma codeseg BANK_40
#pragma constseg BANK_40

void speaker(uint8_t who) __banked
{
    static uint8_t w, h, y, n, left, what[5];

    w = face_tab[4 * who];
    h = face_tab[4 * who + 1];
    n = face_tab[4 * who + 2];
    y = who < MAYORS || who >= FATHERS ? 192 - h : h > 80 ? 8 : 16;
    para_width = who >= FATHERS ? 34 : 62 - ((uint8_t)(w + 3) >> 2);         /* (the fathers take turns beside one list) */
    if (quiet)
        return;
    what[0] = SCRATCH_PAGE;
    what[1] = what[2] = 0;
    what[3] = w;
    for (left = face_tab[4 * who + 3]; left; left--) {
        plat_unpack(strip_page[n], strip_at[n], SCRATCH_PAGE);
        what[4] = strip_rows[n];
        plat_blit(0 - w, y, what);
        y += what[4];
        n++;
    }
}

void purse_note(uint8_t row) __banked
{
    para(row);
    para_add("(You have ");
    para_gold();
    para_add(" gold.)");
    para_end();
}
