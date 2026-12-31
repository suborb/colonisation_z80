/* Europe: the holds of ships, the market, immigration, the docks, voyages, the King's taxes and the Europe screen.  The rules and where they come from are in
   tools/europe.py: tools/play_check.py compares this with it.  The first part is in the main code, the rest in code bank B. */
#include "game.h"
#pragma constseg BANK_24
#include "europe.h"

uint32_t gold;
int16_t crosses, need;
uint8_t tax, rebels, in_europe;
uint8_t nhold, hold_ship[MAX_HOLDS], hold_good[MAX_HOLDS], hold_tons[MAX_HOLDS];
uint8_t cur_ship = 255, cur_good;
uint16_t boycott;
uint8_t tax_rise, party_good, party_col;

uint8_t price[16];                               /* the market: what a good is worth, how near that is to changing, what we have sold (less what we bought) ... */
int16_t drift[16];
int32_t sold[16];
int16_t base[16];                                /* ... and what the rest of the world has */
uint8_t recruit[3];                              /* who waits to emigrate (specialties) */
uint8_t recruits, artillery;                     /* how many were hired, and guns bought: both get dearer */
uint8_t unrest;                                  /* there have been emigrants: from now on those left on the docks keep others away */
uint8_t port_x, port_y;                          /* where a ship comes back to the New World */
uint8_t entry;                                   /* the chosen entry of the docks' list */

/* ---- the holds (main code) ---- */
#pragma constseg BANK_5
#include "holds.h"
#pragma constseg BANK_24

uint8_t free_holds(uint8_t ship)
{
    uint8_t i, n = unit_holds[utype[ship]];

    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == ship && n)
            n--;
    for (i = 0; i < nu; i++)
        if (uboard[i] == ship + 1 && n)
            n--;
    return n;
}

uint8_t most = 200;

uint8_t hold_room(uint8_t ship, uint8_t good)
{
    uint8_t i;
    uint16_t n = nhold < MAX_HOLDS && free_holds(ship) ? 100 : 0;

    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == ship && hold_good[i] == good)
            n += 100 - hold_tons[i];
    return n > most ? most : n;
}

void stow(uint8_t ship, uint8_t good, uint8_t tons)
{
    uint8_t i, n;

    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == ship && hold_good[i] == good) {
            n = 100 - hold_tons[i];
            if (n > tons)
                n = tons;
            hold_tons[i] += n;
            tons -= n;
        }
    if (tons) {
        hold_ship[nhold] = ship;
        hold_good[nhold] = good;
        hold_tons[nhold] = tons;
        nhold++;
    }
}

void drop_hold(uint8_t i)
{
    nhold--;
    for (; i < nhold; i++) {
        hold_ship[i] = hold_ship[i + 1];
        hold_good[i] = hold_good[i + 1];
        hold_tons[i] = hold_tons[i + 1];
    }
}

uint8_t take_from(uint8_t i)
{
    uint8_t n = hold_tons[i];

    if (n > most) {
        hold_tons[i] = n - most;
        return most;
    }
    drop_hold(i);
    return n;
}

uint8_t take_hold(uint8_t ship, uint16_t but, uint8_t *good)
{
    uint8_t i;

    *good = 0;
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == ship && !(but >> hold_good[i] & 1)) {
            *good = hold_good[i];
            return take_from(i);
        }
    return 0;
}

/* choose the next of the player's ships and wagons at (x, y) after cur_ship; the first after the last; 255 if there is none */
void next_ship(uint8_t x, uint8_t y)
{
    uint8_t i, first = 255;

    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && utype[i] >= 12 && utype[i] <= 18 && ux[i] == x && (x >= OFF_MAP || uy[i] == y)) {
            if (first == 255)
                first = i;
            if (i > cur_ship) {
                cur_ship = i;
                return;
            }
        }
    cur_ship = first;
}

void note(uint8_t kind, uint8_t arg)
{
    ev_count++;
    if (kind > ev_kind) {
        ev_kind = kind;
        ev_col = 255;
        ev_arg = arg;
    }
    if (kind == EV_PORT || kind == EV_EMIGRANT)
        tell_later(kind, 255, arg, 0);
}

