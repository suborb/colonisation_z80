#!/usr/bin/env python3
"""What braves do: whom they attack, when they come to a town, what they say there, and how strong a tribe is.  The reference for src/braves.c (tools/play_check.py, tools/game_check.py).
AMIGA, from the program:
  * hunk 89 +$2DC, a brave's turn.  He gives each square round him, and his own, points, and takes the best.  Kept here: what he may attack, when he is due at a town, how he arms himself and how far he goes.
      - a town is attacked by a tribe at 75 or a village at 128, and whoever is outside a town also from 26 for the tribe and 32 for the village;
      - below that a man alone (a colonist, pioneers, a gun), a wagon train alone that has goods, or treasure alone is a temptation from 26 on; treasure 1 time in 8 even to friends;
      - points: the tribe's anger less 50; a soldier 20 when he is next to the village, a colonist 5, pioneers or a scout 10, a gun 35, treasure 50, a wagon train 2, 8 with goods and 10 alone;
        and at war 5 and how the fight would go; a town 500.
      - he visits a town whose people are as near as half their number (2 at least) to his village, when he has not for 2 turns for each square, 5, and 1 for each 8 of all the player's people;
      - in his own village he takes muskets (they are fewer by one 1 time in 1 + difficulty) and 25 horses;
      - a tribe at war comes to the nearest town on its land, however far; an angry village alone stays near home.
  * hunk 94 from +$4C0, the visit: mood_of(), then who begs, brings something or demands.  hunk 89 +$43BC: threat().
PORT: one question a turn: the next brave waits; the player's nearest town, not the nearest of all; the squares' other points are left out (he walks straight), and an attack must be worth more than 10.  He makes a
    "surprise raid" only in peace (the original says so before every attack)."""
import combat
import economy as ec
import movement as mv
import natives
import tribes

CALM, GRUMBLES, DEMANDS = 1, 2, 3                               # mood_of()
LAUGHS, SEES_THROUGH, TREMBLES, BOWS = range(4)                 # threat()
WORTH_IT, NEAR_HOME = 10, 3


