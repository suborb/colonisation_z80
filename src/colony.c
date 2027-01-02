/* The colony screen, in a code bank of its own (F: bank 34).  What the colony makes is worked out before by colony_facts (economy.c, bank A); the pictures are the Amiga game's
   (Building.ss, Icons.ss) in the art banks (tools/mkdata.py art.h). */
#pragma codeseg BANK_34
#pragma constseg BANK_34
#pragma bssseg BANK_34
#include "game.h"
#include "texts.h"
#include "art_ids.h"
#include "atlas.h"

/* The buildings come in chains, each upgrade replacing the one before: first building, tiers, x, the row's baseline (both in the building area, which starts at pixel 64, 16;
   a building stands on its baseline) and the job whose workers stand in front of it (255 none).  Four rows: the big buildings, the forts, the shops, the houses.  The places
   are this port's own: the Amiga's are in its program. */
static const uint8_t chain[] = {
     9, 1,   8,  48,  17,       /* Town Hall (Statesman) */
    37, 2,  61,  48,  16,       /* Church, Cathedral (Preacher) */
     6, 3, 117,  48, 255,       /* Docks, Drydock, Shipyard */
     0, 3,   9,  64, 255,       /* Stockade, Fort, Fortress */
     3, 3,  82,  64,  15,       /* Armory, Magazine, Arsenal (Gunsmith) */
    15, 2, 136,  64, 255,       /* Warehouse, Expansion */
    12, 3,   9,  88,  18,       /* Schoolhouse, College, University (Teacher) */
    35, 2,  56,  88,  13,       /* Carpenter's Shop, Lumber Mill (Carpenter) */
    17, 1, 104,  88, 255,       /* Stable */
    19, 2, 152,  88, 255,       /* Printing Press, Newspaper */
    18, 1, 169,  88, 255,       /* Custom House */
    21, 3,   9, 111,  11,       /* Weaver's House, Shop, Textile Mill (Weaver) */
    24, 3,  33, 111,  10,       /* Tobacconist's House, Shop, Cigar Factory (Tobacconist) */
    27, 3,  57, 111,   9,       /* Rum Distiller's House, Distillery, Rum Factory (Distiller) */
    32, 3,  81, 111,  12,       /* Fur Trader's House, Trading Post, Fur Factory (Fur Trader) */
    39, 3, 105, 111,  14        /* Blacksmith's House, Shop, Iron Works (Blacksmith) */
};
#define NCHAIN 16
/* the building of chain i that stands: its picture, or 255 */
static uint8_t standing(uint8_t i)
{
    static const uint8_t *c;
    static uint8_t j, n;

    c = chain + 5 * i;
    n = 255;
    for (j = 0; j < c[1]; j++)
        if (has_building(c[0] + j))
            n = c[0] + j;
    if (n == 16)
        return 47;                                                  /* (the Stable's and the Warehouse Expansion's pictures are out of order in Building.ss) */
    return n == 17 ? 46 : n;
}

/* ---- the three strips below the field: who is in the town and who stands outside it, what is in port and its holds, the warehouse ---- */
#define LAND_END 88                                                 /* the squares of the land are 24 x 24, from line 16 on; the panel's words are under them */
#define PEOPLE_TOP 128
#define PORT_TOP 144
#define GATE 160                                                    /* pixels: from here on stands who is outside, */
#define PORT_HOLDS 88                                               /* and from here on are the holds of the chosen ship or wagon train, */
#define HOLD_WIDTH 28
#define WOOD_LIGHT 24
#define WOOD_DARK 27
#define SHIPS_SHOWN 5
/* what is filled before it is drawn: not what a picture covers, but the Aquarius+ has its letters in front of the pictures, and only a fill takes them away */
#ifdef AQPLUS
#define PANEL_FROM 16
#define GREEN_FROM 16
#else
#define PANEL_FROM LAND_END
#define GREEN_FROM (16 + 34)                                        /* under the sky */
#endif

static uint8_t outside(uint8_t i)                                   /* does unit i stand outside the gate? */
{
    return unation[i] == PLAYER && utype[i] < 12 && !uboard[i] && ux[i] == cx[open_col] && uy[i] == cy[open_col];
}

