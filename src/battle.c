/* The screen of a fight (the rules are in combat.c), and the variables the two share.  Those are in the main memory, the rest in bank 32 after the small letters (bank 43 on the Aquarius+). */
#ifdef AQPLUS
#pragma constseg BANK_43
#else
#pragma constseg BANK_32
#endif
#include <string.h>
#include "game.h"
#include "combat.h"
#include "texts.h"
#include "tribe_text.h"

uint8_t uflag[MAXU];                    /* FORT, HURT, PLOWING, ROADWORK */
uint8_t uwork[MAXU];
uint8_t fight, f_unit, f_x, f_y, f_pick, f_who, f_end, f_fate, f_town, f_extra, f_kind, f_breaks, f_lines, f_foe, f_now;
int16_t f_att, f_def;
uint8_t f_facts, f_fact[FACTS], f_much[FACTS], f_base[2];
uint16_t f_sum;

#ifdef AQPLUS
#pragma codeseg BANK_43
#pragma bssseg BANK_43
#else
#pragma codeseg BANK_32
#pragma bssseg BANK_32
#endif

#define VETERAN 21
#define SERVANT 25
#define NONE 255
#define SECOND 19                       /* the column of the other side's strength */

static const char *const tribe_of[8] = { TRIBE_WORDS };
static const char *const homes[8] = { TRIBE_PLACES };

static const char *ours, *noun, *adj, *mine;            /* "English"; "Dutch" or "Tories"; "Dutch" or "Tory"; "Dragoons" */
static char close_to[33];                                   /* the town nearest to the fight */
static uint8_t line;

static const char *who(void) { return f_who == VILLAGERS ? "villagers" : f_who == TOWNSMEN ? "townsmen" : unit_name[f_who]; }

static void next(uint8_t id)
{
    if (line >= 10)
        para_width = 62;                                /* (below the portrait) */
    line = tell(line, id);
    if (line < 14)                                      /* (a long analysis: no room between the paragraphs) */
        line++;
}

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
    small_line(line + i, text, i == f_pick ? GOLD : BG_HEAD);
    small_end();
}

/* the Amiga's combat analysis: what each side's strength is made of */
static const char *const fact_name[] = { "Veteran", "Drake", "Cargo", "Terrain", "Colony", "Village", "Fortified", "Attack", "Ambush", "Spain bonus", "Level", "Fatigue", "Unarmed", "In the open", "Natives",
    "Main colony", "Rebels", "Tories" };

static void one_fact(uint8_t i)
{
    static uint8_t what;

    what = f_fact[i];
    para_add(fact_name[what & F_WHAT]);
    para_add(what & LOWER ? " -" : " +");
    para_num(f_much[i]);
    if (!(what & POINTS))
        para_add("%");
}

static uint8_t fact_from(uint8_t i, uint8_t whose)      /* the next of this side's, from i on */
{
    while (i < f_facts && (f_fact[i] & THEIRS) != whose)
        i++;
    return i;
}

static void two(const char *what, uint16_t a, uint16_t b)
{
    para(line++);
    para_add(what);
    para_num(a);
    para_to(SECOND);
    para_add(what);
    para_num(b);
    para_end();
}

static void analysis(void)
{
    static uint8_t a, b;

    small_letters = 1;
    if (rumours & NO_TABLE)
        return;
    two("Strength ", f_base[0], f_base[1]);
    a = fact_from(0, 0);
    b = fact_from(0, THEIRS);
    while (a < f_facts || b < f_facts) {
        para(line++);
        if (a < f_facts)
            one_fact(a);
        else
            para_add(" ");
        if (b < f_facts) {
            para_to(SECOND);
            one_fact(b);
        }
        para_end();
        a = fact_from(a + 1, 0);
        b = fact_from(b + 1, THEIRS);
    }
    two("Total ", f_att, f_def);
    line++;
}

