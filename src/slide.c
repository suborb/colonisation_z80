/* A unit that takes a step slides from its square to the next, as on the Amiga: the player's own, and the natives' and the other nations' where he sees them.  The options in the Game menu
   turn each off.  Nothing here changes the game.  In code bank P (bank 30; on the Aquarius+ 43). */
#include "plat.h"
#include "game.h"
#include "combat.h"

#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_30
#pragma constseg BANK_30
#pragma bssseg BANK_30
#endif

#define SCOUT 5
#define DE_SOTO 7

static uint8_t far_off(uint8_t a, uint8_t b) { return a > b ? a - b : b - a; }

static uint8_t spotted(uint8_t x, uint8_t y)           /* does somebody of the player's see this square now?  (as see() and look() in view.c have it) */
{
    static uint8_t i, n, m, r, water, more;
    static uint16_t at;

    at = (uint16_t)y * MAP_W + x;
    if (!bit(seen_bits, at))
        return 0;
    water = is_water_sq(terrain_map[at]);
    more = has_father(DE_SOTO) ? 1 : 0;
    for (i = 0; i < nu; i++) {
        if (unation[i] != PLAYER)
            continue;
        n = far_off(ux[i], x);
        if (n > 3)
            continue;
        m = far_off(uy[i], y);
        if (m > n)
            n = m;
        if (n < 2)
            return 1;
        r = 1 + more;
        m = is_ship(utype[i]);
        if (m || utype[i] == SCOUT)
            r++;
        if (n > r)
            continue;
        if (!m)
            m = is_water_sq(terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]]);
        if (m == water)
            return 1;
    }
    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER && far_off(cx[i], x) < 2 && far_off(cy[i], y) < 2)
            return 1;
    return 0;
}

static uint8_t outside(uint8_t x, uint8_t y) { return x < vx || y < vy || x - vx >= VIEW_W || y - vy >= VIEW_H; }

static void show_map(void)
{
    draw_view();
    view_on = 1;
}

void show_step(uint8_t i, uint8_t x, uint8_t y) __banked        /* unit i goes to (x, y), which is next to it: called before it is there */
{
    static uint8_t n, k, px, py, dx, dy, from_x, from_y, wait;
    static uint8_t has_flag;                   /* what the sliding picture is now */

    n = unation[i];
    k = n == PLAYER ? SHOW_OWN : n == NATIVE ? SHOW_INDIANS : SHOW_FOREIGN;
    if (quiet || !(options & k) || ux[i] >= MAP_W)
        return;
    if (n != PLAYER)
        if (!spotted(x, y))
            return;
    from_x = ux[i];
    from_y = uy[i];
    wait = 0;
    if (outside(from_x, from_y) || outside(x, y)) {
        center_on(x, y);
        if (n != PLAYER)
            wait = options & FAST_SLIDE ? 6 : 12;       /* (frames, to see where that is) */
    }
    k = picture(i);
    n = flag_of(i);
    if (k != slide_pic || n != has_flag) {
        slide_pic = k;
        has_flag = n;
        dx = view_on;                                   /* (what is drawn off the screen leaves the map as it is) */
        plat_tile(0, SPARE_ROW, k);
        draw_flag(0, SPARE_ROW, n);
        plat_slide_start();
        view_on = dx;
    }
    px = (from_x - vx) << 4;
    py = (from_y - vy) << 4;
    hidden = arriving = i;                              /* the map without it */
    if (!view_on)
        show_map();
    plat_slide(px, py, 1);
    show_map();
    while (wait) {
        wait--;
        plat_frame();
    }
    n = options & FAST_SLIDE ? 4 : 2;                   /* pixels a frame */
    dx = (uint8_t)(x - from_x) * n;                     /* (255: one back) */
    dy = (uint8_t)(y - from_y) * n;
    for (k = 16; k; k -= n) {
        plat_frame();
        px += dx;
        py += dy;
        plat_slide(px, py, 1);
    }
    hidden = NO_UNIT;
    ux[i] = x;
    uy[i] = y;
    show_map();
    plat_frame();                                       /* (the picture under it is there) */
    plat_slide(px, py, 0);
    hidden = 255;
    ux[i] = from_x;
    uy[i] = from_y;
}
