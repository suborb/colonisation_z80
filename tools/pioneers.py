#!/usr/bin/env python3
"""Pioneers: clearing forest, plowing and building roads.  The reference that src/pioneer.c is tested against (tools/play_check.py, tools/game_check.py); part of tools/game_ref.py's Game.
Where the rules come from: TABLE the game's own tables; SAVE the Amiga saves; WINDOWS the Windows version as decompiled by OpenCol; PORT this port's own.
  * TABLE: a road takes the terrain's work turns; WINDOWS: clearing or plowing 2 more, a trained pioneer half of either.  The turn of the order counts.
  * SAVE: a pioneer carries at most 100 tools (the saves have 100, 60 and 20) and WINDOWS: uses 20 a job; without tools he is a colonist (a Jesuit: a missionary).
  * SAVE: plowed land is open land or hills, never forest (423 squares in 26 saves).  WINDOWS: forest is cleared first, which leaves the open land under it, with that land's prime resource.
  * WINDOWS: clearing brings lumber to the player's nearest town within 3 squares: 20 tons, or with a lumber mill 20 for each ton in the terrain table and 20 more; an expert twice that.
  * WINDOWS: work on the land of a village (within 1 square of it, cities 2, the most advanced 3; not land bought from it) makes its tribe angrier: clearing forest 5 and the difficulty,
    roads 3 and the difficulty, twice that at 2 squares and three times beside it.  Plowing open land does not.
  * WINDOWS: what plowed land and roads yield is in tools/economy.py; that a road starts at a town too, in tools/movement.py.
  * PORT: the keys; not in a town (plow before founding it); a pioneer woken from his work starts it again.
"""
import economy as ec
import europe
import natives as na

PLOW, ROAD = 4, 8                       # Combat.flag bits: at work
PIONEER, MISSIONARY = 2, 3              # unit types
EXPERT, JESUIT = 20, 24                 # specialties
WORK = [r[3] for r in ec.TERRAIN]       # TABLE: turns, by economy.terrain_row
JOB_TOOLS = 20
LUMBER_MILL = 36                        # a building
CLEARED, PLOWED, BUILT = range(3)       # the event's argument
REACH = [1, 1, 2, 3]                    # WINDOWS: whose land it is, by the tribe's level


class Pioneers:
    def pioneers_start(self):
        self.worked = []
        self.work = [0] * len(self.units)       # low 4 bits: turns at the job; high: jobs done with these tools

    def tools_used(self, i): return JOB_TOOLS * (self.work[i] >> 4)

    def order_work(self, i, job):
        """'g' and 'b' outside a town: True when the chosen pioneer has begun"""
        if i == 255:
            return False
        x, y, kind, nation = self.units[i]
        if kind != PIONEER or nation != 0 or self.board[i] or not self.moves[i] or self.town_at(x, y) is not None:
            return False
        row = ec.terrain_row(self.land.at(x, y))
        if self.land.bit(self.land.road, x, y) if job == ROAD else not 8 <= row < 16 and self.land.bit(self.land.plow, x, y):
            return False
        if (job == ROAD or 8 <= row < 16) and self.object(3 if job == ROAD else 2, x, y):      # (tools/land.py: the natives object first)
            return True
        self.begin(i, job)
        return True

    def begin(self, i, job):
        self.flag[i] = job
        self.work[i] &= 0xF0
        self.toil(i)

    def toil(self, i):
        x, y = self.units[i][:2]
        job, expert, row = self.flag[i], self.spec[i] == EXPERT, ec.terrain_row(self.land.at(x, y))
        self.moves[i] = 0
        self.work[i] += 1
        if self.work[i] & 15 < WORK[row] + (2 if job == PLOW else 0) >> expert:
            return
        self.flag[i] = 0
        self.work[i] = (self.work[i] & 0xF0) + 16
        at, town, base = y * self.land.w + x, None, 3
        if job == ROAD:
            self.land.road[at >> 3] |= 1 << (at & 7)
            self.world.m[at] |= 8
            done = BUILT
        elif 8 <= row < 16:
            done, base = CLEARED, 5
            town = self.lumber(x, y, row, expert)
            self.land.t[at] -= 8
            shift = 4 * (at & 1)
            self.land.res[at >> 1] = self.land.res[at >> 1] & 0xF0 >> shift | (self.land.cleared[at >> 1] >> shift & 15) << shift
        else:
            self.land.plow[at >> 3] |= 1 << (at & 7)
            done, base = PLOWED, 0
        if self.work[i] >> 4 == 5:
            self.units[i][2] = MISSIONARY if self.spec[i] == JESUIT else 0
            self.work[i] = 0
        if base:
            self.trespass(x, y, base + self.hard)
        self.worked.append((town, 'land', done))

    def lumber(self, x, y, row, expert):
        """the town that got some, or None"""
        best, k = 4, None
        for n, c in enumerate(self.cols):
            if c[2] == 0 and na.dist(c[0] - x, c[1] - y) <= min(best, 3):       # (the last of the nearest)
                best, k = na.dist(c[0] - x, c[1] - y), n
        if k is None:
            return None
        c = self.colony(k)
        n = 20 * (ec.YIELD[row][ec.LUMBER] + 1 if c.has(LUMBER_MILL) else 1) << expert
        n = max(0, min(n, c.cap() - c.stock(ec.LUMBER)))
        ec.put16(c.r, ec.R_GOODS + 2 * ec.LUMBER, c.stock(ec.LUMBER) + n)
        return k if n else None

    def trespass(self, x, y, base):
        w = self.whose_land(x, y)
        if w:
            self.offend(self.village[w[0]]['tribe'], base * (3 if w[1] <= 1 else 2 if w[1] == 2 else 1))

    def pioneers_turn(self):
        """as the turn ends: for the player this is the start of his next one"""
        self.worked = []
        for i, u in enumerate(self.units):
            if u[3] == 0 and self.flag[i] & (PLOW | ROAD):
                self.toil(i)
            elif u[3] == 0 and u[2] == 0 and self.spec[i] == ec.CONVERT:        # MANUAL: converts without work go back to their tribe after 8 turns
                self.work[i] += 1
                if self.work[i] >= 8:
                    self.remove_unit(i)
                    self.worked.append((None, 'faith', 0))
        self.events += self.worked
