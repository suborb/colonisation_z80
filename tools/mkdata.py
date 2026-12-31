#!/usr/bin/env python3
"""Export the data the Next prototype embeds: usage mkdata.py SAVE OUTDIR
  atlas_0.bin, atlas_1.bin, atlas_2.bin   the picture atlas, 160 pictures of 16x16 8bpp (256 bytes) and a page of smaller pieces, in three 16 KB banks: the 12 base terrain tiles, the
               mountain, hill, forest and river pictures, the colony, village and unit pictures, the resource pictures (tools/terrain.py)
  resource_map.bin   2088 bytes, a nibble a square (low nibble the even square): the prime resource there, terrain.RES_* or 0
  atlas.h     the picture numbers
  terrain.bin  the save's terrain layer, 58x72 raw bytes (low 5 bits = terrain, high bits = flags)
  sprites.bin  16x16 8bpp sprites, 256 bytes each, transparent = 0xE3: 0 colony, 1 native village, 2 + type the units
  scenario.bin the game's starting state: colonies, villages and units from the save (see make_scenario); the runtime builds its lists from it
  ocean.bin    522 bytes: a bit a square, set where a ship may sail (the water connected to the sea lane; tools/movement.py)
  road.bin     522 bytes: a bit a square, set where the save has a road (the mask layer's 0x08 bit); plow.bin the same for plowed land (0x40)
  names.bin    the towns' names, one after the other, the scenario's first (tools/start.py)
  art_N.bin, art.h, art.inc   the colony screen's art in 16 KB banks from ART_BANK0: the building sprites, the goods icons and the colonists' portraits (Amiga Building.ss and Icons.ss),
               each inside one 8 KB page, then the colonies' detail records; art.h has the sprite descriptors (page, offset, w, h) for the C code (see make_art)
  econ.h       the colony economy's tables, from tools/economy.py
  colonies.bin the colonies' starting records (tools/economy.py), the same bytes that are in the last art page
  rules.h      the rule tables the C game uses, generated from build/rules.json (unit moves, terrain move costs)
  names.h      the names of terrains, units, buildings, jobs and goods (src/names.c)
  europe.h, holds.h   the tables of src/europe.c, and Europe's starting state, from tools/europe.py
  overlay.bin  58x72 bytes (what the scenario looks like drawn: the checker's expectation): 0 = nothing, else (sprite + 1) | flag << 5, flag 0 = none or 1 + nation (a flag in that power's colour)
  palette.pal  the Layer 2 palette (256 x 2 bytes, Next format)
Reads build/next (tools/mknext.py's output)."""
import cities, sight
import revolution
import texts
import music
import sounds
import portraits
import letters
import pedia
import woodcuts
import screens
import score
import json, struct, sys, zlib
from pathlib import Path
import sav, mknext, terrain, pattern, movement, economy, europe, congress, natives, combat, pioneers, rivals, start, newland

NEXT = Path(__file__).resolve().parent.parent / 'build/next'


# Icons.ss picture for each unit type: the unit table of the game itself (NamesENG @UNIT) gives each type's picture number, which is the Icons.ss index plus one
# (checked on the ships: caravel 6, merchantman 7, galleon 8 ... are Icons.ss 5, 6, 7 ...).
ICON_COLONY = 0
# A native village's picture is by its tribe's level (sav.TRIBE_LEVEL): Icons.ss 10 small tents (semi-nomadic camp), 11 big huts (agrarian village),
# 12 a stepped pyramid (advanced city, Aztec), 13 blue-white terraces (civilized city, Inca).  Icon 3, the tents with a red flag, is probably the capital's;
# which village is the capital is not known (the record's capital byte is not found), so it is unused.  Tribes of one level are told apart by a flag.
ICON_VILLAGE_LEVEL = [10, 11, 12, 13]
ICON_FOR_TYPE = [u['picture'] - 1 for u in json.loads((Path(__file__).resolve().parent.parent / 'build/rules.json').read_text())['UNIT']]
SPRITE_COLONY, SPRITE_VILLAGE, SPRITE_UNIT = 0, 1, 5      # the village pictures are 1-4 by level, the units 5 + type


def icon16(n):
    """Icons.ss picture n on a 16x16 canvas: centred across (a wider one is cropped to its middle 16), at the bottom."""
    idx = (NEXT / 'Icons.idx').read_bytes()
    o = 2 + n * 10
    off = idx[o] | idx[o + 1] << 8 | idx[o + 2] << 16
    w, h = idx[o + 3], idx[o + 4]
    assert h <= 16, f'icon {n} is {w}x{h}'
    px = (NEXT / 'Icons.bin').read_bytes()
    canvas = [[mknext.TRANSPARENT] * 16 for _ in range(16)]
    for y in range(h):
        for x in range(w):
            cx = x + (16 - w) // 2 if w <= 16 else x - (w - 16) // 2
            if 0 <= cx < 16:
                canvas[16 - h + y][cx] = px[off + y * w + x]
    return b''.join(bytes(r) for r in canvas)


def make_overlay(d, info):
    """58x72 bytes: 0 nothing, else (sprite + 1) | flag << 5 with flag 0 none or 1 + the nation (a flag colour for the four powers).
    When several things share a square the highest priority is drawn: colony, ship, village, any other unit."""
    best = {}

    def put(x, y, pri, sprite, flag):
        if (x, y) not in best or best[(x, y)][0] < pri:
            best[(x, y)] = (pri, (sprite + 1) | flag << 5)

    for i, col in enumerate(sav.colonies(d, info['colonies'])):
        put(col['x'], col['y'], 4, SPRITE_COLONY, d[sav.HDR_COLONY0 + i * sav.COLONY_SIZE + 26] + 1)
    for v in sav.villages(d, info):
        level = sav.TRIBE_LEVEL[v['tribe']]
        mates = [t for t in range(8) if sav.TRIBE_LEVEL[t] == level]       # a lone tribe of its level needs no flag
        put(v['x'], v['y'], 2, SPRITE_VILLAGE + level, 5 + mates.index(v['tribe']) if len(mates) > 1 else 0)
    for u in sav.units(d, info):
        if u['on_map']:
            put(u['x'], u['y'], 3 if u['type'] in sav.SHIPS else 1, SPRITE_UNIT + u['type'], u['nation'] + 1 if u['nation'] < 4 else 0)
    ov = bytearray(sav.LAYER)
    for (x, y), (_, v) in best.items():
        ov[y * sav.W + x] = v
    return bytes(ov)


