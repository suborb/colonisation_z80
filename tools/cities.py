#!/usr/bin/env python3
"""The lost cities: what the player's people find when they step on one.  The reference for src/cities.c (tools/play_check.py, tools/game_check.py).
  * AMIGA (hunk 45): one of nine things, each as likely; most then look at who it is, where, and how many have been explored: come_upon().  A scout has a level of 1, a seasoned one 2, and with
    Hernando de Soto one more, and then nothing bad happens: another is drawn instead.  He does nothing for others.
  * PORT: people are those in the towns; where there is no room for another unit, ruins or trinkets take the place of what would bring one; the tribe of a burial ground tells after what was found.
  * PORT: where they are (tools/mkdata.py places them: the saves are from late in a game, with nearly every square visited).  A lost city is number CITY among the prime resources of the map, and is no use to a farmer.
    What the other powers find is in tools/rivals.py; one that another power builds a town on is gone.
"""
import economy as ec
import movement as mv
import natives as na
import woodcuts

CITY = 14                                                       # in the resource map
DE_SOTO, PIONEER, SCOUT, SEASONED, TREASURE = 7, 2, 5, 22, 10
NOTHING, VANISHED, SHRINES, MOUNDS, SURVIVORS, GIFT, RUINS, CIBOLA, FOUNTAIN, SACRED, EMPTY, TRINKETS, HOARD = range(1, 14)     # rumor: the screens; MOUNDS asks
SUM = {GIFT: 2, RUINS: 10, TRINKETS: 10}                         # so much gold for each point of the dice: DICE
DICE = {GIFT: (4, 10), RUINS: (3, 8), TRINKETS: (3, 8)}         # how many, and up to what
NOBODY, YOUTH = 255, 8
GRAVE_ANGER = 100
WARM = 4                                                        # so many explored before the Fountain of Youth is found
SEVEN = 7                                                       # cities of Cibola
SPARED = 64                                                     # in `rumours`, below it how many were explored (at most WARM) and, times 8, how many were of Cibola


