#!/usr/bin/env python3
"""Read Colonization (Amiga) .sav files. Little-endian. Layout is partly reverse-engineered:
confirmed = header counts, 202-byte colony records, map layers. Unknown = units/villages/powers."""
import struct, sys
from pathlib import Path

W, H = 58, 72
LAYER = W * H
HDR_COLONY0 = 0x186
COLONY_SIZE = 202


def load_bytes(d):
    assert d[:8] == b'COLONIZE'
    w, h = struct.unpack_from('<HH', d, 0x0c)
    assert (w, h) == (W, H)
    n_vill, n_units, n_col = struct.unpack_from('<HHH', d, 0x2a)
    return d, dict(villages=n_vill, units=n_units, colonies=n_col)


def load(path):
    return load_bytes(Path(path).read_bytes())


def colonies(d, n):
    out = []
    for i in range(n):
        o = HDR_COLONY0 + i * COLONY_SIZE
        out.append(dict(x=d[o], y=d[o + 1], name=d[o + 2:o + 26].split(b'\0')[0].decode('latin1')))
    return out


# Colony record fields (offsets in the 202-byte record).  VERIFIED against 210 distinct colonies from the ten saves (see check_colonies):
#   26 nation (0 England, 1 France, 2 Spain, 3 Netherlands)   31 population (1-32)
#   32..63 occupation of each colonist (only the first `population` are live; the rest can hold stale values)
#   64..95 specialty of each colonist (a unit type; 28 = none, by far the commonest)
#   112..119 the colonist working each of the 8 squares around the town (0xFF = nobody)
#   154..185 goods stock: 16 little-endian words
# NOT decoded: buildings and fortification (a bit array was tried and failed), hammers/bells/crosses (candidates at 145/149/195, weak), the rest.
NATIONS = ['England', 'France', 'Spain', 'Netherlands']
OCCUPATIONS = ['farmer', 'sugar planter', 'tobacco planter', 'cotton planter', 'fur trapper', 'lumberjack', 'ore miner', 'silver miner',
               'fisherman', 'distiller', 'tobacconist', 'weaver', 'fur trader', 'carpenter', 'blacksmith', 'gunsmith', 'preacher',
               'statesman', 'teacher']
GOODS = ['food', 'sugar', 'tobacco', 'cotton', 'furs', 'lumber', 'ore', 'silver', 'horses', 'rum', 'cigars', 'cloth', 'coats',
         'trade goods', 'tools', 'muskets']
# The 8 worked-square slots (bytes 112-119) are the squares round the colony in this order.  VERIFIED on all colonies in the saves: the 191 fishermen
# stand on water at the mapped square, and none of the 415 other field workers do.
WORKED_DIRS = [(0, -1), (1, 0), (0, 1), (-1, 0), (-1, -1), (1, -1), (1, 1), (-1, 1)]        # N E S W NW NE SE SW
FIELD_JOBS = 9          # occupations 0-8 work a square outside the town; the rest work in buildings


def colony(d, i):
    o = HDR_COLONY0 + i * COLONY_SIZE
    r = d[o:o + COLONY_SIZE]
    pop = r[31]
    return dict(
        x=r[0], y=r[1], name=r[2:26].split(b'\0')[0].decode('latin1'), nation=r[26], population=pop,
        occupations=list(r[32:32 + pop]), specialties=list(r[64:64 + pop]),
        worked=[None if v == 0xFF else v for v in r[112:120]],
        worked_squares=[None if r[112 + k] == 0xFF else (r[0] + WORKED_DIRS[k][0], r[1] + WORKED_DIRS[k][1], r[112 + k]) for k in range(8)],
        goods={g: r[154 + 2 * k] | r[155 + 2 * k] << 8 for k, g in enumerate(GOODS)})


def check_colonies(d, n):
    """The invariants that identified these fields: returns the number of colonies that break any."""
    bad = 0
    for i in range(n):
        c = colony(d, i)
        workers = [w for w in c['worked'] if w is not None]
        ok = (c['nation'] < 4 and 1 <= c['population'] <= 32 and all(w < c['population'] for w in workers)
              and len(workers) == sum(1 for j in c['occupations'] if j < FIELD_JOBS)
              and all(j <= 18 for j in c['occupations']))
        bad += not ok
    return bad


# Units: 28 bytes each straight after the colonies.  VERIFIED (all ten saves): +0 x, +1 y (x == y >= 0xE5 means "not on the map": in Europe or
# aboard a ship), +2 type, +3 low nibble = nation (0-3 the powers as for colonies; 4 + tribe number 0-7 for natives - agrees with Tribe.txt), +3
# high nibble = something else (status).  The type list is the PC game's; ships (13-18) are always on water, wagons and braves never.
UNIT_SIZE = 28
UNIT_TYPES = ['colonist', 'soldier', 'pioneer', 'missionary', 'dragoon', 'scout', 'regulars', 'continental cavalry', 'cavalry', 'continental army',
              'treasure', 'artillery', 'wagon train', 'caravel', 'merchantman', 'galleon', 'privateer', 'frigate', 'man-o-war', 'brave', 'armed brave',
              'mounted brave', 'mounted warrior']        # the order of NamesENG.txt @UNIT, which is the game's own (types 6-9 differ from the PC game's)