static uint8_t in_port(uint8_t i)
{
    return unation[i] == PLAYER && utype[i] >= 12 && utype[i] <= 18 && ux[i] == cx[open_col] && uy[i] == cy[open_col];
}

static uint8_t outsiders(void)
{
    static uint8_t i, n;

    n = 0;
    for (i = 0; i < nu; i++)
        n += outside(i);
    return n;
}

static uint8_t ships_passed(void)                                   /* how many ships are left out at the left, for the chosen one to be seen */
{
    static uint8_t i, n;

    n = 0;
    if (cur_ship != 255)
        for (i = 0; i < cur_ship; i++)
            n += in_port(i);
    return n < SHIPS_SHOWN ? 0 : n - SHIPS_SHOWN + 1;
}

/* n of them in a row `width` pixels long: how far apart, at most `wide` */
static uint8_t apart(uint8_t n, uint8_t width, uint8_t wide)
{
    return n < 2 || (uint16_t)(n - 1) * wide <= width - 16 ? wide : (width - 16) / (n - 1);
}

/* who or what is at x in the strips */
static uint8_t strip_spot(uint8_t x, uint8_t y)
{
    static uint8_t i, n, step, at;

    if (y >= STORE_TOP) {
        spot = x >> 4;
        return A_GOOD;
    }
    if (y >= PORT_TOP) {
        n = 0;
        if (x < PORT_HOLDS) {
            at = x / 17 + ships_passed();
            for (i = 0; i < nu; i++)
                if (in_port(i) && n++ == at) {
                    spot = i;
                    return THE_SHIP;
                }
            return NO_SPOT;
        }
        at = (x - PORT_HOLDS) / HOLD_WIDTH;
        for (i = 0; i < nhold; i++)
            if (hold_ship[i] == cur_ship && n++ == at) {
                spot = i;
                return A_HOLD;
            }
        spot = 255;                                                 /* (an empty one) */
        return cur_ship == 255 ? NO_SPOT : A_HOLD;
    }
    if (x < GATE) {
        step = apart(rec[R_POP], GATE - 2, 11);
        for (n = rec[R_POP]; n--;) {                                /* (the last one drawn is on top) */
            at = 2 + n * step;
            if (x >= at && x < at + 11) {
                spot = n;
                return A_PERSON;
            }
        }
        return THE_LINE;
    }
    n = outsiders();
    step = apart(n, 254 - GATE, 17);
    for (i = nu; i--;)
        if (outside(i)) {
            at = GATE + 2 + --n * step;
            if (x >= at && x < at + 16) {
                spot = i;
                return AN_OUTSIDER;
            }
        }
    return THE_GATE;
}

/* ---- what each part of the screen shows: a part that would show the same again is left alone, or the whole screen flickers with every click ---- */
#define P_FIELD 9                                                   /* (0-8 are the squares of the land, the last the town's own) */
#define P_CHOSEN 10
#define P_PEOPLE 11
#define P_PORT 12
#define P_GOODS 13
static uint16_t shown[P_GOODS + 16], sum;
static uint8_t anew, shown_col, line_x, line_y, was_job, was_sel, was_out;   /* anew: everything is drawn; the gold line in the field (line_y 0: none); who was chosen in the strip and outside it */

static void add(uint8_t v) { sum = sum * 25173 + v + 1; }

static void add_int(int16_t n)
{
    add(n);
    add(n >> 8);
}

static uint8_t same(uint8_t part)
{
    if (!anew && shown[part] == sum)
        return 1;
    shown[part] = sum;
    return 0;
}

