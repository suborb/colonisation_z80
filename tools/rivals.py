#!/usr/bin/env python3
"""The other European powers' towns: they farm, build, grow and arm themselves.  The reference for rivals_turn in src/economy.c (tools/play_check.py, tools/economy_check.py, tools/game_check.py).
Their economy is the player's (tools/economy.py), with what the Windows version gives a computer's town: food of half the difficulty level a turn (SAVE: the save pair), tools when a building needs them,
100 tons of lumber when it has none and no forest, and no famine for a shortage under 3.  Who does what is this port's own, far simpler than the original, but in its order (WINDOWS, colony_plan):
  farmers while a square gives 3 food and the town is to grow; a lumberjack when lumber is low; a carpenter; the rest at what pays best.  What it builds: the original's order, less what the port has no use for.
  * WINDOWS: people come from Europe as they do to the player, by crosses, less England's advantage.  PORT: they go straight to a town, and so do a town's own children.
  * PORT: every 16 turns a town sells what it has over 20 tons of what Europe wants (100 of muskets), at the player's prices without moving them (SAVE: each power has prices of its own); freight and
    the King take a quarter, and 1% more every 4 turns (SAVE: their taxes climb like that).  The purse pays for 50 muskets when a garrison lacks them, for a colonist when there is 1000 in it (600), and for the ships of tools/voyages.py.  Who takes a town takes its
    people's share of the loser's gold (WINDOWS: the braves' looting reckons so; that it is so here is this port's).
  * PORT: a town of 3 has a garrison of half its people, at most 3: soldiers, dug in, armed with muskets it makes or buys, looked at every 16 turns.  At war a town of 5 with its garrison sends more of them out to fight.
"""
import economy as ec
import natives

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
TRADE = (1, 2, 3, 4, 6, 7, 9, 10, 11, 12, 15)              # what they sell
RICH, HIRE, FULL, PIONEERS = 1000, 600, 60000, 1000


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
        self.purse = [0] * 4                    # their gold (the player's is `gold`)

    # --- treasure
    def hoard(self, n, x, y, much):
        u = self.new_unit(10, x, y, much)
        if u: self.units[u - 1][3] = n
        else: self.pay_in(n, 100 * much)

    def rival_finds(self, i):
        """somebody of theirs has come to a lost city.  AMIGA, hunk 45 (the same for every power): nine things that are as likely, and seven cities of Cibola for all together; two to four thousand in a city of Cibola (only in deserts, hills and
        mountains) or a burial mound, 30 to 240 in ruins.  PORT: the rest (a chief's small gift, people lost or found, immigrants, an angry tribe) is left out; a mound has a treasure (22 to 36 hundred there), nothing or trinkets, each a third of the time (36, 24 and 40 of 100 there); the sum in ruins is drawn once, not as three dice"""
        x, y, _, n = self.units[i]
        what, v = self.rnd() % 9, self.land.at(x, y)
        if what == 1: what = self.rnd() % 3
        elif what == 0:
            if not (v & 32 or v < 24 and v & 7 == 1) or self.rumours & 56 == 56: return
            self.rumours += 8
        if what == 0: self.hoard(n, x, y, self.range(21, 40))
        elif what == 2: self.pay_in(n, 10 * self.range(3, 24))

    def rival_loots(self, n, v):
        """they burn a village (AMIGA, hunk 86: treasure as for the player)"""
        much = self.loot(natives.LEVEL[v['tribe']], v['flags'] & natives.CAPITAL, False)
        if much: self.hoard(n, v['x'], v['y'], much)

    def pay_in(self, n, gold):
        self.purse[n] = min(FULL, self.purse[n] + gold)

    def plunder(self, k, winner):
        """town k is about to change hands"""
        loser = self.cols[k][2]
        if loser == 5:                          # (the King: tools/revolution.py)
            return
        people = sum(c[3] for c in self.cols if c[2] == loser)
        has = min(FULL, self.gold) if loser == 0 else self.purse[loser]
        n = self.cols[k][3] * has // (people + 1)
        if loser == 0: self.gold -= n
        else: self.purse[loser] -= n
        if winner == 0: self.gold += n
        elif winner < 4: self.pay_in(winner, n)

    def sell_surplus(self, t, n):
        made = 0
        for g in TRADE:
            over = t.stock(g) - (100 if g == ec.MUSKETS else RAW)
            if over > 0:
                ec.put16(t.r, ec.R_GOODS + 2 * g, t.stock(g) - over)
                made += over * self.bid(g)
        self.pay_in(n, made * (75 - min(self.turn >> 2, 50)) // 100)

    def town(self, k):
        c = self.cols[k]
        town = Town(self.land, c[0], c[1], self.recs[k], False)
        town.hard = self.hard
        return town

    def settle(self, k, who):
        self.town(k).join(who, self.free(k))
        return True

    def improve_land(self, t, n):
        """PORT: their pioneers are not shown: every 8 turns a town with 20 tools, or whose power has 1000 gold and pays 100 of it, plows one of the fields that it works (sugar, tobacco, cotton, food), or builds a road there (the rest)"""
        for d in range(8):
            i = t.r[ec.R_FIELD + d]
            if i == ec.NOBODY or t.job(i) == ec.FISHERMAN: continue
            x, y = t.x + ec.DIRS[d][0], t.y + ec.DIRS[d][1]
            at, plow = y * self.land.w + x, t.job(i) < 4
            if plow and 8 <= ec.terrain_row(self.land.at(x, y)) < 16 or self.land.bit(self.land.plow if plow else self.land.road, x, y): continue
            (self.land.plow if plow else self.land.road)[at >> 3] |= 1 << (at & 7)
            if not plow: self.world.m[at] |= 8
            if t.stock(ec.TOOLS) >= 20: ec.put16(t.r, ec.R_GOODS + 2 * ec.TOOLS, t.stock(ec.TOOLS) - 20)
            else: self.purse[n] -= 100
            return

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
                if t.stock(ec.TOOLS) >= 20 or self.purse[c[2]] >= PIONEERS: self.improve_land(t, c[2])
            t.turn(lambda kind: t.pop() < LIMIT and self.settle(k, ec.NO_SPECIALTY), self.rnd)
            gain[c[2]] += t.net(ec.CROSSES)
            if (self.turn + k) & 15 == 8:
                self.sell_surplus(t, c[2])
            pop, muskets = t.pop(), t.stock(ec.MUSKETS)
            if pop >= 3:
                cost = 50 * self.price[ec.MUSKETS] + 50
                if (self.turn + k) & 15 == 0 and muskets < 50 and self.purse[c[2]] >= cost:
                    muskets += 50
                    self.purse[c[2]] -= cost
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
            hired = self.turn & 7 == n and self.purse[n] >= RICH
            enough = 2 * (people + sum(u[3] == n for u in self.units)) + 8
            if self.power_of(n) == 0: enough = enough * 2 // 3                      # (England)
            if not hired and self.pilgrims[n] <= enough:
                continue
            if not hired:
                self.pilgrims[n] = 0
            at = self.rnd() % len(self.cols)
            for _ in self.cols:
                if self.cols[at][2] == n and self.cols[at][3] < LIMIT:
                    self.settle(at, ec.NO_SPECIALTY)
                    self.cols[at][3] += 1
                    if hired:
                        self.purse[n] -= HIRE
                    break
                at = (at + 1) % len(self.cols)
