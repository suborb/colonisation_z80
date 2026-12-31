/* What is told in a box of its own on the map, in the Amiga's words, one box after another; and what is said about a place for a town.  hints.c asks for them (hint TALE_BOX).
   When, in the Amiga's program: @WELLSEASONED hunk 89 +$414E, @REFIT hunk 79 +$2DA, @KINGVICTORY hunk 96 +$6422, @EXTINCT hunk 89 +$27E, @USEDUPTOOLS hunk 62 +$1E0, @REBELUP, @REBELUP50 and @REBELDOWN hunk 70
   +$2328, the places for towns hunk 15 +$17F4.  PORT: here and not in tools/texts.py, whose bank is full.
   On the Next in bank 30, after the towns' records; on the Aquarius+ in bank 43. */
#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma constseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_30
#pragma constseg BANK_30
#pragma bssseg BANK_30
#endif
#include "game.h"
#include "texts.h"
#include "tribe_text.h"

#define NONE 255
#define PIONEER 2
#define CONVERT 27
#define MOST 8
#define UNTOLD 255

static uint8_t n_tales, t_kind[MOST], t_arg[MOST], t_town[MOST];
static uint8_t tens;                    /* how many tens of percent for independence he has been told of */
static uint8_t t_pick;                  /* a question: 0 no, 1 yes */

/* ---- the list ---- */
void tales_forget(void) __banked
{
    n_tales = 0;
    tens = UNTOLD;
}

void tell_tale(uint8_t kind, uint8_t arg, uint8_t town) __banked
{
    if ((kind < TALE_SEA && options & NO_REPORTS) || n_tales >= MOST)
        return;
    t_kind[n_tales] = kind;
    t_arg[n_tales] = arg;
    t_town[n_tales++] = town;
}

uint8_t tale_due(void) __banked
{
    if (tens == UNTOLD)
        tens = rebels / 10;
    t_pick = 0;
    return n_tales;
}

static void told(void)                                  /* the first of them has been read */
{
    static uint8_t i;

    n_tales--;
    for (i = 0; i < n_tales; i++) {
        t_kind[i] = t_kind[i + 1];
        t_arg[i] = t_arg[i + 1];
        t_town[i] = t_town[i + 1];
    }
}

uint8_t tale_does(uint8_t key, uint8_t row) __banked
{
    static uint8_t kind;

    kind = t_kind[0];
    if (kind >= TALE_NO_PORT) {
        if (row != 255) {                               /* (each has a row or two) */
            if (row >= gold_top && row <= gold_end)
                ;
            else if ((t_pick && row < gold_top && row + 4 > gold_top) || (!t_pick && row > gold_end && row < gold_end + 4))
                t_pick ^= 1;
            else
                return HINT_STAYS;
        } else if (key == K_UP || key == K_DOWN) {
            t_pick ^= 1;
            return HINT_MOVED;
        } else if (key == K_ESC)
            t_pick = 0;
        else if (key != K_ENTER && key != ' ')
            return HINT_STAYS;
    }
    told();
    return kind >= TALE_NO_PORT && t_pick && good_site(kind + 1) ? HINT_FOUND : HINT_CLOSES;
}

/* ---- the words ---- */
static void share(const char *a, uint8_t n, const char *b)
{
    para_add(a);
    para_num(n);
    para_add(b);
}

static void town_of(uint8_t k)
{
    para_add("{");
    para_town(k);
    para_add("{");
}

static const char *const tribe_word[8] = { TRIBE_WORDS };
static const char *const beaten[8] = { "the Holy Roman Empire", "the Portuguese", "the Ottoman Turks", "the Barbary Pirates", "Russia", "Prussia", "Sweden", "Denmark" };

