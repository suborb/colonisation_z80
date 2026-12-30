/* The colony screen, in a code bank of its own (F: bank 34).  What the colony makes is worked out before by colony_facts (economy.c, bank A); the pictures are the Amiga game's
   (Building.ss, Icons.ss) in the art banks (tools/mkdata.py art.h). */
#pragma codeseg BANK_34
#pragma constseg BANK_34
#pragma bssseg BANK_34
#include "game.h"
#include "art_ids.h"

/* The buildings come in chains, each upgrade replacing the one before: first building, tiers, x, the row's baseline (both in the building area, which starts at pixel 64, 16;
   a building stands on its baseline) and the job whose workers stand in front of it (255 none).  Four rows: the big buildings, the forts, the shops, the houses.  The places
   are this port's own: the Amiga's are in its program. */
static const uint8_t chain[] = {
     9, 1,   0,  48,  17,       /* Town Hall (Statesman) */
    37, 2,  56,  48,  16,       /* Church, Cathedral (Preacher) */
     6, 3, 117,  48, 255,       /* Docks, Drydock, Shipyard */
     0, 3,   0,  64, 255,       /* Stockade, Fort, Fortress */
     3, 3,  78,  64,  15,       /* Armory, Magazine, Arsenal (Gunsmith) */
    15, 2, 128,  64, 255,       /* Warehouse, Expansion */
    12, 3,   0,  88,  18,       /* Schoolhouse, College, University (Teacher) */
    35, 2,  48,  88,  13,       /* Carpenter's Shop, Lumber Mill (Carpenter) */
    17, 1,  96,  88, 255,       /* Stable */
    19, 2, 144,  88, 255,       /* Printing Press, Newspaper */
    18, 1, 168,  88, 255,       /* Custom House */
    21, 3,   0, 111,  11,       /* Weaver's House, Shop, Textile Mill (Weaver) */
    24, 3,  24, 111,  10,       /* Tobacconist's House, Shop, Cigar Factory (Tobacconist) */
    27, 3,  48, 111,   9,       /* Rum Distiller's House, Distillery, Rum Factory (Distiller) */
    32, 3,  72, 111,  12,       /* Fur Trader's House, Trading Post, Fur Factory (Fur Trader) */
    39, 3,  96, 111,  14        /* Blacksmith's House, Shop, Iron Works (Blacksmith) */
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
#define PEOPLE_TOP 128
#define PORT_TOP 144
#define STORE_TOP 163
#define GATE 160                                                    /* pixels: from here on stands who is outside, */
#define PORT_HOLDS 88                                               /* and from here on are the holds of the chosen ship or wagon train, */
#define HOLD_WIDTH 28
#define SHIPS_SHOWN 5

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

static void draw_people(uint8_t mine)
{
    static uint8_t i, n, step, x;

    plat_fill(0, PEOPLE_TOP - 1, 0, 1, BLACK);
    step = apart(rec[R_POP], GATE - 2, 11);
    for (i = 0; i < rec[R_POP]; i++) {
        x = 2 + i * step;
        art_person(x, PEOPLE_TOP, rec[R_FOLK + 1 + 2 * i]);
        if (mine && i == csel && outsider >= A_GOODS_LINE)
            plat_fill(x, PEOPLE_TOP + 14, 9, 2, GOLD);
    }
    if (!mine)
        return;
    plat_fill(GATE, PEOPLE_TOP, 1, PORT_TOP - PEOPLE_TOP, BLACK);
    n = outsiders();
    if (!n)
        show_on(GATE / 4 + 1, PEOPLE_TOP / 8, "Outside the town", 16, BLACK, BG_HEAD);
    step = apart(n, 254 - GATE, 17);
    x = GATE + 2;
    for (i = 0; i < nu; i++)
        if (outside(i)) {
            if (utype[i])
                unit_at(x, PEOPLE_TOP, i);
            else
                art_person(x + 4, PEOPLE_TOP, uspec[i]);          /* (beside his flag) */
            if (i == outsider || uflag[i] & SENTRY)                 /* (white: goes aboard the next ship that leaves) */
                plat_fill(x, PEOPLE_TOP + 14, 14, 2, i == outsider ? GOLD : WHITE);
            town_letter(x, PEOPLE_TOP / 8, i);
            x += step;
        }
}

static void draw_port(void)
{
    char line[4];
    static uint8_t i, n, x, skip;

    plat_fill(0, PORT_TOP, 0, 1, BLACK);
    if (cur_ship == 255) {
        show_on(1, 19, "No ship or wagon train is here", 30, BLACK, BG_HEAD);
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
                plat_fill(x, PORT_TOP + 17, 16, 2, GOLD);
            x += 17;
        }
    n = free_holds(cur_ship);
    x = PORT_HOLDS;
    for (i = 0; i < nhold; i++)
        if (hold_ship[i] == cur_ship) {
            plat_fill(x, PORT_TOP + 2, HOLD_WIDTH - 2, 16, BG_FIELD);
            art_good(x + 1, PORT_TOP + 4, hold_good[i]);
            blank(line, 3);
            put_num(line, hold_tons[i] > 99 ? 0 : hold_tons[i] > 9 ? 1 : 2, hold_tons[i]);
            show_on((x + 12) / 4, PORT_TOP / 8 + 1, line, 3, WHITE, BG_FIELD);
            x += HOLD_WIDTH;
        }
    while (n--) {
        plat_fill(x, PORT_TOP + 2, HOLD_WIDTH - 2, 16, BG_FIELD);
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
    if (x < 48 && y >= 16 && y < 64) {
        for (d = 0; d < 8; d++)
            if ((uint8_t)(1 + DX[d]) == x >> 4 && (uint8_t)(2 + DY[d]) == y >> 4) {
                spot = rec[R_FIELD + d];
                if (spot != 255)
                    return A_PERSON;
                spot = d;
                return A_FIELD;
            }
        return THE_TOWN;
    }
    if (x < 64)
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

/* a line of the left panel: a label at the left and a number (signed if `sign`) ending at the right edge of its fifteen columns */
#define PANEL 15
static void stat(uint8_t row, const char *label, int16_t n, uint8_t sign)
{
    char line[PANEL], digits[8];
    uint8_t p, k, m = 0;

    blank(line, PANEL);
    put_str(line, 0, label);
    if (sign)
        digits[m++] = n < 0 ? '-' : '+';
    m = put_num(digits, m, n < 0 ? -n : n);
    for (k = 0; k < m; k++)
        line[PANEL - m + k] = digits[k];
    show_on(0, row, line, PANEL, BLACK, BG_HEAD);
}

static void made(uint8_t col, uint8_t row, uint8_t n, uint8_t good)   /* on the land: a good and how much of it, up to small column col */
{
    char line[4];
    uint8_t p;

    if (!n)
        return;
    art_good((col << 2) - art_size(ART_GOODS + good)[0], row << 3, good);
    p = put_num(line, 0, n);
    show_on(col - p, row + 1, line, p, WHITE, BLACK);
}

/* The screen is the Amiga's: a light blue frame (the header, the left panel, the warehouse along the bottom) round a green field with the buildings on it, thin black rules
   between them.  Header 0-15, left panel x 0-63, field x 64-255 y 16-126, the people y 127-143,
   the port y 144-162, the warehouse y 163-191. */
void draw_colony(uint8_t k) __banked
{
    char line[32];
    uint8_t d, i, j, tx, ty, p, st, hy, w, h, spr, job, mine = cnation[k] == PLAYER;
    const uint8_t *c;
    const char *nm;
    int16_t net;
    uint16_t n, tools = 0;

    if (outsider < A_GOODS_LINE && !outside(outsider))
        outsider = 255;
    wooden = 0;
    plat_fill(0, 0, 0, 16, BG_HEAD);
    plat_fill(0, 16, 63, PEOPLE_TOP - 16, BG_HEAD);
    plat_fill(0, PEOPLE_TOP, 0, 192 - PEOPLE_TOP, BG_HEAD);
    plat_fill(64, 16, 192, PEOPLE_TOP - 16, BG_FIELD);
    art(64, 16, ART_SKY);                                           /* the sky, hills and grass of the Amiga screen's land panels, ending in the field's green */
    plat_fill(63, 16, 1, PEOPLE_TOP - 16, BLACK);                               /* the rules: round the field here, under the header and over the warehouse after the words that touch them */

    /* the header: the colony, and the selected colonist, his job and what he makes */
    para_width = 62;
    para(0);
    para_town(k);
    if (mine) {
        para_to(28);
        para_add("Rebels ");
        para_num(cs_sons);
        para_add("%");
    }
    para_to(48);
    para_add("Population ");
    para_num(rec[R_POP]);
    para_end();
    para(1);
    if (refused)
        says_refused();
    else if (sure)
        para_add(sure == 2 ? "Abandon this colony and all of our hard work?  Once more: yes" : "This colonist forgets the trade?  Once more: yes");
    else if (mine && outsider < A_GOODS_LINE) {                             /* who was chosen outside the gate */
        i = outsider;
        para_add(unit_name[utype[i]]);
        if (uspec[i] < 18) {
            para_add(", ");
            para_add(job_name[uspec[i]]);
        }
        if (utype[i] == PIONEER) {
            para_add(": ");
            para_num(100 - 20 * (uwork[i] >> 4));
            para_add(" tools");
        }
        if (uflag[i] & SENTRY)
            says_boarding();
        else if (!utype[i])
            para_add(": bring muskets, horses or tools");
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
            para_add(" turns to go");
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

    /* the land: what the town's own square makes, and on each of the eight round it that is worked the colonist, and what he makes there */
    draw_land(k);
    made(6, 4, cs_farm, G_FOOD);
    made(8, 4, cs_crop, cs_kind);
    for (d = 0; d < 8; d++) {
        tx = 1 + DX[d];
        ty = 2 + DY[d];
        i = rec[R_FIELD + d];
        if (i == 255) {
            if (mine && claimed(cx[k] + DX[d], cy[k] + DY[d]))
                plat_fill(tx * 16 + 1, ty * 16 + 1, 4, 4, RED);         /* the natives' land */
            continue;
        }
        plat_cursor(tx, ty, mine && i == csel ? GOLD : WHITE);
        made(tx * 4 + 4, ty * 2, cs_yield[i], cs_good[i]);
        art_person(tx * 16 + 1, ty * 16 + 1, rec[R_FOLK + 1 + 2 * i]);
    }

    /* the buildings, the highest of each chain standing on its row's baseline, with the colonists who work in them in front */
    for (i = 0; i < NCHAIN; i++) {
        c = chain + 5 * i;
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
                if (mine && j == csel)
                    plat_fill(tx, ty + h - 1, 10, 2, GOLD);         /* the selected one stands on a gold line */
                p++;
            }
        if (p && c[4] < 18) {                                       /* what they make, red when there is too little for them to work on */
            n = 0;
            for (j = 0; j < rec[R_POP]; j++)
                if (rec[R_FOLK + 2 * j] == c[4]) {
                    n += cs_yield[j];
                    p = cs_good[j];
                }
            net = cs_net[p];
            if (p < 16)
                net += cs_used[p];
            blank(line, 3);
            put_num(line, net > 99 ? 0 : net > 9 ? 1 : 2, net);
            tx = (64 + c[2] + w) / 4;
            ty = (9 + c[3]) >> 3;
            show_on(tx - 3, ty, line, 3, net < (int16_t)n ? RED : WHITE, BG_FIELD);
            c = art_size(ART_GOODS + p);                            /* over it, what it is */
            art_good((tx << 2) - c[0], (ty << 3) - c[1], p);
        }
    }

    /* what the colony makes and what it is building */
    net = cs_net[G_FOOD];
    stat(8, "Food", net, 1);
    blank(line, 7);                                                 /* (made - eaten) */
    p = put_num(line, 0, net + cs_used[G_FOOD]);
    line[p++] = '-';
    p = put_num(line, p, cs_used[G_FOOD]);
    show_on(5, 8, line, p, BLACK, BG_HEAD);
    blank(line, PANEL);
    if (net > 0) {
        n = stock(G_FOOD);
        n = n >= GROWTH_FOOD ? 1 : (GROWTH_FOOD - n + net - 1) / net;
        p = put_str(line, 0, n > 99 ? "Grows:" : "Grows: ");
        p = put_num(line, p, n);
        put_str(line, p, n == 1 ? " turn" : " turns");
    } else
        put_str(line, 0, net < 0 ? "Hungry" : "No growth");
    show_on(0, 9, line, PANEL, BLACK, BG_HEAD);
    stat(10, "Hammers", cs_net[G_HAMMERS], 1);
    stat(11, "Bells", cs_net[G_BELLS], 1);

    st = rec[R_ITEM];
    nm = item_name(st);
    for (p = 0; nm[p]; p++)
        ;
    if (p > PANEL)                                                  /* split a long name at the last space that will do */
        for (p = PANEL; nm[p] != ' '; p--)
            ;
    show_on(0, 12, nm, p, BLACK, BG_HEAD);
    if (nm[p]) {
        nm += p + 1;
        for (p = 0; nm[p]; p++)
            ;
        show_on(0, 13, nm, p, BLACK, BG_HEAD);
    }
    plat_fill(0, 96, 63, 1, BLACK);                                /* below this: what it is building */
    if (st < NITEMS) {
        tools = cs_tools;
        blank(line, PANEL);
        p = put_str(line, 0, "Hammers ");
        p = put_num(line, p, get16(R_HAMMERS));
        line[p++] = '/';
        put_num(line, p, cs_hammers);
        show_on(0, 14, line, PANEL, BLACK, BG_HEAD);
        if (tools) {
            blank(line, PANEL);
            p = put_str(line, 0, "Tools   ");
            p = put_num(line, p, stock(G_TOOLS));
            line[p++] = '/';
            put_num(line, p, tools);
            show_on(0, 15, line, PANEL, stock(G_TOOLS) < tools ? RED : BLACK, BG_HEAD);
        }
    }

    plat_fill(0, 15, 0, 1, BLACK);
    draw_people(mine);
    if (mine)
        draw_port();
    plat_fill(0, STORE_TOP, 0, 1, BLACK);

    /* the warehouse: the 16 goods in a row, an icon, how much it grows or shrinks by, and how much there is */
    for (i = 0; i < 16; i++) {
        tx = i * 16;
        art(tx + 2, STORE_TOP + 1, ART_GOODS + i);
        n = stock(i);
        net = cs_net[i];
        blank(line, 4);
        if (net) {                                                  /* what it grows by in a turn */
            line[0] = net < 0 ? '-' : '+';
            put_num(line, 1, net < 0 ? -net : net);
        }
        show_on(i * 4, 22, line, 4, net < 0 ? RED : WHITE, BG_HEAD);
        blank(line, 4);
        put_num(line, n > 99 ? 0 : 1, n);
        show_on(i * 4, 23, line, 4, BLACK, mine && i == cur_good && (cur_ship != 255 || has_building(B_CUSTOM_HOUSE)) ? GOLD : BG_HEAD);
        if (mine && has_building(B_CUSTOM_HOUSE) && (get16(R_CUSTOM) >> i & 1))
            plat_fill(tx, STORE_TOP + 2, 3, 3, GOLD);               /* the custom house sells it */
    }
}

/* MANUAL: gold completes what is being built, at the end of the turn.  PORT, as no file gives the price: 10 gold and 2 more a level of difficulty for a hammer that is missing, twice that when there is
   none yet, and for a ton of tools that is missing its price in Europe */
uint8_t buy_item(uint8_t pay) __banked
{
    static uint16_t n;

    if (rec[R_ITEM] >= NITEMS || (rec[R_ITEM] < UNIT_ITEM && has_building(rec[R_ITEM])))
        return 0;
    n = get16(R_HAMMERS);
    buy_cost = n < cs_hammers ? (cs_hammers - n) * (10 + 2 * DIFFICULTY) : 0;
    if (!n)
        buy_cost *= 2;
    if (stock(G_TOOLS) < cs_tools)
        buy_cost += (cs_tools - stock(G_TOOLS)) * price[G_TOOLS];
    if (!buy_cost)
        return 0;
    if (pay) {
        if (gold < buy_cost)
            return 0;
        gold -= buy_cost;
        if (n < cs_hammers)
            put16(R_HAMMERS, cs_hammers);
        if (stock(G_TOOLS) < cs_tools)
            put16(R_GOODS + 2 * G_TOOLS, cs_tools);
        save_colony();
    }
    return 1;
}
