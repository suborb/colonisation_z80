/* How a town's Sons of Liberty rise and fall in a turn, and what is told of it: tools/economy.py is the reference.  On the Next in code bank M (bank 41), on the Aquarius+ in bank 43. */
#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#endif
#include "game.h"

#define ST_MAJORITY 1                   /* R_STATUS */
#define ST_UNANIMOUS 2
#define ST_BEHIND 4                     /* an inefficient government */

void sentiment(int16_t made) __banked                               /* the open town's, which makes so many bells: both counts fade by a 64th */
{
    static uint16_t bells, cap;
    static uint8_t s, st, was, kind;

    bells = get16(R_BELLS);
    cap = get16(R_BELLS_CAP);
    was = town_sons();
    st = rec[R_STATUS];
    if ((int16_t)rec[R_POP] > made)
        made -= was / 20;
    cap -= cap >> 6;
    if (cap == 0)
        cap = 1;
    cap += 2 * (uint16_t)rec[R_POP];
    bells -= bells >> 6;
    if (made < 0 && bells < (uint16_t)-made)
        bells = 0;
    else
        bells += made;
    if (bells > cap)
        bells = cap;
    put16(R_BELLS, bells);
    put16(R_BELLS_CAP, cap);
    s = town_sons();
    kind = 0;
    if (s >= 50 && !(st & ST_MAJORITY)) {
        st |= ST_MAJORITY;
        kind = EV_MAJORITY;
    } else if (s >= 100 && !(st & ST_UNANIMOUS)) {
        st |= ST_UNANIMOUS;
        kind = EV_ALL_REBELS;
    } else if (s < 95 && (st & ST_UNANIMOUS)) {
        st &= ~ST_UNANIMOUS;
        kind = EV_NOT_ALL;
    } else if (s < 50 && (st & ST_MAJORITY)) {
        st &= ~ST_MAJORITY;
        kind = EV_NO_MAJORITY;
    } else if (s / 10 > was / 10)                       /* TABLE (hunk 93 +$D7C): told at every ten per cent */
        kind = EV_SONS_UP;
    else if ((uint8_t)(s + 4) / 10 < was / 10)
        kind = EV_SONS_DOWN;
    if (cnation[rec_col] == PLAYER) {
        if (kind)
            tell_later(kind, rec_col, s, 0);
        kind = 0;
        was = 10 - DIFFICULTY;                          /* TABLE (hunk 93 +$DFE): so many Tories, and everybody makes 1 less */
        if ((uint16_t)rec[R_POP] * (uint8_t)(100 - s) / 100 >= was) {
            if (!(st & ST_BEHIND))
                kind = EV_INEFFICIENT;
            st |= ST_BEHIND;
        } else {
            if (st & ST_BEHIND)
                kind = EV_EFFICIENT;
            st &= ~ST_BEHIND;
        }
        if (kind)
            tell_later(kind, rec_col, was, 0);
    }
    rec[R_STATUS] = st;
}