uint8_t bid(uint8_t g) { return price[g] ? price[g] - 1 : 0; }

int16_t market(uint16_t n, uint8_t g)                   /* how far n tons move its price; half as far for the Dutch */
{
    n <<= sale_shift[g];
    return REALM == NETHERLANDS ? n >> 1 : n;
}

void earn(uint8_t g, uint16_t n)
{
    uint16_t gross = (uint16_t)bid(g) * n;

    drift[g] += market(n, g);
    sold[g] += n;
    gross -= (uint16_t)((uint32_t)gross * tax / 100);
    if (rebellion)                                      /* (smugglers pay half) */
        gross >>= 1;
    gold += gross;
    income[g] += gross;
}

#pragma codeseg BANK_24

void europe_start(void)
{
    uint8_t g;

    for (g = 0; g < 16; g++) {
        price[g] = price0[g];
        drift[g] = drift0[g];
        base[g] = base0[g];
        sold[g] = sold0[g];
        income[g] = income0[g];
    }
    for (g = 0; g < 3; g++)
        recruit[g] = recruit0[g];
    gold = GOLD0;
    tax = TAX0;
    recruits = RECRUITS0;
    artillery = ARTILLERY0;
    crosses = CROSSES0;
    need = NEED0;
    unrest = UNREST0;
    boycott = BOYCOTT0;
    port_x = PORT_X0;
    port_y = PORT_Y0;
}

static uint8_t roll(uint8_t n) { return rnd() % n; }            /* 0 .. n - 1 */

/* ---- the market ---- */
static uint8_t ask(uint8_t g) { return price[g] + spread[g]; }

/* a good's price is drawn towards the share it has of its group's sales */
static void pull(uint8_t g, int32_t total, int32_t vol, uint8_t more, uint8_t strength)
{
    int16_t step = (uint8_t)(up[g] + down[g]) / 2 * strength;

    if (total < 1)
        total = 1;
    if (vol < 1)
        vol = 1;
    total = total * 3 / vol + more;
    if (total < price[g])
        drift[g] += step;
    else if (total > price[g])
        drift[g] -= step;
}

/* the turn's drift of every good (255), or that of one just traded */
static void adjust_prices(uint8_t only)
{
    int32_t s[16], fine = 0, raw;
    uint8_t g;
    int16_t lim, step;

    for (g = 0; g < 16; g++) {
        s[g] = base[g];
        if (sold[g] > 0)
            s[g] += sold[g];
        base[g] -= (int16_t)(s[g] >> 7);
        if (g >= 9 && g <= 12)
            fine += s[g];
    }
    s[4] >>= 1;                                         /* furs count half */
    raw = s[1] + s[2] + s[3] + s[4];
    for (g = 0; g < 16; g++) {
        if (only != 255 && g != only)
            continue;
        if (g >= 9 && g <= 12)
            pull(g, fine, s[g], 0, 100);
        else if (g >= 1 && g <= 4)
            pull(g, raw, s[g], g == 4 ? (turn < 108 ? 2 : turn < 308) : 0, 1);      /* (furs are dearer before 1600, turn 108, and 1700) */
        step = drift_turn[g];
        if (REALM == NETHERLANDS && step < 0)
            step += step;                               /* (their prices recover faster) */
        drift[g] += step;
        lim = up[g] * 100;
        if (drift[g] <= -lim) {
            drift[g] += lim;
            if (price[g] < price_max[g])
                price[g]++;
        }
        lim = down[g] * 100;
        if (drift[g] >= lim) {
            drift[g] -= lim;
            if (price[g] > price_min[g])
                price[g]--;
        }
        if (only != 255)
            drift[g] -= step;
    }
}

static void sell_hold(uint8_t ship)
{
    uint8_t g, n = take_hold(ship, boycott, &g);

    if (!n)
        return;
    earn(g, n);
    adjust_prices(g);
}

