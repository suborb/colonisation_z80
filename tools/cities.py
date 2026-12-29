#!/usr/bin/env python3
"""The lost cities: what the player's people find when they step on one.  The reference for src/cities.c (tools/play_check.py, tools/game_check.py).
  * TABLE (the game's messages @LOSTCITY1-9, @BURIAL1-3, @SCREWED): the things that can happen.  TABLE (Pedia): with Hernando de Soto they are always good.
  * PORT, as the original's figures were not to hand: how likely each is (ordinary people, scouts, seasoned scouts, who fare better), the sums, how many come for the Fountain of Youth, and that the
    tribe of the nearest village within NEAR squares is the one that is offended.
  * PORT: where they are (tools/mkdata.py places them: the saves are from late in a game, with nearly every square visited).  A lost city is number CITY among the prime resources of the map, and is no use to a farmer.
    Only the player explores them; one that another power builds a town on is gone.
"""
import woodcuts
import movement as mv

CITY = 14                                                       # in the resource map
DE_SOTO, SCOUT, SEASONED, TREASURE = 7, 5, 22, 10
NOTHING, VANISHED, SHRINES, MOUNDS, SURVIVORS, GIFT, RUINS, CIBOLA, FOUNTAIN, SACRED, EMPTY, TRINKETS, HOARD = range(1, 14)     # rumor: the screens; MOUNDS asks
CHANCE = [[30, 15, 8, 12, 10, 13, 8, 2, 2],                     # of 100, in that order, the first three bad: ordinary people,
          [24, 8, 6, 14, 12, 18, 12, 3, 3],                     # scouts,
          [20, 3, 4, 16, 14, 21, 14, 4, 4]]                     # seasoned scouts
DIG = [20, 35, 30, 15]                                          # SACRED, EMPTY, TRINKETS, HOARD: the first two bad
assert all(sum(c) == 100 for c in CHANCE + [DIG])
SUM = {GIFT: (3, 10), RUINS: (10, 40), TRINKETS: (5, 20), CIBOLA: (20, 60), HOARD: (10, 25)}     # tens of gold; the last two are treasure, in hundreds
NEAR, NOBODY, YOUTH = 5, 255, 5
SHRINE_ANGER, GRAVE_ANGER = 15, 100


def pick(chances, r):
    k = 0
    while r >= chances[k]:
        r -= chances[k]
        k += 1
    return k


class Cities:
    def cities_start(self):
        self.rumor = self.fountain = 0
        self.found_there = dict(unit=0, pick=0, sum=0, tribe=NOBODY)

    def raze_city(self, x, y):
        """if there is a lost city: gone, True"""
        at = y * mv.W + x
        if self.land.resource(x, y) != CITY: return False
        self.land.res[at >> 1] &= 0xF0 >> 4 * (at & 1)
        return True

    def explore(self, i):
        """the player's unit i has just moved: into a lost city?"""
        u, f = self.units[i], self.found_there
        if u[2] == TREASURE or not self.raze_city(u[0], u[1]): return False
        f.update(unit=i, pick=0, sum=0, tribe=NOBODY)
        best = NEAR + 1
        for v in self.village:
            d = max(abs(v['x'] - u[0]), abs(v['y'] - u[1]))
            if v['x'] != 255 and d < best: best, f['tribe'] = d, v['tribe']
        c = CHANCE[0 if u[2] != SCOUT else 2 if self.spec[i] == SEASONED else 1]
        self.come_upon(NOTHING + pick(c, self.range(sum(c[:3]) if self.has_father(DE_SOTO) else 0, 99)))
        return True

    def come_upon(self, what):
        f = self.found_there
        x, y = self.units[f['unit']][:2]
        if f['tribe'] == NOBODY: what = {SHRINES: NOTHING, SACRED: EMPTY}.get(what, what)
        if self.slot() >= 160: what = {SURVIVORS: RUINS, CIBOLA: RUINS, FOUNTAIN: RUINS, HOARD: TRINKETS}.get(what, what)     # (no room for more units)
        if what in SUM: f['sum'] = self.range(*SUM[what]) * (100 if what in (CIBOLA, HOARD) else 10)
        if what in (GIFT, RUINS, TRINKETS): self.gold += f['sum']
        elif what in (CIBOLA, HOARD): self.new_unit(TREASURE, x, y, f['sum'] // 100)
        elif what == SURVIVORS: self.new_unit(0, x, y)
        elif what == VANISHED: self.lose_unit(f['unit'])
        elif what in (SHRINES, SACRED): self.offend(f['tribe'], SHRINE_ANGER if what == SHRINES else GRAVE_ANGER)
        self.rumor = what
        if what == FOUNTAIN: self.cut(woodcuts.FOUNTAIN)

    def rumor_key(self, k):
        f = self.found_there
        if self.rumor == MOUNDS and k in ('w', 'x'):
            f['pick'] ^= 1
        elif k in ('b', 'enter'):
            if self.rumor == MOUNDS and not f['pick']:
                self.come_upon(SACRED + pick(DIG, self.range(sum(DIG[:2]) if self.has_father(DE_SOTO) else 0, 99)))
                return
            if self.rumor == FOUNTAIN:                          # one after the other, on the screen of the docks
                self.fountain, self.choosing, self.pick = YOUTH, 2, 0
            self.rumor = 0

    def youth(self):
        """one has been chosen: the next, while there is room"""
        if self.fountain:
            self.fountain -= 1
            if self.slot() >= 160: self.fountain = 0
            if self.fountain: self.choosing, self.pick = 2, 0


def place(terrain, resource, taken, w=58, h=72, most=36):
    """where the lost cities are: on land without a prime resource, 2 from every town, village and unit, 3 from each other, in an order that looks like none"""
    import zlib
    sites = [(x, y) for y in range(2, h - 2) for x in range(2, w - 2) if terrain[y * w + x] & 31 < 24 and terrain[y * w + x] >> 5 != 5 and not resource[y * w + x]
             and all(max(abs(x - a), abs(y - b)) >= 2 for a, b in taken)]
    out = []
    for x, y in sorted(sites, key=lambda s: zlib.crc32(bytes(s) + b'lost')):
        if len(out) < most and all(max(abs(x - a), abs(y - b)) >= 3 for a, b in out): out.append((x, y))
    return out