static void draw_people(uint8_t mine)
{
    static uint8_t i, n, step, x, all;

    sum = 0;
    for (i = 0; i < rec[R_POP]; i++)
        add(rec[R_FOLK + 1 + 2 * i]);
    if (mine)
        for (i = 0; i < nu; i++)
            if (outside(i)) {
                add(i);
                add(utype[i]);
                add(uspec[i]);
                add(uflag[i]);
            }
    all = !same(P_PEOPLE);
    if (all) {
        plat_fill(0, PEOPLE_TOP, 0, PORT_TOP - PEOPLE_TOP, BG_HEAD);
        was_sel = was_out = 255;
    }
    step = apart(rec[R_POP], GATE - 2, 11);
    plat_fill(0, PEOPLE_TOP - 1, 0, 1, BLACK);                      /* (what is above may have been drawn over it, and hats reach into the field) */
    for (i = 0; i < rec[R_POP]; i++)
        art_person(2 + i * step, PEOPLE_TOP, rec[R_FOLK + 1 + 2 * i]);
    if (!mine)
        return;
    if (was_sel != 255)
        plat_fill(2 + was_sel * step, PEOPLE_TOP + 14, 9, 2, BG_HEAD);
    was_sel = 255;
    if (outsider >= A_GOODS_LINE) {
        was_sel = csel;
        plat_fill(2 + csel * step, PEOPLE_TOP + 14, 9, 2, GOLD);
    }
    if (all)
        plat_fill(GATE, PEOPLE_TOP, 1, PORT_TOP - PEOPLE_TOP, BLACK);
    else if ( was_out == outsider)
        return;
    n = outsiders();
    if (!n)
        show_on(GATE / 4 + 1, PEOPLE_TOP / 8, "Outside the town", 16, BLACK, BG_HEAD);
    step = apart(n, 254 - GATE, 17);
    if (step < 17)                                                  /* (they hide each other: all of them again) */
        all = 1;
    x = GATE + 2;
    for (i = 0; i < nu; i++)
        if (outside(i)) {
            if (all || i == outsider || i == was_out) {
                if (i == was_out)
                    plat_fill(x, PEOPLE_TOP + 14, 14, 2, BG_HEAD);
                if (utype[i])
                    unit_at(x, PEOPLE_TOP, i);
                else
                    art_person(x + 4, PEOPLE_TOP, uspec[i]);        /* (beside his flag) */
                if (i == outsider || uflag[i] & SENTRY)             /* (white: goes aboard the next ship that leaves) */
                    plat_fill(x, PEOPLE_TOP + 14, 14, 2, i == outsider ? GOLD : WHITE);
                town_letter(x, PEOPLE_TOP / 8, i);
            }
            x += step;
        }
    was_out = outsider;
}

static void draw_port(void)
{
    char line[4];
    static uint8_t i, n, x, skip;

    sum = cur_ship;
    for (i = 0; i < nu; i++)
        if (in_port(i)) {
            add(i);
            add(utype[i]);
            add(uflag[i]);
        }
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == cur_ship) {
            add(hold_good[i]);
            add(hold_tons[i]);
        }
    if (same(P_PORT))
        return;
    plat_fill(0, PORT_TOP, 0, STORE_TOP - PORT_TOP, BG_HEAD);
    plat_fill(0, PORT_TOP, 0, 1, BLACK);
    if (cur_ship == 255) {
        show_on(1, 19, "No ship or wagon here", 21, BLACK, BG_HEAD);
        return;
    }
    skip = ships_passed();
    x = 1;
    for (i = 0; i < nu && x < 17 * SHIPS_SHOWN; i++)
        if (in_port(i)) {
            if (skip) {
                skip--;
                continue;
            }
            unit_at(x, PORT_TOP + 1, i);
            town_letter(x, PORT_TOP / 8, i);
            if (i == cur_ship)
                plat_fill(x, PORT_TOP + 15, 16, 2, GOLD);
            x += 17;
        }
    n = free_holds(cur_ship);
    skip = n;
    for (i = 0; i < nhold; i++)
        skip += hold_ship[i] == cur_ship;
    if (skip) {                                                     /* the holds are dark places in the wood, as in Europe */
        wood_line(PORT_HOLDS / 4, PORT_TOP / 8, skip * (HOLD_WIDTH / 4), 2, BG_HEAD);
        plat_fill(PORT_HOLDS, PORT_TOP, 256 - PORT_HOLDS, 1, BLACK);
        plat_fill(PORT_HOLDS, PORT_TOP + 16, skip * HOLD_WIDTH, 1, WOOD_LIGHT);
    }
    x = PORT_HOLDS;
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == cur_ship) {
            plat_fill(x + 2, PORT_TOP + 3, HOLD_WIDTH - 4, 13, BG_HEAD);          /* (light behind a good: most are dark) */
            art_good(x + 2, PORT_TOP + 3, hold_good[i]);
            blank(line, 3);
            put_num(line, hold_tons[i] > 99 ? 0 : hold_tons[i] > 9 ? 1 : 2, hold_tons[i]);
            show_on((x + 12) / 4, PORT_TOP / 8 + 1, line, 3, BLACK, BG_HEAD);
            x += HOLD_WIDTH;
        }
    while (n--) {
        plat_fill(x + 2, PORT_TOP + 3, HOLD_WIDTH - 4, 13, BLACK);
        x += HOLD_WIDTH;
    }
}