static void buy_goods(uint8_t ship, uint8_t g)          /* as many tons as there is room and gold for, at most 100 */
{
    uint8_t n = hold_room(ship, g), a = ask(g);

    if (n > 100)
        n = 100;
    if (gold < (uint16_t)a * n) {
        n = (uint16_t)gold / a;
        cut_short = g + 1;                              /* (tutor.c) */
    }
    if (!n)
        return;
    gold -= (uint16_t)a * n;
    income[g] -= (uint16_t)a * n;
    drift[g] -= market(n, g);
    sold[g] -= n;
    stow(ship, g, n);
    adjust_prices(g);
}

/* ---- people ---- */
static uint8_t is_specialist(uint8_t who) { return who < 25 && who != 19; }

/* who takes a place among the three waiting to emigrate */
static uint8_t fill_docks(uint8_t pool)
{
    uint8_t n, r;

    if (!pool) {
        if (roll(15) < 2)
            return has_father(BREWSTER) ? NO_SPECIALTY : 26;
        if (roll(10) < 2)
            return has_father(BREWSTER) ? NO_SPECIALTY : 25;
        if (roll(8) < 2)
            return NO_SPECIALTY;
    }
    if (is_specialist(recruit[0]) && is_specialist(recruit[1]) && is_specialist(recruit[2]))
        return NO_SPECIALTY;
    for (n = 0; n < 100; n++) {
        r = rnd() & 31;
        if (r >= 25)
            continue;
        r = remap[r];
        if (r != recruit[0] && r != recruit[1] && r != recruit[2])
            return r;
    }
    return NO_SPECIALTY;
}

void new_docks(void) __banked                                    /* a new game: who waits */
{
    recruit[0] = recruit[1] = recruit[2] = NO_SPECIALTY;
    recruit[0] = fill_docks(0);
    recruit[1] = fill_docks(0);
    recruit[2] = fill_docks(0);
}

/* somebody is on the docks: as a pioneer, missionary, scout, soldier or dragoon if that is his trade */
static void arrive(uint8_t who)
{
    uint8_t type = 0;

    if (who == 20)
        type = 2;
    else if (who == 24)
        type = 3;
    else if (who == 22)
        type = 5;
    else if (who == 21)
        type = roll(7) ? 1 : 4;
    new_unit(type, IN_PORT, 0, who);
}

void emigrate(uint8_t n) __banked                                /* the one the player chose */
{
    arrive(recruit[n]);
    recruit[n] = fill_docks(0);
}

/* the docks' list: the three who wait, then what is for sale, then who can be trained */
#define NSHOP (3 + NBUY + NTRAIN)
#if NSHOP != SHOP_LINES || NBUY != BUY_LINES
#error ui.c counts on them (game.h)
#endif

static uint16_t shop(uint8_t n, uint8_t *what)          /* entry n: its price, and the specialty or unit type */
{
    uint16_t p, low;

    if (n < 3) {
        *what = recruit[n];
        p = (DIFFICULTY + recruits) * 20 + 140;
        low = p / 5;
        if (low < 100)
            low = 100;
        p -= (int32_t)(p - low) * crosses / (need + 1);
        return (int16_t)p < 10 ? 10 : p;
    }
    n -= 3;
    if (n < NBUY) {
        *what = buy_type[n];
        return n ? buy_price[n] : buy_price[0] + 100 * artillery;
    }
    n -= NBUY;
    *what = train_job[n];
    return train_price[n];
}

static void shop_buy(uint8_t n)
{
    uint8_t what;
    uint16_t p = shop(n, &what);

    if (p > gold || nu >= MAXU)
        return;
    gold -= p;
    if (n >= 3 && n < 3 + NBUY) {
        if (n == 3)
            artillery++;
        new_unit(what, IN_PORT, 0, NO_SPECIALTY);
        return;
    }
    arrive(what);
    if (n < 3) {
        crosses = 0;
        recruit[n] = fill_docks(0);
        if (recruits < 180)
            recruits++;
    }
}

uint8_t asking_price(uint8_t g) __banked { return ask(g); }

uint16_t shop_price(uint8_t n) __banked                  /* the same for the screen: `spot` is the specialty or unit type */
{
    return shop(n, &spot);
}

