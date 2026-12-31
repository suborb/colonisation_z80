/* The Next only: more of the wood below the map, in the border: 256 x 16 pixels with the chosen unit and what is in its holds.  (On the Aquarius+ that is in the panel: target/aqplus/panel.c.)
   It is drawn in the page off the screen, and is shown as 16 hardware sprites, which can be in the border (strip_send() and strip_show() in plat_zxn.asm). */
#pragma codeseg BANK_24
#pragma constseg BANK_24
#pragma bssseg BANK_24
#include <string.h>
#include "plat.h"
#include "game.h"
#include "art_ids.h"

#define TOP 0                           /* the boxes' first line: they are as high as the strip */

extern void strip_send(void);
extern void strip_show(uint8_t on) __z88dk_fastcall;

static uint16_t shown, sum;             /* (0: nothing yet) */
static uint8_t at, plank[5];            /* ART_WOOD's descriptor, but only 16 lines */

static void add(uint8_t v) { sum = sum * 33 + v; }

static void a_box(uint8_t colour)                         /* the next of them */
{
    plat_fill(at, TOP, 16, 16, 24);
    plat_fill(at + 1, TOP + 1, 14, 14, colour);
}

static void goods(uint8_t good, uint8_t tons)           /* a box, and how much beside it */
{
    static uint8_t col;
    static const uint8_t *size;

    a_box(BG_HEAD);
    size = art_size(ART_GOODS + good);
    art_good(at + ((17 - size[0]) >> 1), TOP + ((17 - size[1]) >> 1), good);
    col = (at + 19) >> 2;
    if (tons >= 100)
        plat_sign(col++, 1, '1', INK);
    if (tons >= 10)
        plat_sign(col++, 1, '0' + tons / 10 % 10, INK);
    plat_sign(col++, 1, '0' + tons % 10, INK);
    at = (col << 2) + 2;
}

void strip_off(void) __banked { strip_show(0); little_map(0); }

void show_panel(void) __banked                          /* the map is drawn */
{
    static uint8_t i;

    if (quiet)
        return;
    sum = 1;
    if (sel != 255) {
        add(picture(sel));
        add(uwork[sel] >> 4);
        add(free_holds(sel));
        for (i = 0; i < nhold; i++)
            if (hold_ship[i] == sel) {
                add(hold_good[i]);
                add(hold_tons[i]);
            }
        for (i = 0; i < nu; i++)
            if (uboard[i] == sel + 1)
                add(picture(i));
    }
    if (sum != shown) {
        shown = sum;
        memcpy(plank, art_size(ART_WOOD) - 3, 5);
        plank[4] = 16;
        plat_aside(1);
        at = 0;
        do {
            plat_blit(at, 0, plank);
            at += 32;
        } while (at);
        if (sel != 255) {
            unit_at(4, TOP, sel);
            at = 26;
            for (i = 0; i < nu; i++)
                if (uboard[i] == sel + 1) {
                    a_box(BG_HEAD);
                    unit_at(at, TOP, i);
                    at += 18;
                }
            for (i = 0; i < nhold; i++)
                if (hold_ship[i] == sel)
                    goods(hold_good[i], hold_tons[i]);
            if (utype[sel] == PIONEER)
                goods(G_TOOLS, 100 - 20 * (uwork[sel] >> 4));
            for (i = free_holds(sel); i; i--) {
                a_box(BLACK);
                at += 18;
            }
        }
        plat_aside(0);
        strip_send();
    }
    strip_show(1);
    little_map(1);
}
