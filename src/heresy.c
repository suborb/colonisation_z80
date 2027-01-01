/* A missionary denounces the mission of another power.  The rules are in tools/braves.py.  In code bank K (bank 39); the villages' variables are in bank D. */
#pragma codeseg BANK_39
#pragma constseg BANK_39
#pragma bssseg BANK_39
#include "game.h"
#include "tribes.h"
#include "visit.h"

#define NONE 255
#define EXPERT 16
#define CAPITAL 4

/* natives.c, in bank D */
extern uint8_t v_mission[], v_size[], v_flags[];

static int8_t step_of(int16_t n) { return n >= 75 ? 4 : n / 25 + 1; }

uint8_t denounce(uint8_t power, uint8_t sly) __banked   /* the mission of p_village: does he win?  (sly: an expert) */
{
    static uint8_t t, v, owner, best, capital, m, by, won;
    static int16_t good, bad, rise, fall;

    t = wtribe[p_village];
    m = d_get(v_mission + p_village);
    owner = m & 15;
    best = m & EXPERT;
    capital = d_get(v_flags + p_village) & CAPITAL;
    good = bad = 0;
    colony_worths();                                    /* (as they are now: for anger_by()) */
    for (v = 0; v < nv; v++) {
        if (wtribe[v] != t || wx[v] == 255)
            continue;
        by = anger_by(v);
        if (by == owner)
            good += n_strength;
        else if (by == power)
            bad += n_strength;
        m = d_get(v_mission + v);
        if (m != NONE) {
            rise = d_get(v_size + v);
            if (m & EXPERT)
                rise += rise;
            if (d_get(v_flags + v) & CAPITAL)
                rise += rise;
            good += rise;
        }
    }
    rise = anger_at(t, owner);
    good += capital ? rise << 4 : rise;
    if (!capital)
        bad += anger_at(t, power) >> 1;
    rise = step_of(good);
    fall = step_of(bad);
    if (capital) {
        good += range(1, 20);
        bad += range(1, 20);
        rise += rise;
        fall += fall;
    }
    if (sly) {
        good += good;
        rise += rise;
    }
    if (best) {
        bad += bad;
        fall += fall;
    }
    won = range(1, good + bad > 1 ? good + bad : 1) <= good;
    if (won)
        d_put(v_mission + p_village, sly ? power + EXPERT : power);
    if (!owner)
        offend(t, won ? rise : -rise);
    if (!power)
        offend(t, won ? -fall : fall);
    return won;
}