/* ---- what can be done with somebody on the docks (the Amiga's program, hunk 96: tools/europe.py) ---- */
static const uint8_t deal_good[] = { G_MUSKETS, G_MUSKETS, G_TOOLS, G_TOOLS, G_HORSES, G_HORSES };

uint16_t dock_price(uint8_t what) __banked               /* what it costs, or brings */
{
    static uint8_t g;

    if (what < DOCK_ARM || what > DOCK_SELL_HORSES)
        return 0;
    g = deal_good[what - DOCK_ARM];
    return (uint16_t)((what - DOCK_ARM) & 1 ? bid(g) : ask(g)) * (g == G_TOOLS ? 100 : 50);
}

static uint8_t waits_there(uint8_t i) { return unation[i] == PLAYER && ux[i] == IN_PORT && !is_ship(utype[i]) && !uboard[i]; }

static uint8_t first_there(void)
{
    static uint8_t j;

    for (j = 0; !waits_there(j); j++)
        ;
    return j;
}

uint8_t dock_can(uint8_t i, uint8_t what) __banked       /* 0 no, 1 yes, 2 if there were gold for it */
{
    static uint8_t t, ok;

    t = utype[i];
    if (what == DOCK_BOARD)
        return (uflag[i] & FORT) != 0;
    if (what == DOCK_STAY)
        return !(uflag[i] & FORT);
    if (what == DOCK_FRONT)
        return first_there() != i;
    ok = 0;
    switch (what) {
    case DOCK_ARM: ok = t == 0 || t == 5; break;
    case DOCK_SELL_ARMS: ok = t == 1 || t == 4; break;
    case DOCK_TOOLS: case DOCK_BLESS: ok = t == 0; break;
    case DOCK_SELL_TOOLS: ok = t == 2; break;
    case DOCK_HORSES: ok = t == 0 || t == 1; break;
    case DOCK_SELL_HORSES: ok = t == 4 || t == 5; break;
    case DOCK_UNBLESS: return t == 3 && uspec[i] != 24;
    }
    if (!ok)
        return 0;
    if (what == DOCK_BLESS)
        return uspec[i] != 27;
    if (boycott >> deal_good[what - DOCK_ARM] & 1)
        return 0;
    if ((what - DOCK_ARM) & 1)
        return 1;
    if (uspec[i] == 27)
        return 0;
    return gold < dock_price(what) ? 2 : 1;
}

void dock_do(uint8_t i, uint8_t what) __banked
{
    static uint8_t t, g, n, j;
    static uint16_t p;

    if (dock_can(i, what) != 1)
        return;
    t = utype[i];
    p = dock_price(what);
    if (p) {
        g = deal_good[what - DOCK_ARM];
        n = g == G_TOOLS ? 100 : 50;
        if ((what - DOCK_ARM) & 1) {                    /* (untaxed, though the adviser's figures count the tax) */
            drift[g] += market(n, g);
            sold[g] += n;
            gold += p;
            income[g] += (uint16_t)((uint32_t)p * (uint8_t)(100 - tax) / 100);
        } else {
            drift[g] -= market(n, g);
            sold[g] -= n;
            gold -= p;
            income[g] -= p;
        }
    }
    switch (what) {
    case DOCK_STAY: uflag[i] |= FORT; return;
    case DOCK_BOARD: uflag[i] &= ~FORT; return;
    case DOCK_FRONT:                                    /* the others move up: they board in the order of their numbers */
        g = uspec[i];
        n = uflag[i];
        for (j = i; j-- > first_there(); )
            if (waits_there(j)) {
                utype[i] = utype[j];
                uspec[i] = uspec[j];
                uflag[i] = uflag[j];
                uwork[i] = uwork[j];
                i = j;
            }
        utype[i] = t;
        uspec[i] = g;
        uflag[i] = n;
        uwork[i] = 0;
        outsider = i;
        return;
    case DOCK_ARM: t = t == 5 ? 4 : 1; break;
    case DOCK_SELL_ARMS: t = t == 4 ? 5 : 0; break;
    case DOCK_TOOLS: t = 2; break;
    case DOCK_HORSES: t = t == 1 ? 4 : 5; break;
    case DOCK_SELL_HORSES: t = t == 4 ? 1 : 0; break;
    case DOCK_BLESS: t = 3; break;
    default: t = 0;
    }
    utype[i] = t;
    uwork[i] = 0;
}

