/* The screen of a fight (the rules are in combat.c), and the variables the two share.  Those are in the main memory, the rest in code bank M (bank 41). */
#pragma constseg BANK_41
#include "game.h"
#include "combat.h"
#include "texts.h"
#include "tribe_text.h"

uint8_t uflag[MAXU];                    /* FORT, HURT, PLOWING, ROADWORK */
uint8_t uwork[MAXU];
uint8_t fight, f_unit, f_x, f_y, f_pick, f_who, f_end, f_fate, f_town, f_extra, f_kind, f_breaks, f_lines, f_foe, f_now;
int16_t f_att, f_def;
uint16_t f_sum;

#pragma codeseg BANK_41

#define VETERAN 21
#define SERVANT 25
#define NONE 255

static const char *const tribe_of[8] = { TRIBE_WORDS };
static const char *const homes[8] = { TRIBE_PLACES };

static const char *ours, *noun, *adj, *mine;            /* "English"; "Dutch" or "Tories"; "Dutch" or "Tory"; "Dragoons" */
static char close_to[33];                                   /* the town nearest to the fight */
static uint8_t line;

static const char *who(void) { return f_who == VILLAGERS ? "villagers" : f_who == TOWNSMEN ? "townsmen" : unit_name[f_who]; }

static void next(uint8_t id) { line = tell(line, id) + 1; }

static void find_near(void)
{
    static uint8_t k, best, d, e, at;

    best = NONE;
    at = 0;
    for (k = 0; k < nc; k++) {
        d = cx[k] > f_x ? cx[k] - f_x : f_x - cx[k];
        e = cy[k] > f_y ? cy[k] - f_y : f_y - cy[k];
        if (e > d)
            d = e;
        if (d < best) {
            best = d;
            at = k;
        }
    }
    close_to[put_colony_name(close_to, 0, at)] = 0;
}

static void parties(uint8_t we_first)                   /* told_s: one side, and the unit; then the other */
{
    told_s[0] = we_first ? ours : adj;
    told_s[1] = we_first ? mine : who();
    told_s[2] = we_first ? adj : ours;
    told_s[3] = we_first ? who() : mine;
}

static void loser(uint8_t we)                           /* what became of him */
{
    static uint8_t kind;

    kind = we ? f_kind : f_who;
    parties(we);
    if (f_fate == DEMOTED) {
        told_s[2] = unit_name[f_now];
        next(T_DEMOTE);
    } else if (f_fate == DAMAGED) {
        told_s[2] = "port";
        next(is_ship(kind) ? T_SHIPDAMAGE : T_ARTILLERY);
    } else if (f_fate == CAPTURED) {
        told_s[1] = ours;
        told_n[0] = 100 * (uint16_t)f_now;
        next(kind == 10 ? T_LOOTCAPTURE : kind ? T_WAGONCAPTURE : T_COLONISTCAPTURE);
    } else if (is_ship(kind))
        next(T_SHIPSUNK);
    else if (kind == 11)
        next(T_ARTILLERY2);
    else if (we || f_foe < 8) {
        para(line);
        para_add("The ");
        para_add(told_s[0]);
        para_add(" ");
        para_add(told_s[1]);
        para_add(" are lost.");
        line = para_end() + 1;
    }
}

static void promoted(void)
{
    static uint8_t s;

    s = uspec[f_unit];
    told_s[0] = utype[f_unit] != f_kind || s == VETERAN ? mine : ours;
    told_s[1] = s == SERVANT ? "petty criminal" : "indentured servant";
    told_s[2] = s == SERVANT ? "indentured servant" : "free colonist";
    next(utype[f_unit] != f_kind ? T_CONTINENTAL : s == VETERAN ? T_VETERAN : T_VALOR);
}

static void outcome(void)
{
    if (f_end == EVADED) {
        parties(0);
        next(T_EVASIVE);
        return;
    }
    told_s[0] = f_foe < 8 ? ours : noun;
    told_s[1] = f_foe < 8 ? adj : ours;
    told_s[2] = f_foe < 8 ? who() : mine;
    told_s[3] = close_to;
    if (f_end != WON) {
        next(f_foe < 8 ? T_EUROPELOSE : T_INDIANWIN0);
        loser(1);
        return;
    }
    if (f_town == TAKEN) {
        told_s[2] = close_to;
        next(T_CAPTURED3);
    } else if (f_town == BURNT) {
        told_s[0] = ours;
        told_s[1] = adj;
        told_s[2] = homes[f_foe - 8];
        told_n[0] = f_sum * 100;
        next(f_sum ? T_LOOT : T_LOOT2);
    } else {
        next(f_foe < 8 ? T_EUROPEWIN : T_INDIANLOSE);
        if (f_town == SMALLER) {
            para_text(line, "Part of the village is burnt.");
            line += 2;
        } else
            loser(0);
    }
    if (f_extra & PROMOTED)
        promoted();
    if (f_extra & JOINED) {
        told_s[0] = adj;
        told_s[1] = ours;
        next(T_INDIANSLAVES);
    }
    if (f_extra & BOWED) {
        para(line);
        para_add("The whole ");
        para_add(adj);
        para_add(" tribe submits.");
        para_end();
    }
}

static void to_choose(uint8_t i, const char *text)
{
    small_line(12 + 2 * i, text, i == f_pick ? GOLD : BG_HEAD);
    small_end();
}

void draw_fight(void) __banked
{
    static uint8_t i;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    ours = people_of(PLAYER);
    line = 3;
    if (f_end == CASHED && fight == RESULT) {
        para_text(0, "News from Europe");
        speaker(GENTLEMAN);
        told_s[0] = ours;
        told_s[1] = home_port;
        told_n[0] = f_sum / (uint8_t)(100 - f_who) * 100;
        told_n[1] = f_who;
        told_n[2] = f_sum;
        next(T_LOOTCASH);
        para_text(23, go_hint);
        return;
    }
    noun = adj = f_foe >= 8 ? tribe_of[f_foe - 8] : f_foe == 5 ? "Tory" : people_of(f_foe);
    if (f_foe == 5)
        noun = "Tories";
    mine = unit_name[f_kind];
    find_near();
    para(0);
    para_add("Our ");
    para_add(mine);
    para_add(" against the ");
    if (f_who < VILLAGERS && f_foe < 8) {
        para_add(adj);
        para_add(" ");
    }
    para_add(who());
    para_end();
    para(1);
    para_add("Strength ");
    para_num(f_att);
    para_add(" against ");
    para_num(f_def);
    para_end();
    speaker(is_ship(f_kind) ? SAILOR : TROOPER);
    if (fight != ASK) {
        outcome();
        para_text(23, go_hint);
        return;
    }
    told_s[0] = noun;
    i = f_breaks ? T_HAVETREATY : T_WHACKINDIANS;
    tell(3, i);
    para_width = 62;                                    /* (below the portrait) */
    if (f_breaks) {
        tell_line(12, i, 1, f_pick ? BG_HEAD : GOLD);
        tell_line(14, i, 2, f_pick == 1 ? GOLD : BG_HEAD);
    } else {
        to_choose(0, "Leave them in peace.");
        to_choose(1, "Attack!");
    }
    if (f_lines > 2)
        to_choose(2, "Demand tribute.");
    para_text(23, choose_hint);
}
