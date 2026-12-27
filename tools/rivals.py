#!/usr/bin/env python3
"""The other European powers' towns: they farm, build, grow and arm themselves.  The reference for rivals_turn in src/economy.c (tools/play_check.py, tools/economy_check.py, tools/game_check.py).
Their economy is the player's (tools/economy.py), with what the Windows version gives a computer's town: food of half the difficulty level a turn (SAVE: the save pair), tools when a building needs them,
100 tons of lumber when it has none and no forest, and no famine for a shortage under 3.  Who does what is this port's own, far simpler than the original, but in its order (WINDOWS, colony_plan):
  farmers while a square gives 3 food and the town is to grow; a lumberjack when lumber is low; a carpenter; the rest at what pays best.  What it builds: the original's order, less what the port has no use for.
  * WINDOWS: people come from Europe as they do to the player, by crosses, less England's advantage.  PORT: they go straight to a town, and so do a town's own children.
  * PORT: a town of 3 has a garrison of half its people, at most 3: soldiers, dug in, armed with muskets it makes or that a ship brings every 16 turns.  At war a town of 5 with its garrison sends more of them out to fight.
"""
import economy as ec

LIMIT = 12                              # WINDOWS: a town's size when it works the 8 squares round it
SPARE = 4                               # food a turn that a growing town aims to have over
LOW_LUMBER = 20
RAW = 20                                # enough of a raw material for a workshop
UNITS_LEFT = 20                         # units the rivals leave for the others
VALUE = [0, 4, 3, 2, 4, 0, 3, 15, 0, 10, 10, 10, 10, 0, 4, 8]                              # what a ton is worth to them
BELL_VALUE = 4
FIELDS = (1, 2, 3, 4, 6, 7)             # field jobs of the rest
SHOPS = (9, 10, 11, 12, 14, 15)
BUILD = [6, 0, 36, 15, 3, 1, 37, 19, 40, 16, 12, 7, 20, 2, 4, 13, 17]                      # docks, stockade, mill, warehouse, armory, fort, church, press, smith, expansion, school, drydock, newspaper, fortress ...
SOLDIER, FORT = 1, 1


class Town(ec.Colony):
    def next_building(self):
        self.r[ec.R_ITEM] = next((b for b in BUILD if self.eligible(b)), ec.NOTHING)

    def choose(self, job):
        """who is best for it: with that trade, without one, or anybody idle; None when all are at work"""
        idle = [i for i in range(self.pop()) if self.job(i) == ec.IDLE]
        for good in (lambda s: s == job or job == ec.FARMER and s == ec.FISHERMAN, lambda s: s >= ec.IDLE, lambda s: True):
            for i in idle:
                if good(self.spec(i)):
                    return i

    def best_square(self, i, jobs, value=lambda j: 1):
        best = 0, None, None
        for d in range(8):
            if self.open >> d & 1 and self.r[ec.R_FIELD + d] == ec.NOBODY:
                for j in jobs:
                    n = self.field_yield(d, j, self.spec(i)) * value(j)
                    if n > best[0]:
                        best = n, d, j
        return best

    def send(self, i, d, job):
        self.r[ec.R_FIELD + d], self.r[ec.R_FOLK + 2 * i] = i, job

    def plan(self, free):
        r, pop = self.r, self.pop()
        for i in range(pop):
            r[ec.R_FOLK + 2 * i] = ec.IDLE
        r[ec.R_FIELD:ec.R_FIELD + 8] = bytes([ec.NOBODY] * 8)
        self.open = sum(free(d) << d for d in range(8))
        self.compute()
        made = self.prod[ec.FOOD]
        while made < 2 * pop + (SPARE if pop < LIMIT else 0):
            i = self.choose(ec.FARMER)
            if i is None:
                return
            n, d, j = self.best_square(i, (ec.FARMER, ec.FISHERMAN))
            if n < 3 and (made >= 2 * pop or not n):
                break
            self.send(i, d, j)
            made += n
        lumber = self.stock(ec.LUMBER)
        if lumber < LOW_LUMBER:
            i = self.choose(ec.LUMBERJACK)
            if i is None:
                return
            n, d, j = self.best_square(i, (ec.LUMBERJACK,))
            if n:
                self.send(i, d, j)
                lumber += n
            elif lumber < 2:                            # WINDOWS: no forest: a ship brings some
                lumber = 100 + lumber
                ec.put16(r, ec.R_GOODS + 2 * ec.LUMBER, lumber)
        if lumber and r[ec.R_ITEM] != ec.NOTHING:
            i = self.choose(ec.CARPENTER)
            if i is None:
                return
            r[ec.R_FOLK + 2 * i] = ec.CARPENTER
        for i in range(pop):
            if self.job(i) != ec.IDLE:
                continue
            best, d, job = self.best_square(i, FIELDS, lambda j: VALUE[j])
            for j in SHOPS + (ec.STATESMAN,):
                if j != ec.STATESMAN and self.stock(ec.INPUT[j]) < RAW or not self.has(ec.JOB_BUILDING[j]) or self.count(j) >= ec.MAX_IN_BUILDING:
                    continue
                n = self.indoor_yield(j, self.spec(i)) * (BELL_VALUE if j == ec.STATESMAN else VALUE[j])
                if n > best:
                    best, d, job = n, None, j
            if d is not None:
                self.send(i, d, job)
            elif best:
                r[ec.R_FOLK + 2 * i] = job


