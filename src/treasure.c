/* A treasure in one of the player's ports, and those of the other powers: what they find in the lost cities and in the villages they burn, and the way home with it.  The rules are in tools/rivals.py and
   tools/combat.py: tools/play_check.py compares this with them.  In code bank R on the Next (bank 42), in bank 12 on the Aquarius+: where there is room. */
#include "game.h"
#include "combat.h"
#include "texts.h"

#define TREASURE 10
#define GALLEON 15
#define CAPITAL 4                       /* v_flags */

extern uint8_t v_flags[];               /* natives.c, in bank D */

#ifdef AQPLUS
#pragma codeseg BANK_12
#pragma constseg BANK_12
#pragma bssseg BANK_12
#else
#pragma codeseg BANK_42
#pragma constseg BANK_42
#pragma bssseg BANK_42
#endif

uint8_t h_unit, h_pick, h_pct;          /* the one the King would take, the line chosen, the share that is kept (not static for the checks) */
uint16_t h_sum;                         /* and the gold it has brought */

void treasure_sold(uint8_t i) __banked                  /* (of two that come to Europe at once the sum is told) */
{
    static uint16_t n;

    n = uspec[i] * (100 - h_pct);                       /* (hundreds of gold, and hundredths) */
    gold += n;
    if (fight != CASHED)
        h_sum = 0;
    h_sum += n;
    fight = CASHED;
    lose_unit(i);
}

uint8_t treasure_home(uint8_t i) __banked               /* treasure has come to a port, or to Europe */
{
    static uint8_t j;

    if (utype[i] != TREASURE)
        return 0;
    h_pct = tax;
    if (ux[i] == IN_PORT) {
        if (h_pct > 50)
            h_pct = 50;
        treasure_sold(i);
        return 1;
    }
    if (colony_at(ux[i], uy[i]) == 255 || !coastal(ux[i], uy[i]))
        return 0;
    if (rebellion) {                                    /* foreign agents buy it */
        h_pct = 0;
        treasure_sold(i);
        return 1;
    }
    if (!has_father(CORTES)) {
        for (j = 0; j < nu; j++)
            if (unation[j] == PLAYER && utype[j] == GALLEON)
                return 0;                               /* he has a galleon for it */
        h_pct += h_pct;
        j = 50 + 5 * DIFFICULTY;
        if (h_pct < j)
            h_pct = j;
    }
    if (h_pct > 90)
        h_pct = 90;
    h_unit = i;
    h_pick = 0;
    fight = KINGS_OFFER;
    return 1;
}

void draw_treasure(void) __banked
{
    static uint8_t text;

    box();
    told_s[0] = people_of(PLAYER);
    told_s[1] = home_port;
    told_s[2] = country_of(PLAYER);
    told_n[0] = told_n[1] = h_pct;
    told_n[2] = h_sum;
    speaker(GENTLEMAN);
    if (fight == KINGS_OFFER) {
        text = has_father(CORTES) != 0 ? T_KINGGALLEON3 : T_KINGGALLEON2;
        tell(3, text);
        tell_line(15, text, 1, h_pick ? BG_HEAD : GOLD);
        tell_line(17, text, 2, h_pick ? GOLD : BG_HEAD);
        para_text(23, choose_hint);
        return;
    }
    told_n[0] = h_sum / (uint8_t)(100 - h_pct) * 100;
    tell(3, rebellion != 0 ? T_CASHTREASURE : T_LOOTCASH);
    para_text(23, go_hint);
}

/* ---- the other powers' ---- */
void rival_hoard(uint8_t n, uint8_t x, uint8_t y, uint8_t much) __banked        /* in hundreds of gold: somebody has to take it to a town of theirs */
{
    static uint8_t u;

    u = new_unit(TREASURE, x, y, much);
    if (u)
        unation[u - 1] = n;
    else
        pay_in(n, 100 * (uint16_t)much);
}

void rival_loots(uint8_t n, uint8_t v, uint8_t level) __banked          /* they burn a village */
{
    level = loot(level | RIVALS, d_get(v_flags + v) & CAPITAL);
    if (level)
        rival_hoard(n, wx[v], wy[v], level);
}

void rival_cash(uint8_t i) __banked                     /* it has come to their town: it is theirs, and we hear of it */
{
    tell_tale(TALE_FLEET, uspec[i], unation[i]);
    pay_in(unation[i], 100 * (uint16_t)uspec[i]);
    lose_unit(i);
}

void rival_finds(uint8_t i) __banked                    /* in a lost city */
{
    static uint8_t what, v;

    v = terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]];
    what = rnd() % 9;
    if (what == 1)                                      /* burial mounds: treasure, nothing, or trinkets */
        what = rnd() % 3;
    else if (!what) {                                   /* the Seven Cities are in high land or in deserts */
        if (!((v & 32) || (v < 24 && (v & 7) == 1)) || (rumours & 56) == 56)
            return;
        rumours += 8;
    }
    if (!what)
        rival_hoard(unation[i], ux[i], uy[i], range(21, 40));
    else if (what == 2)                                 /* ruins, or trinkets */
        pay_in(unation[i], 10 * range(3, 24));
}
