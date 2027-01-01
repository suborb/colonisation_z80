/* The King's army before the war, the power that joins us in it, and the powers our privateers have wronged.  The rules are in tools/revolution.py: tools/play_check.py compares this with them.  In code bank H (bank 36) */
#pragma codeseg BANK_36
#pragma constseg BANK_36
#pragma bssseg BANK_36
#include "game.h"
#include "rally_tab.h"
#define SOME
#define USES_ATTACK_OF
#include "combat_tab.h"

#define A_UNIT 1800
#define SOLDIER 1
#define DRAGOON 4
#define CONT_CAVALRY 7
#define CONT_ARMY 9
#define ARTILLERY 11
#define PRIVATEER 16
#define FRIGATE 17
#define MAN_O_WAR 18
#define VETERAN 21

static uint16_t land[4], afield[4], folk[4];            /* of each power: its strength ashore, how much of that is outside its towns, and its people */
static uint8_t ships[4], raiders[4], towns[4];          /* (raiders: privateers and frigates) */

static void count_powers(void)
{
    static uint8_t i, n, t, s;

    for (n = 0; n < 4; n++) {
        land[n] = afield[n] = folk[n] = 0;
        ships[n] = raiders[n] = towns[n] = 0;
    }
    for (i = 0; i < nu; i++) {
        n = unation[i];
        t = utype[i];
        if (n > 3 || t > MAN_O_WAR)
            continue;
        if (is_ship(t)) {
            ships[n]++;
            if (t == PRIVATEER || t == FRIGATE)
                raiders[n]++;
            continue;
        }
        if (t < 10)
            folk[n]++;
        s = attack_of[t] * 8;
        if ((t == SOLDIER || t == DRAGOON) && uspec[i] == VETERAN)
            s += s >> 1;
        land[n] += s;
        if (colony_at(ux[i], uy[i]) == 255 && (afield[n] += s) > 255)
            afield[n] = 255;
    }
    for (i = 0; i < nc; i++) {
        n = cnation[i];
        if (n < 4) {
            towns[n]++;
            folk[n] += cpop[i];
        }
    }
}

uint8_t out_armed(uint8_t n) __banked
{
    count_powers();
    return afield[n] > afield[0] ? afield[n] - afield[0] : 0;
}

void find_allies(void) __banked                         /* as we declare: who may join us, with what, and who hires out soldiers */
{
    static uint8_t n, low, high, h, cap;
    static uint16_t worth[4];

    count_powers();
    low = high = 1;
    for (n = 1; n < 4; n++) {
        worth[n] = ships[n] * 3 + towns[n] * 2 + folk[n];
        if (worth[n] < worth[low])
            low = n;
        if (worth[n] >= worth[high])
            high = n;
    }
    n = low == high ? 1 : 6 - low - high;
    if (!(crown[2] & 1) && towns[low]) {
        cede(low, n);
        count_powers();
    }
    ALLY = n;
    HIRER = high;
    h = 4 - DIFFICULTY;
    cap = (raiders[n] + (h >> 1) + 4) >> 1;
    AID_SHIPS = cap;
    cap += cap;
    AID_GUNS = ((land[n] + 1) / 32 + (h >> 1) + 4) >> 1;
    if (AID_GUNS > cap)
        AID_GUNS = cap;
    AID_HORSE = ((afield[n] + 1) / 16 + (h >> 1) + 2) >> 1;
    if (AID_HORSE > cap)
        AID_HORSE = cap;
    cap = 3 * cap - AID_GUNS - AID_HORSE;
    AID_FOOT = (folk[n] / 10 + h + 5) >> 1;
    if (AID_FOOT > cap)
        AID_FOOT = cap;
}

static uint8_t port(uint8_t k) { return cnation[k] == PLAYER && coastal(cx[k], cy[k]); }

static void land_some(uint8_t type, uint8_t n, uint8_t k)
{
    while (n--)
        new_unit(type, cx[k], cy[k], NO_SPECIALTY);
}

void help_lands(void) __banked                          /* each turn once they have joined, as long as they have ships: a man-o-war and up to six units, at one of our ports, the bigger the likelier */
{
    static uint8_t k, d, x, y, horse, guns, foot;
    static uint16_t n;

    if (next_father == HELP || !AID_SHIPS || free_slot() > MAXU - 8)
        return;
    n = 0;
    for (k = 0; k < nc; k++)
        if (port(k))
            n += cpop[k];
    if (!n)
        return;
    horse = rnd();
    n = ((uint16_t)horse << 8 | rnd()) % n;
    for (k = 0; !port(k) || n >= cpop[k]; k++)
        if (port(k))
            n -= cpop[k];
    for (d = 0; d < 8; d++) {
        x = cx[k] + DX[d];
        y = cy[k] + DY[d];
        if (bit(ocean_bits, (uint16_t)y * MAP_W + x) && !blocked_for(PLAYER, x, y))
            break;
    }
    if (d == 8)                                         /* no way in: another turn */
        return;
    AID_SHIPS--;
    horse = AID_HORSE < 2 ? AID_HORSE : 2;
    guns = AID_GUNS < 2 ? AID_GUNS : 2;
    foot = 6 - horse - guns;
    if (foot > AID_FOOT)
        foot = AID_FOOT;
    AID_HORSE -= horse;
    AID_GUNS -= guns;
    AID_FOOT -= foot;
    new_unit(MAN_O_WAR, x, y, NO_SPECIALTY);
    land_some(CONT_ARMY, foot, k);
    land_some(CONT_CAVALRY, horse, k);
    land_some(ARTILLERY, guns, k);
    tell_tale(TALE_LANDS, ALLY, k);
}

