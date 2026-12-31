#!/usr/bin/env python3
"""The natives: visits to their villages (trade, learning, the chief, missions), how angry a tribe is, and what braves bring to the player's towns.  The Python reference that
src/natives.c is tested against.  Tags as in tools/economy.py.  Only what they think of the player (England) is kept.

SAVE: a village is 18 bytes: x, y, 4 + tribe, flags (2 has taught, 4 capital, 8 the chief has spoken), size, mission (power + 16 for an expert, 255 none), growth, the good last
refused, sold, bought (255 none), and what it holds against each power (4 i16).  A tribe is 78 bytes: level 2, muskets 7, herds 8, horses i16 10, silver i16 12, 16 goods' drift 14,
calm 54 (i8 each power), treaty 58 (0x20 met, 0x40 peace), anger 70 (i16 each power).  tools/save_pair_check.py: village_anger() gives the Amiga's own numbers for a turn.

`Natives` is a part of game_ref.Game.  Not in it: fighting, whose land it is, what the natives ask for and the other powers' missions (tools/tribes.py); nor Sepulveda,
who makes missions less welcome and conquered natives join: the second needs fighting."""
import sight
import struct
import tribes
import economy as ec
import woodcuts
import europe
import movement as mv
import sav

FATHERS = dict(coronado=6, pocahontas=16, brebeuf=22, las_casas=24)
EXPERT = 16
NONE = 255
TAUGHT, CAPITAL, SPOKE, PAID = 2, 4, 8, 16
ARMED = {1: 2, 4: 3, 5: 1, 7: 5, 9: 4}                           # who may demand tribute (MANUAL: soldiers, dragoons and scouts), and how much he frightens them
LEVEL = sav.TRIBE_LEVEL
LIVE, CHIEF, MISSION, TRADE = 1, 2, 3, 4                         # what a unit can do in a village: colonists and pioneers, scouts, missionaries, wagons and ships
WHAT = {0: LIVE, 2: LIVE, 5: CHIEF, 3: MISSION, 12: TRADE, **{t: TRADE for t in mv.SHIPS}}
# the visit's screens
GREET, HOLD, SELL, BUY_WHICH, BUY, SAID = range(1, 7)
# what they say at the end (`said`)
(NOT_MET, MAD_AT_SHIPS, NO_TRADE, NO_NEED, NO_MORE, HAGGLED, EMPTY, POOR, DONE, LEARN_MAD, LEARN_CRIMINAL, LEARN_CONVERT, LEARN_MASTER, LEARN_ALREADY, LEARN_SLOW, LEARNED,
 CHIEF_BORED, CHIEF_KILL, CHIEF_GUIDES, CHIEF_TALES, CHIEF_GIFT, MISSION_SAID) = range(22)       # (MISSION_SAID + 0-3: curious, cautious, offended, hostile)
TRIBUTE_PAID, TRIBUTE_POOR, TRIBUTE_LAUGH, TRIBUTE_NO = range(MISSION_SAID + 4, MISSION_SAID + 8)
WAGON_LOST, GRUDGED = MISSION_SAID + 8, MISSION_SAID + 9         # TABLE: @KILLWAGONS, @GRUDGEWAGONS      # TABLE: @EXTORTSTUFF, POOR, LAUGH and NO
SKILL_SCOUT, FISHERMAN = 22, 8
ATTACK = {1: 2, 4: 3, 6: 5, 7: 5, 8: 6, 9: 4, 11: 7}             # TABLE: the land units that frighten a village (more than 1)

# what an open square adds to sugar, tobacco, cotton, ore, food, cold and warm.  WINDOWS
OPEN_LAND = [(0, 0, 0, 2, 0, 3, 0), (0, 0, 0, 0, 0, 0, 4), (0, 0, 1, 0, 5, 2, 0), (0, 0, 4, 0, 3, 2, 0), (0, 4, 0, 0, 3, 0, 2), (4, 0, 0, 0, 3, 0, 2), (0, 2, 0, 1, 2, 0, 0), (2, 0, 0, 1, 2, 0, 0)]
# the words of the screen
PLACE = ['camp', 'village', 'city', 'city']
MOOD = ['They wave to you happily.', 'They frown at you.', 'Warriors eye you warily.', 'You hear war drums inside.']
VALUE = ['of poor quality', 'good', 'fine', 'excellent']
ACT = ['Live and learn among them', 'Speak with the chief', 'Found a mission', 'Trade with them', 'Demand tribute']
SAY = ['They do not know your people:', 'send somebody on foot first.', 'They are angry with you,', 'and will not trade with ships.', 'They are at war with you,', 'and will not trade.',
       'They have enough of that,', 'and need no more now.', 'You have asked too much for', 'that before: they want no more.', 'Their patience is at an end:', 'they will not trade for it.',
       'You have brought no goods,', 'so there is nothing to trade.', 'You do not have so much gold.', '', 'They thank you for the trade.', '', 'Your manners infuriate them:', 'they teach you nothing.',
       'They will not teach a criminal.', '', 'He was born here, and knows', 'all that they could teach him.', 'They only teach people who', 'have no trade yet.',
       'This village has already taught', 'what it knows to somebody.', 'He finds their ways difficult.', 'Perhaps another time.', 'They have taught him all', 'that they know.',
       'The chief is always pleased', 'to see travellers.', 'You have broken their taboos:', 'your scout is killed.', 'The chief sends guides:', 'your scout is now an expert.',
       'The chief tells tales of', 'the lands around.', 'The chief is glad to see you.', '', 'Your mission is founded.', 'They are curious.', 'Your mission is founded.', 'They are cautious.',
       'Your mission is founded.', 'They are offended.', 'Your mission is founded.', 'They are hostile.',
       'They bow before your weapons,', 'and will deliver:', 'They tremble before you, but', 'have nothing worthy to give.', 'They laugh at your threats:', 'do not try their patience.',
       'You have had your tribute:', 'they are not so foolish.']


