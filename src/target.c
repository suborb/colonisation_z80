/* The King's landings: which port he goes for.  The rules are in tools/revolution.py.  In code bank Q (bank 12) */
#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#include "game.h"
#include "siege_tab.h"

#define PORTS 10

uint8_t target(void) __banked           /* and the_guard; or 255 */
{
    static uint8_t k, i, t, s, n, got, at, foes;
    static uint16_t worth, most;
    static int16_t v, best;

    at = 255;
    best = n = 0;
    for (k = 0; k < nc; k++) {
        if (cnation[k] != PLAYER || !coastal(cx[k], cy[k]) || ++n > PORTS)
            continue;
        t = rebels_in(k);                               /* (that loads its record) */
        foes = 0;
        v = (125 - t) * cpop[k];
        worth = (stock(G_MUSKETS) + 50) / 100 + 1;
        got = 100 - t;
        for (i = 0; i < nu; i++) {                      /* who stands there, and how many of the King's men beside it */
            t = utype[i];
            if (unation[i] == KING) {
                if (t != MAN_O_WAR && (uint8_t)(ux[i] - cx[k] + 1) < 3 && (uint8_t)(uy[i] - cy[k] + 1) < 3)
                    foes++;
            } else if (unation[i] == PLAYER && ux[i] == cx[k] && uy[i] == cy[k] && !is_ship(t)) {
                s = siege_def[t];
                if (s > 1)
                    v -= 75;
                if (t == ARTILLERY && uflag[i] & HURT)
                    s -= 2;
                s <<= 3;
                if ((t == SOLDIER || t == DRAGOON) && uspec[i] == VETERAN)
                    s += s >> 1;
                worth += s >> 4;
            }
        }
        if (v < got)
            v = got;
        i = count_forts();
        if (i == 3)
            worth += worth;
        else if (i == 2)
            worth += worth >> 1;
        worth = worth > foes ? worth - foes : 0;
        if (worth > 255)
            worth = 255;
        s = worth >> 3;                                 /* has he enough for it? */
        if (!s || force[0] >= force[1] + force[2])
            s = 1;
        most = force[0] + (force[1] < s ? force[1] : s);
        most += force[2] < s ? force[2] : s;
        if (most >= worth && most)
            v += 16384;
        else if (most >= 6)
            v += 8192;
        if (v >= best) {                                /* (of equals the last) */
            best = v;
            at = k;
            the_guard = worth;
        }
    }
    return at;
}