class Cities:
    def cities_start(self):
        self.rumor = self.fountain = self.rumours = 0
        self.found_there = dict(unit=0, pick=0, sum=0, tribe=NOBODY)

    def raze_city(self, x, y):
        """if there is a lost city: gone, True"""
        at = y * mv.W + x
        if self.land.resource(x, y) != CITY: return False
        self.land.res[at >> 1] &= 0xF0 >> 4 * (at & 1)
        return True

    def explore(self, i):
        """the player's unit i has just moved: into a lost city, or next to strangers?"""
        u, f = self.units[i], self.found_there
        if u[2] == TREASURE or not self.raze_city(u[0], u[1]): return self.meet_near(i)
        f.update(unit=i, pick=0, sum=0, tribe=NOBODY, angry=False)
        level = 0 if u[2] != SCOUT else 2 if self.spec[i] == SEASONED else 1
        f['good'] = bool(level and self.has_father(DE_SOTO))
        f['level'] = level = level + f['good']
        if self.rumours & 7 < WARM: self.rumours += 1
        self.uncover(self.come_upon(u, level, f['good']))
        return True

    def near_tribe(self, u):
        """how far the nearest village is, and whose (AMIGA, hunk 90 +$3B8: the last of equals)"""
        best = 255, NOBODY
        for v in self.village:
            d = na.dist(v['x'] - u[0], v['y'] - u[1])
            if v['x'] != 255 and d <= best[0]: best = d, v['tribe']
        return best

    def dice(self, what):
        n, most = DICE[what]
        return SUM[what] * sum(self.range(1, most) for _ in range(n))

    def come_upon(self, u, level, good):
        """AMIGA, hunk 45 +$C6 to +$4C6"""
        f, v, least = self.found_there, self.land.at(*u[:2]), 0
        high, kind = v & 32, v & 7 if v & 31 < 24 else 0
        far, tribe = self.near_tribe(u)
        while True:
            least = min(least + 1, 3)
            n = max(least, self.range(1, 9))
            what = {1: FOUNTAIN, 2: CIBOLA, 3: RUINS, 4: MOUNDS, 5: VANISHED, 6: NOTHING, 7: GIFT, 8: SHRINES, 9: SURVIVORS}[n]
            f['roll'] = roll = self.range(1, 100) + 10 * level
            if what in (VANISHED, SHRINES) and self.range(0, level):
                if good: continue
                what = NOTHING
            if what == FOUNTAIN:
                if self.rebellion: what = CIBOLA
                elif not good and (high or kind < 4 or self.rumours & 7 < WARM): what = VANISHED if roll <= 10 else NOTHING
            if what == CIBOLA:
                there = high or kind == 1
                if good and not self.range(0, 2): there = True
                if there and self.rumours & 56 < 8 * SEVEN and self.slot() < 160:
                    self.rumours += 8
                    f['sum'] = 100 * (20 + 10 * level + self.range(1, 20))
                else: what = VANISHED if roll <= 10 else SHRINES if roll < 25 else NOTHING
            if what == SHRINES:
                if good: continue
                if far > 2: what = NOTHING
                else:
                    f['tribe'] = tribe
                    delta = self.range(1, 6) + 5 * (self.hard - level) + 5
                    if self.tribe[tribe]['met'] and delta > 0: self.offend(tribe, delta)
            if what in DICE:
                f['sum'] = self.dice(what)
                if what == RUINS: f['sum'] = f['sum'] * (level + 2) // 2
            if what == VANISHED:
                people, towns = sum(r[ec.R_POP] for c, r in zip(self.cols, self.recs) if c[2] == 0), sum(c[2] == 0 for c in self.cols)
                if not self.rumours & SPARED:               # (the first time they come upon burial mounds instead)
                    self.rumours |= SPARED
                    what = MOUNDS
                elif people <= 4 and towns <= 2 or u[2] == PIONEER and people <= 8 and self.range(0, 1): what = NOTHING
            if what in (VANISHED, NOTHING) and good: continue
            if what == SURVIVORS and self.slot() >= 160: what, f['sum'] = RUINS, self.dice(RUINS)
            return what

    def dig(self):
        """the burial mounds.  AMIGA, hunk 45 +$5F4"""
        f = self.found_there
        far, tribe = self.near_tribe(self.units[f['unit']])
        level, roll = f['level'], f['roll']
        f['angry'] = tribe != NOBODY and self.range(1, min(far, 26) + 5 << level) <= 3 and self.tribe[tribe]['met'] != 0
        if f['angry']: f['tribe'] = tribe
        if roll < 25: return EMPTY
        if roll < 50 or roll < 65 and not f['angry'] or self.slot() >= 160:
            f['sum'] = self.dice(TRINKETS)
            return TRINKETS
        f['sum'] = 100 * (20 + 2 * (self.range(1, 8) + 2 * level))
        return HOARD

    def uncover(self, what):
        f = self.found_there
        x, y = self.units[f['unit']][:2]
        if what in DICE: self.gold += f['sum']
        elif what in (CIBOLA, HOARD): self.new_unit(TREASURE, x, y, f['sum'] // 100)
        elif what == SURVIVORS: self.new_unit(0, x, y)
        elif what == VANISHED: self.lose_unit(f['unit'])
        elif what == SACRED: self.offend(f['tribe'], GRAVE_ANGER)
        self.rumor = what
        if what == FOUNTAIN: self.cut(woodcuts.FOUNTAIN)

    def rumor_key(self, k):
        f = self.found_there
        if self.rumor == MOUNDS and k in ('w', 'x'):
            f['pick'] ^= 1
        elif k in ('b', 'enter'):
            if self.rumor == MOUNDS and not f['pick']:
                self.uncover(self.dig())
                return
            if f['angry']:                                      # whose graves they were
                f['angry'] = False
                self.uncover(SACRED)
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