SHIPS = range(13, 19)
# Powers: 4 x 316 bytes after the units (not decoded).  Villages: 18 bytes each straight after that.  VERIFIED: the run of village-shaped
# records is as long as the header's village count (Colony04) and the per-tribe counts agree across saves.  +0 x, +1 y, +2 4 + tribe number.
POWERS_SIZE = 4 * 316
VILLAGE_SIZE = 18


def units(d, info):
    o = HDR_COLONY0 + info['colonies'] * COLONY_SIZE
    out = []
    for i in range(info['units']):
        r = d[o + i * UNIT_SIZE:o + (i + 1) * UNIT_SIZE]
        out.append(dict(x=r[0], y=r[1], type=r[2], nation=r[3] & 15, status=r[3] >> 4, on_map=r[0] < W and r[1] < H))
    return out


def villages(d, info):
    o = HDR_COLONY0 + info['colonies'] * COLONY_SIZE + info['units'] * UNIT_SIZE + POWERS_SIZE
    out = []
    for i in range(info['villages']):
        r = d[o + i * VILLAGE_SIZE:o + (i + 1) * VILLAGE_SIZE]
        out.append(dict(x=r[0], y=r[1], tribe=r[2] - 4))
    return out


def check_units(d, info, terrain):
    """Invariants for units and villages: returns a list of problems."""
    bad = []
    water = lambda x, y: terrain[y * W + x] & 31 in (24, 25, 26)
    for i, u in enumerate(units(d, info)):
        if u['type'] > 22:
            bad.append(f"unit {i}: type {u['type']}")
        elif u['on_map'] and u['type'] in SHIPS and not water(u['x'], u['y']) and (u['x'], u['y']) not in {(c['x'], c['y']) for c in colonies(d, info['colonies'])}:
            bad.append(f"unit {i}: ship on land at {u['x']},{u['y']}")
        elif u['on_map'] and u['type'] in (12, 19, 20, 21, 22) and water(u['x'], u['y']):
            bad.append(f"unit {i}: {UNIT_TYPES[u['type']]} on water")
        elif u['nation'] > 11:
            bad.append(f"unit {i}: nation {u['nation']}")
    for i, v in enumerate(villages(d, info)):
        if not (v['x'] < W and v['y'] < H and 0 <= v['tribe'] <= 7) or water(v['x'], v['y']):
            bad.append(f"village {i}: {v}")
    return bad


TRIBES = ['Inca', 'Aztec', 'Arawak', 'Iroquois', 'Cherokee', 'Apache', 'Sioux', 'Tupi']        # tribe number 0-7 (NamesENG.txt @TRIBES, Format.md's power table)
TRIBE_LEVEL = [3, 2, 1, 1, 1, 0, 0, 0]       # NamesENG.txt @TRIBES: 0 semi-nomadic (camps), 1 agrarian (villages), 2 advanced and 3 civilized (cities)

# The four map layers follow the reports (https://github.com/nawagers/Colonization-SAV-files/blob/master/Format.md; the offsets and these layer
# meanings agree with what was found here from the saves):
#   terrain          bits 0-2 base, 3 forest, 4 special (with forest: arctic 0, ocean 1, sea lane 2), 5 hills, 6 river, 7 prominent (hills -> mountains,
#                    minor -> major river)
#   mask             0x01 unit, 0x02 colony/village, 0x04 suppress prime resource, 0x08 road, 0x10 purchased tribal land, 0x20 Pacific, 0x40 plowed
#   visitor/path     low nibble the ocean or continent number, high nibble the last visitor (0-3 powers, 4-11 tribes, 0xF unvisited)
#   visibility/score high nibble a visibility bit for England, France, Spain, Netherlands (0x10, 0x20, 0x40, 0x80), low nibble the colony site score
# Prime resources are NOT stored: they follow a fixed pattern by position (only the suppress bit and an offset in the header are saved).
LAYER_NAMES = ('terrain', 'mask', 'visitor', 'visibility')
REPORTS_AFTER = 3005        # bytes from the end of the colonies, units and villages to the terrain map (powers, tribes, reports)


def layers(d, info=None):
    """(offset of the terrain map, [terrain, mask, visitor/path, visibility/score])"""
    if info is None:
        _, info = load_bytes(d)
    first = info['colonies'] * COLONY_SIZE + info['units'] * UNIT_SIZE + info['villages'] * VILLAGE_SIZE + REPORTS_AFTER
    return first, [d[first + k * LAYER: first + (k + 1) * LAYER] for k in range(4)]


if __name__ == '__main__':
    d, c = load(sys.argv[1])
    print(c)
    for col in colonies(d, c['colonies']):
        print(col)
    f, ls = layers(d, c)
    print('layers at', hex(f), [len(x) for x in ls])
    print('colonies breaking the verified invariants:', check_colonies(d, c['colonies']))
    print('unit/village problems:', check_units(d, c, ls[0])[:5])
