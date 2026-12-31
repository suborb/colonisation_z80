/* The Next only: a little map of the world at the right end of the wood below the picture, a pixel for four squares, with the view's frame.  It is made of hardware sprites (target/zxn/little.asm).
   In the music player's bank, where there is room after the longest tune.  The wood is 32 lines high and the world 36: two at the top and two at the bottom are left out.
   Across: 1 the edge, 2 to 30 the map, 31 the edge. */
#pragma codeseg BANK_1
#pragma constseg BANK_1
#pragma bssseg BANK_1
#include "plat.h"
#include "game.h"

#define EDGE_COLOUR 24
#define SEE_THROUGH 0xE3
#define PARTS 4                         /* of eight lines */
#define LEFT 2
#define SKIP 2
#define WIDE 29
#define HIGH 32
#define PLACE (256 - 32)                /* its first pixel across, */
#define FIRST (BAR + 176)               /* and line, as the pointer counts */
#define BELOW 16                        /* how far the pointer can go below the picture */
#define AT(line, x) ((uint8_t *)((uint16_t)(line) << 5) + (x))         /* in the page off the screen, which is where the ROM was */

extern void world_start(uint16_t at) __z88dk_fastcall;                  /* target/world.inc */
extern void world_line(uint8_t *to) __z88dk_fastcall;
extern void little_page(uint8_t page) __z88dk_fastcall;                 /* target/zxn/little.asm */
extern void little_pair(uint8_t *to) __z88dk_fastcall;
extern void little_send(uint8_t n) __z88dk_fastcall;
extern void little_frame(void);
extern void little_show(uint8_t on, uint8_t x, uint8_t y) __smallc;

static uint8_t there, turning, was_x, was_y, was_vx, was_vy;
static uint16_t made_in;                /* the turn */

static void part(uint8_t n)                             /* lines 8 * n on */
{
    static uint8_t i;
    static uint8_t *to;
    static uint8_t line;
    static uint16_t at;

    little_page(95);
    world_start(((uint16_t)n * 16 + 2 * SKIP) * MAP_W);
    for (to = AT(0, 0); to != AT(8, 0); to += 32) {
        world_line(AT(16, 0));
        world_line(AT(16, MAP_W));
        to[0] = SEE_THROUGH;
        to[LEFT - 1] = to[LEFT + WIDE] = EDGE_COLOUR;
        little_pair(to + LEFT);
    }
    for (i = 0; i < nc; i++) {
        line = (cy[i] >> 1) - SKIP;
        at = (uint16_t)cy[i] * MAP_W + cx[i];
        if (line >> 3 == n && cx[i] < MAP_W && seen_bits[at >> 3] >> (at & 7) & 1)
            *(AT(line & 7, LEFT) + (cx[i] >> 1)) = FLAG_COLOUR_0 + power_of(cnation[i]);
    }
    little_send(n);
    little_page(255);
}

void little_map(uint8_t on) __banked                    /* the map is drawn; or (0) something else has the screen */
{
    static uint8_t i, x, y;

    if (on) {
        x = sel == 255 ? curx : ux[sel];
        y = sel == 255 ? cury : uy[sel];
        if (!there || made_in != turn) {
            little_frame();
            for (i = 0; i < PARTS; i++)
                part(i);
            made_in = turn;
        } else if (sel != 255 && (x != was_x || y != was_y)) {      /* what may have been found since: round the unit */
            i = (uint8_t)((y >> 1) - SKIP - 1) >> 3;
            if (i < PARTS)
                part(i);
            y = (uint8_t)((y >> 1) - SKIP + 1) >> 3;
            if (y != i && y < PARTS)
                part(y);
            y = uy[sel];
        } else if (vx == was_vx && vy == was_vy) {                  /* and some more each time, but not while the map moves */
            if (++turning >= PARTS)
                turning = 0;
            part(turning);
        }
        was_x = x;
        was_y = y;
        was_vx = vx;
        was_vy = vy;
    } else
        mouse_out = 0;
    there = on;
    y = vy >> 1;                                                /* (the frame stays on it) */
    y = y < SKIP ? 0 : y - SKIP;
    if (y > HIGH - 6)
        y = HIGH - 6;
    little_show(on, vx >> 1, y);
}

uint8_t mouse_below(uint8_t dy) __banked                /* the mouse goes dy down: how much of that is not on the strip below the picture */
{
    static uint16_t at;

    if (!there)
        return dy;
    if (dy < 128) {
        at = (uint16_t)py + mouse_out + dy;
        if (at < BAR + 192)
            return dy;
        at -= BAR + 191;
        mouse_out = at < BELOW ? at : BELOW;
        if (py != BAR + 191)                                    /* (ui.c stops at the edge) */
            return dy;
    } else {
        dy += mouse_out;
        if (dy >= 128) {
            mouse_out = 0;
            return dy;
        }
        if (!mouse_out)
            return dy;
        mouse_out = dy;
    }
    return 0;
}

uint8_t little_click(void) __banked                     /* on it: that is what is looked at */
{
    static uint8_t x, y;

    x = px - (PLACE + LEFT);
    y = py + mouse_out - FIRST;
    if (x >= WIDE || y >= HIGH)
        return 0;
    x <<= 1;
    y = (y + SKIP) << 1;
    if (sel == 255) {
        viewing = 1;
        curx = x ? x : 1;
        cury = y;
    }
    center_on(x, y);
    return 1;
}
