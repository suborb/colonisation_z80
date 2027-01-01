/* What the status line says of the selected unit, or of the square under the map cursor.  In code bank P (bank 30; on the Aquarius+ 43). */
#include "game.h"

#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_30
#pragma constseg BANK_30
#pragma bssseg BANK_30
#endif

/* ---- the status line's second row: the selected unit, or what is under the map cursor (the first row, and the King's question over both, is draw_status) ---- */
static uint8_t terr_open(uint8_t v) { v >>= 5; return v == 0 || v == 2 || v == 6; }      /* no hills or mountains */

static const char *terrain_name(uint8_t v)
{
    uint8_t k = v & 31, f = v >> 5;

    if (k >= 24)
        return other_name[k - 24];
    if (f == 5)
        return other_name[3];
    if (f == 1 || f == 3)
        return other_name[4];
    return (k & 8) ? forest_name[k & 7] : open_name[k & 7];
}

void draw_where(void) __banked
{
    uint8_t c, i;
    uint16_t at;

#ifdef AQPLUS
    panel_text(19, 24);
#else
    status(23);
#endif
    if (sel != 255) {
        para_unit(sel);
#ifndef AQPLUS
        if (utype[sel] != PIONEER)                      /* (he has one, and there is no room for it) */
#endif
        {
            THEN("moves ");
            para_num((umoves[sel] + 2) / 3);
        }
        if (uboard[sel])
            THEN("aboard");
        if (utype[sel] != PIONEER && can_found(sel))
            THEN("B: colony");
        else if (can_join(sel))
            THEN("B: join");
        else if (utype[sel] == PIONEER && !uboard[sel]) {
            THEN("tools ");
            para_num(100 - 20 * (uwork[sel] >> 4));
            i = terrain_map[at = (uint16_t)uy[sel] * MAP_W + ux[sel]];
            if ((i & 31) >= 8 && (i & 31) < 16 && terr_open(i))
                THEN("P: clear");
            else if (!bit(plow_bits, at))
                THEN("P: plow");
            if (!bit(road_bits, at))
                THEN("R: road");
        }
        else if (is_ship(utype[sel])) {
            THEN("");
            para_num(free_holds(sel));
            para_add(" holds free");
            if (can_sail(sel))
                THEN("R: Europe");
        }
    } else if (!viewing)
        para_add("End of Turn. Press Space for the next turn.");
    else if (!ended()) {                       /* nothing selected: say what is under the cursor */
        c = colony_at(curx, cury);
        if (!bit(seen_bits, (uint16_t)cury * MAP_W + curx))
            para_add("Unexplored");
        else if (c != 255) {
            para_town(c);
#ifndef AQPLUS
            if (cnation[c] != PLAYER)                   /* (his own: there is no room) */
#endif
            {
                para_add(" (");
                para_add(nation_name[cnation[c]]);
                para_add(")");
            }
            THEN("population ");
            para_num(cpop[c]);
            if (cnation[c] == PLAYER)
                THEN("Enter: go in");
        } else {
            for (i = 0; i < nv && !(wx[i] == curx && wy[i] == cury); i++)
                ;
            if (i < nv)
                para_add("Native village");
            else {
                for (i = 0; i < nu && !(ux[i] == curx && uy[i] == cury && (unation[i] == PLAYER || in_sight(curx, cury))); i++)
                    ;
                if (i < nu) {
                    para_unit(i);
                    para_add(" (");
                    para_add(nation_name[unation[i]]);
                    para_add(")");
                    if (uflag[i] & (PLOWING | ROADWORK | SENTRY | ROUTED))
                        THEN("A: wake");
                } else {
                    at = (uint16_t)cury * MAP_W + curx;
                    para_add(terrain_name(terrain_map[at]));
                    if (bit(plow_bits, at))
                        para_add(", plowed");
                    if (bit(road_bits, at))
                        para_add(", road");
                }
            }
        }
    }
#ifdef AQPLUS
    panel_text_end();
#else
    status_end();
#endif
}
