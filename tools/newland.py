"""Making a new world: "a New World" and "customise" on the title menu.  The reference for src/newland.c (tools/play_check.py, tools/game_check.py), which does the same sums with the same random numbers.
  * TABLE (GameENG @CLAND, @CCONT, @CTEMP, @CCLIM): four questions of three answers: land mass, land form, temperature, climate; the middle answers are the ordinary world.
  * MANUAL: an imaginary, plausible world; the east and west edges are the way home, polar ice closes the north and the south.
  * SAVE: how much of what grows where is America's (BELTS: its squares by their distance from the row the rain forest is thickest in), and so are the amounts of land, mountains, hills and rivers, how many villages
    each tribe has, and that there are no fish 3 squares or more from land.  The prime resources are America's pattern in another place, as in every map of the game (tools/pattern.py).
  * SAVE: a square's region is the land or water it is joined to on all 8 sides (exactly the save's, but for the map's edge); a ship sails where the water joins the sea lane.
  * PORT: all the rest, as nothing we have says how the original draws its worlds: land is drawn by random walks, mountains by walks that hold their direction, rivers by walks that end in the sea; a square often
    takes after its western or northern neighbour; an arid world draws once more when it has drawn something wet, a wet one when something dry; a tribe's first village is its capital, the rest are round it;
    each village has a brave to begin with."""
import movement as mv, natives as na, pattern, terrain as te, cities

W, H = mv.W, mv.H
MASS, FORM, TEMPERATURE, CLIMATE = range(4)
ASK = [('Land mass', ['Small', 'Normal', 'Large']), ('Land form', ['Archipelago', 'Normal', 'Large continents']), ('Temperature', ['Cool', 'Temperate', 'Warm']), ('Climate', ['Arid', 'Normal', 'Wet'])]
NORMAL = [1, 1, 1, 1]
LAND = [800, 1200, 1700]                # squares of land
STEPS, MORE = [6, 24, 110], [15, 63, 127]           # a walk's length: so many, and up to so many more
WEST, EAST, NORTH, SOUTH = 3, 45, 2, 68             # where a walk stays
EQUATOR = 36
# by belts of 5 rows from the equator: tundra desert plains prairie grassland savannah marsh swamp, boreal scrub mixed broadleaf conifer tropical wetland rain
BELTS = [[0, 4, 0, 1, 0, 18, 0, 12, 0, 3, 0, 0, 0, 24, 0, 102], [0, 7, 5, 12, 2, 37, 2, 23, 0, 8, 3, 1, 0, 75, 1, 54], [0, 7, 1, 18, 8, 17, 0, 3, 0, 5, 3, 3, 14, 25, 0, 16],
         [3, 8, 2, 12, 0, 15, 0, 0, 3, 12, 0, 5, 0, 44, 3, 1], [5, 25, 0, 17, 10, 7, 0, 0, 3, 25, 2, 15, 29, 2, 4, 0], [0, 12, 25, 41, 6, 0, 0, 0, 0, 4, 41, 18, 8, 0, 0, 0],
         [3, 0, 10, 5, 14, 0, 0, 0, 77, 0, 52, 0, 11, 0, 0, 0], [29, 0, 0, 2, 5, 0, 0, 0, 71, 0, 3, 0, 1, 0, 0, 0]]
WET_KINDS = sum(1 << k for k in (6, 7, 13, 14, 15))
DRY_KINDS = sum(1 << k for k in (1, 2, 3, 9))
VILLAGES = [5, 3, 5, 11, 4, 7, 7, 14]   # of each tribe, in America
SHARE = [6, 8, 9]                       # eighths of them, by the land mass
BRAVE = 19
SPRITE_VILLAGE = 1                      # (tools/mkdata.py)
QUEUE = 1024
LOST = 36                               # lost cities
HILLS, RIVER, MOUNTAINS, MAJOR = 1, 2, 5, 6         # features, in the top 3 bits
SITE = [0] * 64                         # the pattern: bit (y & 3) of entry (x + 3 y) & 63
for _x, _y in pattern.SITES: SITE[_x + 3 * _y & 63] |= 1 << (_y & 3)