void draw_tale(void) __banked
{
    static uint8_t kind, arg, k, row;

    kind = t_kind[0];
    arg = t_arg[0];
    k = t_town[0];
    if (kind != TALE_KING)
        speaker(kind == TALE_REFIT || kind == TALE_SEA ? SAILOR : kind == TALE_REBELS || kind == TALE_TORIES || kind == TALE_EXTINCT ? GENTLEMAN : SCOUT_MAN);
    para(3);
    if (kind == TALE_SEASONED)
        para_add("Our {Scouts{ have improved to {Seasoned{ status, Your Excellency.");
    else if (kind == TALE_NO_TOOLS)
        para_add("Our {pioneer{ has reverted to {colonist{ status after using all its {tools{.");
    else if (kind == TALE_REFIT) {
        para_add("{");
        para_add(unit_name[arg]);
        para_add("{ has completed its repairs in ");
        if (k == NONE) {
            para_add("{");
            para_add(home_port);
            para_add("{");
        } else
            town_of(k);
        para_add(".");
    } else if (kind == TALE_EXTINCT) {
        para_add("The ");
        para_add(tribe_word[arg]);
        para_add(" tribe has been wiped out.");
    } else if (kind == TALE_KING) {
        para_add("\"To celebrate our recent victory over ");
        para_add(beaten[turn / 15 & 7]);
        share(", we have magnanimously decided to LOWER your tax rate by {", arg, "%{.  The tax rate is now {");
        share("", tax, "%{.  You may, as always, kiss our royal pinky ring.\"");
    } else if (kind == TALE_REBELS) {
        share("{Rebel{ sentiment is rising in the colonies, Your Excellency!  {", arg, "%{ of the population supports the idea of independence from ");
        para_add(country_of(PLAYER));
        para_add(arg >= 50 ? ".  Some of the Founding Fathers think we should request an audience with the King and declare our independence!"
            : ".  As our colonists begin to feel more self-sufficient, they also become more productive.  Any colony with at least {50%{ Sons of Liberty membership receives a {+1{ production bonus.");
    } else if (kind == TALE_TORIES) {
        share("{Tory{ sentiment is once again on the rise in the colonies, Your Excellency.  Only {", arg, "%{ of the population now supports the notion of independence from ");
        para_add(country_of(PLAYER));
        para_add(".");
    } else if (kind == TALE_SEA)
        para_add("It may surprise you to learn that colonies cannot be built at sea.");
    else if (kind == TALE_NEAR) {
        para_add("This land is too near to ");
        town_of(k);
        para_add(" for a new colony, Your Excellency.");
    } else if (kind == TALE_MOUNTAIN)
        para_add("Colonies cannot be built in the {mountains{, Your Excellency.");
    else if (kind == TALE_ARCTIC)
        para_add("Colonies cannot be built in the {arctic{, Your Excellency.");
    else if (kind == TALE_NO_PORT)
        para_add("This square does not have access to the {ocean{, Your Excellency.  If we build a {colony{ here we must transport its produce to {port{ using {wagon trains{, which we can build in any colony.");
    else if (kind == TALE_NO_SPACES)
        para_add("There are only a few productive squares adjacent to this square, Your Excellency.  A colony built here may have a lower potential for growth than we hope.  Perhaps we should move on to a larger area?");
    else
        para_add("None of the spaces surrounding this square are forested, Your Excellency.  A colony built here will have a hard time getting enough lumber to supply its carpenters.");
    row = para_end();
    if (kind >= TALE_NO_PORT) {
        small_line(row + 1, kind == TALE_NO_PORT ? "\"Oh, I forgot about that.\"" : "Cancel action.", t_pick ? BG_HEAD : GOLD);
        small_end();
        small_line(row + 3, kind == TALE_NO_PORT ? "\"And that is exactly what I had in mind.\"" : "Build colony anyway.", t_pick ? GOLD : BG_HEAD);
        small_end();
    }
    para_text(23, kind >= TALE_NO_PORT ? choose_hint : go_hint);
}

void wagon_words(uint8_t lost, uint8_t tribe) __banked  /* a visit to an angry tribe (visit.c) */
{
    para(3);
    para_add(lost ? "Your Excellency!  Our {wagon train{ has disappeared without a trace in {" : "\"We grudgingly receive your wagons in spite of the atrocities you have committed against the {");
    para_add(tribe_word[tribe]);
    para_add(lost ? "{ country." : "{ people.\"");
    para_end();
}

