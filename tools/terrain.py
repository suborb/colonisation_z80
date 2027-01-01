#!/usr/bin/env python3
"""How a map square is drawn, and the picture atlas of the Next build.

The save's terrain byte: low 5 bits the terrain (0-7 land, 8-15 the forested version of land type n-8, 24 arctic, 25 ocean, 26 sea lane); the high bits: 0x20 hills, 0xA0 mountains, 0x40 a river,
0xC0 a great river.  A sea square at a river's mouth has the river's bits too.

TABLE: square() is what the Amiga's program does (hunk 73 from +$7F4; the fringes +$552, the land round a sea square +$1D4).  Terrain.ss has the 12 tiles, then for each tile the fringes it lays over the
edges of its neighbours; Phys0.ss the rest.  src/view.c is the same in C (tools/map_check.py).

The atlas is 192 pictures of 16x16 pixels (256 bytes) in six 8 KB pages (three 16 KB banks); a picture's number is its position.  The last page has the pieces instead: what is smaller than a square,
each with its size and its place in the square (tools/mkdata.py make_pieces()).
"""
# atlas picture numbers
PIC_MOUNTAIN, PIC_HILLS, PIC_FOREST = 12, 28, 44        # 16 each, by which neighbours are the same
PIC_RIVER_MAJOR, PIC_RIVER_MINOR = 60, 76               # 16 each; no river has the first (one without neighbours is drawn as with all four), so they are:
PIC_UNEXPLORED, PIC_PLOWED = 60, 76
PIC_UNITS = 92                                          # the colony, the four village levels and a picture for each unit type (tools/mkdata.py)
PIC_LOST_CITY = 120                                     # (number 14 in the resource map: tools/cities.py)
PIC_BAY = 121                                           # 4: sea with land on two sides
PIC_TRADE = 125                                         # 28: a colonist, by his trade (TABLE, the Amiga program's hunk 31: tools/mkdata.py PERSON)
PIC_ORDINARY = 153                                      # 5: a soldier, pioneer, missionary, dragoon and scout who is no expert at it
PIC_HURT = 158                                          # a damaged gun
PIC_STAR = 159                                          # a tribe's capital has it over the village's picture (the Amiga: Icons.ss 17)
NPICS = 160
# Phys0.ss pictures the atlas overlays come from: (first atlas picture, first Phys0 picture, count)
ATLAS_FROM_PHYS0 = [(PIC_MOUNTAIN, 32, 16), (PIC_HILLS, 48, 16), (PIC_FOREST, 64, 16), (PIC_RIVER_MAJOR, 0, 16), (PIC_RIVER_MINOR, 16, 16), (PIC_LOST_CITY, 103, 1), (PIC_BAY, 150, 4), (PIC_UNEXPLORED, 148, 1),
                    (PIC_PLOWED, 149, 1)]
# pieces
PIECE_FRINGE = 0                                        # 48: tile * 4 + the side (N E S W)
PIECE_COAST = 48                                        # 32: a quarter of a sea square: 4 * (its land: 1 the side before it, 2 its corner, 4 the side after it, clockwise) + the quarter (TL TR BR BL)
PIECE_MOUTH = 80                                        # 8: a river's mouth: the side, and 4 for a small river
PIECE_ROAD = 88                                         # 9: a road on its own, then one towards each neighbour that has one (N NE E SE S SW W NW)
PIECE_RESOURCE = 97                                     # 13: resource n is PIECE_RESOURCE + n - 1
PIECE_LETTER = 110                                      # 12: the letter on a unit's flag, for its orders (- F S G P R): white, and black for the light flags
NPIECES = 122


ARCTIC, OCEAN, SEALANE = 24, 25, 26


def is_mountain(v): return v & 0xA0 == 0xA0
def is_hills(v): return v & 0xA0 == 0x20
def is_water(v): return (v & 31) in (OCEAN, SEALANE)
def low(k): return k & 7 if k < 24 else k               # the ground: without its trees
def tile(k): return 8 if k in (9, 17) else k & 7 if k < 24 else k - 15      # the tile of a kind of terrain: a desert's trees are scrub