def base_size(tribe, flags):
    """WINDOWS: what a village grows back to"""
    return (LEVEL[tribe] * 2 + 3) + (LEVEL[tribe] + 1 if flags & CAPITAL else 0)


def ours(v): return v['mission'] & 15 == 0                      # has the player a mission there?  (none is 255)


def factor(tension): return min(3, tension // 25)                # WINDOWS


def dist(dx, dy):                                                # WINDOWS
    dx, dy = abs(dx), abs(dy)
    return max(dx, dy) + min(dx, dy) // 2


def div(a, b):
    """C's division: towards zero"""
    return abs(a) // b * (1 if a >= 0 else -1)


def read_natives(d, info):
    o = sav.HDR_COLONY0 + info['colonies'] * sav.COLONY_SIZE
    units = [d[o + k * sav.UNIT_SIZE:o + (k + 1) * sav.UNIT_SIZE] for k in range(info['units'])]
    o += info['units'] * sav.UNIT_SIZE + sav.POWERS_SIZE
    vil = [d[o + k * sav.VILLAGE_SIZE:o + (k + 1) * sav.VILLAGE_SIZE] for k in range(info['villages'])]
    o += info['villages'] * sav.VILLAGE_SIZE
    tribe = [d[o + k * 78:o + (k + 1) * 78] for k in range(8)]
    i16 = lambda r, at: struct.unpack_from('<h', r, at)[0]
    _, layers = sav.layers(d, info)
    return dict(
        village=[dict(x=v[0], y=v[1], tribe=v[2] - 4, flags=v[3] & (TAUGHT | CAPITAL | SPOKE), size=v[4], mission=v[5] if v[5] & 15 < 4 else NONE, growth=v[6], refused=v[7], sold=v[8],
                      bought=v[9], anger=i16(v, 10)) for v in vil],
        tribe=[dict(muskets=t[7], herds=t[8], horses=i16(t, 10), silver=i16(t, 12), drift=list(struct.unpack_from('<16h', t, 14)), calm=struct.unpack_from('b', t, 54)[0],
                    met=int(t[58] & 0x40 != 0), anger=i16(t, 70)) for t in tribe],
        region=bytes(b & 15 for b in layers[2]),
        home=[u[6] for u in units if u[0] < sav.W and u[1] < sav.H and u[3] & 15 >= 4])


class Natives:
    def natives_start(self, s):
        self.village, self.tribe, self.region = [dict(v) for v in s['village']], [dict(t, drift=t['drift'][:]) for t in s['tribe']], s['region']
        self.count = [sum(v['tribe'] == t for v in self.village) for t in range(8)]
        home = iter(s['home'])
        for i, u in enumerate(self.units):                      # a brave's `spec` is the village he is from
            if u[3] == 4:
                self.spec[i] = next(home)
        self.visit = 0                                          # the player's unit is in a village: which screen (GREET ... SAID)
        self.nat = dict(unit=0, v=0, pick=0, n=0, hold=0, price=0, limit=0, good=0, tons=0, kind=0, round=0, mood=0, discount=0, said=0, arg=0)
        self.offer = [0, 0, 0]                                  # what they sell: three goods
        self.wants = [0, 0, 0]                                  # what they need most

    def range(self, a, b):
        """a to b, both included"""
        n = b - a + 1
        return a + (self.rnd() % n if n <= 256 else (self.rnd() << 8 | self.rnd()) % n)

    # --- what a village has and needs
    def supply(self, v):
        """WINDOWS: (sell, buy), a number for each good, from the squares within 2 that no colony uses (PORT: the original looks for those on the wrong side of the village)"""
        t = self.tribe[v['tribe']]
        level, used = LEVEL[v['tribe']], set()
        for k, c in enumerate(self.cols):
            if abs(c[0] - v['x']) <= 3 and abs(c[1] - v['y']) <= 3:
                used.add((c[0], c[1]))
                used |= {(c[0] + dx, c[1] + dy) for d, (dx, dy) in enumerate(mv.DIRS) if self.recs[k][ec.R_FIELD + d] != ec.NOBODY}
        mountains = hills = cold_forest = deep = cold = warm = food = sugar = sea = cotton = tobacco = ore = 0
        for y in range(v['y'] - 2, v['y'] + 3):
            for x in range(v['x'] - 2, v['x'] + 3):
                if not (1 <= x < mv.W and 1 <= y < mv.H) or (x, y) in used:
                    continue
                r = ec.terrain_row(self.terrain[y * mv.W + x])
                if r == ec.MOUNTAINS: mountains += 1
                elif r == ec.HILLS: hills += 1
                elif r == ec.ARCTIC: cold += 4
                elif r in (ec.OCEAN, ec.LANE):
                    sea += level + 1
                    while sea >= 3:
                        food += 2
                        sea -= 3
                elif r >= 8:
                    food += 1
                    if r >= 11:
                        deep += 1
                        warm += 1
                        sugar += 2 * (r == 13)
                        tobacco += 2 * (r == 12)
                        cotton += 2 * (r == 11)
                    else:
                        cold_forest += 1
                        cold += 2
                else:                                           # tundra, desert, plains, prairie, grassland, savannah, marsh, swamp
                    sugar, tobacco, cotton, ore, food, cold, warm = (a + b for a, b in zip((sugar, tobacco, cotton, ore, food, cold, warm), OPEN_LAND[r]))
        s1 = v['size'] + 1
        sell, buy = [0] * 16, [0] * 16
        sell[ec.FOOD] = (level + s1) * food // (7 - level)
        buy[ec.FOOD] = s1 * s1 * 4 >> (level > 1)
        if level >= 2:
            sell[ec.SILVER] = t['silver'] // max(1, self.count[v['tribe']]) + mountains * (8 if level > 2 else 4)
        if level >= 1:
            sell[ec.ORE] = hills * 2 + mountains + ore
        sell[ec.FURS] = (cold_forest * 2 + deep // 2) // (level + 1)
        sell[ec.COATS] = (level + sell[ec.FURS]) * 2 // 4 * 2
        sell[ec.COTTON], sell[ec.TOBACCO], sell[ec.SUGAR] = cotton, tobacco, sugar
        sell[ec.CLOTH] = (level + cotton) * 2 // 4 * 2
        buy[ec.CLOTH] = (level + s1) * s1 + warm // 2 + cold
        buy[ec.COTTON] = sell[ec.CLOTH] + warm
        buy[ec.TOBACCO] = (6 - level) * s1 + cold * 2 + 5
        buy[ec.CIGARS] = s1 * 4 + (5 - level) * 2 + 4
        buy[ec.COATS] = cold * 8 + sell[ec.FURS]
        buy[ec.RUM] = s1 * 4 + level * 8 + warm * 2
        buy[ec.TRADE] = (level + 2) * (s1 + 3) + 8
        buy[ec.TOOLS] = min(50, level * s1 << min(cold // 2 + 1, 6))         # (PORT: the original's 16 bits overflow here in the cold)
        buy[ec.MUSKETS] = (7 - level - t['muskets']) * 4
        sell[ec.HORSES] = t['horses'] // (self.count[v['tribe']] // 2 + 1)
        buy[ec.HORSES] = (9 - level - t['herds']) * 4
        buy = [min(50, max(0, n)) for n in buy]
        if v['flags'] & CAPITAL:
            buy = [n * 2 if g < 8 else n + n // 2 if g >= 13 else n for g, n in enumerate(buy)]
            sell = [n * 2 if g >= 7 else n for g, n in enumerate(sell)]
        for g in range(16):
            s0, b0, d = sell[g], buy[g], t['drift'][g]
            if d > 0: buy[g] -= (d + 50) // 100 * 2
            elif d < 0: sell[g] += div(d + 50, 100) * 2
            s, b = sell[g], buy[g]
            sell[g] = max(int(s0 > 0), s - (b >> 1))
            buy[g] = max(int(b0 > 0), b - (s >> 1))
        return sell, buy

    def trade_lists(self, v):
        """(sell, buy, the goods they have in order from the least): WINDOWS: they do not buy what they have most of"""
        sell, buy = self.supply(v)
        if sell[0] > 0:
            buy[0] = 0
        sell[0] = 0
        order = sorted(range(16), key=lambda g: sell[g])
        for i in (15, 14, 13):
            buy[order[i]] = 0
        return sell, buy, order

    def wanted(self, v, buy):
        """the three goods they need most, for what they say"""
        buy = [0 if g in (v['sold'], v['bought']) else n for g, n in enumerate(buy)]
        self.wants = sorted(range(16), key=lambda g: buy[g])[:-4:-1]

    def skill(self, v):
        """WINDOWS: what the village teaches, drawn from what it has, always the same draw (PORT: our own generator for it)"""
        level, w = LEVEL[v['tribe']], self.supply(v)[0]
        w[8] = 0
        if level < 1:
            w[12] = w[6] = 0
            w[0] >>= 1
        if level < 2:
            w[11] = w[10] = w[7] = 0
            w[0] -= w[0] >> 2
        if level < 3: w[9] = 0
        else: w[7] += w[7] >> 1
        was, self.rng = self.rng, (v['y'] << 8 | v['x']) ^ 0x5A5A
        self.rnd()
        roll, s = self.range(1, max(1, sum(w))), 0
        while s < 15 and roll > w[s]:
            roll -= w[s]
            s += 1
        if s == 4 and (v['x'] + v['y']) % 3 == 0:
            s = SKILL_SCOUT
        if s == 0:
            water = sum(self.land.is_water(v['x'] + dx, v['y'] + dy) for dx in range(-2, 3) for dy in range(-2, 3) if abs(dx) + abs(dy) < 4)
            if self.range(1, 20) < water:
                s = FISHERMAN
        self.rng = was
        return s

    # --- anger
    def anger_by(self, n):
        """WINDOWS, SAVE (the save pair): which power most troubles village n, and how much: (power or None, strength)"""
        v = self.village[n]
        x, y, level = v['x'], v['y'], LEVEL[v['tribe']]
        force = {}
        for u in self.units:                                    # soldiers within 2 squares
            dx, dy = u[0] - x, u[1] - y
            if u[3] < 4 and u[2] in ATTACK and abs(dx) <= 2 and abs(dy) <= 2 and abs(dx) + abs(dy) < 4 and not self.land.is_water(u[0], u[1]):
                force[dx, dy, u[3]] = force.get((dx, dy, u[3]), 0) + ATTACK[u[2]]
        near = [0] * 6
        for (dx, dy, nation), f in force.items():
            if any((c[0], c[1]) == (x + dx, y + dy) for c in self.cols):
                f >>= 1
            if max(abs(dx), abs(dy)) > 1:
                f >>= 1
            near[nation] += f
        best, by = 0, None
        for k, c in enumerate(self.cols):
            d = dist(c[0] - x, c[1] - y)
            if d > 6:
                continue
            r, pop = self.recs[k], self.recs[k][ec.R_POP]
            bonus = (sum(bin(b).count('1') for b in r[:6]) - 8 >> 2) + (self.hard if c[2] == 0 else 0)
            p6 = min(pop, 6)
            score = div((min(pop >> 1, level) + (pop - p6) * 2 + p6 + bonus) * 2 - (d + 1), d + 4)
            if self.region[c[1] * mv.W + c[0]] != self.region[y * mv.W + x]:
                score >>= 1
            score += near[c[2]]
            if self.power_of(c[2]) == 1:                        # France
                score >>= 1
            if c[2] == 0 and self.has_father(FATHERS['pocahontas']):
                score >>= 1
            if score > best:
                best, by = score, c[2]
        if by is not None and v['mission'] != NONE:
            if by != v['mission'] & 15: best = best * 2 if v['mission'] & EXPERT else best + (best >> 1)
            else: best = best >> 1 if v['mission'] & EXPERT else best - (best >> 2)
        return by, best

    def mark(self, n):
        """PROGRAM (the Amiga's hunk 31 +$AB6): the marks at a village on the map: None; how many, is the last one dark, how angry (0 to 3: green, blue, yellow, red); or another power, which has one in its colour"""
        by, much = self.anger_by(n)
        if by is None: return None
        if by: return by
        v = self.village[n]
        return min(4, 1 + much // 4), much - 4 * min(3, much // 4) < 3, 3 if self.tribe[v['tribe']]['anger'] >= 75 else min(3, max(0, v['anger']) >> 5)

    def offend(self, tribe, delta):
        """WINDOWS: the tribe is angrier (or, below 0, less)"""
        t = self.tribe[tribe]
        if delta > 0 and self.has_father(FATHERS['pocahontas']):
            delta >>= 1
        was, t['anger'] = t['anger'], min(100, max(0, t['anger'] + delta))
        mine = [v for v in self.village if v['tribe'] == tribe]
        if t['anger'] == 100 and t['met']:
            if self.range(0, 10) <= self.hard + 1:
                for v in mine:
                    if ours(v): v['mission'] = NONE
        elif delta < 0 and was // 5 != min(99, t['anger']) // 5:
            for v in mine:
                v['anger'] = min(v['anger'], 32 if t['anger'] < 50 else 96)

    def natives_turn(self):
        """WINDOWS; SAVE: the growth and anger of a turn"""
        for tribe in range(8):
            t = self.tribe[tribe]
            t['muskets'] = max(0, t['muskets'])
            for n, v in enumerate(self.village):
                if v['tribe'] == tribe and v['x'] != 255:       # (255: burnt)
                    self.village_turn(n, v, t)
            step = LEVEL[tribe] + 1
            t['drift'] = [max(0, d - step) if d > 0 else min(0, d + step) for d in t['drift']]
            if t['herds']:
                t['horses'] = min(t['horses'] + t['herds'], 2 * sum(v['size'] for v in self.village if v['tribe'] == tribe and v['x'] != 255) + 50)

    def village_turn(self, n, v, t):
        if self.turn & 15 == n & 15: v['flags'] &= ~PAID                              # PORT: it may be asked for tribute again
        if not v['flags'] & 1 and v['size'] < base_size(v['tribe'], v['flags']):      # (1: it brings up a brave instead, tools/combat.py)
            v['growth'] += v['size']
            if v['growth'] >= 20:
                v['growth'] = 0
                v['size'] += 1
        if t['met']:
            q = factor(t['anger']) ** 2
            for _ in range(q + 1):
                t['calm'] += self.range(0, 12 - q) == 0
        by, strength = self.anger_by(n)
        shift = int(v['flags'] & CAPITAL != 0)
        if ours(v):
            c = (4 if v['mission'] & EXPERT else 1) << shift
            if self.has_father(FATHERS['las_casas']): c <<= 1
            t['calm'] += c
            v['anger'] = max(0, v['anger'] - 3 * c)
        if by == 0:
            sub = strength << shift
            t['calm'] -= sub
            if ours(v): sub >>= 1
            v['anger'] += sub + t['anger'] // 5
        while t['calm'] >= 8:
            t['calm'] -= 8
            self.offend(v['tribe'], -1)
        while t['calm'] <= -8:
            t['calm'] += 8
            self.offend(v['tribe'], 1)

    def meet(self, tribe):
        """WINDOWS: the first meeting: peace (PORT: it is not a question)"""
        t = self.tribe[tribe]
        if not t['met']:
            t['met'], t['anger'] = 1, min(t['anger'], 20)
            self.cut({0: woodcuts.INCA, 1: woodcuts.AZTEC}.get(tribe, woodcuts.NATIVES))
            return True

    # --- a brave comes to one of the player's towns
    def brave_meets(self, i, k):
        """WINDOWS.  He may ask for something (tools/tribes.py), or bring a convert from a mission, food or a present"""
        n = self.spec[i]
        v = self.village[n]
        t, level = self.tribe[v['tribe']], LEVEL[v['tribe']]
        if self.meet(v['tribe']):
            self.moves[i] = 0
            self.events.append((k, 'met', v['tribe']))
            return
        if t['anger'] >= 75:
            return
        angry = v['anger'] >= 128
        if angry and v['anger'] - 128 > self.range(1, 128):
            return
        if max(t['anger'] - 25, 0) * 4 + v['anger'] > self.range(1, 328) or angry or t['anger'] >= 50:
            return self.asks(tribes.ASKS, i, k)
        v['anger'] = 0
        r, c = self.recs[k], self.cols[k]
        self.moves[i] = 0
        if ours(v) and self.range(0, 15) < (level + 2) * (2 if v['mission'] & EXPERT else 1):
            if self.new_unit(0, c[0], c[1], ec.CONVERT):
                self.events.append((k, 'convert', 0))
            return
        sell, buy = self.supply(v)
        stock = lambda g: ec.u16(r, ec.R_GOODS + 2 * g)
        if not self.plea and sell[0] < buy[0] and stock(0) >= 100 and self.rnd() & 3 == 0:
            return self.asks(tribes.BEGS, i, k)
        if sell[0] > buy[0] and stock(0) <= 25:
            ec.put16(r, ec.R_GOODS, 75)
            self.events.append((k, 'gift', 0))
            return
        cap = 100 + 100 * r[ec.R_WAREHOUSES]
        sell = [0] + [1 if stock(g) > cap - 10 else sell[g] for g in range(1, 16)]
        order = sorted(range(16), key=lambda g: sell[g])
        at = 16 - self.range(1, 3)
        while order[at] == 0 or order[at] == ec.SILVER and level < 2:
            at -= 1
        g = order[at]
        n = max(5, min(100, sell[g] + 5, 100 // (self.bid(g) + 1)))
        n = max(2, min(n, cap - stock(g)))
        ec.put16(r, ec.R_GOODS + 2 * g, stock(g) + n)
        self.events.append((k, 'gift', g))

    # --- the player's unit in a village
    def say(self, what, arg=0):
        self.visit = SAID
        self.nat.update(said=what, arg=arg, pick=0, n=1)

    def show(self, what, n):
        self.visit = what
        self.nat.update(pick=0, n=n)

    def enter_village(self, i, n):
        """a unit with moves left steps towards a village: it stays where it is, and its turn is over"""
        v, kind = self.village[n], self.units[i][2]
        t = self.tribe[v['tribe']]
        self.moves[i] = 0
        self.nat.update(unit=i, v=n)
        self.cut(woodcuts.VILLAGE)
        if kind in mv.SHIPS:
            if not t['met']:
                return self.say(NOT_MET)
            if t['anger'] >= 75 or v['anger'] >= 64:
                return self.say(MAD_AT_SHIPS)
        self.nat['arg'] = int(bool(self.meet(v['tribe'])))      # (they welcome you)
        if kind == 3: return self.missionary(n, self.nat['arg'])
        self.show(GREET, 3 if kind == 5 else 2 if kind in WHAT else 1)      # (a scout may also demand tribute)

    def native_key(self, k):
        """W and X go through the lines, B or Enter takes one; the last line is always to leave"""
        a = self.nat
        if k in ('w', 'x'):
            a['pick'] = (a['pick'] + (1 if k == 'x' else a['n'] - 1)) % a['n']
            return
        if k not in ('b', 'enter'):
            return
        pick, last = a['pick'], a['pick'] == a['n'] - 1
        v = self.village[a['v']]
        if self.visit == SAID and a['said'] == GRUDGED: self.trade(v)
        elif self.visit == SAID or last and self.visit != SELL:
            self.visit = 0
        elif self.visit == GREET:
            what = WHAT[self.units[a['unit']][2]]
            if pick == 1: self.extort(v)
            elif what == TRADE: self.drive_in(v)
            elif what == LIVE: self.live(v)
            else: self.chief(v)
        elif self.visit == HOLD:
            a['hold'] = pick
            self.offer_hold(v)
        elif self.visit == SELL:
            self.sell_key(v, 3 if last else pick)
        elif self.visit == BUY_WHICH:
            self.price_of(v, self.offer[pick])
        else:
            self.buy_key(v, pick)

    def ships_holds_of(self, ship): return [h for h in self.holds if h[0] == ship]

    def ships_holds(self): return self.ships_holds_of(self.nat['unit'])

    def drive_in(self, v):
        """TABLE (hunk 89 +$39FA): a wagon train comes to a tribe that is very angry"""
        anger = self.tribe[v['tribe']]['anger']
        if anger < 75: return self.trade(v)
        roll = self.range(0, 500)
        if roll <= anger:
            self.lose_unit(self.nat['unit'])
            return self.say(WAGON_LOST)
        self.say(NO_TRADE if roll <= 2 * anger else GRUDGED)

    def trade(self, v):
        holds = self.ships_holds()
        if not holds:
            self.wanted(v, self.trade_lists(v)[1])
            return self.say(EMPTY)
        self.nat['hold'] = 0
        if len(holds) > 1:
            self.show(HOLD, len(holds) + 1)
        else:
            self.offer_hold(v)

    def offer_hold(self, v):
        """WINDOWS: what they pay for a hold"""
        a, t = self.nat, self.tribe[v['tribe']]
        _, g, tons = self.ships_holds()[a['hold']]
        buy = self.trade_lists(v)[1]
        a.update(good=g, tons=tons)
        if g in (v['sold'], v['bought']) or buy[g] == 0:
            self.wanted(v, buy)
            return self.say(NO_NEED)
        if v['refused'] == g:
            return self.say(NO_MORE)
        roll = self.range(1, 5)
        bonus = 6 + (g > 8)
        if g == ec.TRADE: bonus -= self.range(0, 7)
        if g == ec.MUSKETS: bonus += 12 - t['muskets']
        if g == ec.HORSES: bonus += 10 - t['herds']
        if g == ec.TOOLS: bonus += 1
        disc = 0 if g in (ec.MUSKETS, ec.HORSES) else factor(t['anger']) * 2
        if buy[g] >= 20: disc >>= 1
        price = max(0, buy[g] * (4 - self.hard + bonus + roll - disc) * 2) + roll * 5
        price = max(1, price * tons // 100 // 2)
        a.update(kind=min(3, max(0, buy[g] + 4 - disc) // 10), mood=(buy[g] + 4 - disc >> 2) + self.range(0, 1) - 4, price=price, limit=(buy[g] + 1) * 4 + price, round=0, discount=disc,
                 arg=buy[g])
        self.show(SELL, 4)

    def soothe(self, v, much):
        v['anger'] = 0 if self.nat['tons'] == 100 else max(0, v['anger'] - much)

    def sell_key(self, v, pick):
        """0 accept, 1 ask for more, 2 give it (only at first), 3 leave"""
        a, t = self.nat, self.tribe[v['tribe']]
        g, tons = a['good'], a['tons']
        if pick == 3:
            self.visit = 0
        elif pick == 1:
            if a['mood'] > 0 and self.range(1, a['mood'] * 8) > self.hard:
                a['mood'] -= 1
                a['price'] += max(1, self.range((a['arg'] >> 1) + 1, a['arg'] * 2 + 1) * tons // 100)
                if a['price'] >= a['limit']:
                    a['limit'] = a['price'] + 10
                a['round'] = 1
                self.show(SELL, 3)
            else:
                v['refused'] = g
                self.offend(v['tribe'], (a['discount'] >> 1) + 1)
                self.say(HAGGLED)
        else:
            self.holds.remove(self.ships_holds()[a['hold']])
            v['refused'], v['sold'] = NONE, g
            if pick == 0:
                self.gold += a['price']
                t['drift'][g] += tons
                if a['mood'] > 0:
                    self.offend(v['tribe'], -2 * a['mood'])
                    self.soothe(v, tons)
                if g == ec.MUSKETS: t['muskets'] += (tons >= 25) + (tons >= 50)
                if g == ec.HORSES:
                    t['horses'] += tons >> 2
                    t['herds'] += (tons >= 25) + (tons >= 50)
            else:
                if a['mood'] >= 0:
                    self.offend(v['tribe'], -4 * (a['mood'] + 1))
                    self.soothe(v, tons * 2)
                if g == ec.MUSKETS: t['muskets'] += 1
                if g == ec.HORSES:
                    t['horses'] += tons >> 2
                    t['herds'] += 1
            if not self.free_holds(a['unit']):
                return self.say(DONE)
            order = self.trade_lists(v)[2]                      # WINDOWS: three of the goods they have most of, but no food, muskets, tools or trade goods
            order = [12 if g == 0 and i >= 13 else g for i, g in enumerate(order)]
            self.offer = [g for g in reversed(order) if g not in (0, ec.TRADE, ec.TOOLS, ec.MUSKETS)][:3]
            self.show(BUY_WHICH, 4)

    def price_of(self, v, g):
        """WINDOWS: what they ask for it: as many tons as you brought, a ship a quarter of that"""
        a, t = self.nat, self.tribe[v['tribe']]
        if self.units[a['unit']][2] in mv.SHIPS:
            a['tons'] = max(1, a['tons'] >> 2)
        have = self.trade_lists(v)[0][g]
        price = 200
        if g >= 8: price += (4 - LEVEL[v['tribe']]) * 50
        if g >= 7: price += self.bid(g) * (self.hard * 2 + 15)
        price += self.range(0, price)
        price += t['anger'] * 4 - have * 4
        price = max(50, div(price * a['tons'], 100) + (self.hard + self.range(0, 2)) * 10)
        a.update(good=g, price=price, limit=max(10, price >> 1), arg=min(255, have))
        self.show(BUY, 3)

    def buy_key(self, v, pick):
        """0 pay, 1 offer less (2 leaves)"""
        a, tribe = self.nat, v['tribe']
        if pick == 0:
            if self.gold < a['price']:
                self.offend(tribe, 1)
                return self.say(POOR)
            self.gold -= a['price']
            v['bought'] = NONE if a['good'] == ec.RUM else a['good']
            self.tribe[tribe]['drift'][a['good']] -= a['tons']
            self.stow(a['unit'], a['good'], a['tons'])
            self.offend(tribe, -self.range(0, a['price'] // 25 + 1))
            self.say(DONE)
        elif self.range(0, a['arg'] // 25 + 8) > self.hard + 1 and a['price'] > 10:
            a['price'] = max(10, a['price'] - max(1, a['price'] >> 2))
            a['limit'] = max(10, a['price'] >> 1)
            if self.range(1, 8 - self.hard) == 1:
                self.offend(tribe, 1)
            self.show(BUY, 3)
        else:
            self.offend(tribe, 2)
            self.say(HAGGLED, 1)

    def live(self, v):
        """WINDOWS: a colonist without a trade learns what the village knows; a village teaches once, a capital always"""
        a, t = self.nat, self.tribe[v['tribe']]
        s, who = self.skill(v), self.spec[a['unit']]
        if factor(t['anger']) > 1:
            self.offend(v['tribe'], 3)
            return self.say(LEARN_MAD)
        if who == ec.CRIMINAL: return self.say(LEARN_CRIMINAL)
        if who == ec.CONVERT: return self.say(LEARN_CONVERT)
        if who not in (ec.NO_SPECIALTY, ec.SERVANT): return self.say(LEARN_MASTER, who)
        if v['flags'] & TAUGHT and not v['flags'] & CAPITAL: return self.say(LEARN_ALREADY)
        if t['anger'] >= 25 and self.range(1, 1000) < self.hard * 200 + 100: return self.say(LEARN_SLOW)
        self.spec[a['unit']] = s
        v['flags'] |= TAUGHT
        self.say(LEARNED, s)

    def chief(self, v):
        """WINDOWS"""
        a, t = self.nat, self.tribe[v['tribe']]
        scout = int(self.spec[a['unit']] == SKILL_SCOUT)
        roll = self.range(0, 100 + 40 * scout)
        kill = t['anger'] >= 75 or t['anger'] >= 25 and t['anger'] >> 2 >= roll or v['tribe'] == 2 and self.range(0, 8 - self.hard << scout) == 0
        self.wanted(v, self.trade_lists(v)[1])
        if kill:
            if self.has_father(FATHERS['coronado']):
                return self.say(CHIEF_BORED, self.skill(v))
            self.remove_unit(a['unit'])
            return self.say(CHIEF_KILL)
        if roll <= t['anger'] or v['flags'] & SPOKE:
            return self.say(CHIEF_BORED, self.skill(v))
        v['flags'] |= SPOKE
        k = self.range(1, 3)
        if k == 1 and not scout:
            self.spec[a['unit']] = SKILL_SCOUT
            self.say(CHIEF_GUIDES, self.skill(v))
        elif k < 3:
            self.say(CHIEF_TALES, self.skill(v))
            self.see(v['x'], v['y'], sight.TALES, sight.ALL)
        else:
            n = 10 - self.hard
            gift = self.range(1, n) + self.range(1, n) + self.range(1, n)
            gift = gift * 4 * self.range(1, 6) * (LEVEL[v['tribe']] + 1)
            self.gold += gift
            a['price'] = gift
            self.say(CHIEF_GIFT, self.skill(v))

    def demand_of(self, i, n):
        """a soldier asks for tribute instead of attacking (from the question in tools/combat.py)"""
        self.moves[i] = 0
        self.nat.update(unit=i, v=n)
        self.tribe[self.village[n]['tribe']]['met'] = 1
        self.extort(self.village[n])

    def extort(self, v):
        """Tribute.  TABLE (@EXTORT...): goods, delivered to a town; or they have nothing, or laugh, or will not be fooled again.  MANUAL: it angers the tribe, a capital more.
        PORT: the player's armed units within 2 squares against the size of the village and the level of the tribe, double for a capital; an angry tribe always laughs; a village pays once in 16 turns or so;
        what they have most of, at most 50 tons, to the nearest town"""
        a, t = self.nat, self.tribe[v['tribe']]
        capital = v['flags'] & CAPITAL != 0
        self.offend(v['tribe'], (1 + self.hard) * (3 if capital else 1))
        v['anger'] += 64
        if v['flags'] & PAID: return self.say(TRIBUTE_NO)
        might = min(200, sum(ARMED.get(u[2], 0) for u in self.units if u[3] == 0 and abs(u[0] - v['x']) <= 2 and abs(u[1] - v['y']) <= 2))
        theirs = v['size'] + 2 * LEVEL[v['tribe']] + 2 << capital
        if t['anger'] >= 75 or self.range(1, might + theirs) > might: return self.say(TRIBUTE_LAUGH)
        sell, _, order = self.trade_lists(v)
        g, best = order[15], None
        for k, c in enumerate(self.cols):
            if c[2] == 0 and (best is None or dist(c[0] - v['x'], c[1] - v['y']) < best[0]): best = dist(c[0] - v['x'], c[1] - v['y']), k
        if best is None or sell[g] <= 0: return self.say(TRIBUTE_POOR)
        r = self.recs[best[1]]
        at = ec.R_GOODS + 2 * g
        n = min(50, sell[g] + 5, 100 + 100 * r[ec.R_WAREHOUSES] - ec.u16(r, at))
        if n <= 0: return self.say(TRIBUTE_POOR)
        ec.put16(r, at, ec.u16(r, at) + n)
        v['flags'] |= PAID
        a.update(good=g, tons=n)
        self.say(TRIBUTE_PAID, best[1])

    def mission(self, v):
        """WINDOWS: the missionary stays"""
        a, tribe = self.nat, v['tribe']
        n = sum(w['tribe'] == tribe and ours(w) for w in self.village)
        if self.has_father(FATHERS['las_casas']): n >>= 1
        if self.has_father(FATHERS['pocahontas']): n >>= 1
        mood = factor(self.tribe[tribe]['anger'])
        alarm = n * 8 - (25, 15, 10, 5)[mood]
        if v['flags'] & CAPITAL: alarm += abs(alarm) * 8
        if alarm >= -5: mood = max(1, mood)
        if alarm > 0: mood = max(2, mood)
        if alarm >= 10: mood = 3
        v['mission'] = EXPERT if self.spec[a['unit']] == 24 or self.has_father(FATHERS['brebeuf']) else 0
        self.remove_unit(a['unit'])
        self.offend(tribe, alarm)
        self.say(MISSION_SAID + mood)

    def natives_father(self, f):
        """WINDOWS: what a father who joins changes at once"""
        if f == FATHERS['pocahontas']:
            for t in range(8):
                if self.tribe[t]['anger']:
                    self.offend(t, -self.tribe[t]['anger'])
            for v in self.village:
                v['anger'] = 0
        if f == FATHERS['brebeuf']:
            for v in self.village:
                if ours(v):
                    v['mission'] = EXPERT