class Braves:
    def braves_start(self): self.mood = [0] * 8                 # what a tribe has done this turn: 1 demanded, 2 been friendly

    def all_people(self): return sum(r[ec.R_POP] for r, c in zip(self.recs, self.cols) if c[2] == 0)

    def nearest_town(self, x, y):
        """the player's, on the same land: (how far, which) or None"""
        here = self.region[y * mv.W + x]
        return min(((natives.dist(c[0] - x, c[1] - y), k) for k, c in enumerate(self.cols) if c[2] == 0 and self.region[c[1] * mv.W + c[0]] == here), default=None)

    # --- who is worth an attack
    def worth(self, i, x, y, cross):
        """points for an attack on the player at (x, y), or None"""
        v = self.village[self.spec[i]]
        anger = self.tribe[v['tribe']]['anger']
        k = self.town_at(x, y)
        town = k is not None and self.cols[k][2] == 0
        there = [j for j, u in enumerate(self.units) if (u[0], u[1]) == (x, y) and u[3] == 0]
        if not there and not town: return None
        beside = natives.dist(x - v['x'], y - v['y']) <= 1
        alone, force, bait, rich, s = len(there) == 1, cross, False, False, anger - 50
        for j in there:
            kind = self.units[j][2]
            if kind in (1, 4): s += 20 if beside else 0
            elif kind in (0, 2, 11): s, bait = s + {0: 5, 2: 10, 11: 35}[kind], bait or alone
            elif kind == 5: s += 10
            elif kind == 10:
                if alone: s, bait, rich = s + 50, True, True
            elif kind == 12:
                s += 2
                full = any(h[0] == j for h in self.holds)
                if full: s += 8
                if (full or self.range(50, 100) < anger) and alone: s, bait = s + 10, True
        if town: s += 20 if anger >= 75 else 10 if anger >= 50 else 0
        if anger <= 25 and not force:
            if not rich or self.range(0, 7): return None
        elif not town and v['anger'] >= 32: force = True
        if not (bait or force): return None
        if cross:
            if town: return s + 505
            att, dfn, _ = self.odds(i, x, y)
            s += 5 + (att - dfn + 30 if att >= dfn else 2 * (att - dfn))
        return s if s + self.range(1, 5) > WORTH_IT else None

    def brave_turn(self, i):
        """True when that decided his turn"""
        u, v = self.units[i], self.village[self.spec[i]]
        tribe = v['tribe']
        t, home = self.tribe[tribe], self.home[i]
        mad = bool(t['met']) and t['anger'] >= 75
        cross = mad or bool(t['met']) and v['anger'] >= 128
        foe = self.foe[tribe] & 3 if self.foe[tribe] and not cross else 0       # incited against another power: tools/tribes.py
        now, goal = self.turn - self.turn // 25, None
        near = None if mad else self.nearest_town(*u[:2])
        calls = wagon = None
        if near:                                                # is he due?
            since = now - self.work[i] & 255
            wagon = None if near[0] == 1 else next((w[:2] for w in self.units if w[2] == 12 and w[3] == 0 and max(abs(w[0] - u[0]), abs(w[1] - u[1])) < 2 and self.town_at(*w[:2]) is None), None)
            calls = (near[0] == 1 or wagon) and (v['anger'] >= 128 or since >= 2 * natives.dist(u[0] - v['x'], u[1] - v['y']) + 5)
        if self.moves[i] >= 3 and (not calls or cross or foe):  # (who has come for a visit attacks nobody on the way: +$9A6)
            best, start = None, self.rnd()
            for n in range(8):
                x, y = u[0] + mv.DIRS[start + n & 7][0], u[1] + mv.DIRS[start + n & 7][1]
                if not (1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2) or self.land.is_water(x, y): continue
                if foe:
                    s = 500 if any((c[0], c[1], c[2]) == (x, y, foe) for c in self.cols) or any(w[:2] == [x, y] and w[3] == foe for w in self.units) else None
                else: s = self.worth(i, x, y, cross) if t['met'] and self.mood[tribe] != 2 else None
                if s is not None and (best is None or s > best[0]): best = s, x, y
            if best:
                if not foe: self.mood[tribe] = 1
                self.raid(i, *best[1:])
                return True
        if near:
            if calls:
                if not self.plea:                               # (else he waits)
                    self.work[i] = now & 255
                    if wagon: self.brave_at(i, *wagon)
                    else: self.brave_meets(i, near[1])
                self.moves[i] = 0
                return True
            c = self.cols[near[1]]
            far = natives.dist(c[0] - v['x'], c[1] - v['y'])
            if not cross and not foe and far <= max(2, self.recs[near[1]][ec.R_POP] >> 1) and since >= 2 * far + 5 + (self.all_people() >> 3): goal = c[0], c[1]
        if goal is None and u[:2] == [v['x'], v['y']] and (t['muskets'] > 0 and u[2] in (19, 21) or t['horses'] >= 25 and u[2] in (19, 20)):
            if t['muskets'] > 0 and u[2] in (19, 21):
                u[2] += 1
                if self.range(0, self.hard) == 0: t['muskets'] -= 1
            if t['horses'] >= 25 and u[2] in (19, 20):
                u[2] += 2
                t['horses'] -= 25
            self.moves[i] = 0
            return True
        if goal is None and cross:
            near = self.nearest_town(*u[:2])
            if near and (mad or max(abs(self.cols[near[1]][0] - v['x']), abs(self.cols[near[1]][1] - v['y'])) <= NEAR_HOME): goal = tuple(self.cols[near[1]][:2])
        elif goal is None and foe:
            towns = [c for c in self.cols if c[2] == foe and max(abs(c[0] - home[0]), abs(c[1] - home[1])) <= tribes.REACH]
            if towns: goal = tuple(min(towns, key=lambda c: max(abs(c[0] - u[0]), abs(c[1] - u[1])))[:2])
        if goal is None and max(abs(u[0] - home[0]), abs(u[1] - home[1])) > 2: goal = home
        if goal is None: return False
        self.march(i, goal)
        return True

    # --- the visit
    def mood_of(self, n):
        """of the village whose brave has come: 0 he says nothing"""
        v = self.village[n]
        tribe = v['tribe']
        anger = self.tribe[tribe]['anger']
        angry = v['anger'] >= 128 or self.mood[tribe] == 1
        if anger >= 75 or angry and v['anger'] - 128 > self.range(1, 128): return 0
        if self.range(1, 328) < 4 * max(0, anger - 25) + v['anger'] or angry: return DEMANDS
        if anger < 50: return CALM
        self.mood[tribe] = 2
        return GRUMBLES

    def brave_meets(self, i, k):
        """he has come to a town of the player's"""
        n = self.spec[i]
        v = self.village[n]
        if self.meet(n, *self.cols[k][:2]): return
        mood, a = self.mood_of(n), self.wish
        if not mood: return
        a.update(town=k, v=n, unit=i, pick=0, mood=mood)
        sell, buy = self.supply(v)
        food = ec.u16(self.recs[k], ec.R_GOODS)
        if buy[0] > sell[0] and food >= 75 and self.range(1, 100) <= buy[0] - sell[0]:
            self.plea, a['sum'] = tribes.BEG, food >> 1
        elif mood == CALM: self.brave_gives(n, k, False)
        else: self.brave_demands()

    def brave_gives(self, n, k, fed):
        """a convert from a mission, food or a present (fed: they have just had some food)"""
        v, r, c = self.village[n], self.recs[k], self.cols[k]
        level = natives.LEVEL[v['tribe']]
        self.mood[v['tribe']], v['anger'] = 2, 0
        if natives.ours(v) and self.range(0, 15) < (level + 2) * (2 if v['mission'] & natives.EXPERT else 1):
            if self.new_unit(0, c[0], c[1], ec.CONVERT): self.events.append((k, 'convert', 0))
            return
        sell, buy = self.supply(v)
        stock = lambda g: ec.u16(r, ec.R_GOODS + 2 * g)
        if sell[0] > buy[0] and stock(0) <= 25 and not fed:
            ec.put16(r, ec.R_GOODS, 75)
            self.events.append((k, 'gift', 0))
            return
        cap = 100 + 100 * r[ec.R_WAREHOUSES]
        sell = [0] + [1 if stock(g) > cap - 10 else sell[g] for g in range(1, 16)]
        order = sorted(range(16), key=lambda g: sell[g])
        at = 16 - self.range(1, 3)
        while order[at] == 0 or order[at] == ec.SILVER and level < 2: at -= 1
        g = order[at]
        m = max(5, min(100, sell[g] + 5, 100 // (self.bid(g) + 1)))
        ec.put16(r, ec.R_GOODS + 2 * g, stock(g) + max(2, min(m, cap - stock(g))))
        self.events.append((k, 'gift', g))

    def brave_demands(self):
        """the goods of the town that are worth most, at most 100 tons; a tribe that is friendly this turn, or finds nothing there, only complains"""
        a = self.wish
        v, r = self.village[a['v']], self.recs[a['town']]
        t, tribe = self.tribe[v['tribe']], v['tribe']
        best = 0
        if self.mood[tribe] != 2:
            for g in range(16):
                n, price = min(100, ec.u16(r, ec.R_GOODS + 2 * g)), self.bid(g)
                if g == ec.HORSES: price += 10 - t['herds']
                if g == ec.MUSKETS: price += self.hard + 4 - natives.LEVEL[tribe] + self.range(1, 4)
                if price * n > best: best, a['good'], a['sum'] = price * n, g, n
        if not best:
            self.plea, v['anger'] = tribes.COMMENT, 0
            return
        self.plea, self.mood[tribe], a['worth'] = tribes.GOODS, 1, best // 25
        if self.range(0, self.hard + 1) == 0: a['sum'] = max(1, a['sum'] >> 1)

    def calm_down(self, tribe, much):
        """an offer soothes them, and down to 70 at least"""
        while self.tribe[tribe]['anger'] - much > 70: much += 5
        self.offend(tribe, -much)

    def hands_over(self):
        """GOODS: what becomes of them"""
        a = self.wish
        v, r, g = self.village[a['v']], self.recs[a['town']], a['good']
        t, u = self.tribe[v['tribe']], self.units[a['unit']]
        v['anger'] = 0
        self.calm_down(v['tribe'], a['worth'])
        ec.put16(r, ec.R_GOODS + 2 * g, ec.u16(r, ec.R_GOODS + 2 * g) - a['sum'])
        brave = u[3] == 4
        if g == ec.MUSKETS:
            if brave and u[2] in (19, 21): u[2] += 1
            else: t['muskets'] += 1
        if g == ec.HORSES:
            t['herds'] += 1
            if brave and u[2] in (19, 20): u[2] += 2
            else: t['horses'] += 50

    def begged(self, given):
        """BEG: the answer, and how the visit goes on"""
        a = self.wish
        n, k = a['v'], a['town']
        v, r, calm = self.village[n], self.recs[k], a['mood'] == CALM
        tribe, capital = v['tribe'], bool(v['flags'] & natives.CAPITAL)
        if given:
            ec.put16(r, ec.R_GOODS, ec.u16(r, ec.R_GOODS) - a['sum'])
            v['anger'] = 0
            self.calm_down(tribe, 10 if capital else 5)
            if calm or self.range(0, self.hard) == 0: self.brave_gives(n, k, True)
            return
        v['anger'] += v['anger'] >> 1
        self.offend(tribe, (self.hard + 1 >> 1) + 1 << capital >> (a['mood'] != DEMANDS))
        self.mood[tribe] = 0
        if not calm: self.brave_demands()

    def brave_at(self, i, x, y):
        """hunk 94 +$106C: he is beside a wagon train.  When he would make a demand, he wants all that is in its first hold"""
        a, n = self.wish, self.spec[i]
        a.update(x=x, y=y)
        h = self.wagon_load()
        if not h or not self.tribe[self.village[n]['tribe']]['met'] or self.mood_of(n) != DEMANDS: return
        self.mood[self.village[n]['tribe']] = 1
        self.plea = tribes.WAGONS
        a.update(v=n, good=h[1], sum=h[2], pick=0)

    # --- strength
    def might_of(self, side, region):
        """(all the strength on land of the player or a tribe, what of it is in that region: the player's not in his towns, and 255 at most)"""
        every = there = 0
        for i, u in enumerate(self.units):
            if u[3] != (0 if side is None else 4) or u[0] >= mv.W or self.is_ship(i) or side is not None and self.village[self.spec[i]]['tribe'] != side: continue
            s = self.strength(i, combat.ATT)
            every += s
            if self.region[u[1] * mv.W + u[0]] == region and (side is not None or self.town_at(u[0], u[1]) is None): there += s
        return every if side is None else min(255, every), min(255, there)

    def threat(self, v):
        """a tribute is demanded of the village: what they make of it"""
        t, region = self.tribe[v['tribe']], self.region[v['y'] * mv.W + v['x']]
        every, there = self.might_of(None, region)
        force = (every >> 1) + there
        if self.realm == 2: force += force >> 1
        if self.has_father(combat.CORTES): force += force >> 1
        every, there = self.might_of(v['tribe'], region)
        resist = ((every >> 1) + there) * 2 + (t['anger'] >> 1)
        won = self.range(0, force) > self.range(0, resist)
        if self.nearest_town(v['x'], v['y']) is None: won = False
        if not won and resist >= force or t['anger'] >= 75: what = LAUGHS
        elif not won and t['anger'] >= 50: what = SEES_THROUGH
        elif not won or v['flags'] & natives.PAID: return TREMBLES
        else: what = BOWS
        self.offend(v['tribe'], (self.hard + 1) * (2 if what == BOWS else 1))
        return what

    def price_of_war(self, power, n, expert):
        """hunk 89 +$47C2: what the tribe of village n wants to attack somebody, from a missionary of this power"""
        v = self.village[n]
        tribe = v['tribe']
        t = self.tribe[tribe]
        s = 2 * (self.might_of(tribe, 0)[0] >> 3) + 6 * self.count[tribe] + 2 * max(0, t['muskets']) + 2 * t['herds']
        price = (75 + self.anger_at(tribe, power)) * s
        if self.power_of(power) == 1: price = price * 2 // 3
        for w in self.village:
            if w['tribe'] == tribe and w['x'] != 255 and w['mission'] != natives.NONE and w['mission'] & 15 == power:
                price -= (1000 if w['mission'] & natives.EXPERT else 250) << bool(w['flags'] & natives.CAPITAL)
        return min(60000, max(500, price - 1500 * bool(expert) - 500 * bool(v['flags'] & natives.CAPITAL)))

    def anger_at(self, tribe, power):
        """PORT: with the other powers it is war or not"""
        return self.tribe[tribe]['anger'] if power == 0 else 75 if self.foe[tribe] and self.foe[tribe] & 3 == power else 0

    def denounce(self, n, power, expert):
        """hunk 89 +$21CC: a missionary of this power denounces the mission in village n: did he win?"""
        v = self.village[n]
        tribe, owner, best = v['tribe'], v['mission'] & 15, v['mission'] & natives.EXPERT
        capital = bool(v['flags'] & natives.CAPITAL)
        good = bad = 0
        for m, w in enumerate(self.village):
            if w['tribe'] != tribe or w['x'] == 255: continue
            by, much = self.anger_by(m)
            if by == owner: good += much
            elif by == power: bad += much
            if w['mission'] != natives.NONE: good += w['size'] << bool(w['mission'] & natives.EXPERT) << bool(w['flags'] & natives.CAPITAL)
        hates, minds = self.anger_at(tribe, owner), self.anger_at(tribe, power)
        good += hates << 4 if capital else hates
        bad += 0 if capital else minds >> 1
        rise, fall = natives.factor(good) + 1, natives.factor(bad) + 1
        if capital:
            good, bad = good + self.range(1, 20), bad + self.range(1, 20)
            rise, fall = 2 * rise, 2 * fall
        if expert: good, rise = 2 * good, 2 * rise
        if best: bad, fall = 2 * bad, 2 * fall
        won = self.range(1, max(1, good + bad)) <= good
        if won: v['mission'] = power + (natives.EXPERT if expert else 0)
        if owner == 0: self.offend(tribe, rise if won else -rise)
        if power == 0: self.offend(tribe, -fall if won else fall)
        return won
