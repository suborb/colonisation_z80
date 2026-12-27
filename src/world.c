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
    load_scenario();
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
        if (unation[i] == PLAYER || unation[i] == DEAD || uboard[i])
            continue;
        if (unation[i] == NATIVE && brave_fights(i))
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
            try_move(i, d);
        }
    }
}

static const char *const war_word[8] = { "raid beaten off", "ship damaged", " stolen", "gold stolen", " burnt", "man killed", " beaten by braves", "destroyed!" };

/* ---- the status line: the bottom two rows of characters ---- */
static const char *terrain_name(uint8_t v)
{
    uint8_t k = v & 31, f = v >> 5;

    if (k >= 24)
        return other_name[k - 24];
    if (f == 5)
        return other_name[3];
    if (f == 1 || f == 3)
        return other_name[4];
    return (k & 8) ? forest_name[k & 7] : open_name[k & 7];
}

void draw_status(void)
{
    char line[32];
    uint8_t c, p, i;
    uint16_t pop = 0;

    for (c = 0; c < nc; c++)
        if (cnation[c] == PLAYER)
            pop += cpop[c];
    blank(line, 32);
    if (turn > MAX_TURNS) {
        p = put_str(line, 0, "Game over  population ");
        put_num(line, p, pop);
    } else if (tax_rise) {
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
            p = put_str(line, p, " reaches London");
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
        else if (ev_kind >= EV_BEATEN) {
            if (ev_kind == EV_LOST)
                p = put_str(line, p, unit_name[ev_arg]);
            else if (ev_kind == EV_STOLEN)
                p = put_str(line, p, good_name[ev_arg]);
            else if (ev_kind == EV_BURNT)
                p = put_str(line, p, build_name[ev_arg]);
            p = put_str(line, p, war_word[ev_kind - EV_BEATEN]);
        } else if (ev_kind == EV_CONVERT)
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
    if (tax_rise && turn <= MAX_TURNS) {
        p = put_str(line, 0, "B: ");
        p = put_colony_name(line, p, party_col);
        p = put_str(line, p, " ");
        p = put_str(line, p, good_name[party_good]);
        put_str(line, p, " Party");
    } else if (sel != 255) {
        p = put_str(line, 0, unit_name[utype[sel]]);
        p = put_str(line, p + 1, "moves ");
        p = put_num(line, p, (umoves[sel] + 2) / 3);
        if (uboard[sel])
            p = put_str(line, p + 1, "aboard");
        if (can_found(sel))
            put_str(line, p + 1, "B: colony");
        else if (can_join(sel))
            put_str(line, p + 1, "B: join");
        else if (is_ship(utype[sel])) {
            p = put_num(line, p + 1, free_holds(sel));
            p = put_str(line, p, " free");
            if (can_sail(sel))
                put_str(line, p + 1, "B: Europe");
        }
    } else if (turn <= MAX_TURNS) {                     /* nothing selected: say what is under the cursor */
        c = colony_at(curx, cury);
        if (c != 255) {
            p = put_colony_name(line, 0, c);
            p = put_str(line, p, " (");
            p = put_str(line, p, nation_name[cnation[c]]);
            p = put_str(line, p, ") pop ");
            p = put_num(line, p, cpop[c]);
            put_str(line, p + 1, "Enter");
        } else {
            for (i = 0; i < nv && !(wx[i] == curx && wy[i] == cury); i++)
                ;
            if (i < nv)
                put_str(line, 0, "Native village");
            else {
                for (i = 0; i < nu && !(ux[i] == curx && uy[i] == cury && unation[i] != DEAD); i++)
                    ;
                if (i < nu) {
                    p = put_str(line, 0, unit_name[utype[i]]);
                    p = put_str(line, p, " (");
                    p = put_str(line, p, nation_name[unation[i]]);
                    put_str(line, p, ")");
                } else
                    put_str(line, 0, terrain_name(terrain_map[(uint16_t)cury * MAP_W + curx]));
            }
        }
    }
    show_on(0, 23, line, 32, INK, PAPER);
}
