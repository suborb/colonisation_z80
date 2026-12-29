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

/* a line of the left panel: a label at the left and a number (signed if `sign`) ending at the right edge of its eight columns */
static void stat(uint8_t row, const char *label, int16_t n, uint8_t sign)
{
    char line[8], digits[8];
    uint8_t p, k, m = 0;

    blank(line, 8);
    put_str(line, 0, label);
    if (sign)
        digits[m++] = n < 0 ? '-' : '+';
    m = put_num(digits, m, n < 0 ? -n : n);
    for (k = 0; k < m; k++)
        line[8 - m + k] = digits[k];
    show_on(0, row, line, 8, BLACK, BG_HEAD);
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
    plat_fill(0, 15, 0, 1, BLACK);                                  /* the rules: under the header, round the field, over the warehouse */
    plat_fill(63, 16, 1, 128, BLACK);
    plat_fill(0, 143, 0, 1, BLACK);

    /* the header: the colony, and the selected colonist, his job and what he makes */
    blank(line, 32);
    put_colony_name(line, 1, k);
    p = put_str(line, 26, "pop ");
    put_num(line, p, rec[R_POP]);
    show_on(0, 0, line, 32, BLACK, BG_HEAD);
    blank(line, 32);
    if (mine) {
        p = put_num(line, 1, csel + 1);
        job = rec[R_FOLK + 2 * csel];
        p = put_str(line, p + 1, job_name[job < JOB_IDLE ? job : JOB_IDLE]);
        i = cs_yield[csel];
        st = cs_good[csel];
        if (sure) {
            blank(line, 32);
            put_str(line, 1, sure == 2 ? "O: abandon this colony?" : "P: he forgets his trade?");
        } else if (job == 18) {
            p = put_str(line, p, ": ");
            p = put_num(line, p, i);
            put_str(line, p, " turns to go");
        } else if (job < JOB_IDLE) {
            p = put_str(line, p, ": ");
            hy = cs_short;
            if (hy != 255) {                                        /* (a workshop with too little raw material) */
                p = put_str(line, p, "short of ");
                put_str(line, p, good_name[hy]);
            } else {
                p = put_num(line, p, i);
                put_str(line, p + 1, good_name[st]);
            }
        }
    } else
    {
        p = put_str(line, 1, nation_name[cnation[k]]);
        st = pact_of(PLAYER, cnation[k]);
        p = put_str(line, p, st == WAR ? " (war) " : st == PEACE ? " (peace) " : " ");
        if (cnation[k] < 4) {
            p = put_num(line, p, purse[cnation[k]]);
            put_str(line, p, " gold");
        }
    }
    show_on(0, 1, line, 32, BLACK, BG_HEAD);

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
        show_on(tx * 2 + 2 - p, ty * 2 + 1, line, p, WHITE, BLACK);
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
    blank(line, 8);
    if (net > 0) {
        n = stock(G_FOOD);
        p = put_str(line, 0, "Grow ");
        p = put_num(line, p, n >= GROWTH_FOOD ? 1 : (GROWTH_FOOD - n + net - 1) / net);
        put_str(line, p, "t");
    } else
        put_str(line, 0, net < 0 ? "Hungry" : "No grow");
    show_on(0, 9, line, 8, BLACK, BG_HEAD);
    stat(10, "Hamrs", cs_net[G_HAMMERS], 1);
    stat(11, "Bells", cs_net[G_BELLS], 1);
    stat(12, "Rebel%", cs_sons, 0);

    show_on(0, 13, "Making: ", 8, BLACK, BG_HEAD);
    st = rec[R_ITEM];
    nm = item_name(st);
    for (j = 0; nm[j]; j++)
        ;
    p = j > 8 ? 8 : j;                                              /* split a long name at its last space in the first nine letters, or with a hyphen */
    hy = 0;
    if (j > 8) {
        for (i = 8; i > 0 && nm[i] != ' '; i--)
            ;
        if (i)
            p = i;
        else {
            p = 7;
            hy = 1;
        }
    }
    blank(line, 8);
    for (i = 0; i < p; i++)
        line[i] = nm[i];
    if (hy)
        line[7] = '-';
    show_on(0, 14, line, 8, BLACK, BG_HEAD);
    blank(line, 8);
    if (nm[p] == ' ')
        p++;
    for (i = 0; i < 8 && nm[p + i]; i++)
        line[i] = nm[p + i];
    show_on(0, 15, line, 8, BLACK, BG_HEAD);
    blank(line, 32);
    if (st < NITEMS) {
        n = cs_hammers;
        tools = cs_tools;
        p = put_num(line, 0, get16(R_HAMMERS));
        line[p++] = '/';
        put_num(line, p, n);
        if (tools) {
            p = put_str(line, 8, "Tools");
            put_num(line, 16 - (tools > 99 ? 3 : 2), tools);
        }
    }
    show_on(0, 16, line, 8, BLACK, BG_HEAD);
    show_on(0, 17, line + 8, 8, stock(G_TOOLS) < tools ? RED : BLACK, BG_HEAD);

    /* the warehouse: the 16 goods, eight to a line, an icon over its amount (right-aligned in three columns; white when it is growing, red when it is shrinking) */
    for (i = 0; i < 16; i++) {
        tx = (i & 7) * 4;                                           /* its column, and the line of its icon */
        ty = 145 + (i >> 3) * 23;
        art(tx * 8 + 4, ty, ART_GOODS + i);
        n = stock(i);
        if (n > 999)
            n = 999;
        blank(line, 3);
        p = n > 99 ? 0 : n > 9 ? 1 : 2;
        put_num(line, p, n);
        net = cs_net[i];
        show_on(tx, 20 + (i >> 3) * 3, line, 3, net > 0 ? WHITE : net < 0 ? RED : BLACK, mine && i == cur_good && (cur_ship != 255 || has_building(B_CUSTOM_HOUSE)) ? GOLD : BG_HEAD);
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