/* ---- a place for a town ---- */
uint8_t good_site(uint8_t from) __banked                /* the chosen unit is to found one here: 0 when something is said about it first.  from: the questions before that one have been answered */
{
    static uint8_t i, d, x, y, v, n, wood;
    static uint16_t at;

    i = sel;
    if (utype[i] > 5 || uspec[i] == CONVERT || rebellion || colony_at(ux[i], uy[i]) != 255)
        return 1;
    x = ux[i];
    y = uy[i];
    v = terrain_map[(uint16_t)y * MAP_W + x];
    if (uboard[i] || is_water_sq(v)) {
        tell_tale(TALE_SEA, 0, 0);
        return 0;
    }
    for (d = 0; d < 8; d++) {
        n = colony_at(x + DX[d], y + DY[d]);
        if (n != 255) {
            tell_tale(TALE_NEAR, 0, n);
            return 0;
        }
    }
    if (v >> 5 == 5 || (v & 31) == 24) {
        tell_tale(v >> 5 == 5 ? TALE_MOUNTAIN : TALE_ARCTIC, 0, 0);
        return 0;
    }
    if (options & NO_HINTS)                             /* PORT */
        return 1;
    if (from <= TALE_NO_PORT && !coastal(x, y)) {
        tell_tale(TALE_NO_PORT, 0, 0);
        return 0;
    }
    if (DIFFICULTY > 1)
        return 1;
    n = wood = 0;
    for (d = 0; d < 9; d++) {                           /* this square too */
        at = (uint16_t)y * MAP_W + x;
        if (d < 8)
            at += DX[d] + (int16_t)DY[d] * MAP_W;
        v = terrain_map[at];
        if (is_water_sq(v))
            ;
        else if (v & 0x20)                                   /* hills or mountains */
            n++;
        else {
            v &= 31;
            if (v != 24 && v != 1)                      /* (nor desert) */
                n++;
            if (v >= 8 && v < 24)
                wood = 1;
        }
        v = resource_map[at >> 1];
        if (at & 1)
            v >>= 4;
        v &= 15;
        if (v && v != LOST_CITY)                        /* a prime resource counts as one more, fish too */
            n++;
    }
    if (from <= TALE_NO_SPACES && n < 4) {
        tell_tale(TALE_NO_SPACES, 0, 0);
        return 0;
    }
    if (from <= TALE_NO_WOOD && !wood) {
        tell_tale(TALE_NO_WOOD, 0, 0);
        return 0;
    }
    return 1;
}

uint8_t founds_at_once(void) __banked                   /* he joins the town or founds one with B; a pioneer, for whom that is a road, by way of the orders */
{
    return can_join(sel) || (utype[sel] != PIONEER && can_found(sel)) || order_now(DO_FOUND);
}

/* ---- as a turn ends ---- */
void mend(void) __banked                                /* ships under repair in a town: two turns' work in each (tools/combat.py) */
{
    static uint8_t i;

    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && uflag[i] & HURT && is_ship(utype[i]) && ux[i] < MAP_W) {
            if (uwork[i] > 2)
                uwork[i] -= 2;
            else {
                uwork[i] = 0;
                uflag[i] &= ~HURT;
                tell_tale(TALE_REFIT, utype[i], colony_at(ux[i], uy[i]));
            }
        }
}

static void mood(void)                                  /* what the colonies think of independence, at every ten per cent */
{
    static uint8_t k, n;

    if (tens == UNTOLD)
        tens = rebels / 10;
    n = 0;
    for (k = 0; k < nc; k++)
        if (cnation[k] == PLAYER && n < 4)
            n += cpop[k];
    if (rebellion || n < 4)
        return;
    if (rebels / 10 > tens) {
        tens = rebels / 10;
        tell_tale(TALE_REBELS, rebels, 0);
    } else if ((uint8_t)(rebels + 4) / 10 < tens) {
        tens = rebels / 10;
        tell_tale(TALE_TORIES, rebels, 0);
    }
}

void tidings(void) __banked                             /* what the calendar brings.  PORT: he is warned ten years before the end */
{
    mood();
    if (turn == 108 && !(options & NO_HINTS))
        tell_later(EV_FAITH, 255, 1, 0);
    else if (turn == PEACE_ENDS - 20 && !rebellion)
        tell_later(EV_FAITH, 255, 2, 0);
    else if (turn == WAR_ENDS - 20 && rebellion == AT_WAR)
        tell_later(EV_FAITH, 255, 3, 0);
}
