/* What the map writes over its squares.  The Amiga's program: hunk 31, +$D84 the towns, +$7F4 the villages; the reference is mark() in tools/natives.py.
   PORT: a name leaves out the squares where somebody stands; the villages' marks are those of the last turn's end; another power's town shows how many live there now.  In code bank G (bank 35). */
#include "plat.h"
#include "game.h"
#include "visit.h"
#include "saves.h"

extern uint8_t v_mission[MAXV];         /* natives.c, bank D, as the next two: by d_get() */
extern int16_t v_anger[MAXV], t_anger[8];

/* (these two in the main code, where there is more room) */
void mark_village(uint8_t v, uint8_t by)
{
    uint8_t n = 0;
    int16_t left = n_strength, anger;

    if (by == PLAYER) {
        for (n = 1; left > 3 && n < 4; n++)
            left -= 4;
        if (left < 3)
            n += MARK_FAINT;
        anger = d_get16(v_anger + v);
        if (anger > 96 || d_get16(t_anger + wtribe[v]) > 74)
            anger = 96;
        if (anger > 0)
            n += (uint8_t)anger >> 5 << 4;
    } else if (by != NONE)
        n = MARK_OTHERS | by << 3;
    v_mark[v] = n;
}

void mark_villages(void)
{
    uint8_t v, by;

    colony_worths();
    for (v = 0; v < nv; v++)
        if (wx[v] != 255) {
            by = anger_by(v);
            mark_village(v, by);
        }
}

#pragma codeseg BANK_35
#pragma constseg BANK_35
#pragma bssseg BANK_35

#define EXPERT 16                       /* v_mission */
#define GREEN 36
#define DARK_GREEN 6
#define LIGHT_BLUE 30
#define DARK_BLUE 11
#define YELLOW 34
#define DARK_YELLOW 5
#define DARK_RED 15
static const uint8_t mark_ink[8] = { GREEN, LIGHT_BLUE, YELLOW, RED, DARK_GREEN, DARK_BLUE, DARK_YELLOW, DARK_RED };

static uint8_t town_sign(uint8_t k)                     /* how many live there, and from bit 6 up the town's status */
{
    uint8_t status;

    plat_peek(REC_PAGE, (uint16_t)k * REC_SIZE + R_STATUS, &status, 1);
    return cpop[k] | status << 6;
}

uint16_t signs_sum(void) __banked
{
    static uint8_t i;
    static uint16_t sum;

    sum = 0;
    for (i = 0; i < nc; i++)                            /* (a name may come in from the left, or from above) */
        if (cx[i] < MAP_W && (uint8_t)(cx[i] - vx + 3) < VIEW_W + 3 && (uint8_t)(cy[i] - vy + 1) < VIEW_H + 1) {
            sum = sum * 5 + town_sign(i);
            if (bit(seen_bits, (uint16_t)cy[i] * MAP_W + cx[i]))
                sum += 777;
        }
    for (i = 0; i < nv; i++)
        if ((uint8_t)(wx[i] - vx) < VIEW_W && (uint8_t)(wy[i] - vy) < VIEW_H)
            sum = sum * 5 + v_mark[i] + d_get(v_mission + i);
    return sum;
}

static void town_number(uint8_t col, uint8_t row, uint8_t k)
{
    static uint8_t n, ink;

    if (k == 255)
        return;
    n = town_sign(k);
    ink = n & 128 ? LIGHT_BLUE : n & 64 ? GREEN : WHITE;
    n &= 63;
    if (n > 9)
        plat_sign(col, row, '0' + n / 10, ink);
    plat_sign(col + 1, row, '0' + n % 10, ink);
}

static const uint8_t dark_flag[4] = { DARK_RED, DARK_BLUE, DARK_YELLOW, 23 };

static void village_marks(uint8_t x, uint8_t y, uint8_t v)       /* (its square's top left pixel) */
{
    static uint8_t n, ink, last, paper;

    n = v_mark[v];
    paper = BLACK;
    x += 6;
    y += 4;
    if (n & MARK_OTHERS) {
        paper = FLAG_COLOUR_0 + power_of(n >> 3 & 7);
        last = BLACK;
        n = 1;
    } else {
        ink = mark_ink[n >> 4];
        last = n & MARK_FAINT ? mark_ink[(n >> 4) + 4] : ink;
        n &= 7;
    }
    for (; n; n--) {
        if (n == 1)
            ink = last;
        plat_fill(x, y, 3, 7, paper);
        plat_fill(x + 1, y + 1, 1, 3, ink);
        plat_fill(x + 1, y + 5, 1, 1, ink);
        x += 2;
    }
    n = d_get(v_mission + v);
    if (n == NONE)
        return;
    x += 2;                                             /* a cross: bright for an expert's mission */
    y++;
    if ((x & 15) > 11 || (x & 15) < 6) {                /* (it would leave the square) */
        x = (x - 6 & 0xF0) + 11;
        y += 5;
    }
    ink = power_of(n & 15);
    ink = n & EXPERT ? FLAG_COLOUR_0 + ink : dark_flag[ink];
    plat_fill(x, y, 5, 6, BLACK);
    plat_fill(x + 2, y + 1, 1, 4, ink);
    plat_fill(x + 1, y + 2, 3, 1, ink);
}

#define NAME_SQUARES 4                  /* a name goes over so many at most: 16 letters */
void signs(uint8_t tx, uint8_t ty, uint8_t over, uint8_t who) __banked
{
    static uint8_t x, y, i;
    static char name[34];

    x = vx + tx;
    y = vy + ty;
    if (over && !bit(seen_bits, (uint16_t)y * MAP_W + x))
        return;
    who &= 15;
    if (who == A_COLONY)
        town_number(tx * 4 + 2, ty * 2 + 1, colony_at(x, y));
    else if (who == A_VILLAGE) {
        for (i = 0; i < nv; i++)
            if (wx[i] == x && wy[i] == y)
                village_marks(tx << 4, ty << 4, i);
    } else if (!over && y) {
        y--;
        for (i = 0; (i = plat_find(cy, y, i, nc)) != 255; i++) {
            over = x - cx[i];
            if (naming & N_TOWN && i == name_col)               /* (he has not said yet what it is called) */
                continue;
            if (over < NAME_SQUARES && bit(seen_bits, (uint16_t)y * MAP_W + cx[i])) {
                name[put_colony_name(name, 0, i)] = 0;
                x = tx << 2;
                over <<= 2;
                for (i = 0; name[i] && i < over + 4; i++)
                    if (i >= over)
                        plat_sign(x++, ty << 1, name[i], WHITE);
                return;
            }
        }
    }
}
