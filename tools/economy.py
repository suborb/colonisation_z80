#!/usr/bin/env python3
"""The colony economy: the Python reference that src/economy.c is tested against (tools/economy_check.py, tools/game_check.py).

Sources, by tag:
  TABLE    the Amiga game's own tables (build/rules.json, from NamesENG.txt)
  SAVE     verified on the saved games
  WINDOWS  the rules of the Windows version, read (not copied) from the OpenCol decompilation, https://github.com/OpenCol/win-port.  The Amiga program itself has not been
           read, so where the two versions differ these may be wrong for the Amiga.
  GUIDE    "Colonization: The Official Strategy Guide", pp. 49-50, and tests by players, as told at https://civilization.fandom.com/wiki/Education_(Col)
  PORT     this port's own choice

A colony is a 128 byte record (RECORD below), the same bytes the game keeps, so the two can be compared exactly."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RULES = json.loads((ROOT / 'build/rules.json').read_text())

# --- the record.  tools/mkdata.py makes the first ones from the save
SIZE = 128
R_BLD, R_ITEM, R_WAREHOUSES, R_HAMMERS, R_BELLS, R_GOODS, R_FOLK, R_POP, R_STATUS, R_FIELD, R_BELLS_CAP, R_CUSTOM, R_TEACH = 0, 6, 7, 8, 10, 12, 44, 108, 109, 110, 118, 120, 122
# R_BLD 6 bytes, bit n = building n; R_ITEM what is being built: 0-41 a building, 42-48 unit types 11-17, 255 nothing; R_HAMMERS, R_BELLS, R_BELLS_CAP u16;
# R_GOODS 16 u16; R_FOLK 32 pairs (job, specialty); R_FIELD the colonist on each of the 8 squares in the order of DIRS, 255 none; R_CUSTOM u16, a bit for each good the custom house sells;
# R_TEACH the turns each of up to three teachers has taught, in the order of the colonists
ST_MAJORITY, ST_UNANIMOUS = 1, 2        # Sons of Liberty have reached 50%, 100%
NOBODY = NOTHING = 255

FOOD, SUGAR, TOBACCO, COTTON, FURS, LUMBER, ORE, SILVER, HORSES, RUM, CIGARS, CLOTH, COATS, TRADE, TOOLS, MUSKETS, HAMMERS, CROSSES, BELLS = range(19)
FARMER, LUMBERJACK, SILVER_MINER, FISHERMAN = 0, 5, 7, 8                   # jobs 0-7 make good 0-7, 8 makes food; 9-17 work indoors
DISTILLER, CARPENTER, BLACKSMITH, GUNSMITH, PREACHER, STATESMAN, TEACHER, IDLE = 9, 13, 14, 15, 16, 17, 18, 19
SERVANT, CRIMINAL, CONVERT, NO_SPECIALTY = 25, 26, 27, 28

FOOD_PER_COLONIST = 2           # TABLE (Pedia CARGO0)
GROWTH_FOOD = 200               # WINDOWS: a new colonist (a unit, outside the colony) at this much food, which is used up
MAX_COLONISTS = 32              # SAVE (32 slots)
MAX_IN_BUILDING = 3             # SAVE (never more in 387 colonies)
DIFFICULTY = 2                  # SAVE: Colony04.sav is played at Conquistador
DIRS = [(0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)]      # N NE E SE S SW W NW

# --- the terrain rows: 0-7 open, 8-15 forested, 16 arctic, 17 ocean, 18 sea lane, 19 mountains, 20 hills.  TABLE: the last 9 numbers of a row, by field job
TERRAIN = RULES['UNFORESTED'] + RULES['FORESTED'] + RULES['OTHER']
YIELD = [r[5:14] for r in TERRAIN]
ARCTIC, OCEAN, LANE, MOUNTAINS, HILLS = range(16, 21)


def terrain_row(v):
    k, feat = v & 31, v >> 5
    if k >= 24:
        return min(ARCTIC + k - 24, LANE)
    if feat == 5:
        return MOUNTAINS
    if feat in (1, 3):
        return HILLS
    return k & 15


# --- prime resources, numbered as in tools/terrain.py (0 none).  WINDOWS: what each adds to a field job (doubled for an expert), -1 = the yield is doubled
import terrain as _t
BONUS = [[0] * 9 for _ in range(15)]                              # (14: a lost city, no use to a farmer)
for _res, _job, _n in ((_t.RES_OASIS, 0, 2), (_t.RES_WHEAT, 0, 2), (_t.RES_GAME, 0, 2), (_t.RES_GAME, 4, 2), (_t.RES_BEAVER, 4, 3), (_t.RES_COTTON, 3, -1), (_t.RES_TOBACCO, 2, -1), (_t.RES_SUGAR, 1, -1),
                       (_t.RES_TIMBER, 5, 2), (_t.RES_MINERALS, 6, 3), (_t.RES_ORE, 6, 2), (_t.RES_MINERALS, 7, 1), (_t.RES_SILVER, 7, 2), (_t.RES_FISH, 8, 3)):
    BONUS[_res][_job] = _n

# --- buildings
FAMILY = [(0, 1, 2), (3, 4, 5), (6, 7, 8), (9, 10, 11, 30, 31), (12, 13, 14), (15, 16), (17,), (18,), (19, 20), (21, 22, 23), (24, 25, 26), (27, 28, 29), (32, 33, 34),
          (35, 36), (37, 38), (39, 40, 41)]
PREV = [NOTHING] * 42
for _f in FAMILY:
    for _a, _b in zip(_f, _f[1:]):
        PREV[_b] = _a
DOCKS, DRYDOCK, SHIPYARD, WAREHOUSE, EXPANSION, STABLE, PRESS, NEWSPAPER, MILL, CHURCH, CATHEDRAL, ARMORY = 6, 7, 8, 15, 16, 17, 19, 20, 36, 37, 38, 3
JOB_BUILDING = {9: 27, 10: 24, 11: 21, 12: 32, 13: 35, 14: 39, 15: 3, 16: 37, 17: 9, 18: 12}
SCHOOL, FREE = 12, (NO_SPECIALTY, IDLE)                        # (both numbers mean a free colonist)
TEACH_LEVEL = [j['col2'] for j in RULES['JOB'][:28]] + [4]      # TABLE: the school a trade needs: 1 schoolhouse, 2 college, 3 university, 4 none
ON_THE_JOB = range(SUGAR, FURS + 1)                             # GUIDE: only these are learned in the fields
NEVER = 255
# WINDOWS: the later town halls and the capitol cannot be built; the factories, the arsenal and the iron works need Adam Smith and the custom house Peter Stuyvesant
SMITH, STUYVESANT, HUDSON, LA_SALLE, JEFFERSON, PAINE, BOLIVAR, PENN = 0, 3, 8, 9, 15, 17, 18, 21                  # (the fathers are in tools/congress.py)
CUSTOM_HOUSE = 18
NEEDS_FATHER = {**{b: SMITH for b in (5, 23, 26, 29, 34, 41)}, CUSTOM_HOUSE: STUYVESANT}
CUSTOM_GOODS = 0x1ede           # what a new custom house sells: sugar to furs, ore, silver, rum to coats.  WINDOWS; SAVE: the word at 138 of 202 colony records
MIN_POP = [NEVER if i in (10, 11, 30, 31) else b['colonists'] for i, b in enumerate(RULES['BUILDING'])]        # TABLE
NITEMS = 49
UNIT_ITEM = 42                  # items 42-48 are unit types 11-17: artillery, wagon train, caravel ... frigate


def item_cost(item):
    """(hammers, tools).  TABLE; WINDOWS for what the columns mean: a building's tools x10; a unit's col7 x32 hammers (at least 39) and col8 x10 tools"""
    if item < UNIT_ITEM:
        b = RULES['BUILDING'][item]
        return b['hammers'], b['tools'] * 10
    u = RULES['UNIT'][item - UNIT_ITEM + 11]
    return max(39, u['col7'] * 32), u['col8'] * 10


# WINDOWS: what a unit that settles in a colony hands in, by unit type 0-5 (colonist, soldier, pioneer, missionary, dragoon, scout): (muskets, horses, tools)
KIT = [(0, 0, 0), (50, 0, 0), (0, 0, 100), (0, 0, 0), (50, 50, 0), (0, 50, 0)]

INPUT = {RUM: SUGAR, CIGARS: TOBACCO, CLOTH: COTTON, COATS: FURS, TOOLS: ORE, MUSKETS: TOOLS, HAMMERS: LUMBER, HORSES: HORSES}         # what is short when a good is not made


def u16(r, o): return r[o] | r[o + 1] << 8
def put16(r, o, v): r[o], r[o + 1] = v & 255, v >> 8 & 255
def half(n): return n >> 1


class Land:
    """what the economy needs of the map: the terrain bytes, the resource numbers, the roads and plowed squares and the navigable ocean"""
    def __init__(self, terrain, resource, road, ocean, plow=None, w=58, h=72):
        self.t, self.res, self.road, self.ocean, self.w, self.h = terrain, resource, road, ocean, w, h
        self.plow = plow or bytes((w * h + 7) // 8)

    def at(self, x, y): return self.t[y * self.w + x]
    def resource(self, x, y): i = y * self.w + x; return self.res[i >> 1] >> (4 * (i & 1)) & 15
    def bit(self, m, x, y): i = y * self.w + x; return m[i >> 3] >> (i & 7) & 1
    def is_water(self, x, y): return 0 <= x < self.w and 0 <= y < self.h and self.at(x, y) & 31 in (25, 26)
    def coastal(self, x, y): return any(0 <= x + a < self.w and 0 <= y + b < self.h and self.bit(self.ocean, x + a, y + b) for a, b in DIRS)


class Colony:
    """the rules, applied to one record"""
    hard = DIFFICULTY

    def __init__(self, land, x, y, rec, human=True, fathers=0, tax=0):
        self.land, self.x, self.y, self.r, self.human = land, x, y, rec, human
        self.fathers, self.tax = fathers if human else 0, tax

    def father(self, f): return self.fathers >> f & 1

    # --- the record
    def has(self, b): return self.r[b >> 3] >> (b & 7) & 1
    def pop(self): return self.r[R_POP]
    def job(self, i): return self.r[R_FOLK + 2 * i]
    def spec(self, i): return self.r[R_FOLK + 2 * i + 1]
    def stock(self, g): return u16(self.r, R_GOODS + 2 * g)
    def level(self, first): return sum(self.has(b) for b in range(first, first + 3))     # only for the three-tier shops
    def cap(self): return 100 + 100 * self.r[R_WAREHOUSES]                                # TABLE (Pedia BUILDING15/16)
    def sons(self):                                                                       # WINDOWS
        cap = u16(self.r, R_BELLS_CAP)
        return min(100, (u16(self.r, R_BELLS) * 100 // cap if cap else 0) + 20 * self.father(BOLIVAR))

    def morale(self):
        """WINDOWS: +1 for a rebel majority and +1 more for unanimity, less 1 for every 10 Tories, less the difficulty (only a human player's colony minds its Tories)"""
        tories = (self.pop() * (100 - self.sons()) + 50) // 100 if self.human else 0
        st = self.r[R_STATUS]
        return (st & 1) + (st >> 1 & 1) - tories // (10 - self.hard)

    # --- what is made
    def field_yield(self, d, job, spec):
        """AMIGA (hunk 84 +$1926, over the TABLE yields): what a colonist of specialty `spec` makes at field job `job` on the square in direction d"""
        x, y = self.x + DIRS[d][0], self.y + DIRS[d][1]
        v, res = self.land.at(x, y), self.land.resource(x, y)
        road, river, major = self.land.bit(self.land.road, x, y), v >> 6 & 1, v >> 6 == 3
        expert, food, morale = spec == job, job in (FARMER, FISHERMAN), self.morale()
        n = YIELD[terrain_row(v)][job]
        if n and job == FISHERMAN:                      # the open sea is poorer than the shore
            water = sum(self.land.is_water(x + a, y + b) for a, b in DIRS)
            n += -2 if water == 8 else -1 if water >= 6 else 1
        if n and job == FURS:
            n += road + river + major
        n = max(0, n)
        if n and morale > 0:
            n += morale
        if n and expert:
            n = n + 2 + max(0, morale) if food else n * 2
        bonus = BONUS[res][job]
        if bonus < 0:
            n *= 2
        elif not (res == _t.RES_FISH and n == 0):
            n += bonus * 2 if expert else bonus
        poor_silver = job == SILVER_MINER and res == 0
        if poor_silver and n:                           # silver off a deposit: 1, and only with a road or an expert
            n = 1 if road or expert else 0
        if job == LUMBERJACK:
            n *= 2
        if n and not poor_silver:
            step = 2 if job == LUMBERJACK or (expert and not food) else 1
            extra = step if job == FARMER else 0
            if road and job > COTTON:
                extra += step
            if job <= COTTON and self.land.bit(self.land.plow, x, y):
                extra += step
            if river:
                extra += step
                if major and extra == step:
                    extra += step
            n += extra
        if job == FISHERMAN and not self.has(DOCKS):
            n = 0
        if job == FURS and self.father(HUDSON):
            n *= 2
        if n and spec == CONVERT and job in (0, 1, 2, 3, 4, 8):
            n += 1
        if n and morale < 0:
            n = max(0, n + morale)
        return n

    def indoor_yield(self, job, spec):
        """WINDOWS: what a colonist makes at an indoor job, before any shortage of its raw material"""
        rate = 1 if spec in (CRIMINAL, CONVERT) else 2 if spec == SERVANT else 3
        expert, m = spec == job, self.morale()
        if job in (CARPENTER, PREACHER):
            n = (6 if expert else rate) + m
            if self.has(MILL if job == CARPENTER else CATHEDRAL):
                n *= 2
            if job == PREACHER and self.father(PENN):
                n += half(n)
        elif job == STATESMAN:
            n = (rate + m) * (2 if expert else 1)
        elif DISTILLER <= job <= GUNSMITH:
            n, level = rate + m, self.level(JOB_BUILDING[job])
            if level > 1:
                n += rate
            if level > 2:
                n += half(n)
            if expert:
                n *= 2
        else:
            return 0
        return max(0, n)

    def worker_yield(self, i):
        """(what colonist i makes, how much)"""
        job = self.job(i)
        if job <= FISHERMAN:
            d = self.r.index(i, R_FIELD, R_FIELD + 8) - R_FIELD if i in self.r[R_FIELD:R_FIELD + 8] else None
            return (FOOD if job == FISHERMAN else job), 0 if d is None else self.field_yield(d, job, self.spec(i))
        good = {CARPENTER: HAMMERS, PREACHER: CROSSES, STATESMAN: BELLS}.get(job, job)
        return (good, self.indoor_yield(job, self.spec(i))) if job <= STATESMAN else (FOOD, 0)

    def compute(self):
        """WINDOWS: self.prod (19 goods made, as if no raw material ran short), self.used and self.short (raw material wanted but not there)"""
        p, used, short = [0] * 19, [0] * 16, [0] * 16
        self.prod, self.used, self.short = p, used, short
        # the town's own square works itself: food, and the best of the other goods except lumber; more of both at the easy levels
        # (AMIGA, hunk 84 +$1F98: 2 food and 1 of the other at Discoverer, 1 food at Explorer, for every power's towns)
        v, res = self.land.at(self.x, self.y), self.land.resource(self.x, self.y)
        row, st = terrain_row(v), self.r[R_STATUS]
        town = (st & 1) + (st >> 1 & 1)
        food = 0 if row == ARCTIC else 1 if row in (1, 9) else 2 if row in (MOUNTAINS, HILLS) or 8 <= row < 16 else 3
        p[FOOD] = food + (2 if res in (_t.RES_OASIS, _t.RES_WHEAT, _t.RES_GAME) else 0) + max(0, 2 - self.hard) + town + self.land.bit(self.land.plow, self.x, self.y)
        best, kind = 0, 0
        for g in range(1, 8):
            if g == LUMBER:
                continue
            n = YIELD[row][g]
            n = n * 2 if BONUS[res][g] < 0 else n + BONUS[res][g]
            if n > best:
                best, kind = n, g
        if best:
            best += (v >> 6 & 1) + (v >> 6 == 3) + (self.hard == 0) + town
            p[kind] += best
        self.square = [(n, g) for n, g in ((p[FOOD], FOOD), (best, kind)) if n]     # (for the town's screen)
        for i in range(self.pop()):
            good, n = self.worker_yield(i)
            p[good] += n
        p[CROSSES] += 1 + self.has(CHURCH) + self.has(CATHEDRAL)
        p[BELLS] += 1
        if self.father(JEFFERSON):
            p[BELLS] += half(p[BELLS])
        if self.father(PAINE):
            p[BELLS] += self.tax * p[BELLS] // 100
        if self.has(NEWSPAPER):
            p[BELLS] *= 2
        elif self.has(PRESS):
            p[BELLS] += half(p[BELLS])
        # horses breed on half the spare food
        horses, eat = self.stock(HORSES), FOOD_PER_COLONIST * self.pop()
        breed = 0
        if horses >= 2:
            step = 25 if self.has(STABLE) else 50
            breed = (horses + step - 1) // step * 2
        feed = min(breed, half(max(0, p[FOOD] - eat) + 1), max(0, self.cap() - horses))
        p[HORSES] += breed
        short[HORSES] = breed - feed

        def use(raw, n):
            used[raw] = n
            made = p[raw] - (short[ORE] if raw == TOOLS else 0)
            short[raw] = max(0, n - made - self.stock(raw))
        def factory(raw, good, first):                  # a factory makes half as much again from the same raw material
            use(raw, p[good] * 2 // 3 if self.level(first) > 2 else p[good])
        use(FOOD, eat + feed)
        use(LUMBER, p[HAMMERS])
        factory(ORE, TOOLS, 39)
        factory(TOBACCO, CIGARS, 24)
        factory(COTTON, CLOTH, 21)
        factory(FURS, COATS, 32)
        factory(SUGAR, RUM, 27)
        use(TOOLS, p[MUSKETS])

    def net(self, g):
        """the change in good g this turn (or the hammers, crosses, bells made)"""
        n = self.prod[g] - (self.used[g] if g < 16 else 0)
        return n - self.short[INPUT[g]] if g in INPUT else n

    # --- building
    def eligible(self, item):
        """WINDOWS: may the colony start on this?"""
        if item >= UNIT_ITEM:
            t = item - UNIT_ITEM + 11
            return bool(self.has(ARMORY) if t == 11 else 1 if t == 12 else self.has(SHIPYARD))
        if self.has(item) or MIN_POP[item] == NEVER or self.pop() < MIN_POP[item] or (PREV[item] != NOTHING and not self.has(PREV[item])):
            return False
        if item in NEEDS_FATHER and not self.father(NEEDS_FATHER[item]):
            return False
        return item not in (DOCKS, DRYDOCK) or self.land.coastal(self.x, self.y)

    # --- a turn.  Returns the events as (kind, argument); make_unit(type) puts a new unit in the colony and says whether there was room, rnd() is the game's generator,
    # sell(good, tons) sells in Europe
    def turn(self, make_unit, rnd, sell=lambda good, tons: None):
        r, events = self.r, []
        self.compute()
        had_food = self.stock(FOOD)
        self.told, hundreds = [], [self.stock(g) // 100 for g in range(16)]          # what else he hears of (the news, not the status line): (kind, of what, how much)
        for g in range(16):
            put16(r, R_GOODS + 2 * g, max(0, self.stock(g) + self.net(g) + (0 if self.human or g else self.hard // 2)))        # WINDOWS, SAVE: the computer's towns get some food
            if self.human and self.has(CUSTOM_HOUSE) and u16(r, R_CUSTOM) >> g & 1 and self.stock(g) >= 100:          # WINDOWS: down to 50
                sell(g, self.stock(g) - 50)
                put16(r, R_GOODS + 2 * g, 50)
        # TABLE (hunk 93 of the Amiga's program, +$13BA to +$1728): food, and the raw materials of which there is nothing at all
        loss = -self.net(FOOD)
        if self.short[FOOD]:
            if had_food or self.pop() == 1: self.told.append(('NO_FOOD', 0, 0))
        elif loss > 0 and self.stock(FOOD) < 4 * loss: self.told.append(('LOW_FOOD', 0, min(255, self.stock(FOOD))))
        self.told += [('OUT_OF', g, 0) for g in (SUGAR, TOBACCO, COTTON, FURS, LUMBER, ORE, TOOLS) if self.short[g] and self.short[g] >= self.used[g]]
        self.dig_out(rnd, events)
        # liberty (WINDOWS): both counts fade by a 64th
        bells, cap, sons = u16(r, R_BELLS), u16(r, R_BELLS_CAP), self.sons()
        made = self.prod[BELLS]
        if self.pop() > made:
            made -= sons // 20
        cap = max(1, cap - (cap >> 6)) + 2 * self.pop()
        put16(r, R_BELLS_CAP, cap)
        put16(r, R_BELLS, min(cap, max(0, bells - (bells >> 6) + made)))
        was, sons, st = sons, self.sons(), r[R_STATUS]
        self.told_of_liberty(was, sons, st)
        if sons >= 50 and not st & ST_MAJORITY: st |= ST_MAJORITY
        elif sons >= 100 and not st & ST_UNANIMOUS: st |= ST_UNANIMOUS
        elif sons < 95 and st & ST_UNANIMOUS: st &= ~ST_UNANIMOUS
        elif sons < 50 and st & ST_MAJORITY: st &= ~ST_MAJORITY
        if self.human: st = st & ~4 | (4 if self.pop() * (100 - sons) // 100 >= 10 - self.hard else 0)      # TABLE (hunk 93 +$DFE): an inefficient government; only told
        r[R_STATUS] = st
        if self.stock(FOOD) >= GROWTH_FOOD and make_unit(0):
            put16(r, R_GOODS, self.stock(FOOD) - GROWTH_FOOD)
            events.append(('colonist', 0))
        if self.short[FOOD] > (0 if self.human else 2) and not had_food and self.pop() > 1:           # (PORT: the last colonist holds on; in the original the colony is abandoned)
            self.remove(rnd() % self.pop())
            events.append(('starved', 0))
        if self.human: self.learn(rnd, events)
        # construction (WINDOWS)
        put16(r, R_HAMMERS, u16(r, R_HAMMERS) + max(0, self.net(HAMMERS)))
        item = r[R_ITEM]
        if item < NITEMS:
            hammers, tools = item_cost(item)
            if u16(r, R_HAMMERS) >= hammers:
                if item < UNIT_ITEM and self.has(item):
                    r[R_ITEM] = NOTHING
                elif self.stock(TOOLS) < tools and self.human:            # (WINDOWS: the computer's towns are given them)
                    events.append(('tools', item))
                elif item < UNIT_ITEM or make_unit(item - UNIT_ITEM + 11):
                    put16(r, R_GOODS + 2 * TOOLS, max(0, self.stock(TOOLS) - tools))
                    put16(r, R_HAMMERS, 0)
                    if item < UNIT_ITEM:
                        r[item >> 3] |= 1 << (item & 7)
                        if item in (WAREHOUSE, EXPANSION):
                            r[R_WAREHOUSES] += 1
                        r[R_ITEM] = NOTHING                                 # (PORT: the original leaves the finished building there and complains next time)
                    events.append(('built', item))
        # what does not fit in the warehouse is thrown away; food is not limited (WINDOWS, less a rounding quirk that lets 1 ton over)
        for g in range(1, 16):
            if self.stock(g) > self.cap():
                put16(r, R_GOODS + 2 * g, self.cap())
        # TABLE (hunk 93 +$1BAA): another hundred tons; PORT: only of what is made to be sold, and not when the warehouse is full, which is told as well
        self.told += [('CARGO', g, 0) for g in (1, 2, 3, 4, 7, 9, 10, 11, 12) if self.stock(g) // 100 > hundreds[g] and self.stock(g) < self.cap()]
        if not self.human:
            self.told = []
            put16(r, R_GOODS, min(self.stock(FOOD), GROWTH_FOOD))                   # PORT
        return events

    def told_of_liberty(self, was, sons, st):
        """TABLE (hunk 93 +$C3C to +$EC2)"""
        kind = ('MAJORITY' if sons >= 50 and not st & 1 else 'ALL_REBELS' if sons >= 100 and not st & 2 else 'NOT_ALL' if sons < 95 and st & 2 else 'NO_MAJORITY' if sons < 50 and st & 1
                else 'SONS_UP' if sons // 10 > was // 10 else 'SONS_DOWN' if (sons + 4) // 10 < was // 10 else None)
        if kind: self.told.append((kind, sons, 0))
        limit = 10 - self.hard
        behind = self.pop() * (100 - sons) // 100 >= limit
        if behind != bool(st & 4): self.told.append(('INEFFICIENT' if behind else 'EFFICIENT', limit, 0))

    def dig_out(self, rnd, events):
        """MANUAL: silver, ore and mineral deposits are used up by mining.  SAVE: a silver mine is left as a depleted one, of the others nothing.  PORT: each turn 1 chance in 512 for each ton mined"""
        for d in range(8):
            i = self.r[R_FIELD + d]
            if i == NOBODY or self.job(i) not in (ORE, SILVER): continue
            x, y = self.x + DIRS[d][0], self.y + DIRS[d][1]
            res = self.land.resource(x, y)
            if res not in (_t.RES_MINERALS, _t.RES_SILVER, _t.RES_ORE) or rnd() >= self.field_yield(d, self.job(i), self.spec(i)) or rnd() & 1: continue
            at = y * self.land.w + x
            shift = 4 * (at & 1)
            self.land.res[at >> 1] = self.land.res[at >> 1] & 0xF0 >> shift | (_t.RES_DEPLETED if res == _t.RES_SILVER else 0) << shift
            events.append(('depleted', 0))

    # --- schools
    def school(self): return self.level(SCHOOL)

    def learn(self, rnd, events):
        """GUIDE: a teacher needs 4, 6 or 8 turns on end, by the level of his trade; then the first criminal, servant or free colonist of the town becomes a servant, free, or learns the trade (TABLE: @TRAIN...).
        PORT: when there is nobody he starts again.  GUIDE: planters and trappers may pick up their trade in the fields, criminals and servants under 1 time in 100 a turn, and all less often when there is
        already such an expert somewhere; PORT: 1 in 50 or so for the others, and half as often"""
        r, n = self.r, 0
        for i in range(self.pop()):
            if self.job(i) != TEACHER: continue
            level = TEACH_LEVEL[self.spec(i)]
            if n < self.school() and level <= self.school():
                r[R_TEACH + n] += 1
                if r[R_TEACH + n] >= 2 + 2 * level:
                    r[R_TEACH + n] = 0
                    j = next((j for j in range(self.pop()) if self.spec(j) in (CRIMINAL, SERVANT, *FREE)), None)
                    if j is None: events.append(('no pupil', 0))
                    else:
                        now = SERVANT if self.spec(j) == CRIMINAL else NO_SPECIALTY if self.spec(j) == SERVANT else self.spec(i)
                        r[R_FOLK + 2 * j + 1] = now
                        events.append(('taught', now))
            n += 1
        for i in range(self.pop()):
            job, spec = self.job(i), self.spec(i)
            if job not in ON_THE_JOB or spec not in (CRIMINAL, SERVANT, *FREE): continue
            if (rnd() % 50 != 49) if spec in FREE else rnd() != 255: continue
            if self.expert(job) and rnd() & 1: continue
            r[R_FOLK + 2 * i + 1] = job
            events.append(('taught', job))

    def expert(self, job): return any(self.spec(i) == job for i in range(self.pop()))       # (tools/game_ref.py: anywhere)

    def teaching(self, i):
        """which of the teachers he is"""
        return sum(self.job(j) == TEACHER for j in range(i))

    def turns_left(self, i): return 2 + 2 * TEACH_LEVEL[self.spec(i)] - self.r[R_TEACH + self.teaching(i)]

    def may_teach(self, i):
        """TABLE (@NOTEACHER, @NEEDCOLLEGE, @NEEDUNIVERSITY, @SCHOOL1, @COLLEGE2, @UNIV3)"""
        return TEACH_LEVEL[self.spec(i)] <= self.school() and self.count(TEACHER) < self.school()

    def clear_trade(self, i):
        """MANUAL ("Clear Specialty"): he is a free colonist again"""
        if self.spec(i) < SERVANT and self.spec(i) != IDLE:
            if self.job(i) == TEACHER:
                self.leave_field(i)
                self.r[R_FOLK + 2 * i] = IDLE
            self.r[R_FOLK + 2 * i + 1] = NO_SPECIALTY

    def may_leave(self):
        """MANUAL: with a stockade no town may fall below 3.  The last colonist: tools/game_ref.py abandon"""
        return self.pop() > (3 if self.level(0) else 1)

    # --- people
    def remove(self, i):
        self.leave_field(i)
        r, pop = self.r, self.pop()
        for j in range(i, pop - 1):
            r[R_FOLK + 2 * j:R_FOLK + 2 * j + 2] = r[R_FOLK + 2 * j + 2:R_FOLK + 2 * j + 4]
        r[R_FOLK + 2 * pop - 2:R_FOLK + 2 * pop] = bytes(2)
        for d in range(R_FIELD, R_FIELD + 8):
            if r[d] != NOBODY:
                if r[d] == i: r[d] = NOBODY
                elif r[d] > i: r[d] -= 1
        r[R_POP] = pop - 1
        put16(r, R_BELLS_CAP, max(0, u16(r, R_BELLS_CAP) - 100))

    def leave_field(self, i):
        if self.job(i) == TEACHER:                              # his turns are lost, and those of the teachers after him move up
            n = self.teaching(i)
            if n < 3: self.r[R_TEACH + n:R_TEACH + 3] = self.r[R_TEACH + n + 1:R_TEACH + 3] + bytes(1)
            self.r[R_FOLK + 2 * i] = IDLE
        for d in range(R_FIELD, R_FIELD + 8):
            if self.r[d] == i:
                self.r[d] = NOBODY

    def best_job(self, d, spec, jobs):
        """(yield, job) of the best of these field jobs on a square, the first at a tie"""
        return max(((self.field_yield(d, j, spec), -j) for j in jobs), key=lambda t: t)

    def place(self, i, free):
        """PORT: a newcomer takes the free square with the most food, else a seat in the town hall, else idles.  free(d) says whether a square may be worked"""
        self.leave_field(i)
        best, where, job = 0, None, IDLE
        for d in range(8):
            if self.r[R_FIELD + d] == NOBODY and free(d) and not self.claimed(d):
                for j in (FARMER, FISHERMAN):
                    n = self.field_yield(d, j, self.spec(i))
                    if n > best:
                        best, where, job = n, d, j
        self.r[R_FOLK + 2 * i] = IDLE
        if where is not None:
            self.r[R_FIELD + where] = i
        elif self.count(STATESMAN) < MAX_IN_BUILDING:
            job = STATESMAN
        self.r[R_FOLK + 2 * i] = job

    def count(self, job): return sum(self.job(i) == job for i in range(self.pop()))

    def hand_in(self, unit, tools_used=0):
        for g, n in zip((MUSKETS, HORSES, TOOLS), KIT[unit]):
            put16(self.r, R_GOODS + 2 * g, self.stock(g) + n - (tools_used if g == TOOLS else 0))

    def join(self, spec, free, unit=0, tools_used=0):
        """a unit of type `unit` settles in the colony, with what he carries."""
        i = self.pop()
        self.hand_in(unit, tools_used)
        self.r[R_POP] += 1
        self.r[R_FOLK + 2 * i], self.r[R_FOLK + 2 * i + 1] = IDLE, spec
        put16(self.r, R_BELLS_CAP, u16(self.r, R_BELLS_CAP) + 100)                    # WINDOWS (SAVE: 200 for a colony of one)
        self.place(i, free)
        if self.pop() >= 3 and self.father(LA_SALLE):
            self.r[0] |= 1                                                             # (building 0: the stockade)

    # --- the player's orders on the colony screen (PORT)
    def claimed(self, d): return False          # (tools/game_ref.py: is it the natives' land?)

    def would_field(self, i, d, free): return self.r[R_FIELD + d] == NOBODY and free(d) and bool(self.best_job(d, self.spec(i), range(9))[0])

    def order_field(self, i, d, free):
        """colonist i to the square in direction d; if he is there already, on to the next crop that grows there"""
        r = self.r
        if r[R_FIELD + d] == i:
            for n in range(1, 9):
                j = (self.job(i) + n) % 9
                if self.field_yield(d, j, self.spec(i)):
                    r[R_FOLK + 2 * i] = j
                    return
        elif r[R_FIELD + d] == NOBODY and free(d):
            n, neg = self.best_job(d, self.spec(i), range(9))
            if not n:
                return
            job = self.job(i)
            if job > FISHERMAN or not self.field_yield(d, job, self.spec(i)):
                job = -neg
            self.leave_field(i)
            r[R_FIELD + d], r[R_FOLK + 2 * i] = i, job

    def order_indoors(self, i):
        """colonist i to the next indoor job that has its building and a place"""
        job = max(self.job(i), FISHERMAN)
        for _ in range(DISTILLER, IDLE):
            job = job + 1 if job < TEACHER else DISTILLER
            if job != self.job(i) and (self.may_teach(i) if job == TEACHER else self.has(JOB_BUILDING[job]) and self.count(job) < MAX_IN_BUILDING):
                self.leave_field(i)
                if job == TEACHER:
                    n = self.teaching(i)
                    self.r[R_TEACH + n:R_TEACH + 3] = bytes(1) + self.r[R_TEACH + n:R_TEACH + 2]
                self.r[R_FOLK + 2 * i] = job
                return

    def order_build(self):
        item = self.r[R_ITEM] if self.r[R_ITEM] < NITEMS else NITEMS - 1
        for _ in range(NITEMS):
            item = (item + 1) % NITEMS
            if self.eligible(item):
                self.r[R_ITEM] = item
                return


def new_record(coastal):
    """a colony just founded, with nobody in it yet.  SAVE: the seven starting buildings; WINDOWS: the docks (on the coast) or a warehouse is the first thing it builds"""
    r = bytearray(SIZE)
    for b in (9, 21, 24, 27, 32, 35, 39):
        r[b >> 3] |= 1 << (b & 7)
    r[R_ITEM] = DOCKS if coastal else WAREHOUSE
    r[R_FIELD:R_FIELD + 8] = bytes([NOBODY] * 8)
    put16(r, R_BELLS_CAP, 100)
    put16(r, R_CUSTOM, CUSTOM_GOODS)
    return r


def record_from_save(c):
    """the record of a colony in a saved game: c is its 202 bytes"""
    r = bytearray(SIZE)
    pop = min(c[31], MAX_COLONISTS)
    r[0:6] = c[132:138]
    r[R_ITEM], r[R_WAREHOUSES] = c[148], c[149]
    r[R_CUSTOM:R_CUSTOM + 2] = c[138:140]
    r[R_HAMMERS:R_HAMMERS + 2] = c[146:148]
    r[R_GOODS:R_GOODS + 32] = c[154:186]
    for i in range(pop):
        r[R_FOLK + 2 * i], r[R_FOLK + 2 * i + 1] = c[32 + i], c[64 + i]
    r[R_POP] = pop
    r[R_STATUS] = (1 if c[28] & 4 else 0) | (2 if c[28] & 2 else 0)
    import sav
    for k, d in enumerate(sav.WORKED_DIRS):
        r[R_FIELD + DIRS.index(d)] = c[112 + k]
    put16(r, R_BELLS, min(65535, int.from_bytes(c[194:198], 'little')))
    put16(r, R_BELLS_CAP, min(65535, int.from_bytes(c[198:202], 'little')))
    return r