static void the_sides(void)
{
    ours = people_of(PLAYER);
    noun = adj = f_foe >= 8 ? tribe_of[f_foe - 8] : f_foe == 5 ? "Tory" : people_of(f_foe);
    if (f_foe == 5)
        noun = "Tories";
    mine = f_kind == TOWNSMEN ? "townsmen" : unit_name[f_kind];
    find_near();
    speaker(is_ship(f_kind) ? SAILOR : TROOPER);
}

void draw_fight(void) __banked
{
    static uint8_t i;

    box();
    line = 1;
    if (f_end == CASHED && fight == RESULT) {
        ours = people_of(PLAYER);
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
    the_sides();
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
    analysis();
    if (fight != ASK) {
        outcome();
        para_text(23, go_hint);
        return;
    }
    told_s[0] = noun;
    i = f_breaks ? T_HAVETREATY : T_WHACKINDIANS;
    next(i);
    para_width = 62;                                    /* (below the portrait) */
    if (f_breaks) {
        tell_line(line, i, 1, f_pick ? BG_HEAD : GOLD);
        tell_line(line + 1, i, 2, f_pick == 1 ? GOLD : BG_HEAD);
    } else {
        to_choose(0, "Leave them in peace.");
        to_choose(1, "Attack!");
    }
    if (f_lines > 2)
        to_choose(2, "Demand tribute.");
    para_text(23, choose_hint);
}

/* ---- attacks on the player.  TABLE (@EUROPEWIN, @EUROPELOSE, @CAPTURED, @INDIANWIN0, @INDIANLOSE, @INDIANWINCOLONY, @INDIANBURNCOLONY, @RAIDNOTHING to @RAIDGOLD): the Amiga tells each when it happens.
   PORT: here they are told one after another when the others have moved, with the table of the fight. ---- */
#define KEPT 8                                                      /* at most: of more, the first, and the last town that was lost */
#define PARTS 18
#define PART_BYTES 53
static const struct { uint8_t *at; uint8_t n; } part[PARTS] = {
    { &f_unit, 1 }, { &f_x, 1 }, { &f_y, 1 }, { &f_who, 1 }, { &f_end, 1 }, { &f_fate, 1 }, { &f_town, 1 }, { &f_extra, 1 }, { &f_kind, 1 }, { &f_foe, 1 }, { &f_now, 1 }, { &f_breaks, 1 },
    { (uint8_t *)&f_att, 2 }, { (uint8_t *)&f_def, 2 }, { (uint8_t *)&f_sum, 2 }, { &f_facts, 1 }, { f_fact, FACTS }, { f_much, FACTS }
};
static uint8_t kept[KEPT][PART_BYTES], n_kept, bases[KEPT][2];

void battles_forget(void) __banked { n_kept = 0; }

static void carry_over(uint8_t back)                                /* the variables to the last on the list, or back from the first */
{
    static uint8_t i;
    static uint8_t *p;

    p = kept[back ? 0 : n_kept];
    for (i = 0; i < PARTS; i++) {
        if (back)
            memcpy(part[i].at, p, part[i].n);
        else
            memcpy(p, part[i].at, part[i].n);
        p += part[i].n;
    }
}

uint8_t battle_due(void) __banked
{
    if (!n_kept)
        return 0;
    carry_over(1);
    memcpy(f_base, bases[0], 2);
    n_kept--;
    memmove(kept[0], kept[1], (KEPT - 1) * PART_BYTES);
    memmove(bases[0], bases[1], (KEPT - 1) * 2);
    center_on(f_x, f_y);
    return 1;
}

void battle_seen(void) __banked                                     /* the box is closed: after the last, back to whose turn it is */
{
    if (!n_kept)
        look_at(sel);
}

void set_upon(uint8_t i, uint8_t kind, uint8_t x, uint8_t y) __banked
{
    f_unit = colony_at(x, y);
    f_x = x;
    f_y = y;
    f_kind = kind;
    f_who = utype[i];
    f_foe = unation[i] == NATIVE ? 8 + wtribe[uspec[i]] : unation[i];
    f_town = NO_TOWN;
    f_extra = 0;
    f_sum = 0;
}

void fought(uint8_t end, uint8_t fate, uint8_t loser) __banked
{
    static uint8_t i;
    static int16_t n;

    if (options & NO_REPORTS)
        return;
    f_end = end;
    f_fate = fate;
    f_now = fate == CAPTURED ? uspec[loser] : utype[loser];
    if (n_kept == KEPT) {
        if (f_town < BURNT)
            return;
        n_kept--;
    }
    n = f_att;                                                      /* (odds() has the attacker's first, and here his own are) */
    f_att = f_def;
    f_def = n;
    for (i = 0; i < f_facts; i++)
        f_fact[i] ^= THEIRS;
    bases[n_kept][0] = f_base[1];
    bases[n_kept][1] = f_base[0];
    carry_over(0);
    n_kept++;
}

static void words(const char *a, const char *b, const char *c)
{
    para_add(a);
    para_add(b);
    para_add(c);
}

static void raided(void)                                            /* a raid on a town that was beaten off, and what it did all the same: f_extra as ev_kind, f_breaks as ev_arg */
{
    words("{", noun, "{ raiding party ");
    if (f_extra == EV_STOLEN) {
        words("attacks stores in {", close_to, "{!  Large quantities of {");
        words(good_name[f_breaks], "{ stolen.  Colonists outraged!", "");
    } else if (f_extra == EV_BURNT) {
        words("burns buildings in {", close_to, "{!  {");
        words(build_name[f_breaks], "{ destroyed.  Colonists demand immediate vengeance!", "");
    } else if (f_extra == EV_SHIP_HIT) {
        words("attacks harbor in {", close_to, "{!  {");
        words(unit_name[f_breaks], "{ damaged.  Colonists appalled!", "");
    } else if (f_extra == EV_LOOTED) {
        words("seizes strongboxes in {", close_to, "{!  Merchants report {");
        para_num(f_sum);
        para_add("${ plundered.  Colonists enraged!");
    } else
        words("wiped out in {", close_to, "{!  Colonists jubilant!");
}

void draw_battle(void) __banked                                     /* what battle_due() has found */
{
    the_sides();
    if (f_unit != NONE)                                             /* (it may be gone from the map) */
        close_to[put_colony_name(close_to, 0, f_unit)] = 0;
    para(0);
    words(f_foe < 8 ? "The " : "", adj, " ");
    words(who(), " attack our ", mine);
    para_end();
    line = 1;
    analysis();
    told_s[0] = f_foe < 8 ? ours : noun;
    told_s[1] = f_foe < 8 ? adj : ours;
    told_s[2] = f_foe < 8 ? who() : mine;
    told_s[3] = close_to;
    if (f_end == EVADED) {
        parties(1);
        next(T_EVASIVE);
    } else if (f_town || (f_end == WON && f_foe >= 8 && f_unit != NONE)) {
        if (line >= 10)
            para_width = 62;
        para(line);
        if (f_end == WON)
            raided();
        else if (f_town == TAKEN) {
            words("{", noun, "{ march into {");
            words(close_to, "{!", "");
            if (f_sum) {
                para_add("  {");
                para_num(f_sum);
                para_add("${ plundered!");
            }
        } else {
            words("{", noun, "{ massacre {");
            words(ours, "{ colonists at {", close_to);
            para_add("{!  ");
            if (f_town == BURNT)
                para_add("Colony burned to the ground!  King demands explanation!");
            else
                words("{", f_breaks < 28 && f_breaks != NO_SPECIALTY ? job_name[f_breaks] : "Colonist", "{ dies fending off onslaught.");
        }
        para_end();
    } else if (f_end == WON) {
        next(f_foe < 8 ? T_EUROPEWIN : T_INDIANLOSE);
        loser(0);
    } else {
        next(f_foe < 8 ? T_EUROPELOSE : T_INDIANWIN0);
        loser(1);
    }
    para_text(23, go_hint);
}
