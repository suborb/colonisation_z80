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
     0, 3,   0,  72, 255,       /* Stockade, Fort, Fortress */
     3, 3,  78,  72,  15,       /* Armory, Magazine, Arsenal (Gunsmith) */
    15, 2, 128,  72, 255,       /* Warehouse, Expansion */
    12, 3,   0, 100,  18,       /* Schoolhouse, College, University (Teacher) */
    35, 2,  48, 100,  13,       /* Carpenter's Shop, Lumber Mill (Carpenter) */
    17, 1,  96, 100, 255,       /* Stable */
    19, 2, 144, 100, 255,       /* Printing Press, Newspaper */
    18, 1, 168, 100, 255,       /* Custom House */
    21, 3,   0, 127,  11,       /* Weaver's House, Shop, Textile Mill (Weaver) */
    24, 3,  24, 127,  10,       /* Tobacconist's House, Shop, Cigar Factory (Tobacconist) */
    27, 3,  48, 127,   9,       /* Rum Distiller's House, Distillery, Rum Factory (Distiller) */
    32, 3,  72, 127,  12,       /* Fur Trader's House, Trading Post, Fur Factory (Fur Trader) */
    39, 3,  96, 127,  14        /* Blacksmith's House, Shop, Iron Works (Blacksmith) */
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

/* the same places as draw_colony() draws at */
uint8_t town_spot(uint8_t i) __banked
{
    static uint8_t x, y, d, j, p, w, h, top, left, shop;
    static const uint8_t *c;

    x = px;
    y = py - BAR;
    if (y >= 145) {
        spot = (y >= 168 ? 8 : 0) + (x >> 5);
        return A_GOOD;
    }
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
        return y >= 104 ? THE_ITEM : NO_SPOT;
    if (x >= 200 && y >= 126)
        return THE_SHIP;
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

/* The screen is the Amiga's: a light blue frame (the header, the left panel, the warehouse along the bottom) round a green field with the buildings on it, thin black rules
   between them.  Header 0-15, left panel x 0-63, field x 64-255 y 16-143, warehouse y 144-191. */
void draw_colony(uint8_t k) __banked
{
    char line[32];
    uint8_t d, i, j, tx, ty, p, st, hy, w, h, spr, job, mine = cnation[k] == PLAYER;
    const uint8_t *c;
    const char *nm;
    int16_t net;
    uint16_t n, tools = 0;

    plat_fill(0, 0, 0, 192, BG_HEAD);
    plat_fill(64, 16, 192, 128, BG_FIELD);
    art(64, 16, ART_SKY);                                           /* the sky, hills and grass of the Amiga screen's land panels, ending in the field's green */
    plat_fill(63, 16, 1, 128, BLACK);                               /* the rules: round the field here, under the header and over the warehouse after the words that touch them */

    /* the header: the colony, and the selected colonist, his job and what he makes */
    para_width = 62;
    para(0);
    para_town(k);
    para_to(48);
    para_add("Population ");
    para_num(rec[R_POP]);
    para_end();
    para(1);
    if (sure)
        para_add(sure == 2 ? "Abandon this colony and all of our hard work?  Once more: yes" : "This colonist forgets the trade?  Once more: yes");
    else if (mine) {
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

    /* the land: the eight squares round the colony, on each one worked the colonist and what he makes there */
    draw_land(k);
    for (d = 0; d < 8; d++) {
        tx = 1 + DX[d];
        ty = 2 + DY[d];
        i = rec[R_FIELD + d];
        if (i == 255) {
            if (mine && claimed(cx[k] + DX[d], cy[k] + DY[d]))
                plat_fill(tx * 16 + 1, ty * 16 + 1, 4, 4, RED);         /* the natives' land */
            continue;
        }
        art(tx * 16 + 1, ty * 16, portrait(rec[R_FOLK + 1 + 2 * i]));
        p = put_num(line, 0, cs_yield[i]);
        show_on(tx * 4 + 4 - p, ty * 2 + 1, line, p, WHITE, BLACK);
        plat_cursor(tx, ty, mine && i == csel ? GOLD : WHITE);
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
                art(tx, ty + h - 16, portrait(rec[R_FOLK + 1 + 2 * j]));
                if (mine && j == csel)
                    plat_fill(tx, ty + h - 1, 10, 2, GOLD);         /* the selected one stands on a gold line */
                p++;
            }
    }

    /* what the colony makes and what it is building */
    net = cs_net[G_FOOD];
    stat(8, "Food", net, 1);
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
    stat(12, "Rebels, %", cs_sons, 0);

    show_on(0, 13, "Making:", 7, BLACK, BG_HEAD);
    st = rec[R_ITEM];
    nm = item_name(st);
    for (p = 0; nm[p]; p++)
        ;
    if (p > PANEL)                                                  /* split a long name at the last space that will do */
        for (p = PANEL; nm[p] != ' '; p--)
            ;
    show_on(0, 14, nm, p, BLACK, BG_HEAD);
    if (nm[p]) {
        nm += p + 1;
        for (p = 0; nm[p]; p++)
            ;
        show_on(0, 15, nm, p, BLACK, BG_HEAD);
    }
    if (st < NITEMS) {
        tools = cs_tools;
        blank(line, PANEL);
        p = put_str(line, 0, "Hammers ");
        p = put_num(line, p, get16(R_HAMMERS));
        line[p++] = '/';
        put_num(line, p, cs_hammers);
        show_on(0, 16, line, PANEL, BLACK, BG_HEAD);
        if (tools) {
            blank(line, PANEL);
            p = put_str(line, 0, "Tools   ");
            p = put_num(line, p, stock(G_TOOLS));
            line[p++] = '/';
            put_num(line, p, tools);
            show_on(0, 17, line, PANEL, stock(G_TOOLS) < tools ? RED : BLACK, BG_HEAD);
        }
    }

    plat_fill(0, 15, 0, 1, BLACK);
    plat_fill(0, 143, 0, 1, BLACK);

    /* the warehouse: the 16 goods, eight to a line, an icon over its amount (under it; white when it is growing, red when it is shrinking) */
    for (i = 0; i < 16; i++) {
        tx = (i & 7) * 4;                                           /* its column, and the line of its icon */
        ty = 145 + (i >> 3) * 23;
        art(tx * 8 + 4, ty, ART_GOODS + i);
        n = stock(i);
        blank(line, 6);
        put_num(line, n > 99 ? 1 : 2, n);
        net = cs_net[i];
        show_on(tx * 2, 20 + (i >> 3) * 3, line, 6, net > 0 ? WHITE : net < 0 ? RED : BLACK, mine && i == cur_good && (cur_ship != 255 || has_building(B_CUSTOM_HOUSE)) ? GOLD : BG_HEAD);
        if (mine && has_building(B_CUSTOM_HOUSE) && (get16(R_CUSTOM) >> i & 1))
            plat_fill(tx * 8 + 25, ty + 2, 5, 5, GOLD);             /* the custom house sells it */
    }
    if (mine)
        draw_ship(cur_ship, 200, 126, 6);                       /* the chosen ship in port and what is in its holds */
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
