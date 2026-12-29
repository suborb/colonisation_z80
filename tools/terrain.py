#!/usr/bin/env python3
"""Terrain pictures for a map square, and the picture atlas layout the Next build uses.

The save's terrain byte: low 5 bits the terrain (0-7 land, 8-15 the forested version of land type n-8, 24 arctic, 25 ocean, 26 sea lane); the
high bits a feature: 0x20 hills, 0xA0 mountains, 0x40 minor river, 0xC0 major river, 0x60 hills with a river (seen once).
A square is its base tile, then a feature picture, then a river picture.  Each feature has 16 pictures chosen by which of the four neighbours
join it: picture = first + E*1 + W*2 + S*4 + N*8 (checked against where each picture's art meets the tile's edges in Phys0.ss).

The atlas is 192 pictures of 16x16 pixels (256 bytes) in six 8 KB pages (three 16 KB banks); a picture's number is its position.  src/game.c is written to
the same layout and gets the numbers from the atlas.h that tools/mkdata.py writes.
"""
# atlas picture numbers
PIC_MOUNTAIN, PIC_HILLS, PIC_FOREST = 12, 28, 44        # 16, 16 and 15 pictures (forest has no all-four-neighbours picture)
PIC_RIVER_MAJOR, PIC_RIVER_MINOR = 59, 75               # 16 each (mask 0 is unused)
PIC_UNITS = 91                                          # the colony, the four village levels and a picture for each unit type (tools/mkdata.py)
PIC_RESOURCE = 119                                      # one picture for each of the 13 resources below (resource n is picture PIC_RESOURCE + n - 1)
PIC_FOREST_INTERIOR = 132                               # 8 lighter pictures for a forest square whose four neighbours are all forest (FOREST_INTERIOR_FROM)
PIC_COAST = 140                                         # 7 pictures, each holding four 8x8 coast pieces (64 bytes each, row by row): see coast_pieces
PIC_ROAD = 147                                          # 9: a road on its own, then one towards each neighbour that has one (N NE E SE S SW W NW)
PIC_PLOWED = 156
PIC_LOST_CITY = 157                                     # Phys0.ss 103, the picture after the resources (number 14 in the resource map: tools/cities.py)
PIC_TRADE = 158                                         # 28: a colonist, by his trade (TABLE, the Amiga program's hunk 31: tools/mkdata.py PERSON)
PIC_ORDINARY = 186                                      # 5: a soldier, pioneer, missionary, dragoon and scout who is no expert at it
PIC_HURT = 191                                          # a damaged gun.  (No room is left)
NPICS = 192
# Phys0.ss pictures the atlas overlays come from: (first atlas picture, first Phys0 picture, count)
ATLAS_FROM_PHYS0 = [(PIC_MOUNTAIN, 32, 16), (PIC_HILLS, 48, 16), (PIC_FOREST, 64, 15), (PIC_RIVER_MAJOR, 0, 16), (PIC_RIVER_MINOR, 16, 16),
                    (PIC_ROAD, 80, 9), (PIC_PLOWED, 149, 1), (PIC_LOST_CITY, 103, 1)]
# Forest picture 79 (all four neighbours) is not a forest but a texture template the game recolours (Remap.dat), and every other forest picture leaves
# at least one edge open, which shows as a seam inside a forest.  A forest square whose four neighbours are all forest therefore uses one of these
# eight lighter pictures, by position: the two-tree picture (Phys0 64) and its mirror images, and three gentle edge pictures.  (The user chose this
# over the dense pictures I used first, which looked too dark and dense and, picked by (x + y) & 3, repeated in diagonal stripes.)
# Each entry: (Phys0 picture, mirror left-right, mirror top-bottom)
FOREST_INTERIOR_FROM = [(64, False, False), (64, True, False), (70, False, False), (66, False, False),
                        (64, False, True), (65, False, False), (64, True, True), (68, False, False)]


def forest_interior(x, y):
    """which of the eight interior forest pictures (0-7) square (x, y) uses"""
    return (x * 3 + y * 5 + x * y) & 7


