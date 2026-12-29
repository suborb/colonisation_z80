/* The world outside the player's hands: setting the game up from the scenario, the computer's units, and the status line under the map.  All of it is in the second code
   bank (bank 24): call it through IN_CODE_B, and call nothing in bank 25 (economy.c, the colony screen) from here. */
#include "game.h"
#pragma codeseg BANK_24
#pragma constseg BANK_24

/* the starting state (tools/mkdata.py make_scenario): nc, nv, nu, then nc colonies (x, y, nation, population), nv villages (x, y, picture, flag),
   nu units (x, y, type, nation + 8 * what he was trained as) */
extern const uint8_t scenario[];

static void load_scenario(void)
{
    const uint8_t *p = scenario;
    uint8_t i;

    nc = p[0]; nv = p[1]; nu = p[2];
    nc0 = nc;
    p += 3;
    for (i = 0; i < nc; i++) { cx[i] = p[0]; cy[i] = p[1]; cnation[i] = p[2]; cpop[i] = p[3]; p += 4; }
    for (i = 0; i < nv; i++) { wx[i] = p[0]; wy[i] = p[1]; wpic[i] = p[2]; wflag[i] = p[3]; p += 4; }
    for (i = 0; i < nu; i++) { ux[i] = p[0]; uy[i] = p[1]; utype[i] = p[2]; unation[i] = p[3] & 7; uspec[i] = p[3] >> 3; p += 4; }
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

void start_game(void)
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

void ai_turn(void)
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
                        brave_meets(i, nx);
                        continue;
                    }
                }
            }
            if (!try_move(i, d))
                continue;
            if (ship) {
                if (under_fire(i, 1))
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
void draw_status(void)
{
    char line[32];
    uint8_t c, p;
    uint16_t pop = 0;

    for (c = 0; c < nc; c++)
        if (cnation[c] == PLAYER)
            pop += cpop[c];
    blank(line, 32);
    if (tax_rise) {
        p = put_str(line, 0, "Tax up ");
        p = put_num(line, p, tax_rise);
        p = put_str(line, p, " to ");
        p = put_num(line, p, tax);
        put_str(line, p, "%. Enter: pay");
    } else if (news) {                                  /* what happened in the colonies: the most important thing, and how many more */
        p = 0;
        if (ev_col != 255) {
            p = put_colony_name(line, 0, ev_col);
            p = put_str(line, p, ": ");
        }
        if (ev_kind == EV_FATHER) {
            p = put_father(line, p, ev_arg);
            p = put_str(line, p, " joins us");
        } else if (ev_kind == EV_PORT) {
            p = put_str(line, p, unit_name[ev_arg]);
            p = put_str(line, p, " reaches ");
            p = put_str(line, p, home_port);
        } else if (ev_kind == EV_EMIGRANT) {
            p = put_str(line, p, "Emigrant: ");
            p = put_str(line, p, ev_arg == NO_SPECIALTY ? "Colonist" : job_name[ev_arg]);
        } else if (ev_kind == EV_TAX) {
            p = put_str(line, p, "The King's tax is now ");
            p = put_num(line, p, ev_arg);
            p = put_str(line, p, "%");
        } else if (ev_kind == EV_PARTY) {
            p = put_str(line, p, good_name[ev_arg]);
            p = put_str(line, p, " in the sea!");
        } else if (ev_kind == EV_GIFT) {
            p = put_str(line, p, "braves give ");
            p = put_str(line, p, good_name[ev_arg]);
        } else if (ev_kind == EV_MET)
            p = put_str(line, p, "natives, in peace");
        else if (ev_kind == EV_LAND)
            p = put_str(line, p, land_word[ev_arg]);
        else if (ev_kind >= EV_BEATEN) {
            if (ev_kind >= EV_RIVAL_WAR) {
                p = put_str(line, p, nation_name[ev_arg >> 2]);
                p = put_str(line, p, " and ");
                p = put_str(line, p, nation_name[ev_arg & 3]);
            } else if (ev_kind == EV_MUSTERED)
                p = put_num(line, p, ev_arg);
            else if (ev_kind == EV_LOST || (ev_kind >= EV_SLOWED && ev_kind < EV_DEPLETED && ev_kind != EV_TORIES))
                p = put_str(line, p, unit_name[ev_arg]);
            else if (ev_kind == EV_STOLEN)
                p = put_str(line, p, good_name[ev_arg]);
            else if (ev_kind == EV_BURNT)
                p = put_str(line, p, build_name[ev_arg]);
            else if (ev_kind == EV_FORT)
                p = put_str(line, p, fort_word[ev_arg]);
            p = put_str(line, p, ev_kind == EV_SHIP_HIT && ev_arg == OUR_GUNS ? "guns sink a ship" : ev_kind == EV_RIVAL_WAR ? ": war" : ev_kind == EV_RIVAL_PEACE ? ": peace" : war_word[ev_kind - EV_BEATEN]);
        } else if (ev_kind == EV_TAUGHT) {
            if (ev_arg == NO_SPECIALTY)
                p = put_str(line, p, "servant freed");
            else {
                p = put_str(line, p, "new ");
                p = put_str(line, p, job_name[ev_arg]);
            }
        } else if (ev_kind == EV_NO_PUPIL)
            p = put_str(line, p, "no pupils");
        else if (ev_kind == EV_CONVERT)
            p = put_str(line, p, "a convert");
        else if (ev_kind == EV_STARVED)
            p = put_str(line, p, "famine!");
        else if (ev_kind == EV_COLONIST)
            p = put_str(line, p, "colonist");
        else {
            if (ev_kind == EV_TOOLS)
                p = put_str(line, p, "no tools for ");
            p = put_str(line, p, item_name(ev_arg));
            if (ev_kind == EV_BUILT)
                p = put_str(line, p, " built");
        }
        if (ev_count > 1) {
            if (p > 28)
                p = 28;
            p = put_str(line, p, " +");
            put_num(line, p, ev_count - 1);
        }
    } else {
        p = put_str(line, 0, "Turn ");
        p = put_num(line, p, turn);
        p = put_str(line, p, "  Gold ");
        p = put_gold(line, p);
        p = put_str(line, p, "  Pop ");
        put_num(line, p, pop);
    }
    show_on(0, 22, line, 32, INK, PAPER);
    blank(line, 32);
    if (tax_rise && turn <= last_turn) {
        p = put_str(line, 0, "P: ");
        p = put_colony_name(line, p, party_col);
        p = put_str(line, p, " ");
        p = put_str(line, p, good_name[party_good]);
        put_str(line, p, " Party");
        show_on(0, 23, line, 32, INK, PAPER);
    }
}