/* the same places as draw_colony() draws at */
uint8_t town_spot(uint8_t i) __banked
{
    static uint8_t x, y, d, j, p, w, h, top, left, shop;
    static const uint8_t *c;

    x = px;
    y = py - BAR;
    if (y >= PEOPLE_TOP)
        return strip_spot(x, y);
    if (x < 72 && y >= 16 && y < LAND_END) {
        for (d = 0; d < 8; d++)
            if ((uint8_t)(1 + DX[d]) == x / 24 && (uint8_t)(1 + DY[d]) == (uint8_t)(y - 16) / 24) {
                spot = rec[R_FIELD + d];
                if (spot != 255)
                    return A_PERSON;
                spot = d;
                return A_FIELD;
            }
        return THE_TOWN;
    }
    if (x <= 72)
        return y >= 96 ? THE_ITEM : NO_SPOT;
    shop = 255;
    for (i = 0; i < NCHAIN; i++) {
        c = chain + 5 * i;
        d = standing(i);
        if (d == 255 || c[4] == 255)
            continue;
        w = art_size(d)[0];
        h = art_size(d)[1];
        left = 64 + c[2];
        top = 16 + c[3] - h;
        p = 0;
        for (j = 0; j < rec[R_POP]; j++)                            /* who stands in front: the one drawn last is on top */
            if (rec[R_FOLK + 2 * j] == c[4]) {
                d = left + 3 + p * (w > 40 ? 15 : 4);
                if (x >= d && x < d + 12 && y >= (uint8_t)(top + h - 16) && y < (uint8_t)(top + h + 1)) {
                    spot = j;
                    shop = 254;
                }
                p++;
            }
        if (shop == 254)
            return A_PERSON;
        if (x >= left && x < left + w && y >= top && y < (uint8_t)(top + h))
            shop = c[4];
    }
    spot = shop;
    return shop == 255 ? NO_SPOT : A_SHOP;
}

#define PANEL 17                                                    /* the left panel's letters in a line */

static void frame(uint8_t x, uint8_t y, uint8_t colour)                /* round a square of the land */
{
    plat_fill(x, y, 24, 1, colour);
    plat_fill(x, y + 23, 24, 1, colour);
    plat_fill(x, y, 1, 24, colour);
    plat_fill(x + 23, y, 1, 24, colour);
}

/* what the field shows, but for who is chosen */
static void field_sum(void)
{
    static uint8_t i, j, d;
    static const uint8_t *c;

    sum = 0;
    for (i = 0; i < NCHAIN; i++) {
        c = chain + 5 * i;
        d = standing(i);
        add(d);
        if (d == 255 || c[4] == 255)
            continue;
        for (j = 0; j < rec[R_POP]; j++)
            if (rec[R_FOLK + 2 * j] == c[4]) {
                add(rec[R_FOLK + 1 + 2 * j]);
                d = cs_good[j];
                add(d);
                add(cs_yield[j]);
                add_int(cs_net[d]);
                if (d < 16)
                    add(cs_used[d]);
            }
    }
}

/* when a building is drawn again, those of the chains that stand before it (bit n: chain n) */
static const uint16_t before[NCHAIN] = { 0x0008, 0x0018, 0, 0x0080, 0x0080, 0, 0x1800, 0x6000, 0, 0, 0, 0x1000, 0x2000, 0x4000, 0x8000, 0 };      /* (a shop's goods reach on to the next one) */