def sums(belt):
    """the chances as bounds: a random byte (255 counts as 254) means the first kind whose bound is above it"""
    n, out = 0, []
    for w in belt:
        n += w
        out.append(n * 255 // sum(belt))
    return out


BOUNDS = [sums(b) for b in BELTS]


def chart(t):
    """(region of every square, bits where a ship may sail)"""
    label, lane, n = [None] * (W * H), set(), 0
    for s in range(W * H):
        if label[s] is not None: continue
        label[s], todo, water, most = n, [s], mv.is_water(t[s]), 0
        for i, a in enumerate(todo):
            most = max(most, len(todo) - i)
            if t[a] & 31 == te.SEALANE: lane.add(n)
            for dx, dy in mv.DIRS:
                x, y = a % W + dx, a // W + dy
                if 0 <= x < W and 0 <= y < H and label[b := y * W + x] is None and mv.is_water(t[b]) == water:
                    label[b] = n
                    todo.append(b)
        assert most < QUEUE and n < 255
        n += 1
    bits = bytearray((W * H + 7) // 8)
    for s, l in enumerate(label):
        if l in lane: bits[s >> 3] |= 1 << (s & 7)
    return bytes(label), bytes(bits)


class Newland:
    def make_world(self, ask):
        """terrain, resources, regions, tribes and their braves: everything that is there before the first ship"""
        t = self.terrain
        self.draw_land(t, ask)
        self.draw_kinds(t, ask)
        self.draw_mountains(t, LAND[ask[MASS]] // 32)
        self.draw_rivers(t, LAND[ask[MASS]] // 10)
        self.region, self.land.ocean = chart(t)
        self.world.ocean = {(s % W, s // W) for s in range(W * H) if self.land.ocean[s >> 3] >> (s & 7) & 1}
        self.moved = self.rnd() & 63, self.rnd() & 3
        self.draw_resources(t)
        self.settle_tribes(t, ask)
        self.hide_cities(t)

    def add_brave(self, n):
        v = self.village[n]
        self.units[self.new_unit(BRAVE, v['x'], v['y'], n) - 1][3] = 4

    def up_to(self, n): return self.rnd() % n

    def any_land(self, t):
        while True:
            x = 2 + self.up_to(W - 4)
            y = 2 + self.up_to(H - 4)
            if not mv.is_water(t[y * W + x]): return x, y

    def draw_land(self, t, ask):
        t[:] = bytes([te.OCEAN]) * (W * H)
        left, form = LAND[ask[MASS]], ask[FORM]
        while left:
            x = WEST + self.up_to(EAST - WEST)
            y = NORTH + self.up_to(SOUTH - NORTH)
            n = STEPS[form] + (self.rnd() & MORE[form])
            while n and left:
                n -= 1
                for at in (y * W + x, y * W + x + 1, y * W + x + W):
                    if left and t[at] == te.OCEAN:
                        t[at] = 0
                        left -= 1
                d = self.rnd() & 7                      # (east and west come more often than north and south)
                if d < 3: x += 1
                elif d < 6: x -= 1
                elif d == 6: y += 1
                else: y -= 1
                if not (WEST <= x <= EAST and NORTH <= y <= SOUTH): break
        for x in range(W): t[x] = t[(H - 1) * W + x] = te.ARCTIC
        for y in range(1, H - 1):                       # the sea lane: 5 squares out from the last land within 2 rows
            last = 25
            for b in range(max(1, y - 2), min(H - 2, y + 2) + 1):
                for x in range(W - 1, last, -1):
                    if t[b * W + x] == 0:
                        last = x
                        break
            for x in range(W):
                if x < 2 or x >= last + 5: t[y * W + x] = te.SEALANE

    def draw_kinds(self, t, ask):
        warmer = 6 * (ask[TEMPERATURE] - 1)
        for y in range(1, H - 1):
            belt = min(7, max(0, abs(y - EQUATOR) - warmer) // 5)
            for x in range(2, W - 2):
                at = y * W + x
                if mv.is_water(t[at]): continue
                r = self.rnd()
                if r < 96 and not mv.is_water(t[at - 1]): t[at] = t[at - 1]
                elif 96 <= r < 176 and t[at - W] < 24: t[at] = t[at - W]
                else:
                    k = self.draw_kind(belt)
                    if ask[CLIMATE] != 1 and (DRY_KINDS if ask[CLIMATE] else WET_KINDS) >> k & 1: k = self.draw_kind(belt)
                    t[at] = k

    def draw_kind(self, belt):
        r = self.rnd()
        return next(k for k in range(16) if min(r, 254) < BOUNDS[belt][k])

    def draw_mountains(self, t, ridges):
        for _ in range(ridges):
            x, y = self.any_land(t)
            d, n = self.rnd() & 7, 6 + (self.rnd() & 15)
            while n:
                n -= 1
                at = y * W + x
                if mv.is_water(t[at]) or t[at] == te.ARCTIC: break
                r = self.rnd()
                t[at] = t[at] & 31 | (MOUNTAINS if r < 200 else HILLS) << 5
                if r & 3 == 0:                          # foothills
                    dx, dy = mv.DIRS[self.rnd() & 7]
                    b = at + dy * W + dx
                    if t[b] < 24: t[b] |= HILLS << 5
                r = self.rnd() & 7
                if r == 0: d = d + 1 & 7
                elif r == 1: d = d - 1 & 7
                x, y = x + mv.DIRS[d][0], y + mv.DIRS[d][1]

    def draw_rivers(self, t, rivers):
        """from the inside to the nearest sea, the last part a great river"""
        for _ in range(rivers):
            x, y = self.any_land(t)
            best, way = 13, None
            for d in (0, 2, 4, 6):
                dx, dy = mv.DIRS[d]
                for n in range(1, best):
                    if not (0 <= x + n * dx < W and 0 <= y + n * dy < H): break
                    v = t[(y + n * dy) * W + x + n * dx]
                    if v == te.ARCTIC: break
                    if mv.is_water(v):
                        best, way = n, d
                        break
            if way is None or best < 3: continue
            n = 0
            while n < 16:
                n += 1
                at = y * W + x
                v = t[at]
                if mv.is_water(v) and n > 1: t[at] = v | t[was] & 0xC0      # (its mouth)
                if mv.is_water(v) or v == te.ARCTIC or v >> 5 not in (0, HILLS): break
                was = at
                t[at] = v | (RIVER if v >> 5 or n < 6 else MAJOR) << 5
                r = self.rnd() & 7
                d = way + 2 & 7 if r == 0 else way - 2 & 7 if r == 1 else way
                x, y = x + mv.DIRS[d][0], y + mv.DIRS[d][1]

    def prime_at(self, t, x, y, k):
        """the prime resource of a square whose terrain is k (its own, or the same without its trees)"""
        if k & 31 in (te.ARCTIC, te.SEALANE) or not (1 <= x < W - 1 and 1 <= y < H - 1): return 0
        rough = k >> 5 & 1                              # hills, mountains
        a = x + self.moved[0] - (4 if k & 31 < 16 and k & 8 and not rough else 0)
        b = y + self.moved[1]
        if not SITE[a + 3 * b & 63] >> (b & 3) & 1: return 0
        if rough: return te.RES_SILVER if k >> 5 == MOUNTAINS else te.RES_ORE
        if k & 31 == te.OCEAN:
            near = any(0 <= x + dx < W and 0 <= y + dy < H and not mv.is_water(t[(y + dy) * W + x + dx]) for dy in range(-2, 3) for dx in range(-2, 3))
            return te.RES_FISH if near else 0
        return te.RESOURCE_FOREST[k & 7] if k & 8 else te.RESOURCE_UNFORESTED[k & 7]

    def draw_resources(self, t):
        res, cleared = bytearray(W * H // 2), bytearray(W * H // 2)
        for at in range(W * H):
            x, y, v = at % W, at // W, t[at]
            n = c = self.prime_at(t, x, y, v)
            if v & 31 < 16 and v & 8: c = self.prime_at(t, x, y, v - 8)
            res[at >> 1] |= n << 4 * (at & 1)
            cleared[at >> 1] |= c << 4 * (at & 1)
        self.land.res[:] = res
        self.land.cleared = bytes(cleared)

    def gap_to(self, x, y, places): return min((max(abs(x - a), abs(y - b)) for a, b in places), default=99)

    def settle_tribes(self, t, ask):
        good = lambda x, y: t[y * W + x] & 31 < 24 and t[y * W + x] >> 5 != MOUNTAINS
        at, capitals, self.village, self.vils = [], [], [], []
        for tribe in range(8):
            gap = 16
            while True:
                x, y = self.any_land(t)
                if good(x, y) and self.gap_to(x, y, capitals) >= gap and self.gap_to(x, y, at) >= 2: break
                if not self.rnd() & 7 and gap: gap -= 1
            home = x, y
            capitals.append(home)
            for n in range(VILLAGES[tribe] * SHARE[ask[MASS]] >> 3):
                if n:
                    reach = 3
                    while reach < 16:
                        x = home[0] + self.up_to(2 * reach + 1) - reach
                        y = home[1] + self.up_to(2 * reach + 1) - reach
                        if (2 <= x < W - 2 and 2 <= y < H - 2 and good(x, y) and self.region[y * W + x] == self.region[home[1] * W + home[0]] and self.gap_to(x, y, at) >= 2): break
                        if not self.rnd() & 7: reach += 1
                    else: break
                at.append((x, y))
                flags = 0 if n else na.CAPITAL
                self.village.append(dict(x=x, y=y, tribe=tribe, flags=flags, size=na.base_size(tribe, flags), mission=na.NONE, growth=0, refused=na.NONE, sold=na.NONE, bought=na.NONE, anger=0))
                self.vils.append((x, y, *PICTURE[tribe]))
        self.count = [sum(v['tribe'] == n for v in self.village) for n in range(8)]
        for n in self.tribe: n['anger'] = n['met'] = 0

    def hide_cities(self, t):
        """the lost cities"""
        at, homes = [], [(v['x'], v['y']) for v in self.village]
        for _ in range(900):
            x, y = self.any_land(t)
            v, n = t[y * W + x], y * W + x
            if (v & 31 < 24 and v >> 5 != MOUNTAINS and not self.land.res[n >> 1] >> 4 * (n & 1) & 15 and self.gap_to(x, y, homes) >= 2 and self.gap_to(x, y, at) >= 3):
                at.append((x, y))
                self.land.res[n >> 1] |= cities.CITY << 4 * (n & 1)
                if len(at) == LOST: break
        self.hidden = len(at)


def prime_table_ok():
    """SITE says the same as tools/pattern.py"""
    return (bool(SITE[x + 3 * y & 63] >> (y & 3) & 1) == pattern.is_site(x + 1, y + 1, (0, 0)) for x in range(70) for y in range(70))


def picture(tribe):
    """how its villages are drawn: the picture, by the tribe's level, and the colour of the flag that tells it from the others of that level"""
    mates = [t for t in range(8) if na.LEVEL[t] == na.LEVEL[tribe]]
    return SPRITE_VILLAGE + na.LEVEL[tribe], 5 + mates.index(tribe) if len(mates) > 1 else 0


PICTURE = [picture(t) for t in range(8)]