ARCTIC, OCEAN, SEALANE = 24, 25, 26
BASE_TILE = {ARCTIC: 9, OCEAN: 10, SEALANE: 11}         # Terrain.ss tiles (0-7 are the land types themselves)
FEATURE_HILLS, FEATURE_MOUNTAIN, FEATURE_MINOR, FEATURE_MAJOR, FEATURE_HILLS_RIVER = 1, 5, 2, 6, 3


def is_forest(v): return 8 <= (v & 31) <= 15
def is_water(v): return (v & 31) in (OCEAN, SEALANE)
def feature(v): return v >> 5
def is_mountain(v): return feature(v) == FEATURE_MOUNTAIN
def is_hills(v): return feature(v) in (FEATURE_HILLS, FEATURE_HILLS_RIVER)
def is_river(v): return feature(v) in (FEATURE_MINOR, FEATURE_MAJOR, FEATURE_HILLS_RIVER)


def base_tile(v):
    k = v & 31
    return BASE_TILE.get(k, k & 7)


def mask(terrain, w, h, x, y, test):
    """E=1 W=2 S=4 N=8: which neighbours satisfy test (squares off the map do not)"""
    def nb(dx, dy):
        nx, ny = x + dx, y + dy
        return 0 <= nx < w and 0 <= ny < h and test(terrain[ny * w + nx])
    return nb(1, 0) * 1 + nb(-1, 0) * 2 + nb(0, 1) * 4 + nb(0, -1) * 8


def pictures(terrain, w, h, x, y):
    """(base tile, feature picture or None, river picture or None) as atlas picture numbers"""
    v = terrain[y * w + x]
    feat = river = None
    if is_mountain(v):
        feat = PIC_MOUNTAIN + mask(terrain, w, h, x, y, is_mountain)
    elif is_hills(v):
        feat = PIC_HILLS + mask(terrain, w, h, x, y, lambda n: is_hills(n) or is_mountain(n))
    elif is_forest(v):
        m = mask(terrain, w, h, x, y, is_forest)
        feat = PIC_FOREST_INTERIOR + forest_interior(x, y) if m == 15 else PIC_FOREST + m
    if is_river(v):
        m = mask(terrain, w, h, x, y, lambda n: is_river(n) or is_water(n))
        if m:
            river = (PIC_RIVER_MAJOR if feature(v) == FEATURE_MAJOR else PIC_RIVER_MINOR) + m
    return base_tile(v), feat, river



# --- prime resources (see tools/pattern.py for where they are) ---
RES_FISH, RES_OASIS, RES_WHEAT, RES_COTTON, RES_TOBACCO, RES_SUGAR, RES_MINERALS, RES_BEAVER, RES_TIMBER, RES_SILVER, RES_ORE, RES_DEPLETED, RES_GAME = range(1, 14)
# Phys0.ss picture of each: pictures 89 + n follow the game's @RESOURCE list (NamesENG.txt: Depleted Mine, Oasis, Wheat, Prime Cotton, Prime Tobacco,
# Prime Sugar, Minerals, Fishery, Beaver, Game, Prime Timber, Prime Timber, Silver Deposit, Ore Deposit)
PHYS0_FOR_RESOURCE = {RES_DEPLETED: 89, RES_OASIS: 90, RES_WHEAT: 91, RES_COTTON: 92, RES_TOBACCO: 93, RES_SUGAR: 94, RES_MINERALS: 95,
                      RES_FISH: 96, RES_BEAVER: 97, RES_GAME: 98, RES_TIMBER: 99, RES_SILVER: 101, RES_ORE: 102}
# What a prime resource site is, by terrain type 0-7: tundra, desert, plains, prairie, grassland, savannah, marsh, swamp (forested: boreal, scrub, mixed, broadleaf, conifer,
# tropical, wetland, rain).  From the Windows version (OpenCol, g_terrain_bonus); the silver two colonies mine between Colony04.sav and Colony09.sav confirms minerals in wetland
# and rain forest on the Amiga (tools/save_pair_check.py).
# Pictures whose palette slots 2 (white) and 3 (blue) are not the colours the game shows (the tobacco leaf is drawn in them, the user says it
# should not be blue and white): palette entry -> palette entry.  The user chose a brown leaf with a tan rib (20 ccbb99, 22 aa7744).
PALETTE_FIX = {RES_TOBACCO: {3: 22, 2: 20}}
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