/* ---- sneak attacks ---- */
uint8_t secret(uint8_t n) __banked { return (uint8_t)(n - 1) < 3 && pact[n - 1] == WAR && pact_until[n - 1] == SECRET; }

uint8_t treaty(uint8_t n) __banked { return pact_of(PLAYER, n) == PEACE || secret(n); }         /* as far as we know */

uint8_t open_war(uint8_t a, uint8_t b) __banked         /* (those who mean to surprise us do not give themselves away) */
{
    return pact_of(a, b) == WAR && !((a == PLAYER || b == PLAYER) && secret(a | b));
}

void piracy(uint8_t n) __banked                         /* our privateer has attacked somebody of power n */
{
    if (rnd() % 101 > DIFFICULTY)
        return;
    count_powers();
    if (land[n] >= land[PLAYER])
        PLOTS |= 1 << n;
}

void betrayed(uint8_t i, uint8_t kind) __banked         /* unit i attacks one of ours, of that kind */
{
    static uint8_t n;

    n = unation[i];
    if (kind != PRIVATEER && utype[i] != PRIVATEER && secret(n)) {
        pact_until[n - 1] = turn + TRUCE;               /* (now it is a war like any other) */
        tell_tale(TALE_SNEAK, n, 255);
    }
}

static void plot(void)                                  /* who bears us a grudge drops the treaty, once it has run its time, and does not say so */
{
    static uint8_t n;

    for (n = 1; n < 4; n++)
        if (PLOTS >> n & 1 && pact[n - 1] == PEACE && turn >= pact_until[n - 1] && !(rnd() & 3)) {
            PLOTS &= ~(1 << n);
            pact[n - 1] = WAR;
            pact_until[n - 1] = SECRET;
        }
}

void kings_army(void) __banked                          /* what he puts aside each turn buys him a unit now and then.  (The money is in purse[0], which the player has no use for) */
{
    static uint8_t n, k, foot, horse, guns;

    if (rebellion)
        return;
    plot();
    n = 10 + 8 * DIFFICULTY;
    k = turn >= 408 ? 3 : turn >= 308 ? 2 : turn >= 108 ? 1 : 0;          /* 1750, 1700, 1600 */
    purse[0] += (uint16_t)n << k;
    if (purse[0] < A_UNIT)
        return;
    purse[0] -= A_UNIT;
    foot = force[0];
    horse = force[1];
    guns = force[2];
    k = 0;
    if ((uint8_t)(foot + 2) / 3 > horse)
        k = 1;
    if (foot >> 2 > guns)
        k = 2;
    if ((foot + horse + guns + 5) / 10 > force[3])
        k = 3;
    if (force[k] == 255)
        return;
    force[k]++;
    tell_tale(TALE_ARMY, rally_force[k], 255);
}

uint8_t landings(uint8_t k, uint8_t x, uint8_t y) __banked      /* how many squares beside town k his men can step on from here */
{
    static uint8_t d, n;

    for (d = n = 0; d < 8; d++)
        n += lands_on(k, x + DX[d], y + DY[d]);
    return n;
}

/* ---- the war is nearly lost ---- */
uint8_t warned[2];                                      /* what was told last, and its number */

void warn(void) __banked                                /* after tide(): told when it is another thing, or another number, than the last time */
{
    static uint8_t k, ports, towns, kind, n;
    static uint16_t ours, his;

    kind = 0;
    if (rebellion == 1) {
        ports = towns = 0;
        ours = his = 0;
        for (k = 0; k < nc; k++)
            if (cnation[k] == PLAYER) {
                towns++;
                ports += port(k);
                ours += cpop[k];
            } else if (cnation[k] == KING)
                his += cpop[k];
        if (ports < 3) {
            kind = TALE_PORTS;
            n = ports;
        }
        k = (his + 1) * 100 / (ours + his + 2);
        if (k >= 80) {
            kind = TALE_PEOPLE;
            n = k;
        }
        if (towns < 3) {
            kind = TALE_TOWNS;
            n = towns;
        }
        if (kind && (kind != warned[0] || n != warned[1]))
            tell_tale(kind, n, 255);
    }
    warned[0] = kind;
    warned[1] = n;
}