void go_aboard(uint8_t i) __banked                       /* from the docks into the chosen ship at once, or back */
{
    if (uboard[i])
        uboard[i] = 0;
    else if (cur_ship != 255 && free_holds(cur_ship)) {
        uboard[i] = cur_ship + 1;
        uflag[i] &= ~FORT;
    }
}

void sell_one(uint8_t n) __banked                        /* what is in hold n of them all */
{
    static uint8_t g, tons;

    g = hold_good[n];
    if (boycott >> g & 1)
        return;
    tons = take_from(n);
    earn(g, tons);
    adjust_prices(g);
}

void sell_all(void) __banked                             /* that the chosen ship has, but for what Europe boycotts */
{
    static uint8_t n;

    for (n = nhold; n--; )
        if (hold_ship[n] == cur_ship)
            sell_one(n);
}

/* ---- voyages ---- */
static void voyage(uint8_t ship, uint8_t where)         /* one turn; one time in ten two, with three ships or more */
{
    uint8_t i, n = 0, slow = roll(100) >= 89;

    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER && is_ship(utype[i]))
            n++;
    for (i = 0; i < nu; i++)
        if (i == ship || uboard[i] == ship + 1) {
            ux[i] = where;
            uy[i] = slow && n >= 3 && !has_father(MAGELLAN) ? 2 : 1;
            umoves[i] = 0;
        }
}

void sail_to_europe(uint8_t ship) __banked
{
    port_x = ux[ship];
    port_y = uy[ship];
    voyage(ship, TO_EUROPE);
}

static void sail_to_america(uint8_t ship)               /* whoever is on the docks boards, as long as there is a hold free, but those who were told to stay */
{
    uint8_t i;

    for (i = 0; i < nu; i++)
        if (ux[i] == IN_PORT && !is_ship(utype[i]) && !uboard[i] && !(uflag[i] & FORT) && free_holds(ship))
            uboard[i] = ship + 1;
    voyage(ship, TO_AMERICA);
}

/* where a ship comes out of the ocean: the square the last one left by, or one beside it.  0 when others are in the way */
static uint8_t landfall(uint8_t *px, uint8_t *py)
{
    uint8_t d, x = port_x, y = port_y;

    for (d = 0; d < 9; d++) {
        if (d) {
            x = port_x + DX[d - 1];
            y = port_y + DY[d - 1];
        }
        if (x < MAP_W && y < MAP_H && bit(ocean_bits, (uint16_t)y * MAP_W + x) && !blocked_for(PLAYER, x, y)) {
            *px = x;
            *py = y;
            return 1;
        }
    }
    return 0;
}

void port_call(uint8_t ship) __banked                            /* on a trade route: sell r_out, buy r_load, and back */
{
    static uint8_t g, n, more;
    static uint32_t was;

    while ((n = take_hold(ship, ~r_out | boycott, &g)) != 0) {
        earn(g, n);
        adjust_prices(g);
    }
    do {
        more = 0;
        for (g = 0; g < 16; g++)
            if ((r_load & ~boycott) >> g & 1) {
                was = gold;
                buy_goods(ship, g);
                if (gold != was)
                    more = 1;
            }
    } while (more);
    sail_to_america(ship);
}

