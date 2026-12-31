/* The world outside the player's hands: setting the game up from the scenario, the computer's units, and the status line under the map.  All of it is in the second code
   bank (bank 24). */
#include "game.h"
#pragma codeseg BANK_24
#pragma constseg BANK_24

/* the starting state (tools/mkdata.py make_scenario): nc, nv, nu, then nc colonies (x, y, nation, population), nv villages (x, y, picture, flag),
   nu units (x, y, type, nation + 8 * what he was trained as) */
#ifdef __ZXNEXT
#define scenario ((const uint8_t *)512)                 /* after the palette in the page off the screen (target/zxn/data.asm), which is put where the ROM is */
extern void rom_page(uint8_t page) __z88dk_fastcall;
#else
#define rom_page(page)
extern const uint8_t scenario[];
#endif

static void load_scenario(void)
{
    const uint8_t *p = scenario;
    uint8_t i;

    rom_page(95);                                       /* (nothing has been drawn there yet) */
    nc = p[0]; nv = p[1]; nu = p[2];
    nc0 = nc;
    p += 3;
    for (i = 0; i < nc; i++) { cx[i] = p[0]; cy[i] = p[1]; cnation[i] = p[2]; cpop[i] = p[3]; p += 4; }
    for (i = 0; i < nv; i++) { wx[i] = p[0]; wy[i] = p[1]; wpic[i] = p[2]; wflag[i] = p[3]; p += 4; }
    for (i = 0; i < nu; i++) { ux[i] = p[0]; uy[i] = p[1]; utype[i] = p[2]; unation[i] = p[3] & 7; uspec[i] = p[3] >> 3; p += 4; }
    rom_page(255);
}

static void init_game(void)
{
    uint8_t i, j;

    for (i = 0; i < nu; i++) {
        umoves[i] = full_moves(i);
        uboard[i] = 0;
        uhx[i] = ux[i];
        uhy[i] = uy[i];
    }
    for (i = 0; i < nu; i++)                        /* a land unit on the sea in the scenario is aboard the ship there */
        if (!is_ship(utype[i]) && is_water_sq(terrain_map[(uint16_t)uy[i] * MAP_W + ux[i]]))
            for (j = 0; j < nu; j++)
                if (is_ship(utype[j]) && ux[j] == ux[i] && uy[j] == uy[i]) {
                    uboard[i] = j + 1;
                    break;
                }
}

void start_game(void) __banked
{
    cause_start();
    DIFFICULTY = CONQUISTADOR;
    load_scenario();
    for (nc0 = 0; nc0 < nc; nc0++)                  /* (their names come first) */
        town_name[nc0] = nc0;
    name_nations();
    init_game();
    europe_start();
}

/* The computer's units: a random walk.  Each unit with movement makes up to 3 tries (a ship 4) at a random direction; land units do not wander further than LEASH_*
   squares (the natives 2, the European powers 4) from where they started; ships sail anywhere on the ocean; units aboard a ship stay there (the ship carries them). */
#define LEASH_NATIVE 2
#define LEASH_EURO 4

void ai_turn(void) __banked
{
    uint8_t i, n, d, ship, leash, nx, ny, dx, dy;

    for (i = 0; i < nu; i++) {
        if (unation[i] == PLAYER || unation[i] == DEAD || uboard[i] || uflag[i] & FORT)
            continue;
        if (brave_fights(i))
            continue;
        ship = is_ship(utype[i]);
        leash = unation[i] == NATIVE ? LEASH_NATIVE : LEASH_EURO;
        for (n = 0; n < (ship ? 4 : 3) && umoves[i]; n++) {
            d = rnd() & 7;
            if (!ship) {
                nx = ux[i] + DX[d];
                ny = uy[i] + DY[d];
                dx = nx > uhx[i] ? nx - uhx[i] : uhx[i] - nx;
                dy = ny > uhy[i] ? ny - uhy[i] : uhy[i] - ny;
                if (dx > leash || dy > leash)
                    continue;
                if (unation[i] == NATIVE) {
                    nx = colony_at(nx, ny);
                    if (nx != 255 && cnation[nx] == PLAYER) {
                        brave_in_town(i, nx);
                        continue;
                    }
                }
            }
            if (!try_move(i, d))
                continue;
            if (ship) {
                if (fort_fire(i))
                    break;
            } else if (unation[i] < 4 && raze_city((uint16_t)uy[i] * MAP_W + ux[i]))
                pay_in(unation[i], 100 + 100 * (uint16_t)(rnd() & 7));          /* (a lost city of theirs, for gold) */
        }
    }
}