class Rivals:
    def rivals_start(self):
        self.pilgrims = [0] * 4                 # crosses towards each power's next immigrant

    def town(self, k):
        c = self.cols[k]
        return Town(self.land, c[0], c[1], self.recs[k], False)

    def settle(self, k, who):
        self.town(k).join(who, self.free(k))
        return True

    def rivals_turn(self):
        gain = [2] * 4
        for k, c in enumerate(self.cols):
            if not 0 < c[2] < 4:
                continue
            t = self.town(k)
            if t.r[ec.R_ITEM] >= ec.UNIT_ITEM:                          # (nothing, or a unit for whoever had the town before)
                t.next_building()
            if (self.turn + k) & 7 == 0:
                t.plan(self.free(k))
            t.turn(lambda kind: t.pop() < LIMIT and self.settle(k, ec.NO_SPECIALTY), self.rnd)
            gain[c[2]] += t.net(ec.CROSSES)
            pop, muskets = t.pop(), t.stock(ec.MUSKETS)
            if pop >= 3:
                if (self.turn + k) & 15 == 0:
                    muskets += 50
                guards = sum(u[:2] == c[:2] and u[2] in (1, 4, 11) for u in self.units)
                keep = guards < min(3, pop >> 1)
                if muskets >= 50 and (keep or pop >= 5 and self.embattled(c[2])) and self.slot() < 160 - UNITS_LEFT:
                    i = self.new_unit(SOLDIER, c[0], c[1], t.spec(pop - 1)) - 1
                    self.units[i][3], self.flag[i] = c[2], FORT if keep else 0
                    t.remove(pop - 1)
                    muskets -= 50
                ec.put16(t.r, ec.R_GOODS + 2 * ec.MUSKETS, muskets)
            c[3] = t.pop()
        for n in (1, 2, 3):
            people = sum(c[3] for c in self.cols if c[2] == n)
            if not people:
                self.pilgrims[n] = 0
                continue
            self.pilgrims[n] += gain[n]
            if self.pilgrims[n] <= 2 * (people + sum(u[3] == n for u in self.units)) + 8:
                continue
            self.pilgrims[n] = 0
            at = self.rnd() % len(self.cols)
            for _ in self.cols:
                if self.cols[at][2] == n and self.cols[at][3] < LIMIT:
                    self.settle(at, ec.NO_SPECIALTY)
                    self.cols[at][3] += 1
                    break
                at = (at + 1) % len(self.cols)
