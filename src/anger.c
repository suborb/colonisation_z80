/* Which power troubles a village most, and how much: the part of tools/natives.py's anger that looks at towns and soldiers.  natives.c, which asks, makes the village's anger of it.
   In code bank M (bank 41). */
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "game.h"
#include "visit.h"
#include "anger_tab.h"

static const uint8_t built_of[] = { 2, 3, 4, 6, 8 };    /* fourths: how many of the player's buildings count, by difficulty */
extern uint8_t v_mission[];             /* natives.c, bank D: by d_get() */
static int16_t c_worth[MAXC], c_force[25], c_near[6];
static uint8_t c_half[MAXC], c_region[MAXC], c_owner[25], c_narmy;
#ifdef AQPLUS
extern uint8_t c_army[];                /* game.c */
#else
static uint8_t c_army[MAXU];
#endif

void colony_worths(void) __banked                         /* what the towns weigh, and which units are soldiers on land, for anger_by() */
{
    uint8_t k, i, b, pop;
    int16_t n;

    for (k = 0; k < nc; k++) {
        load_colony(k);
        n = 0;
        for (i = 0; i < 6; i++)
            for (b = rec[R_BLD + i]; b; b >>= 1)
                n += b & 1;
        i = 0;
        if (cnation[k] == PLAYER) {
            i = DIFFICULTY;
            n = n * built_of[i] >> 2;
        }
        n = ((n - 8) >> 2) + i;
        pop = rec[R_POP];
        c_worth[k] = n + pop + (pop > 6 ? pop - 6 : 0);
        c_half[k] = pop >> 1;
        plat_peek(REGION_PAGE, (uint16_t)cy[k] * MAP_W + cx[k], &b, 1);
        c_region[k] = b;
    }
    c_narmy = 0;
    for (k = 0; k < nu; k++)
        if (unation[k] < 4 && attack_of[utype[k]] && ux[k] < MAP_W && !is_water_sq(terrain_map[(uint16_t)uy[k] * MAP_W + ux[k]]))
            c_army[c_narmy++] = k;
}

uint8_t anger_by(uint8_t v) __banked                      /* which power most troubles the village (255 none), and how much: n_strength */
{
    static uint8_t i, k, dx, dy, d, x, y, level, by, french, mission, any = 1;
    uint8_t here;                                       /* (on the stack: plat_peek() has its page over half of this bank) */
    static int16_t n;

    x = wx[v];
    y = wy[v];
    level = tribe_level[wtribe[v]];
    plat_peek(REGION_PAGE, (uint16_t)y * MAP_W + x, &here, 1);
    french = power_of(FRANCE);
    by = NONE;

    if (any) {
        for (i = 0; i < 25; i++)
            c_force[i] = 0;
        for (i = 0; i < 4; i++)
            c_near[i] = 0;
        any = 0;
    }
    x -= 2;
    for (d = 0; d < c_narmy; d++) {                     /* soldiers within 2 squares */
        i = c_army[d];
        dx = ux[i] - x;
        if (dx > 4)
            continue;
        dy = uy[i] - y + 2;
        if (dy > 4 || ((dx == 0 || dx == 4) && (dy == 0 || dy == 4)))
            continue;
        k = dy * 5 + dx;
        c_force[k] += attack_of[utype[i]];
        c_owner[k] = unation[i];
        any = 1;
    }
    for (i = 0; any && i < 25; i++)
        if (c_force[i]) {
            dx = i % 5;
            dy = i / 5;
            n = c_force[i];
            if (colony_at(x + dx, y + dy - 2) != 255)
                n >>= 1;
            if (dx == 0 || dx == 4 || dy == 0 || dy == 4)
                n >>= 1;
            c_near[c_owner[i]] += n;
        }
    n_strength = 0;
    x -= 4;                                             /* (6 to the left of the village, and above it) */
    y -= 6;
    for (k = 0; k < nc; k++) {
        dx = cx[k] - x;
        if (dx > 12 || cnation[k] == DEAD)              /* (a lost town is at 255, 255, which would wrap round to the west coast) */
            continue;
        dy = cy[k] - y;
        if (dy > 12)
            continue;
        dx = dx > 6 ? dx - 6 : 6 - dx;
        dy = dy > 6 ? dy - 6 : 6 - dy;
        d = dx > dy ? dx + dy / 2 : dy + dx / 2;
        if (d > 6)
            continue;
        n = ((c_half[k] < level ? c_half[k] : level) + c_worth[k]) * 2 - (d + 1);
        n /= d + 4;
        if (c_region[k] != here)
            n >>= 1;
        n += c_near[cnation[k]];
        if (cnation[k] == french)
            n >>= 1;
        if (cnation[k] == PLAYER && has_father(POCAHONTAS))
            n >>= 1;
        if (n > n_strength) {
            n_strength = n;
            by = cnation[k];
        }
    }
    mission = d_get(v_mission + v);
    if (by != NONE && mission != NONE) {
        if (by != (mission & 15))
            n_strength += mission & EXPERT ? n_strength : n_strength >> 1;
        else
            n_strength -= mission & EXPERT ? n_strength - (n_strength >> 1) : n_strength >> 2;
    }
    return by;
}