/* The screen is the Amiga's: a light blue frame (the header, the left panel, the warehouse along the bottom) round a green field with the buildings on it, thin black rules
   between them.  Header 0-15, the land x 0-71 y 16-87, the panel under it, field x 73-255 y 16-126, the people y 127-143,
   the port y 144-160, the warehouse y 161-191. */
void draw_colony(uint8_t k) __banked
{
    static char line[32];
    static uint8_t d, i, j, tx, ty, p, st, hy, w, h, spr, job, field, mine;
    static const uint8_t *c;
    static const char *nm;
    static int16_t net;
    static uint16_t n, tools, again;

    mine = cnation[k] == PLAYER;
    tools = 0;

    if (outsider < A_GOODS_LINE && !outside(outsider))
        outsider = 255;
    wooden = 0;
    anew = !town_kept || shown_col != k;
    shown_col = k;
    if (anew) {
        plat_panel(0);
        plat_fill(0, 0, 0, 16, BG_HEAD);
        plat_fill(0, PANEL_FROM, 72, PEOPLE_TOP - PANEL_FROM, BG_HEAD);
        plat_fill(0, STORE_TOP, 0, 192 - STORE_TOP, BG_HEAD);
    }

    /* the header: the colony, and the selected colonist, his job and what he makes */
    para_width = 62;
    picking = !anew;                                                /* (only a line that says something else) */
    para(0);
    para_town(k);
    if (mine) {
        para_to(22);
        para_add("Rebels ");
        para_num(cs_sons);
        para_add("%");
        para_to(35);
        para_add("Bells +");
        para_num(cs_net[G_BELLS]);
    }
    para_to(48);
    para_add("Population ");
    para_num(rec[R_POP]);
    para_end();
    para(1);
    if (refused | sure)
        says_refused();
    else if (mine && outsider < A_GOODS_LINE) {                             /* who was chosen outside the gate */
        i = outsider;
        para_unit(i);
        if (utype[i] == PIONEER) {
            para_add(": ");
            para_num(100 - 20 * (uwork[i] >> 4));
            para_add(" tools");
        }
        if (uflag[i] & SENTRY)
            says_boarding();
        else if (!utype[i])
            tell_part(T_OURPOWERS, 17);
    } else if (mine && outsider == A_GOODS_LINE) {                  /* what becomes of the chosen good */
        net = cs_net[cur_good];
        para_add(good_name[cur_good]);
        para_add(": ");
        para_num(net + cs_used[cur_good]);
        para_add(" made, ");
        para_num(cs_used[cur_good]);
        para_add(cur_good == G_FOOD ? " eaten, " : " used, ");
        para_add(net < 0 ? "-" : "+");
        para_num(net < 0 ? -net : net);
        para_add(" a turn");
    } else if (mine) {
        para_num(csel + 1);
        job = rec[R_FOLK + 2 * csel];
        para_add(" ");
        para_add(job_name[job < JOB_IDLE ? job : JOB_IDLE]);
        i = cs_yield[csel];
        hy = cs_short;
        if (job < JOB_IDLE || job == 18)
            para_add(": ");
        if (job == 18) {
            para_num(i);
            para_add(" turns");
        } else if (job < JOB_IDLE) {
            if (hy != 255) {                                        /* (a workshop with too little raw material) */
                para_add("short of ");
                para_add(good_name[hy]);
            } else {
                para_num(i);
                para_add(" ");
                para_add(good_name[cs_good[csel]]);
            }
        }
    } else {
        para_add(nation_name[cnation[k]]);
        st = pact_of(PLAYER, cnation[k]);
        para_add(st == WAR ? " (war)" : st == PEACE ? " (peace)" : "");
        if (cnation[k] < 4) {
            para_add("  ");
            para_num(purse[cnation[k]]);
            para_add(" gold");
        }
    }
    para_end();
    picking = 0;
    plat_fill(0, 15, 0, 1, BLACK);

    /* the land: what the town's own square makes, and on each of the eight round it that is worked the colonist, and what he makes there */
    field_sum();
    field = !same(P_FIELD);
    if (field) {
        plat_fill(72, GREEN_FROM, 184, PEOPLE_TOP - GREEN_FROM, BG_FIELD);
        art(64, 16, ART_SKY);                                       /* the sky, hills and grass of the Amiga screen's land panels, ending in the field's green */
        plat_fill(72, 16, 1, PEOPLE_TOP - 17, BLACK);               /* the rules: round the field here, under the header and over the warehouse after the words that touch them */
    }
    for (d = 0; d < 9; d++) {
        tx = 24;
        ty = 40;
        sum = 0;
        i = 255;
        if (d == 8) {
            add(cs_farm);
            add(cs_crop);
            add(cs_kind);
        } else {
            tx += 24 * DX[d];
            ty += 24 * DY[d];
            i = rec[R_FIELD + d];
            if (i != 255) {
                p = rec[R_FOLK + 1 + 2 * i];
                add(p);
                add(cs_yield[i]);
                add(cs_good[i]);
                add(mine && i == csel);
            } else if (mine)
                sum = taken(cx[k] + DX[d], cy[k] + DY[d]);
        }
        if (same(d) && !(field && tx == 48 && ty < 64))             /* (the sky begins in those two) */
            continue;
        draw_land(k, d);
        if (d == 8) {
            made_here(24, 40, 23, cs_farm, G_FOOD, WHITE);
            made_here(24, 50, 23, cs_crop, cs_kind, WHITE);
        } else if (i != 255) {
            made_here(tx, ty, 23, cs_yield[i], cs_good[i], WHITE);
            picture_at(tx + 8, ty + 8, PIC_TRADE + (p < 28 ? p : 19));
            if (mine && i == csel)
                frame(tx, ty, GOLD);
        } else if (sum == 1)
            totem(tx + 8, ty + 4);                                  /* the natives' land */
        else if (sum)
            picture_at(tx + 4, ty + 4, PIC_UNIT(sum - 2));          /* an enemy keeps it */
    }

    /* the buildings, the highest of each chain standing on its row's baseline, with the colonists who work in them in front */
    job = mine ? rec[R_FOLK + 2 * csel] : 254;
    sum = csel;
    add(job);
    if (!same(P_CHOSEN) || field) {
        again = field ? 0xFFFF : 0;
        if (!field && line_y)
            plat_fill(line_x, line_y, 10, line_y == PEOPLE_TOP - 2 ? 1 : 2, BG_FIELD);
        line_y = 0;
        for (i = 0; i < NCHAIN; i++) {
            c = chain + 5 * i;
            if (c[4] == job || c[4] == was_job)
                again |= 1 << i;
            if (!(again >> i & 1))
                continue;
            again |= before[i];
            spr = standing(i);
            if (spr == 255)
                continue;
            w = art_size(spr)[0];
            h = art_size(spr)[1];
            ty = 16 + c[3] - h;
            art(64 + c[2], ty, spr);
            if (c[4] == 255)
                continue;
            p = 0;
            for (j = 0; j < rec[R_POP]; j++)
                if (rec[R_FOLK + 2 * j] == c[4]) {
                    tx = 64 + c[2] + 3 + p * (w > 40 ? 15 : 4);
                    art_person(tx, ty + h - 15, rec[R_FOLK + 1 + 2 * j]);
                    if (mine && j == csel) {
                        line_x = tx;
                        line_y = ty + h - 1;
                        plat_fill(tx, line_y, 10, line_y == PEOPLE_TOP - 2 ? 1 : 2, GOLD);         /* the selected one stands on a gold line */
                    }
                    p++;
                }
            if (p && c[4] < 18) {                                   /* what they make, red when there is too little for them to work on */
                n = 0;
                for (j = 0; j < rec[R_POP]; j++)
                    if (rec[R_FOLK + 2 * j] == c[4]) {
                        n += cs_yield[j];
                        p = cs_good[j];
                    }
                net = cs_net[p];
                if (p < 16)
                    net += cs_used[p];
                made_here((64 + c[2] + 3) & 0xFC, c[3] - 13, w, net, p, !net || net < (int16_t)n ? RED : WHITE);        /* over the heads of those who work there */
            }
        }
        was_job = job;
    }

    /* what the colony makes and what it is building */
    net = cs_net[G_FOOD];
    blank(line, PANEL);
    p = put_num(line, put_str(line, 0, "Food "), net + cs_used[G_FOOD]);         /* made - eaten, and what that leaves */
    line[p++] = '-';
    put_num(line, p, cs_used[G_FOOD]);
    n = net < 0 ? -net : net;
    p = n > 99 ? PANEL - 3 : n > 9 ? PANEL - 2 : PANEL - 1;
    put_num(line, p, n);
    line[p - 1] = net < 0 ? '-' : '+';
    show_on(0, 11, line, PANEL, BLACK, BG_HEAD);
    blank(line, PANEL);
    if (net > 0) {
        n = stock(G_FOOD);
        n = n >= GROWTH_FOOD ? 1 : (GROWTH_FOOD - n + net - 1) / net;
        p = put_str(line, 0, n > 99 ? "Grows:" : "Grows: ");
        p = put_num(line, p, n);
        put_str(line, p, n == 1 ? " turn" : " turns");
    } else
        put_str(line, 0, net < 0 ? "Hungry" : "No growth");
    show_on(0, 12, line, PANEL, BLACK, BG_HEAD);

    st = rec[R_ITEM];
    nm = item_name(st);
    blank(line, PANEL + 1);
    for (p = 0; nm[p] && p <= PANEL; p++)
        line[p] = nm[p];
    show_on(0, 13, line, PANEL + 1, BLACK, BG_HEAD);
    blank(line, PANEL);
    if (st < NITEMS) {
        tools = cs_tools;
        p = put_str(line, 0, "Hammers ");
        p = put_num(line, p, get16(R_HAMMERS));
        line[p++] = '/';
        put_num(line, p, cs_hammers);
    }
    show_on(0, 14, line, PANEL, BLACK, BG_HEAD);
    blank(line, PANEL);
    if (tools) {
        p = put_str(line, 0, "Tools   ");
        p = put_num(line, p, stock(G_TOOLS));
        line[p++] = '/';
        put_num(line, p, tools);
    }
    show_on(0, 15, line, PANEL, stock(G_TOOLS) < tools ? RED : BLACK, BG_HEAD);

    draw_people(mine);
    if (mine)
        draw_port();
    else if (anew)
        plat_fill(0, PORT_TOP, 0, STORE_TOP - PORT_TOP, BG_HEAD);

    /* the warehouse: the 16 goods in a row, an icon, how much it grows or shrinks by, and how much there is */
    for (i = 0; i < 16; i++) {
        tx = i * 16;
        p = mine && i == cur_good && (cur_ship != 255 || has_building(B_CUSTOM_HOUSE));
        n = stock(i);
        net = cs_net[i];
        st = mine && has_building(B_CUSTOM_HOUSE) && (get16(R_CUSTOM) >> i & 1);
        sum = n;
        add_int(net);
        add(p);
        add(st);
        if (same(P_GOODS + i))
            continue;
        good_box(i, p ? 8 : 0);
        if (net < 0)                                                /* what it grows by in a turn */
            box_number(i, 22, -net, '-', RED, BG_HEAD);
        else if (net)
            box_number(i, 22, net, '+', PLUS, BG_HEAD);
        box_number(i, 23, n, 0, BLACK, p ? GOLD : BG_HEAD);
        if (st)
            plat_fill(tx + 2, STORE_TOP + 2, 3, 3, GOLD);               /* the custom house sells it */
    }
}

void para_unit(uint8_t i) __banked                      /* a colonist is called by his trade; the field or shop trade of one with other work is told after that */
{
    static uint8_t t;

    t = utype[i];
    i = t < 6 ? uspec[i] : NO_SPECIALTY;
    if (t || i == JOB_IDLE || i == NO_SPECIALTY) {          /* (the last two have no trade) */
        para_rank(t, i);
        para_add(unit_name[t]);
        if (i > 17)
            return;
        para_add(", ");
    }
    para_add(job_name[i]);
}