static const char *const land_word[3] = { "land cleared", "land plowed", "road built" };
static const char *const fort_word[3] = { "fires, misses", "ship damaged!", "our ship sunk!" };
static const char *const war_word[21] = { "attack beaten off", "ship damaged", " stolen", "gold stolen", " burnt", "man killed", " beaten", "destroyed!", "", "taken!", "enemies land!", "France helps!", "the King lands!", "", " slows our ship", " slips away", "Tory uprising!", " join the army", " for the King", "a mine is worked out", "a convert goes home" };

/* ---- the status line: the bottom two rows of characters ---- */
void event_words(void) __banked
{
    char name[33];

    if (ev_col != 255) {
        para_town(ev_col);
        para_add(": ");
    }
    if (ev_kind == EV_FATHER) {
        name[put_father(name, 0, ev_arg)] = 0;
        para_add(name);
        para_add(" joins us");
    } else if (ev_kind == EV_PORT) {
        para_add(unit_name[ev_arg]);
        para_add(" reaches ");
        para_add(home_port);
    } else if (ev_kind == EV_EMIGRANT) {
        para_add("Emigrant: ");
        para_add(ev_arg == NO_SPECIALTY ? "Colonist" : job_name[ev_arg]);
    } else if (ev_kind == EV_TAX) {
        para_add("The King's tax is now ");
        para_num(ev_arg);
        para_add("%");
    } else if (ev_kind == EV_PARTY) {
        para_add(good_name[ev_arg]);
        para_add(" in the sea!");
    } else if (ev_kind == EV_GIFT) {
        para_add("braves give ");
        para_add(good_name[ev_arg]);
    } else if (ev_kind == EV_MET)
        para_add("natives, in peace");
    else if (ev_kind == EV_LAND)
        para_add(land_word[ev_arg]);
    else if (ev_kind >= EV_BEATEN) {
        if (ev_kind >= EV_RIVAL_WAR) {
            para_add(nation_name[ev_arg >> 2]);
            para_add(" and ");
            para_add(nation_name[ev_arg & 3]);
        } else if (ev_kind == EV_MUSTERED)
            para_num(ev_arg);
        else if (ev_kind == EV_LOST || (ev_kind >= EV_SLOWED && ev_kind < EV_DEPLETED && ev_kind != EV_TORIES))
            para_add(unit_name[ev_arg]);
        else if (ev_kind == EV_STOLEN)
            para_add(good_name[ev_arg]);
        else if (ev_kind == EV_BURNT)
            para_add(build_name[ev_arg]);
        else if (ev_kind == EV_FORT)
            para_add(fort_word[ev_arg]);
        para_add(ev_kind == EV_SHIP_HIT && ev_arg == OUR_GUNS ? "guns sink a ship" : ev_kind == EV_RIVAL_WAR ? ": war" : ev_kind == EV_RIVAL_PEACE ? ": peace" : war_word[ev_kind - EV_BEATEN]);
    } else if (ev_kind == EV_TAUGHT) {
        if (ev_arg == NO_SPECIALTY)
            para_add("servant freed");
        else {
            para_add("new ");
            para_add(job_name[ev_arg]);
        }
    } else if (ev_kind == EV_NO_PUPIL)
        para_add("no pupils");
    else if (ev_kind == EV_CONVERT)
        para_add("a convert");
    else if (ev_kind == EV_STARVED)
        para_add("famine!");
    else if (ev_kind == EV_COLONIST)
        para_add("colonist");
    else {
        if (ev_kind == EV_TOOLS)
            para_add("no tools for ");
        para_add(item_name(ev_arg));
        if (ev_kind == EV_BUILT)
            para_add(" built");
    }
}

void draw_status(void) __banked
{
    uint8_t c;
    uint16_t pop = 0;

    for (c = 0; c < nc; c++)
        if (cnation[c] == PLAYER)
            pop += cpop[c];
#ifdef AQPLUS
    panel_text(10, 15);
#else
    status(22);
#endif
    if (news) {                                  /* what happened in the colonies: the most important thing, and how many more */
        event_words();
#ifdef AQPLUS
        if (ev_count > 1) {
#else
        if (ev_count > 1 && para_at < UNDER_MAP - 14) {     /* (when there is room) */
#endif
            para_add("  (and ");
            para_num(ev_count - 1);
            para_add(" more)");
        }
    } else {
        para_date(turn);
        THEN("Gold ");
        para_gold();
        THEN("Tax ");
        para_num(tax);
#ifdef AQPLUS
        para_add("%");
        THEN("Population ");
        para_num(pop);
    }
    panel_text_end();
#else
        para_add("%  Population ");
        para_num(pop);
    }
    status_end();
#endif
}

void purse_note(uint8_t row) __banked
{
    para(row);
    para_add("(You have ");
    para_gold();
    para_add(" gold.)");
    para_end();
}