static void ships_turn(void)
{
    uint8_t i, j, at, y;

    for (i = 0; i < nu; i++) {
        if (unation[i] != PLAYER || !is_ship(utype[i]) || (ux[i] != TO_EUROPE && ux[i] != TO_AMERICA))
            continue;
        at = ux[i];
        y = uy[i];
        if (y > 1)
            y--;
        else if (at == TO_EUROPE) {
            at = IN_PORT;
            y = 0;
            note(EV_PORT, utype[i]);
            if (uflag[i] & HURT) {
                uflag[i] &= ~HURT;
                tell_tale(TALE_REFIT, utype[i], 255);
            }
            for (j = 0; j < nhold; j++)
                if (hold_ship[j] == i)
                    cut(CUT_CARGO);
        } else
            landfall(&at, &y);                          /* (or it waits a turn more) */
        for (j = 0; j < nu; j++)
            if (j == i || uboard[j] == i + 1) {
                ux[j] = at;
                uy[j] = y;
                if (at == IN_PORT) {
                    uboard[j] = 0;
                    uflag[j] &= ~FORT;
                }
                else if (at < OFF_MAP)
                    umoves[j] = full_moves(j);
            }
    }
}

/* ---- a turn, before the colonies' ---- */
/* what could go into the sea rather than pay: of the goods in the ports' warehouses and not boycotted yet, the one in the middle of what has been traded with Europe, from the
   port with the most of it.  0 if there is nothing */
static uint8_t find_party(void)
{
    uint16_t most[16], n;
    int16_t value[16], total = 0;
    int32_t t;
    uint8_t where[16], g, k;

    for (g = 0; g < 16; g++)
        most[g] = 0;
    for (k = 0; k < nc; k++) {
        if (cnation[k] != PLAYER || !coastal(cx[k], cy[k]))
            continue;
        load_colony(k);
        for (g = 0; g < 16; g++) {
            n = stock(g);
            if (n > most[g] && !(boycott >> g & 1)) {
                most[g] = n;
                where[g] = k;
            }
        }
    }
    for (g = 0; g < 16; g++) {
        t = sold[g];
        if (t < 0)
            t = -t;
        value[g] = t / 100;
        if (g == G_MUSKETS || g == G_HORSES)
            value[g] >>= 2;
        else if (g == G_TOOLS || g == G_FOOD)
            value[g] >>= 1;
        if (most[g])
            total += value[g];
    }
    for (g = 0; g < 16; g++)
        if (most[g]) {
            total -= value[g];
            if (total <= 0) {
                party_good = g;
                party_col = where[g];
                return 1;
            }
        }
    return 0;
}

/* the player refuses: up to 100 tons are lost, as many bells rung, the tax is as before and Europe will not trade the good */
void hold_party(void) __banked
{
    uint16_t n, bells, cap;

    load_colony(party_col);
    n = stock(party_good);
    if (n > 100)
        n = 100;
    add_stock(party_good, -(int16_t)n);
    bells = get16(R_BELLS) + n;
    cap = get16(R_BELLS_CAP);
    put16(R_BELLS, bells > cap ? cap : bells);
    save_colony();
    tax -= tax_rise;
    boycott |= (uint16_t)1 << party_good;
    note(EV_PARTY, party_good);
    ev_col = party_col;
    news = 1;
}

void taxes(void) __banked                                        /* every 18 turns (15 after 1600) from turn 30 the King may change the tax */
{
    uint8_t i;
    uint16_t people = 0;
    uint16_t r;
    int16_t score;
    uint8_t was = tax, by;

    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER)
            people += cpop[i];
    if (turn < 30 || turn % (turn >= 110 ? 15 : 18) || !people || rebellion)
        return;
    r = (uint16_t)rnd() << 8;
    r |= rnd();
    score = r % 1000 + 1 + people + (gold >= 100000 ? 1000 : (uint16_t)(gold / 100)) + turn / 30 + 10 * rebels;
    score -= 5 * tax;
    if (score < 100) {
        by = 2 + roll(4);
        tax = by > tax ? 0 : tax - by;
    } else {
        if (score < 650)
            by = 1;
        else if (score < 950)
            by = 2;
        else if (score < 1100)
            by = 3 + roll(2);
        else
            by = 5 + roll(4);
        tax += by;
        if (tax > 75)
            tax = 75;
    }
    if (tax != was)
        note(EV_TAX, tax);
    if (tax < was)
        tell_tale(TALE_KING, was - tax, 0);
    if (tax > was && find_party())
        tax_rise = tax - was;
}