def sheet_picture(sheet, n):
    """picture n of a build/next sheet: (w, h, x hint, y hint, pixels)"""
    idx = (NEXT / f'{sheet}.idx').read_bytes()
    o = 2 + n * 10
    off = idx[o] | idx[o + 1] << 8 | idx[o + 2] << 16
    w, h = idx[o + 3], idx[o + 4]
    x, y = idx[o + 6] | idx[o + 7] << 8, idx[o + 8] | idx[o + 9] << 8
    return w, h, x, y, (NEXT / f'{sheet}.bin').read_bytes()[off:off + w * h]


def placed16(sheet, n):
    """a Phys0/Terrain picture on a 16x16 canvas at the position the sheet gives it"""
    w, h, ex, ey, px = sheet_picture(sheet, n)
    canvas = [[mknext.TRANSPARENT] * 16 for _ in range(16)]
    for y in range(h):
        for x in range(w):
            canvas[ey + y][ex + x] = px[y * w + x]
    return b''.join(bytes(r) for r in canvas)


LETTERS = '......###......', '####..##.#..#..', '####..###..####', '####..#.##.####', '####.#####..#..', '##.#.###.#.##.#'         # - F S G P R, 3 x 5: src/view.c orders_of()


def make_pieces():
    """the atlas's last page: for each piece 6 bytes (its place in the square: across, down; its width, its height; where its pixels are, from $C000), then the pixels"""
    pieces = [sheet_picture('Terrain', 12 + 8 * n + d) for n in range(12) for d in range(4)]
    for n in range(32):                                     # (each quarter always at its own place)
        w, h, x, y, px = sheet_picture('Phys0', 108 + n)
        pieces.append((w, h, x + (8 if n & 3 in (1, 2) else 0), y + (8 if n & 3 > 1 else 0), px))
    pieces += [sheet_picture('Phys0', n) for n in list(range(140, 148)) + list(range(80, 89)) + [terrain.PHYS0_FOR_RESOURCE[r] for r in range(1, 14)]]
    pieces += [(3, 5, 2, 1, bytes(ink if c == '#' else mknext.TRANSPARENT for c in letter)) for ink in (2, 1) for letter in LETTERS]
    assert len(pieces) == terrain.NPIECES
    table, pixels = b'', b''
    for w, h, x, y, px in pieces:
        assert x + w <= 16 and y + h <= 16
        at = pixels.find(px)
        if at < 0: at, pixels = len(pixels), pixels + px
        table += bytes((x, y, w, h)) + (0xC000 + 6 * len(pieces) + at).to_bytes(2, 'little')
    page = table + pixels
    assert len(page) <= 8192, f'the pieces have {len(page)} bytes'
    return page.ljust(8192, b'\0')


EDGE = 1                                                # black


