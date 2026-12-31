/* What is dragged in a town or in Europe is seen in the arrow's place, as on the Amiga: a good, somebody, a ship.  It is the picture that slides over the map (slide.c).
   On the Next in bank 32, on the Aquarius+ in bank 43. */
#include "plat.h"
#include "game.h"
#include "art_ids.h"
#include "atlas.h"
#include "menu.h"

#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_32
#pragma constseg BANK_32
#pragma bssseg BANK_32
#endif

#define FAR_ENOUGH 4                                                /* pixels: less is a click */
#define SEEN_THROUGH 0xE3                                           /* the transparent colour */
#define EMPTY_PIC 159                                               /* in the atlas: nothing but what is seen through */
enum { UP, DOWN, SHOWN, NOTHING };
static uint8_t state, from_x, from_y, pic, good;

#ifdef AQPLUS
static void shape(void)                                             /* of what is in the cell */
{
    uint8_t line[16];                                               /* (below $C000, for plat_peek()) */
    static uint8_t x, y;
    static uint16_t bits;

    for (y = 0; y < 16; y++) {
        plat_peek(SCRATCH_PAGE, (uint16_t)y << 8, line, 16);
        for (x = 0; x < 16; x++) {
            bits <<= 1;
            if (line[x] != SEEN_THROUGH)
                bits |= 1;
        }
        drag_bits[y] = bits;
    }
}
#endif

static void take_up(uint8_t what)                                   /* `good`: which */
{
    pic = EMPTY_PIC;
    if (what == A_PERSON) {
        pic = rec[R_FOLK + 1 + 2 * good];
        if (pic > 27)
            pic = 19;
        pic += PIC_TRADE;
    } else if (what == AN_OUTSIDER || what == THE_SHIP || what == A_PASSENGER)
        pic = picture(good);
    else if (what == A_HOLD) {
        if (good == 255)                                            /* (an empty one) */
            return;
        good = hold_good[good];
    } else if (what != A_GOOD)
        return;
    plat_tile(0, SPARE_ROW, pic);
    if (pic == EMPTY_PIC) {
        plat_aside(1);
        art_good(3, ASIDE_Y + 2, good);
        plat_aside(0);
    }
#ifdef AQPLUS
    shape();
#endif
    plat_slide_start();
    slide_pic = 255;
    state = SHOWN;
}

uint8_t carry(uint8_t what, uint8_t which) __banked
{
    if (what == NOT_HELD || (menu | naming) || (!in_europe && open_col == 255)) {
        if (state == SHOWN)
            plat_slide(0, 0, 0);
        state = what == NOT_HELD ? UP : NOTHING;
    } else if (state == UP) {                                       /* (what is there is known in the next frame) */
        state = py < BAR ? NOTHING : DOWN;
        from_x = px - FAR_ENOUGH;
        from_y = py - FAR_ENOUGH;
    } else if (state == DOWN) {
        if ((uint8_t)(px - from_x) <= 2 * FAR_ENOUGH && (uint8_t)(py - from_y) <= 2 * FAR_ENOUGH)
            return 1;
        state = NOTHING;
        good = which;
        take_up(what);
    }
    if (state != SHOWN)
        return 1;
    plat_slide(px < 8 ? 0 : px - 8, py - BAR - 8, DRAGGED);               /* (over the picture's upper edge is as well) */
    return 0;
}