# --- the coast ---
# Phys0.ss 112-139 are 28 pieces of 8x8, drawn in the four quadrants (TL TR BL BR) of a map square.  The game puts the coastline through the MIDDLE of
# the land squares next to the sea: a land square lets the sea into the quadrants that face it (the pieces are transparent on their land side), and
# the sea square next to a land corner gets an opaque piece with the land corner in it.  (Read from the pieces' shapes and the real screenshot, where the
# shore runs at about x = 8 inside the land square.)  A piece is numbered Phys0 picture - 112 (0-27).
COAST_PHYS0 = 112
COAST_WATER_EAST = (0, 8, 15, 23)       # Phys0 112 120 127 135: water on the piece's right      (land square, water to its east: right quadrants)
COAST_WATER_SOUTH = (1, 9, 12, 20)      # 113 121 124 132
COAST_WATER_WEST = (2, 10, 13, 21)      # 114 122 125 133
COAST_WATER_NORTH = (3, 11, 14, 22)     # 115 123 126 134
COAST_OUTER = (4, 5, 7, 6)              # 116 117 119 118: opaque, land corner at TL TR BL BR (a sea square whose only land neighbour is diagonal)
COAST_INNER = (18, 19, 17, 16)          # 130 131 129 128: water in the NW NE SW SE corner (a land square with water on both orthogonal sides)
COAST_DIAG = (26, 27, 25, 24)           # 138 139 137 136: water notch NW NE SW SE (a land square with water only on that diagonal)
# Phys0 136 is lavender (an ice shore, not a water notch), so the south-east notch (piece 24) is made from the north-west one (26) turned through 180 degrees
COAST_ROTATED = {24: 26}


# The four opaque corner pieces (Phys0 116-119) are drawn in palette slot 3 (a bright UI blue); the game recolours it to the ocean blue, 11 (Remap.dat row 0
# maps 3 -> 11).  Without it they show as light squares in open sea.  Their white corner (slot 2) is drawn as sand.
COAST_PALETTE_FIX = {3: 11, 2: 20}      # and slot 2 (white) is the beach: 20 is sand
COAST_FIXED = (4, 5, 6, 7)


def coast_pieces(terrain, w, h, x, y):
    """the coast piece (0-27) for each quadrant TL TR BL BR of map square (x, y), or None"""
    def water(dx, dy):
        nx, ny = x + dx, y + dy
        return 0 <= nx < w and 0 <= ny < h and (terrain[ny * w + nx] & 31) in (OCEAN, SEALANE)
    sea = (terrain[y * w + x] & 31) in (OCEAN, SEALANE)
    out = []
    for q, (sv, sh) in enumerate(((-1, -1), (-1, 1), (1, -1), (1, 1))):
        vert, horiz, diag = water(0, sv), water(sh, 0), water(sh, sv)
        variant = (x * 7 + y * 13 + q) & 3
        if sea:
            out.append(COAST_OUTER[q] if vert and horiz and not diag else None)
        elif vert and horiz:
            out.append(COAST_INNER[q])
        elif horiz:
            out.append((COAST_WATER_WEST if sh < 0 else COAST_WATER_EAST)[variant])
        elif vert:
            out.append((COAST_WATER_NORTH if sv < 0 else COAST_WATER_SOUTH)[variant])
        elif diag:
            out.append(COAST_DIAG[q])
        else:
            out.append(None)
    return out


EXPERT_AT = {1: 21, 2: 20, 3: 24, 4: 21, 5: 22}         # who is an expert at what a unit of this type does


def unit_picture(kind, spec, hurt):
    """TABLE (hunk 31): which picture a unit has on the map"""
    if kind == 0: return PIC_TRADE + (spec if spec < 28 else 19)
    if spec != EXPERT_AT.get(kind, spec): return PIC_ORDINARY + kind - 1
    return PIC_HURT if kind == 11 and hurt else PIC_UNITS + 5 + kind