DX, DY = (0, 1, 1, 1, 0, -1, -1, -1), (-1, -1, 0, 1, 1, 1, 0, -1)


def square(t, w, h, x, y, seen, prime, plowed):
    """What is drawn on map square (x, y), without its road and who is there: ('tile' or 'sprite', the atlas picture) and ('piece', its number).
    seen(x, y): has the player seen the square?  prime: the resource there; plowed."""
    at = lambda a, b: t[b * w + a]
    inside = lambda a, b: 1 <= a < w - 1 and 1 <= b < h - 1
    v = at(x, y)
    k, wet, out = v & 31, is_water(v), []

    def fringes(own, hidden=False, open_sea=False):
        """the neighbours' ground over the edges"""
        for d in range(0, 8, 2):
            a, b = x + DX[d], y + DY[d]
            if not (0 <= a < w and 0 <= b < h): continue
            n, unseen = low(at(a, b) & 31), not inside(a, b) or not seen(a, b)
            if hidden and unseen: continue
            if is_water(n) and not wet:                 # the shore: land by that sea
                near = [low(at(a + DX[e], b + DY[e]) & 31) for e in (6, 4, 2, 0) if 0 <= a + DX[e] < w and 0 <= b + DY[e] < h]
                near = [m for m in near if not is_water(m)]
                if not near: continue
                n = near[0]
            if not hidden and not unseen and (n == own or is_water(n) and not open_sea): continue
            out.append(('piece', PIECE_FRINGE + 4 * tile(n) + d // 2))

    if not seen(x, y):
        out.append(('tile', PIC_UNEXPLORED))
        if inside(x, y): fringes(None, hidden=True)
        return out
    land, ground = [], low(k)
    if wet and inside(x, y):
        for d in range(8):
            n = at(x + DX[d], y + DY[d]) & 31
            land.append(not is_water(n))
            if land[d] and d % 2 == 0: ground = low(n)
    if wet and not any(land):
        out.append(('tile', tile(k)))
        fringes(k, open_sea=True)
    else:
        out.append(('tile', tile(ground if wet else k)))
        fringes(ground)
        joined = lambda test: sum(bit for bit, d in ((1, 2), (2, 6), (4, 4), (8, 0)) if 0 <= x + DX[d] < w and 0 <= y + DY[d] < h and test(at(x + DX[d], y + DY[d])))
        trees = lambda n: 8 <= n & 31 < 24 and n & 7 != 1
        if trees(v): out.append(('sprite', PIC_FOREST + joined(trees)))
        if plowed and not wet: out.append(('sprite', PIC_PLOWED))
        if not wet and v & 0x20: out.append(('sprite', (PIC_MOUNTAIN if v & 0x80 else PIC_HILLS) + joined(lambda n: n & 0xA0 == v & 0xA0)))
        if not wet and v & 0x40: out.append(('sprite', (PIC_RIVER_MAJOR if v & 0x80 else PIC_RIVER_MINOR) + (joined(lambda n: n & 0x40) or 15)))
        if wet:
            is_ = lambda *want: all(land[d] == (d in want) for d in range(8) if d not in skip)
            bay = None
            for n, (want, skip) in enumerate((((0, 6, 7), (1, 5)), ((0, 1, 2), (3, 7)), ((4, 5, 6), (3, 7)), ((2, 3, 4), (1, 5)))):
                if is_(*want): bay = n
            if bay is not None: out.append(('sprite', PIC_BAY + bay))
            else:
                for q in range(4): out.append(('piece', PIECE_COAST + 4 * (land[2 * q - 2] + 2 * land[2 * q - 1] + 4 * land[2 * q]) + q))
            if v & 0x40:
                for q in range(4):
                    n = at(x + DX[2 * q], y + DY[2 * q])
                    if n & 0x40 and not is_water(n): out.append(('piece', PIECE_MOUTH + (0 if v & 0x80 else 4) + q))
    if prime: out.append(('sprite', PIC_LOST_CITY) if prime == 14 else ('piece', PIECE_RESOURCE + prime - 1))
    return out


# --- prime resources (see tools/pattern.py for where they are) ---
RES_FISH, RES_OASIS, RES_WHEAT, RES_COTTON, RES_TOBACCO, RES_SUGAR, RES_MINERALS, RES_BEAVER, RES_TIMBER, RES_SILVER, RES_ORE, RES_DEPLETED, RES_GAME = range(1, 14)
# Phys0.ss picture of each: pictures 89 + n follow the game's @RESOURCE list (NamesENG.txt: Depleted Mine, Oasis, Wheat, Prime Cotton, Prime Tobacco,
# Prime Sugar, Minerals, Fishery, Beaver, Game, Prime Timber, Prime Timber, Silver Deposit, Ore Deposit)
PHYS0_FOR_RESOURCE = {RES_DEPLETED: 89, RES_OASIS: 90, RES_WHEAT: 91, RES_COTTON: 92, RES_TOBACCO: 93, RES_SUGAR: 94, RES_MINERALS: 95,
                      RES_FISH: 96, RES_BEAVER: 97, RES_GAME: 98, RES_TIMBER: 99, RES_SILVER: 101, RES_ORE: 102}
# What a prime resource site is, by terrain type 0-7: tundra, desert, plains, prairie, grassland, savannah, marsh, swamp (forested: boreal, scrub, mixed, broadleaf, conifer,
# tropical, wetland, rain).  From the Windows version (OpenCol, g_terrain_bonus); the silver two colonies mine between Colony04.sav and Colony09.sav confirms minerals in wetland
# and rain forest on the Amiga (tools/save_pair_check.py).
RESOURCE_UNFORESTED = [RES_MINERALS, RES_OASIS, RES_WHEAT, RES_COTTON, RES_TOBACCO, RES_SUGAR, RES_MINERALS, RES_MINERALS]
RESOURCE_FOREST = [RES_GAME, RES_OASIS, RES_BEAVER, RES_GAME, RES_TIMBER, RES_TIMBER, RES_MINERALS, RES_MINERALS]


def resource(terrain, mask, w, h, x, y, trans, is_site):
    """the prime resource (RES_*, 0 for none) of buffered map square (x, y).  `is_site(x, y, trans)` is the pattern (tools/pattern.py).
    The mask's suppress bit takes a resource away (fish far offshore, from the start; a worked-out silver mine is left as a depleted one); sea lanes, arctic and the buffer have
    none.  A forested square's pattern is 4 squares to the right of an unforested one's; hills and mountains count as unforested, trees or not.  Mountains hold silver, hills ore."""
    if not (1 <= x < w - 1 and 1 <= y < h - 1):
        return 0
    v, mask_byte = terrain[y * w + x], mask[y * w + x]
    k = v & 31
    if k in (ARCTIC, SEALANE):
        return 0
    if is_mountain(v):
        res = RES_SILVER
    elif is_hills(v):
        res = RES_ORE
    elif k == OCEAN:
        res = RES_FISH
    elif k & 8:
        x, res = x - 4, RESOURCE_FOREST[k & 7]
    else:
        res = RESOURCE_UNFORESTED[k & 7]
    if not is_site(x, y, trans):
        return 0
    if mask_byte & 4:
        return RES_DEPLETED if res == RES_SILVER else 0
    return res


EXPERT_AT = {1: 21, 2: 20, 3: 24, 4: 21, 5: 22}         # who is an expert at what a unit of this type does


def unit_picture(kind, spec, hurt):
    """TABLE (hunk 31): which picture a unit has on the map"""
    if kind == 0: return PIC_TRADE + (spec if spec < 28 else 19)
    if spec != EXPERT_AT.get(kind, spec): return PIC_ORDINARY + kind - 1
    return PIC_HURT if kind == 11 and hurt else PIC_UNITS + 5 + kind