def edged(px):
    """a unit's picture with a dark line round it, or he is lost on the forests and the mountains (PORT: the Amiga's have none)"""
    none = mknext.TRANSPARENT
    def filled(x, y): return 0 <= x < 16 and 0 <= y < 16 and px[16 * y + x] != none
    return bytes(EDGE if v == none and (filled(i % 16 - 1, i // 16) or filled(i % 16 + 1, i // 16) or filled(i % 16, i // 16 - 1) or filled(i % 16, i // 16 + 1)) else v for i, v in enumerate(px))


def make_atlas(out):
    pics = [bytes([mknext.TRANSPARENT]) * 256] * terrain.NPICS
    for n in range(12):                                     # the base tiles are opaque 16x16 pictures at 0,0
        w, h, ex, ey, px = sheet_picture('Terrain', n)
        assert (w, h, ex, ey) == (16, 16, 0, 0), f'terrain tile {n}'
        pics[n] = bytes(px)
    for first, phys, count in terrain.ATLAS_FROM_PHYS0:
        for i in range(count):
            pics[first + i] = placed16('Phys0', phys + i)
    icons = [ICON_COLONY] + ICON_VILLAGE_LEVEL + ICON_FOR_TYPE
    assert terrain.PIC_UNITS + len(icons) <= terrain.PIC_LOST_CITY
    for i, icon in enumerate(icons):
        pics[terrain.PIC_UNITS + i] = icon16(icon) if i < SPRITE_UNIT else edged(icon16(icon))
    for n in range(28): pics[terrain.PIC_TRADE + n] = edged(icon16(PERSON[n]))
    for i, icon in enumerate((74, 73, 77, 76, 75)): pics[terrain.PIC_ORDINARY + i] = edged(icon16(icon))
    pics[terrain.PIC_HURT] = edged(icon16(65))
    atlas = b''.join(pics) + make_pieces()
    for bank in range(3):
        (out / f'atlas_{bank}.bin').write_bytes(atlas[bank * 16384:(bank + 1) * 16384])
    (out / 'atlas.h').write_text(
        '/* made by tools/mkdata.py: picture numbers in the atlas (tools/terrain.py), and where it is */\n'
        + f'#define ATLAS_PAGE 40                    /* its first 8 KB page */\n#define SCRATCH_PAGE {portraits.SCRATCH}                  /* for unpacking */\n'
        + ''.join(f'#define {k} {getattr(terrain, k)}\n' for k in ('PIC_MOUNTAIN', 'PIC_HILLS', 'PIC_FOREST', 'PIC_RIVER_MAJOR', 'PIC_RIVER_MINOR', 'PIC_UNEXPLORED', 'PIC_PLOWED', 'PIC_UNITS', 'PIC_LOST_CITY', 'PIC_BAY', 'PIC_TRADE', 'PIC_ORDINARY', 'PIC_HURT', 'PIECE_FRINGE', 'PIECE_COAST', 'PIECE_MOUTH', 'PIECE_ROAD', 'PIECE_RESOURCE', 'PIECE_LETTER'))
        + f'#define PIC_COLONY (PIC_UNITS + {SPRITE_COLONY})\n#define PIC_VILLAGE(level) (PIC_UNITS + {SPRITE_VILLAGE} + (level))\n'
        + f'#define PIC_UNIT(type) (PIC_UNITS + {SPRITE_UNIT} + (type))\n')
    return len(icons)


def make_scenario(d, info):
    """The starting state the game plays from.  Layout (all bytes): nc, nv, nu, then nc colonies (x, y, nation, population), nv villages (x, y, sprite, flag) and
    nu units (x, y, type, nation + 8 * what he was trained as: 0-3 a power, 4 for the natives).  Units off the map (in Europe, aboard a ship) are not included.  Colonies and units keep
    the order of the save; villages likewise, with the picture and flag they are drawn with (tribe level, tribe flag)."""
    cols = sav.colonies(d, info['colonies'])
    colonies = [(c['x'], c['y'], d[sav.HDR_COLONY0 + i * sav.COLONY_SIZE + 26], d[sav.HDR_COLONY0 + i * sav.COLONY_SIZE + 31]) for i, c in enumerate(cols)]
    villages = []
    for v in sav.villages(d, info):
        level = sav.TRIBE_LEVEL[v['tribe']]
        mates = [t for t in range(8) if sav.TRIBE_LEVEL[t] == level]
        villages.append((v['x'], v['y'], SPRITE_VILLAGE + level, 5 + mates.index(v['tribe']) if len(mates) > 1 else 0))
    units = [(u['x'], u['y'], u['type'], u['nation'] | spec << 3 if u['nation'] < 4 else 4 | 28 << 3)
             for i, u in enumerate(sav.units(d, info)) for spec in [min(28, d[sav.HDR_COLONY0 + info['colonies'] * sav.COLONY_SIZE + i * sav.UNIT_SIZE + 23])] if u['on_map']]
    out = bytes([len(colonies), len(villages), len(units)])
    for rec in colonies + villages + units:
        out += bytes(rec)
    return out


def make_rules_h(out):
    """rules.h: the numbers of the game's rules as C arrays, from the game's own tables (tools/rules.py -> build/rules.json) through tools/movement.py"""
    moves = movement.UNIT_MOVES
    open_cost = [movement._COST[('UNFORESTED', n)] for n in movement.BASE]
    forest_cost = [movement._COST[('FORESTED', n)] for n in movement.FOREST]
    other = {n: movement._COST[('OTHER', n)] for n in ('Arctic', 'Ocean', 'Sea Lane', 'Mountains', 'Hills')}
    (out / 'rules.h').write_text(
        '/* made by tools/mkdata.py from the game\'s tables (build/rules.json): do not edit */\n'
        f'#define NUNIT_TYPES {len(moves)}\n'
        'static const uint8_t unit_moves[NUNIT_TYPES] = {' + ', '.join(map(str, moves)) + '};      /* movement points a turn */\n'
        'static const uint8_t open_cost[8] = {' + ', '.join(map(str, open_cost)) + '};      /* terrain move cost: tundra .. swamp */\n'
        'static const uint8_t forest_cost[8] = {' + ', '.join(map(str, forest_cost)) + '};    /* boreal .. rain forest */\n'
        f'#define COST_ARCTIC {other["Arctic"]}\n#define COST_HILLS {other["Hills"]}\n#define COST_MOUNTAINS {other["Mountains"]}\n'
        )
    rules = json.loads((Path(__file__).resolve().parent.parent / 'build/rules.json').read_text())
    names = lambda array, n, items: f'const char *const {array}[{n}] = {{' + ', '.join('"%s"' % i for i in items) + '};\n'
    (out / 'names.h').write_text(
        '/* made by tools/mkdata.py: the names both code banks use (src/names.c) */\n'
        + names('open_name', 8, movement.BASE)
        + names('forest_name', 8, movement.FOREST)
        + names('other_name', 5, ('Arctic', 'Ocean', 'Sea Lane', 'Mountains', 'Hills'))
        + names('unit_name', len(moves), [u['name'] for u in rules['UNIT']])
        + '/* the 42 buildings (NamesENG @BUILDING) */\n' + names('build_name', 42, [b['name'] for b in rules['BUILDING']])
        + '/* jobs, and what people are trained as; 19 is a colonist without work */\n' + names('job_name', 29, ['Idle' if i == 19 else j['name'] for i, j in enumerate(rules['JOB'][:29])])
        + names('good_name', 19, [c['name'] for c in rules['CARGO']][:18] + ['Bells']))


def make_europe_h(out, d, info):
    """europe.h: the tables of src/europe.c and what Europe starts from, from tools/europe.py"""
    row = lambda v: ', '.join(map(str, v))
    s = europe.start_state(d, info)
    (out / 'europe.h').write_text(
        '/* made by tools/mkdata.py from tools/europe.py: do not edit */\n'
        + ''.join(f'static const uint8_t {n}[16] = {{{row(v)}}};\n' for n, v in (('price_min', europe.PRICE_MIN), ('price_max', europe.PRICE_MAX), ('spread', europe.SPREAD),
                  ('up', europe.UP), ('down', europe.DOWN), ('price0', s['price'])))
        + f'static const int8_t drift_turn[16] = {{{row(europe.DRIFT)}}};\nstatic const int16_t drift0[16] = {{{row(s["drift"])}}};\nstatic const int16_t base0[16] = {{{row(s["base"])}}};\n'
        + f'static const int16_t sold0[16] = {{{row(s["sold"])}}};\nstatic const int32_t income0[16] = {{{row(s["income"])}}};\nstatic const uint8_t recruit0[3] = {{{row(s["recruit"])}}};\n'
        + ''.join(f'#define {n.upper()}0 {s[n]}\n' for n in ('gold', 'tax', 'recruits', 'artillery', 'crosses', 'need', 'unrest', 'boycott')) + f'#define PORT_X0 {s["port"][0]}\n#define PORT_Y0 {s["port"][1]}\n'
        + f'#define NBUY {len(europe.PURCHASE)}\n#define NTRAIN {len(europe.TRAIN)}\n'
        + f'static const uint8_t buy_type[NBUY] = {{{row(t for t, _ in europe.PURCHASE)}}};\nstatic const uint16_t buy_price[NBUY] = {{{row(p for _, p in europe.PURCHASE)}}};\n'
        + f'static const uint8_t train_job[NTRAIN] = {{{row(t for t, _ in europe.TRAIN)}}};\nstatic const uint16_t train_price[NTRAIN] = {{{row(p for _, p in europe.TRAIN)}}};\n'
        + f'static const uint8_t remap[25] = {{{row(europe.REMAP.get(i, i) for i in range(25))}}};      /* who emigrates in whose place */\n'
        )
    (out / 'holds.h').write_text(f'/* made by tools/mkdata.py: holds, by unit type */\nstatic const uint8_t unit_holds[{len(europe.HOLDS)}] = {{{row(europe.HOLDS)}}};\nstatic const uint8_t sale_shift[16] = {{{row(europe.SHIFT)}}};\n')
    words = lambda v: ', '.join(f'"{n}"' for n in v)
    assert max(map(len, congress.EFFECT)) <= 32 and max(map(len, congress.NAMES)) <= 21
    (out / 'congress.h').write_text(
        '/* made by tools/mkdata.py from tools/congress.py: do not edit */\n'
        f'#define NFATHERS 25\n#define NCAT {congress.NCAT}\n#define LIBERTY0 {s["liberty"]}\n#define NEXT_FATHER0 {s["next_father"]}\n'
        f'static const uint8_t fathers0[4] = {{{row(s["fathers"].to_bytes(4, "little"))}}};\n'
        f'static const uint8_t father_cat[25] = {{{row(congress.CATEGORY)}}};\n'
        f'static const uint8_t father_weight[75] = {{{row(w for f in congress.WEIGHT for w in f)}}};      /* before 1600, before 1700, after */\n'
        f'static const char *const father_name[25] = {{{words(congress.NAMES)}}};\nstatic const char *const father_effect[25] = {{{words(congress.EFFECT)}}};\n'
        f'static const char *const cat_name[NCAT] = {{{words(congress.CATEGORIES)}}};\n')



def make_natives_h(out, d, info):
    """natives.h: the tables of src/natives.c and how the villages start, from tools/natives.py"""
    s = natives.read_natives(d, info)
    row = lambda v: ', '.join(map(str, v))
    words = lambda v: ', '.join(f'"{n}"' for n in v)
    vil, tribe, r = s['village'], s['tribe'], s['region']
    assert [v['tribe'] for v in vil] == sorted(v['tribe'] for v in vil)
    assert all(v[k] == 255 for v in vil for k in ('mission', 'refused', 'sold', 'bought')) and not any(t[k] for t in tribe for k in ('muskets', 'herds', 'horses', 'calm')) and not any(any(t['drift']) for t in tribe)
    assert max(map(len, natives.SAY + natives.MOOD + natives.ACT)) <= 31
    # what an open square (tundra ... swamp) adds to: sugar, tobacco, cotton, ore, food, cold, warm (tools/natives.py supply)
    (out / 'natives0.h').write_text('/* made by tools/mkdata.py: how America\'s villages begin */\n'
        + ''.join(f'static const uint8_t v_{k}0[] = {{{row(v[k] for v in vil)}}};\n' for k in ('flags', 'size', 'growth', 'anger'))
        + f'static const uint8_t brave_home[] = {{{row(s["home"])}}};\n'
        + ''.join(f'static const uint8_t t_{k}0[8] = {{{row(t[k] for t in tribe)}}};\n' for k in ('anger', 'met')))
    (out / 'natives.h').write_text(
        '/* made by tools/mkdata.py from tools/natives.py: do not edit */\n'
        + f'static const int16_t t_silver[8] = {{{row(t["silver"] for t in tribe)}}};\n'
        + f'static const uint8_t tribe_level[8] = {{{row(natives.LEVEL)}}};\nstatic const uint8_t open_land[56] = {{{row(n for r in natives.OPEN_LAND for n in r)}}};\n'
        + f'static const uint8_t attack_of[23] = {{{row(natives.ATTACK.get(t, 0) for t in range(23))}}};\n'
        + f'#define REGION_PAGE 64\n')
    (out / 'anger_tab.h').write_text(
        '/* made by tools/mkdata.py from tools/natives.py: do not edit */\n'
        + f'static const uint8_t tribe_level[8] = {{{row(natives.LEVEL)}}};\n'
        + f'static const uint8_t attack_of[23] = {{{row(natives.ATTACK.get(t, 0) for t in range(23))}}};\n#define REGION_PAGE 64\n')
    (out / 'visit_text.h').write_text(
        '/* made by tools/mkdata.py from tools/natives.py: do not edit */\n'
        + ''.join(f'static const char *const {n}[] = {{{words(v)}}};\n' for n, v in (('tribe_name', sav.TRIBES), ('place_word', [natives.PLACE[n] for n in natives.LEVEL]), ('what_word', natives.ACT))))


def make_tribe_text(out):
    (out / 'tribe_text.h').write_text('/* made by tools/mkdata.py: do not edit */\n#define TRIBE_WORDS ' + ', '.join(f'"{t}"' for t in sav.TRIBES) + '\n#define TRIBE_PLACES ' + ', '.join(f'"{natives.PLACE[n]}"' for n in natives.LEVEL) + '\n')


def make_combat_h(out, d, info):
    """combat_tab.h: the tables of src/combat.c, from tools/combat.py"""
    vil = natives.read_natives(d, info)['village']
    row = lambda v: ', '.join(map(str, v))
    tab = lambda n, v: f'static const uint8_t {n}[{len(v)}] = {{{row(v)}}};\n'
    cover = [combat.TERRAIN[economy.terrain_row(v)] for v in range(24)]
    (out / 'combat_tab.h').write_text(
        '/* made by tools/mkdata.py from tools/combat.py: do not edit */\n'
        f'#define COVER_MOUNTAINS {combat.TERRAIN[economy.MOUNTAINS]}\n#define COVER_HILLS {combat.TERRAIN[economy.HILLS]}\n'
        + tab('tribe_level', natives.LEVEL) + tab('cover_tab', cover)
        + tab('attack_of', combat.ATT) + tab('defence_of', combat.DEF) + tab('guns_of', combat.GUNS) + tab('hull_of', combat.HULL) + tab('hold_count', europe.HOLDS))
    (out / 'raid_tab.h').write_text('/* made by tools/mkdata.py from tools/combat.py */\n'
        + tab('building_base', combat.BASE) + tab('raiders_burn', [int(b not in combat.SAFE and combat.BASE[b] != 9) for b in range(42)]))


def make_pioneer_h(out, d, info):
    """pioneer_tab.h: the tables of src/pioneer.c, from tools/pioneers.py"""
    tab = lambda n, v: f'static const uint8_t {n}[{len(v)}] = {{{", ".join(map(str, v))}}};\n'
    (out / 'pioneer_tab.h').write_text(
        '/* made by tools/mkdata.py from tools/pioneers.py: do not edit */\n'
        f'/* this page: a byte a square, its continent or ocean; then a nibble a square, its prime resource once it is cleared; then a bit, bought from the natives */\n'
        f'#define REGION_PAGE 64\n#define CLEARED_AT {sav.LAYER}\n#define BOUGHT_AT {sav.LAYER * 3 // 2}\n'
        + tab('work_turns', pioneers.WORK) + tab('wood', [20 * (r[5] + 1) for r in economy.YIELD[8:16]])
        + tab('reach_of', pioneers.REACH) + tab('tribe_rank', natives.LEVEL)
        + '#define TRIBE_WORDS ' + ', '.join(f'"{t}"' for t in sav.TRIBES) + '\n')


def make_econ_h(out, page):
    (out / 'saves.h').write_text((out / 'saves.h').read_text() + f'#define REC_PAGE {page}\n')
    """econ.h: the tables of src/economy.c, from tools/economy.py.  `page` is the 8 KB page of the colonies' records"""
    costs = [economy.item_cost(i) for i in range(economy.NITEMS)]
    row = lambda v: ', '.join(map(str, v))
    start = economy.new_record(False)
    (out / 'econ.h').write_text(
        '/* made by tools/mkdata.py from tools/economy.py: do not edit */\n'
        f'#define REC_PAGE {page}\n#define MAX_IN_BUILDING {economy.MAX_IN_BUILDING}\n'
        f'#define CUSTOM_GOODS {economy.CUSTOM_GOODS}\n'
        f'/* the rivals\' towns: tools/rivals.py */\n#define TOWN_LIMIT {rivals.LIMIT}\n#define SPARE_FOOD {rivals.SPARE}\n#define LOW_LUMBER {rivals.LOW_LUMBER}\n#define RAW_ENOUGH {rivals.RAW}\n'
        f'#define UNITS_LEFT {rivals.UNITS_LEFT}\n#define BELL_VALUE {rivals.BELL_VALUE}\n#define NBUILD {len(rivals.BUILD)}\n'
        f'static const uint8_t build_order[NBUILD] = {{{row(rivals.BUILD)}}};\nstatic const uint8_t ton_value[16] = {{{row(rivals.VALUE)}}};\n'
        f'#define RES_OASIS {terrain.RES_OASIS}\n#define RES_WHEAT {terrain.RES_WHEAT}\n#define RES_GAME {terrain.RES_GAME}\n#define RES_MINERALS {terrain.RES_MINERALS}\n#define RES_SILVER {terrain.RES_SILVER}\n#define RES_ORE {terrain.RES_ORE}\n#define RES_DEPLETED {terrain.RES_DEPLETED}\n'
        '/* by terrain row (8 open, 8 forested, arctic, ocean, sea lane, mountains, hills), then field job */\n'
        'static const uint8_t yield_tab[21 * 9] = {\n' + ''.join(f'    {row(r)},\n' for r in economy.YIELD) + '};\n'
        '/* by prime resource, then field job: what it adds, -1 = doubles */\n'
        'static const int8_t res_bonus[15 * 9] = {\n' + ''.join(f'    {row(r)},\n' for r in economy.BONUS) + '};\n'
        f'static const uint16_t item_hammers[{economy.NITEMS}] = {{{row(c[0] for c in costs)}}};\n'
        f'static const uint8_t item_tools[{economy.NITEMS}] = {{{row(c[1] // 10 for c in costs)}}};      /* tens */\n'
        f'static const uint8_t build_pop[42] = {{{row(economy.MIN_POP)}}};      /* colonists needed, 255 = cannot be built */\n'
        f'static const uint8_t build_prev[42] = {{{row(economy.PREV)}}};      /* the building it replaces, 255 none */\n'
        f'#define NJOIN {len(economy.KIT)}\nstatic const uint8_t kit[NJOIN * 3] = {{{row(n for k in economy.KIT for n in k)}}};      /* muskets, horses, tools handed in by unit types 0-5 */\n'
        f'static const uint8_t teach_level[29] = {{{row(economy.TEACH_LEVEL)}}};      /* the school each trade needs, 4 none */\n'
        f'static const uint8_t start_bld[6] = {{{row(start[:6])}}};\n')


def make_ocean(d, info, layers):
    cols = sav.colonies(d, info['colonies'])
    world = movement.World(layers[0], layers[1], cols)
    bits = bytearray((sav.LAYER + 7) // 8)
    for (x, y) in world.ocean:
        i = y * sav.W + x
        bits[i >> 3] |= 1 << (i & 7)
    return bytes(bits)


ART_BANK0 = 26                  # the first art bank: 8 KB pages 52, 53, ... (the code bank is 25, page 50: see zpragma.inc)
ART_GOODS, ART_SKY = 48, 67        # sprite ids: 0-47 Building.ss, 48-63 the goods' icons (Icons.ss 22-37), 64-66 the hammer, the cross and the bell, in the order of economy.py's goods.  The people are the map's (make_atlas())
# TABLE (the Amiga program's hunk 31): Icons.ss 81 + n, but these have others: a pioneer, a soldier, a scout and a missionary without their gear, and a convert
PERSON = {n: 81 + n for n in range(28)} | {20: 58, 21: 59, 22: 60, 24: 61, 27: 66}


def idx_sprite(sheet, n):
    """(w, h, pixels) of picture n of a mknext sheet"""
    idx = (NEXT / f'{sheet}.idx').read_bytes()
    o = 2 + n * 10
    off = idx[o] | idx[o + 1] << 8 | idx[o + 2] << 16
    w, h = idx[o + 3], idx[o + 4]
    return w, h, (NEXT / f'{sheet}.bin').read_bytes()[off:off + w * h]


def pik_backdrop():
    """The scenery of the Amiga colony screen (Colony.pik: 320x200, 5 bitplanes a plane after another, the pixel being its palette entry): the sky, hills and grass of its left and
    right land panels (the middle one is the dock), 108 + 84 columns side by side, 192x34, which end in the field's own grass green (entry 7)."""
    pik = (Path(__file__).resolve().parent.parent / 'build/unpacked/Colony.pik').read_bytes()

    def at(x, y):
        return sum((pik[p * 8000 + y * 40 + x // 8] >> (7 - x % 8) & 1) << p for p in range(5))
    cols = list(range(9, 117)) + list(range(212, 296))
    return 192, 34, bytes(at(x, y) for y in range(134, 168) for x in cols)


def make_art(out, d, info):
    """The colony screen's sprites and the colonies' detail records, in 8 KB pages (a sprite never crosses a page: it is mapped into slot 6 to be drawn)."""
    sprites = [idx_sprite('Building', n) for n in range(48)] + [idx_sprite('Icons', 22 + g) for g in range(16)] + [idx_sprite('Icons', n) for n in (54, 56, 62)] + [pik_backdrop(), idx_sprite('WoodTile', 0), idx_sprite('Icons', 108)]             # (the last: a totem pole, on the natives' land)
    pages = [bytearray()]
    table = bytearray()
    for w, h, px in sprites:
        n = next((n for n, page in enumerate(pages) if len(page) + len(px) <= 8192), len(pages))
        if n == len(pages): pages.append(bytearray())
        table += bytes([n, len(pages[n]) & 255, len(pages[n]) >> 8, w, h])
        pages[n] += px
    detail = bytearray()
    for i in range(info['colonies']):
        o = sav.HDR_COLONY0 + i * sav.COLONY_SIZE
        detail += economy.record_from_save(d[o:o + sav.COLONY_SIZE])
    assert len(detail) <= 8192
    (out / 'colonies.bin').write_bytes(detail)           # (for the checkers)
    pages.append(bytearray(detail))                      # the page has room for all 64 records the game can hold
    make_econ_h(out, ART_BANK0 * 2 + len(pages) - 1)
    nbanks = (len(pages) + 1) // 2
    for b in range(nbanks):
        blob = bytes(pages[2 * b].ljust(8192, b'\0')) + bytes((pages[2 * b + 1] if 2 * b + 1 < len(pages) else b'').ljust(8192, b'\0'))
        (out / f'art_{b}.bin').write_bytes(blob if b < nbanks - 1 else blob[:8192])         # (the last has only the towns' records, a page: tales.c comes after them)
    first_page = ART_BANK0 * 2
    tab = bytearray()
    for e in range(len(table) // 5):
        pg, lo, hi, w, h = table[5 * e:5 * e + 5]
        tab += bytes([first_page + pg, lo, hi, w, h])
    (out / 'art.h').write_text(
        '/* made by tools/mkdata.py: the colony screen\'s sprites (id: 0-47 Building.ss, ART_GOODS + n) as page, offset low, offset high, w, h */\n'
        '#include "art_ids.h"\n'
        'static const uint8_t art_tab[] = {' + ', '.join(str(v) for v in tab) + '};\n')
    (out / 'art_ids.h').write_text(f'#define ART_GOODS {ART_GOODS}\n#define ART_SKY {ART_SKY}\n#define ART_WOOD {ART_SKY + 1}\n#define ART_TOTEM {ART_SKY + 2}\n')
    (out / 'art.inc').write_text('; made by tools/mkdata.py: the art banks\n' + ''.join(f'        SECTION BANK_{ART_BANK0 + b}\n        BINARY "assets/common/art_{b}.bin"\n\n' for b in range(nbanks)))
    return len(sprites), len(pages), nbanks


def make_war_h(out, d):
    """what src/revolution.c shares with tools/revolution.py; the King's army is the save's"""
    r = revolution
    regulars, cavalry, ships, guns = struct.unpack_from('<4H', d, 0x6A)
    assert [regulars, cavalry, guns, ships] == r.FORCE0, 'the army in src/game.h and tools/revolution.py is not the one of this save'
    row = lambda v: ', '.join(map(str, v))
    (out / 'war_tab.h').write_text('/* made by tools/mkdata.py from tools/revolution.py */\n'
        f'static const uint8_t war_force[] = {{ {row(r.FORCE)} }}, war_wave[] = {{ {row(r.WAVE)} }}, war_friends[] = {{ {row(r.FRIENDS)} }};\n')
    (out / 'rally_tab.h').write_text('/* made by tools/mkdata.py from tools/revolution.py */\n'
        f'static const uint8_t rally_force[] = {{ {row(r.FORCE)} }};\n#define MILITIA {r.MILITIA}\n')


def make_score_h(out):
    """what src/score.c shares with tools/score.py"""
    names = [(w, *n.split('^')) for w, n in score.honours('^')]          # (what comes before his name, and after)
    assert all(len(w) < 31 for n in names for w in n) and all(len(n) == 3 for n in names), names
    (out / 'score_tab.h').write_text('/* made by tools/mkdata.py from tools/score.py */\n'
        f'#define HONOURS {len(names)}\n#define HONOUR {score.HONOUR}\n#define RATE_BY {score.RATE_BY}\n'
        'const char *const land_name[4] = { ' + ', '.join(f'"{n.strip()}"' for n in score.lands()) + ' };\n'
        'const char *const leader_name[4] = { ' + ', '.join(f'"{n}"' for n in score.leaders()) + ' };\n'
        'static const char honour_text[] =\n' + '\n'.join('    ' + ' '.join(f'"{w}\\0"' for w in n) for n in names) + ';\n')


def make_start_h(out, scenario):
    """the towns' names, and start_tab.h: what src/start.c and src/hands.c share with tools/start.py"""
    pool = start.names(scenario)
    assert len(pool) < 255 and all(len(n) < 24 for n in pool)
    (out / 'names.bin').write_bytes(b''.join(n.encode('latin1') + b'\0' for n in pool))
    row = lambda v: ', '.join(map(str, v))
    words = lambda v: ', '.join(f'"{n}"' for n in v)
    lists = [[pool.index(n) for n in l] + [start.NO_NAME] for l in start.TOWNS]
    (out / 'towns_tab.h').write_text('/* made by tools/mkdata.py from tools/start.py: each nation\'s names for its towns */\n'
        f'static const uint8_t name_list[] = {{ {row(sum(lists, []))} }}, name_first[4] = {{ {row(sum(map(len, lists[:n])) for n in range(4))} }};\n')
    (out / 'start_tab.h').write_text('/* made by tools/mkdata.py from tools/start.py */\n'
        f'static const uint16_t gold_of[5] = {{ {row(start.GOLD)} }};\n\n#define ROWS {start.ROWS}\n'
        f'static const char *const level_word[5] = {{ {words(start.LEVELS)} }};\n')


def make_newland_h(out):
    """newland_tab.h: what src/newland.c shares with tools/newland.py; and the words of its questions for src/start.c"""
    n = newland
    row = lambda v: ', '.join(map(str, v))
    tab = lambda name, v, t='uint8_t': f'static const {t} {name}[{len(v)}] = {{ {row(v)} }};\n'
    assert n.SPRITE_VILLAGE == SPRITE_VILLAGE
    assert all(n.prime_table_ok())
    (out / 'newland_tab.h').write_text('/* made by tools/mkdata.py from tools/newland.py */\n'
        + ''.join(f'#define {k} {getattr(n, k)}\n' for k in ('WEST', 'EAST', 'NORTH', 'SOUTH', 'EQUATOR', 'QUEUE')) + f'#define CITIES {n.LOST}\n#define REGION_PAGE 64\n#define BITS {sav.LAYER // 8}\n'
        + f'#define DRY_KINDS {n.DRY_KINDS}u\n#define WET_KINDS {n.WET_KINDS}u\n#define RES_FISH {terrain.RES_FISH}\n#define RES_SILVER {terrain.RES_SILVER}\n#define RES_ORE {terrain.RES_ORE}\n'
        + tab('land_of', n.LAND, 'uint16_t') + tab('steps_of', n.STEPS) + tab('more_of', n.MORE) + tab('kind_bound', sum(n.BOUNDS, [])) + tab('site_bits', n.SITE) + tab('villages_of', n.VILLAGES)
        + tab('share_of', n.SHARE) + tab('level_of', natives.LEVEL) + tab('tribe_pic', [p for p, _ in n.PICTURE]) + tab('tribe_flag', [f for _, f in n.PICTURE]) + tab('forest_prime', terrain.RESOURCE_FOREST)
        + tab('open_prime', terrain.RESOURCE_UNFORESTED))
    words = lambda v: ', '.join(f'"{w}"' for w in v)
    (out / 'start_tab.h').write_text((out / 'start_tab.h').read_text()
        + f'static const char *const ask_word[4] = {{ {words(a for a, _ in n.ASK)} }};\nstatic const char *const answer_word[12] = {{ {words(w for _, l in n.ASK for w in l)} }};\n')


def make_cities_h(out, d, info):
    """what src/cities.c shares with tools/cities.py"""
    import cities as c
    names = [n for n, _ in sorted(((k, v) for k, v in vars(c).items() if k in ('NOTHING', 'VANISHED', 'SHRINES', 'MOUNDS', 'SURVIVORS', 'GIFT', 'RUINS', 'CIBOLA', 'FOUNTAIN', 'SACRED', 'EMPTY', 'TRINKETS', 'HOARD')), key=lambda t: t[1])]
    row = lambda v: ', '.join(map(str, v))
    (out / 'city_tab.h').write_text('/* made by tools/mkdata.py from tools/cities.py */\n' + ''.join(f'#define {n} {i + 1}\n' for i, n in enumerate(names))
        + ''.join(f'#define {n} {getattr(c, n)}\n' for n in ('NEAR', 'YOUTH', 'SHRINE_ANGER', 'GRAVE_ANGER')) + f'#define DIG_BAD {sum(c.DIG[:2])}\n'
        + f'static const uint8_t city_chance[] = {{ {row(sum(c.CHANCE, []))} }}, city_bad[] = {{ {row(sum(k[:3]) for k in c.CHANCE)} }}, dig_chance[] = {{ {row(c.DIG)} }};\n'
        + ''.join(f'static const uint8_t sum_{n}[] = {{ {row([0] + [c.SUM.get(i, (0, 0))[j] for i in range(1, len(names) + 1)])} }};\n' for j, n in enumerate(('least', 'most'))))


def main(save, out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    nsprites = make_atlas(out)
    d, info = sav.load(save)
    _, layers = sav.layers(d)
    overlay = make_overlay(d, info)
    scenario = make_scenario(d, info)
    (out / 'scenario.bin').write_bytes(scenario)
    (out / 'saves.h').write_text('/* made by tools/mkdata.py: what src/disk.c saves of the map, and which map this is */\n'
        f'#define SCENARIO_SIG {zlib.crc32(scenario) & 0xFFFF}\n#define REGION_PAGE 64\n#define LAND_AT {sav.LAYER}\n#define LAND_LEN {sav.LAYER // 2 + sav.LAYER // 8}\n#define NAMES_AT {sav.LAYER * 3 // 2 + sav.LAYER // 8}\n#define BITS {sav.LAYER // 8}\n#define SCENARIO_CUTS {woodcuts.start_cuts(d)}\n')
    (out / 'sight.h').write_text(f'/* made by tools/mkdata.py from tools/sight.py */\n#define TALES {sight.TALES}\n')
    make_start_h(out, [c['name'] for c in sav.colonies(d, info['colonies'])])
    make_newland_h(out)
    roads, plows, bought = (bytearray((sav.LAYER + 7) // 8) for _ in range(3))
    for i in range(sav.LAYER):
        if layers[1][i] & 8:
            roads[i >> 3] |= 1 << (i & 7)
        if layers[1][i] & 0x40:
            plows[i >> 3] |= 1 << (i & 7)
        if layers[1][i] & 0x10:
            bought[i >> 3] |= 1 << (i & 7)
    (out / 'road.bin').write_bytes(bytes(roads))
    (out / 'plow.bin').write_bytes(bytes(plows))
    (out / 'seen.bin').write_bytes(bytes(sight.start_bits(layers[3], sav.W, sav.H)))
    region, ocean = newland.chart(layers[0])            # (the same as the save's regions, but for the edge of the map and one square)
    assert ocean == make_ocean(d, info, layers)
    (out / 'ocean.bin').write_bytes(ocean)
    art = make_art(out, d, info)
    make_rules_h(out)
    make_europe_h(out, d, info)
    make_natives_h(out, d, info)
    make_combat_h(out, d, info)
    make_tribe_text(out)
    make_pioneer_h(out, d, info)
    trans = pattern.fit_translation(layers[0], layers[1])
    res = bytes(terrain.resource(layers[0], layers[1], sav.W, sav.H, i % sav.W, i // sav.W, trans, pattern.is_site) if trans else 0 for i in range(sav.LAYER))
    taken = [(c['x'], c['y']) for c in sav.colonies(d, info['colonies'])] + [(v['x'], v['y']) for v in sav.villages(d, info)] + [(u['x'], u['y']) for u in sav.units(d, info) if u['on_map']]
    lost = cities.place(layers[0], res, taken)
    res = bytearray(res)
    for x, y in lost: res[y * sav.W + x] = cities.CITY
    make_cities_h(out, d, info)
    make_war_h(out, d)
    make_score_h(out)
    texts.make(out)
    (out / 'resource_map.bin').write_bytes(bytes(res[2 * j] | res[2 * j + 1] << 4 for j in range(sav.LAYER // 2)))
    cleared = [r if not trans or not 8 <= layers[0][i] & 31 < 16 else       # what would be there without the forest
               terrain.resource(layers[0][:i] + bytes([layers[0][i] - 8]) + layers[0][i + 1:], layers[1], sav.W, sav.H, i % sav.W, i // sav.W, trans, pattern.is_site) for i, r in enumerate(res)]
    assert len(region) == sav.LAYER
    (out / 'regions.bin').write_bytes(region + bytes(cleared[2 * j] | cleared[2 * j + 1] << 4 for j in range(sav.LAYER // 2)) + bytes(bought))
    (out / 'overlay.bin').write_bytes(overlay)
    (out / 'terrain.bin').write_bytes(bytes(layers[0]))
    (out / 'palette.pal').write_bytes((NEXT / 'palette.pal').read_bytes())
    music.make(out)
    sounds.make(out)
    (out / 'pictures.bin').write_bytes(screens.make())
    letters.make(out)
    portraits.make(out)                                # (adds the founding fathers' colours to the palette)
    print('the Colonizopedia:', *pedia.make(out), '(bytes in code bank H; free after it in the pages it shares)')
    print('atlas', terrain.NPICS, 'pictures', 'terrain', len(layers[0]), 'sprites', nsprites, 'occupied squares', sum(1 for b in overlay if b), 'resources', sum(1 for b in res if b), 'translation', trans, 'art sprites/pages/banks', art)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