void europe_turn(void) __banked
{
    uint8_t i, who, waiting = 0;
    uint16_t people = 0, mine = 0;

    adjust_prices(255);
    if (rebellion)                                      /* nobody crosses the ocean */
        return;
    for (i = 0; i < nu; i++)
        if (unation[i] == PLAYER) {
            mine++;
            if (ux[i] == IN_PORT && !is_ship(utype[i]))
                waiting++;
        }
    for (i = 0; i < nc; i++)
        if (cnation[i] == PLAYER)
            people += cpop[i];
    need = (people + mine) * 2 + 8;
    if (REALM == ENGLAND)
        need = need * 2 / 3;
    if (unrest && waiting)
        crosses -= 2 * waiting;
    else
        crosses += 2;
    if (crosses < 0)
        crosses = 0;
    if (crosses > need && nu < MAXU) {
        crosses = 0;
        if (has_father(BREWSTER)) {                     /* the player chooses, on the Congress screen */
            choosing |= CHOOSE_EMIGRANT;
            pick = 0;
        } else {
            i = roll(3);
            who = recruit[i];
            recruit[i] = fill_docks((TICK & 3) == 0);
            arrive(who);
            unrest = 1;
            note(EV_EMIGRANT, who);
        }
    }
    ships_turn();
}

/* ---- the Europe screen (port.c draws it) ---- */
uint8_t put_gold(char *line, uint8_t pos)
{
    if (gold >= 10000) {
        pos = put_num(line, pos, gold / 10000);
        line[pos] = '0' + (uint16_t)(gold % 10000) / 1000;
        line[pos + 1] = '0' + (uint16_t)(gold % 1000) / 100;
        line[pos + 2] = '0' + (uint8_t)(gold % 100) / 10;
        line[pos + 3] = '0' + (uint8_t)(gold % 10);
        return pos + 4;
    }
    return put_num(line, pos, gold);
}

void para_gold(void) __banked
{
    char line[9];

    line[put_gold(line, 0)] = 0;
    para_add(line);
}

void open_europe(void) __banked
{
    in_europe = 1;
    cur_ship = 255;
    outsider = 255;
    next_ship(IN_PORT, 0);
    draw_europe();
}

/* Space the next ship, west and east (or G) the good, north and south the docks' list, B buys the entry, L loads 100 tons of the good, U sells a hold, T sails, S or Enter leaves */
void europe_key(uint16_t keys) __banked
{
    uint16_t cost;

    if (keys & (KEY_OPEN | KEY_SHIPS)) {
        in_europe = 0;
        return;
    }
    if (keys & (DIR_E | DIR_W | KEY_GOOD))
        outsider = A_GOODS_LINE;                        /* (the header tells of the good) */
    if (keys & KEY_SELECT)
        next_ship(IN_PORT, 0);
    else if (keys & (DIR_E | KEY_GOOD))
        cur_good = (cur_good + 1) & 15;
    else if (keys & DIR_W)
        cur_good = (cur_good - 1) & 15;
    else if (keys & DIR_S)
        entry = entry == NSHOP - 1 ? 0 : entry + 1;
    else if (keys & DIR_N)
        entry = entry ? entry - 1 : NSHOP - 1;
    else if (keys & KEY_BUILD) {
        shop_buy(entry);
        if (cur_ship == 255)
            next_ship(IN_PORT, 0);
    } else if ((keys & KEY_LOAD) && (boycott >> cur_good & 1)) {       /* the back taxes end a boycott */
        cost = (uint16_t)ask(cur_good) * 500;
        if (gold >= cost) {
            gold -= cost;
            boycott &= ~((uint16_t)1 << cur_good);
        }
    } else if (cur_ship == 255)
        return;
    else if (keys & KEY_LOAD)
        buy_goods(cur_ship, cur_good);
    else if (keys & KEY_UNLOAD)
        sell_hold(cur_ship);
    else if (keys & KEY_ENDTURN) {
        sail_to_america(cur_ship);
        cur_ship = 255;
        next_ship(IN_PORT, 0);
    } else
        return;
    draw_europe();
}
