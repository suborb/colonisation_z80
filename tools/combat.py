#!/usr/bin/env python3
"""Combat: the player's soldiers, guns and warships attack, and angry braves attack his people and raid his towns.  The Python reference that src/combat.c is tested against.
Tags as in tools/economy.py.  `Combat` is a part of game_ref.Game.

WINDOWS: strengths, terrain, the odds, who is hurt and how, raids, loot, promotion.  TABLE: each unit's attack and defence.
PORT: the player is always asked first (the original only when it breaks a peace), and sees the two strengths; where braves go is in tools/braves.py
(the original weighs every square); a damaged ship is in Europe for its repairs or at once in a town with a drydock, a foreign one is gone; the King always fetches treasure from a port;
the other European powers do not fight back.
MANUAL ("Naval Patrol Radius", "Blockading Harbors"): a warship slows enemy ships that pass beside her, unless they slip past (@SHIPSLOW, @SHIPRUN), and attacks those that come and go.  PORT: those that carry
fewer guns than she; the chance is by their speeds, as in evading; she loses a square's movement.  The computer's warships chase what they see within HUNT squares.
PORT: a privateer can be attacked without breaking a peace, as she flies no flag.
MANUAL: in the War of Independence the King's troops attack towns with 50% more, and so do ours once help has come; and the attacker of a town has as many per cent more as people there are on his side.
MANUAL ("Forts and Fortresses"): those of a coastal town open fire on enemy ships that pass beside it and slow them, harder with artillery in the town and when it is a fortress.  PORT: 8 for a fort, 16 for a fortress and
7 for each gun there, against the ship's defence; a hit sinks or damages her as a warship's would; each passing costs a point of movement."""
import economy as ec
import woodcuts
import europe
import movement as mv
import natives as na
import tribes

DRAKE, WASHINGTON, REVERE, CORTES, SEPULVEDA, LAS_CASAS = 13, 11, 12, 10, 23, 24
COLONIST, SOLDIER, MISSIONARY, DRAGOON, SCOUT, TREASURE, ARTILLERY, WAGON, CARAVEL, GALLEON, PRIVATEER, FRIGATE, BRAVE = 0, 1, 3, 4, 5, 10, 11, 12, 13, 15, 16, 17, 19
_U = ec.RULES['UNIT']
ATT, DEF = [u['attack'] for u in _U], [u['defence'] for u in _U]
GUNS, HULL = [u['col9'] for u in _U], [u['col10'] for u in _U]                              # TABLE
TERRAIN = [r[2] for r in ec.RULES['UNFORESTED'] + ec.RULES['FORESTED'] + ec.RULES['OTHER']]        # TABLE: by ec.terrain_row
VETERAN, JESUIT, FREE = 21, 24, 28
FORT, HURT = 1, 2                                               # flag: dug in; a damaged gun
DUG_IN = FORT | 16                                              # beside a town, for now (a garrison has FORT alone)
LACKS_BRAVE = 1                                                 # a village's flag (natives.py has the others)
MARCH = 12
HUNT = 6                                                        # how far a warship sees a ship to chase
MISSED, HIT, SUNK = range(3)                                    # a fort's fire
ASK, RESULT, PRIZE = 1, 2, 4                                              # the screens
OFFER, CASHED = 5, 6                                                     # treasure: the King's galleon would take it, and what it has brought
LOST, WON, EVADED = range(3)                            # what came of it
KING, REGULAR, CONT_CAVALRY, CAVALRY, CONT_ARMY = 5, 6, 7, 8, 9  # the War of Independence: tools/revolution.py
GONE, CAPTURED, DEMOTED, DAMAGED = range(4)                     # what became of the loser
NO_TOWN, SMALLER, BURNT, TAKEN = range(4)                       # and of the town
JOINED, PROMOTED, BOWED = 1, 2, 4                               # (bits) a convert, a promotion, the tribe submits
VILLAGERS, TOWNSMEN = 254, 255                                  # who defended, when it was not a unit
AWAY = 1 | 4 | 8 | 16 | 32                                      # flags: dug in, a pioneer at work, or under orders (tools/orders.py)
SENTRY = 16                                                     # self.flag, as in tools/orders.py
GEAR = [0, 1, 4, 5, 2, 3]                                       # the order 'g' goes through: colonist, soldier, dragoon, scout, pioneer, missionary
BASE = [next(f[0] for f in ec.FAMILY if b in f) for b in range(42)]
SAFE = (0, 1, 2, 21, 24, 27, 32, 35, 39)                        # raiders do not burn these
WORKS_IN = {3: 15, 12: 18, 37: 16}                              # the job a burnt building ends


import powers                                           # (it uses the tables above)


class Combat:
    def combat_start(self):
        self.flag = [0] * len(self.units)
        self.fight = 0                                          # a screen is open: ASK, RESULT, PRIZE
        self.haul = dict(unit=0, pick=0, pct=0, sum=0)
        self.prize, self.prize_pick = [], 0                     # [good, tons] of a beaten ship
        self.bat = dict(unit=0, x=0, y=0, pick=0, att=0, dfn=0, who=0, end=0, fate=0, town=0, extra=0, sum=0)

    def nation_of(self, i): return self.units[i][3]
    def is_ship(self, i): return self.units[i][2] in mv.SHIPS
    def town_at(self, x, y): return next((k for k, c in enumerate(self.cols) if (c[0], c[1]) == (x, y)), None)
    def village_at(self, x, y): return next((n for n, v in enumerate(self.vils) if (v[0], v[1]) == (x, y)), None)
    def forts(self, k): return sum(self.recs[k][0] >> b & 1 for b in range(3))

    # --- strengths
    def strength(self, i, table):
        u = self.units[i]
        s = (table[u[2]] - (2 if u[2] == ARTILLERY and self.flag[i] & HURT else 0)) * 8
        if u[2] in (SOLDIER, DRAGOON) and self.spec[i] == VETERAN or u[2] == PRIVATEER and u[3] == 0 and self.has_father(DRAKE):
            s += s >> 1
        if self.is_ship(i):
            s -= mv_holds(u[2]) - self.free_holds(i)
        return s

    def cover(self, x, y, native, sly, fort):
        """(what the place adds to the defender, in quarters; what it adds to the attacker)"""
        bonus = ambush = 0
        n, k = self.village_at(x, y), self.town_at(x, y)
        if n is not None:
            v = self.village[n]
            bonus = 4 if na.LEVEL[v['tribe']] >= 2 else 2
            if v['flags'] & na.CAPITAL: bonus *= 2
        elif k is not None:
            bonus = 2 + 2 * self.forts(k)
        else:
            t = TERRAIN[ec.terrain_row(self.terrain[y * mv.W + x])]
            if sly and not native: ambush = t                   # an ambush: the land helps the braves, or the rebels (AMBUSHHINT)
            else: bonus = t
        if fort and bonus < 5:
            bonus += 2
        return bonus, ambush

    def defence(self, i, sly):
        u = self.units[i]
        bonus, ambush = self.cover(u[0], u[1], u[3] == 4, sly, self.flag[i] & FORT and not self.is_ship(i))
        return (bonus + 4) * self.strength(i, DEF) >> 2, ambush

    def defender(self, x, y, nation, sly):
        """the best defender of a square, the last of equals (PORT: compared without the original's 16 bit overflow); None when nobody there can fight"""
        best, sea, town = None, self.land.is_water(x, y), self.town_at(x, y) is not None
        for i, u in enumerate(self.units):
            if (u[0], u[1]) != (x, y) or u[3] in (nation, 7) or self.is_ship(i) != sea or town and ATT[u[2]] == 0:
                continue
            d = self.defence(i, sly)[0]
            if u[2] == ARTILLERY:
                if town: d *= 2 if nation == 4 else 1
                elif not self.flag[i] & FORT: d >>= 3
            score = d, -self.strength(i, DEF)
            if best is None or score >= best[0]:
                best = score, i
        return best and best[1]

    def odds(self, i, x, y):
        """(attack, defence, the defending unit or None: the people of the town or village)"""
        u, native = self.units[i], self.units[i][3] == 4
        sly = native or u[3] == 0 and self.rebellion and self.town_at(u[0], u[1]) is None
        d, k, n = self.defender(x, y, u[3], sly), self.town_at(x, y), self.village_at(x, y)
        if d is not None:
            dfn, ambush = self.defence(d, sly)
            weak, mine, kind = DEF[self.units[d][2]] < 2, self.units[d][3] == 0, self.units[d][2]
        else:
            if n is not None:
                t = self.tribe[self.village[n]['tribe']]
                s, mine = DEF[BRAVE + (t['muskets'] > 0) + 2 * (t['horses'] >= 25)], False
            else:
                mine = self.cols[k][2] == 0
                s = 1 + int(mine and self.has_father(REVERE) and ec.u16(self.recs[k], ec.R_GOODS + 2 * ec.MUSKETS) >= 50)
            bonus, ambush = self.cover(x, y, n is not None, sly, False)
            dfn, weak, kind = (bonus + 4) * s * 8 >> 2, s < 2, None
        att = (ambush + 4) * self.strength(i, ATT) >> 2
        att = att * 3 >> 1
        if u[3] == 0 and n is not None and self.realm == 2: att = att * 3 >> 1          # (the Spanish: tools/start.py)
        if u[3] == 0: att += 4 - self.hard
        if mine: dfn += 4 - self.hard
        if self.moves[i] < 3: att = att * self.moves[i] // 3
        if not self.is_ship(i) and weak and ATT[u[2]] > 1: dfn >>= 1
        if k is None and n is None:
            if u[2] == ARTILLERY and not (d is not None and self.flag[d] & FORT): att >>= 2
            if kind == ARTILLERY and not self.flag[d] & FORT: dfn >>= 2
        elif kind == ARTILLERY and native:
            dfn *= 2
        if k is not None:
            towns = [c for c in self.cols if c[2] == self.cols[k][2]]
            if u[3] not in (0, KING) and len(towns) == 1: att = 0              # (the last town cannot fall)
            if mine and self.cols[k][3] >= sum(c[3] for c in towns) >> 1: dfn += (4 - self.hard) * 4
            if self.rebellion:                                  # MANUAL: bombardment, and whoever in the town is on his side
                with_us = self.colony(k).sons()
                if u[3] == KING: att += att * (150 - with_us) // 100
                elif u[3] == 0: att += att * ((0 if self.next_father == 100 else 50) + with_us) // 100          # (100: no help has come yet, tools/revolution.py)
        return att, dfn, d

    # --- casualties
    def empty(self, i):
        """what he carries is lost, and who is aboard"""
        for j in range(len(self.units)):
            if self.board[j] == i + 1:
                self.empty(j)
                self.remove_unit(j)
        self.holds = [h for h in self.holds if h[0] != i]

    def lose_unit(self, i):
        self.empty(i)
        if self.units[i][3] == 4:
            v = self.village[self.spec[i]]
            v['flags'] |= LACKS_BRAVE
        self.remove_unit(i)

    def send_home(self, i, by):
        """WINDOWS: a damaged ship: to the nearest town with a drydock, else to Europe, for as long as the damage takes (`by`: the winner's defence)"""
        u = self.units[i]
        if u[3] != 0:
            return self.lose_unit(i)
        self.empty(i)
        best = None
        for k, c in enumerate(self.cols):
            if c[2] == 0 and self.recs[k][0] >> ec.DRYDOCK & 1:
                n = na.dist(c[0] - u[0], c[1] - u[1])
                if n and (best is None or n <= best[0]):
                    best = n, c
        self.moves[i] = 0
        self.flag[i] = HURT
        turns = max(12 if u[2] == FRIGATE else 1, min(by, DEF[u[2]]))      # TABLE (hunk 86 +$D02, hunk 79 +$1C6): a turn for each point of the winner's defence, at most for each of its own
        if best:
            u[0], u[1] = best[1][:2]
            self.work[i] = turns                                # (mend())
        elif self.rebellion:
            self.lose_unit(i)                                   # (Europe is closed)
        else:
            u[0], u[1] = europe.TO_EUROPE, turns

    def mend(self):
        """TABLE (hunk 79 +$122): ships under repair in a town, two turns' work in each"""
        for i, u in enumerate(self.units):
            if u[3] == 0 and self.is_ship(i) and self.flag[i] & HURT and u[0] < 58:
                self.work[i] = max(0, self.work[i] - 2)
                if not self.work[i]: self.flag[i] &= ~HURT

    def fort_fire(self, i):
        """ship i has just moved: the forts beside her open fire if they are an enemy's.  True when she is gone from there"""
        u = self.units[i]
        if not self.is_ship(i) or self.town_at(u[0], u[1]) is not None:
            return False
        self.patrol(i)
        for k, c in enumerate(self.cols):
            if max(abs(c[0] - u[0]), abs(c[1] - u[1])) > 1 or not self.at_war(u[3], c[2]) or 0 in (u[3], c[2]) and self.secret(u[3] + c[2]) or self.forts(k) < 2:
                continue
            guns = 8 * (self.forts(k) - 1) + 7 * sum(w[:3] == [c[0], c[1], ARTILLERY] and w[3] == c[2] for w in self.units)
            self.moves[i] = max(0, self.moves[i] - 3)
            mine, said = u[3] == 0, MISSED
            if self.range(1, guns + DEF[u[2]]) <= guns:
                said = HIT
                if self.range(1, guns + HULL[u[2]]) > HULL[u[2]]:
                    said = SUNK
                    self.lose_unit(i)
                else: self.send_home(i, guns)
                if u[3] == 7: said = SUNK
            if mine: self.events = [(k, 'fort', said)]
            elif said != MISSED and c[2] == 0: self.events.append((k, 'guns', 0))
            if said != MISSED: return True
        return False

    # --- warships
    def hunts(self, i, j):
        """would warship i attack ship j?  (a privateer flies no flag: he needs no war)"""
        a, b = self.units[i][3], self.units[j][3]
        return self.at_war(a, b) or a != b and a < 4 and b < 4 and self.units[i][2] == PRIVATEER

    def patrol(self, i):
        """ship i has just moved: the first stronger warship beside her that would attack her slows her, unless she slips past"""
        u = self.units[i]
        for j, w in enumerate(self.units):
            if self.is_ship(j) and max(abs(w[0] - u[0]), abs(w[1] - u[1])) <= 1 and ATT[w[2]] > ATT[u[2]] and self.hunts(j, i) and self.town_at(w[0], w[1]) is None:
                a = self.ship_speed(i)
                if self.range(1, a + self.ship_speed(j)) > a:
                    self.moves[i] = max(0, self.moves[i] - 3)
                    if u[3] == 0: self.events = [(None, 'slowed', w[2])]
                return

    def prey(self, i):
        """(how far, which): the nearest ship at sea for warship i, the first of equals; or None"""
        u, best = self.units[i], (HUNT + 1, None)
        for j, w in enumerate(self.units):
            n = max(abs(w[0] - u[0]), abs(w[1] - u[1]))
            if n < best[0] and self.is_ship(j) and w[0] < 240 and self.hunts(i, j) and self.town_at(w[0], w[1]) is None: best = n, j
        return best if best[1] is not None else None

    def lies_off(self, i):
        """beside an enemy's port she waits there for his ships"""
        u = self.units[i]
        return any(max(abs(c[0] - u[0]), abs(c[1] - u[1])) <= 1 and (self.at_war(u[3], c[2]) or u[2] == PRIVATEER and c[2] < 4 and c[2] != u[3]) for c in self.cols)

    def sea_turn(self, i):
        """a warship of the computer's chases and attacks, when the odds are not worse than 1 to 2: True when that decided her turn"""
        u, acted = self.units[i], False
        if ATT[u[2]] < 2: return False
        while self.moves[i] >= 3:
            found = self.prey(i)
            if found is None: return acted or self.lies_off(i)
            x, y = self.units[found[1]][:2]
            if found[0] <= 1:
                att, dfn, d = self.odds(i, x, y)
                if att * 2 < dfn: return acted
                self.storm(i, x, y, att, dfn, d)
                return True
            acted = True
            d = mv.DIRS.index(((x > u[0]) - (x < u[0]), (y > u[1]) - (y < u[1])))
            if not any(self.try_move(i, d + s & 7) for s in (0, 1, -1)):
                self.moves[i] = 0
            elif self.fort_fire(i): return True
        return acted

    def casualty(self, i, by, spent=False):
        """unit i has lost to unit `by`: what becomes of it"""
        u, w = self.units[i], self.units[by]
        if u[3] == 4:
            if spent or self.range(0, 1):                       # his gun and horse go back to the tribe
                t = self.tribe[self.village[self.spec[i]]['tribe']]
                if u[2] in (20, 22): t['muskets'] += 1
                if u[2] in (21, 22): t['horses'] += 25
        elif self.is_ship(i):
            if self.is_ship(by):
                # AMIGA, hunk 86 +$85A: a hold at a time while there is room, and the player says which (prize_key()).  PORT: not when he was attacked; and as the other powers' ships carry nothing that is
                # seen, a trader of theirs that he beats has up to three holds of anything but food
                if w[3] == 0 and not self.rebellion and u[2] < PRIVATEER and self.spec[i] not in (100, 101):
                    for _ in range(self.rnd() & 3):
                        n, g = self.range(20, 100), 1 + self.rnd() % 15
                        if self.room(i, g) >= n: self.stow(i, g, n)
                mine, self.prize = [h for h in self.holds if h[0] == i], []
                if w[3] == 0 and self.fight == RESULT: self.prize, mine = [h[1:] for h in mine], []
                for h in mine:
                    n = min(h[2], self.room(by, h[1]))
                    if n: self.stow(by, h[1], n)
            if self.is_ship(by) and self.range(1, GUNS[w[2]] + HULL[u[2]]) > HULL[u[2]]:
                self.lose_unit(i)
                return GONE
            self.send_home(i, DEF[w[2]] * (1 if self.is_ship(by) else 2))
            return GONE if self.rebellion and u[3] == 7 else DAMAGED
        elif not self.is_ship(by):
            if u[2] in (COLONIST, TREASURE, WAGON) and w[3] == 0:
                u[0], u[1], u[3] = w[0], w[1], 0
                self.moves[i] = self.flag[i] = 0
                if self.spec[i] == VETERAN and u[2] == COLONIST: self.spec[i] = FREE
                return CAPTURED
            fate = self.hurt(i)
            if fate is not None: return fate
        self.lose_unit(i)
        return GONE

    def improve(self, i, base, bonus):
        """WINDOWS: the winner may be promoted"""
        u, s = self.units[i], self.spec[i]
        hardens = s == VETERAN and u[3] == 0 and self.rebellion     # (into the Continental Army: tools/revolution.py)
        if u[2] not in (SOLDIER, DRAGOON) or s not in (19, 25, 26, FREE) and not hardens:
            return False
        chance = base + bonus + (self.hard if u[3] == 0 else -self.hard) - {26: 10, 25: 5}.get(s, 0)
        if not (u[3] == 0 and self.has_father(WASHINGTON)) and self.range(1, max(1, chance)) > bonus:
            return False
        if hardens: return self.harden(i)
        self.spec[i] = {26: 25, 25: FREE}.get(s, VETERAN)
        return True

    def ship_speed(self, i):
        t = self.units[i][2]
        n = (self.full_moves(i) + 3) * (2 if t == PRIVATEER else 1) + (3 if t == GALLEON else 0)
        return max(1, n - 4 * (mv_holds(t) - self.free_holds(i)))

    def lose_town(self, k):
        c = self.cols[k]
        self.world.colonies.discard((c[0], c[1]))
        c[0] = c[1] = 255
        c[2] = 7

    # --- the player attacks
    def can_attack(self, i, d):
        """does a step that way mean a fight?  (a scout goes into a village to talk)"""
        u = self.units[i]
        x, y = u[0] + mv.DIRS[d][0], u[1] + mv.DIRS[d][1]
        if not ATT[u[2]] or not self.moves[i] or self.board[i] or not (1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2) or not self.blocked_for(u[3], x, y):
            return False
        if self.land.is_water(x, y) != self.is_ship(i) or u[2] == SCOUT and self.village_at(x, y) is not None:
            return False
        return not (self.rebellion and any(0 < n < 4 and (a, b) == (x, y) for a, b, n in [c[:3] for c in self.cols] + [[w[0], w[1], w[3]] for w in self.units]))      # NOWARSDURINGREV

    def seems_peace(self, who, x, y):
        n = self.units[who][3] if who is not None else self.cols[self.town_at(x, y)][2]
        return self.pact_with(n) == powers.PEACE or self.secret(n)

    def ask_fight(self, i, d):
        u = self.units[i]
        x, y = u[0] + mv.DIRS[d][0], u[1] + mv.DIRS[d][1]
        att, dfn, who = self.odds(i, x, y)
        self.fight = ASK
        self.breaks = self.pact_with(self.units[who][3] if who is not None else self.cols[self.town_at(x, y)][2] if self.town_at(x, y) is not None else 4) != powers.STRANGERS and self.seems_peace(who, x, y) and u[2] != PRIVATEER and not (who is not None and self.units[who][2] == PRIVATEER)
        self.bat.update(n=3 if u[2] in na.ARMED and self.village_at(x, y) is not None else 2, unit=i, x=x, y=y, pick=0, att=att, dfn=dfn, who=self.units[who][2] if who is not None else VILLAGERS if self.village_at(x, y) is not None else TOWNSMEN)

    def fight_key(self, k):
        b = self.bat
        if self.fight >= OFFER: return self.treasure_key(k)
        if self.fight == PRIZE: return self.prize_key(k)
        if k in ('w', 'x'):
            if self.fight == ASK: b['pick'] = (b['pick'] + (1 if k == 'x' else b['n'] - 1)) % b['n']
        elif k in ('b', 'enter'):
            if self.fight == ASK and b['pick'] == 2:            # tribute (tools/natives.py)
                self.fight = 0
                self.demand_of(b['unit'], self.village_at(b['x'], b['y']))
            elif self.fight == ASK and b['pick']:
                self.fight = RESULT
                self.attack(b['unit'], b['x'], b['y'])
            elif self.fight == RESULT and self.prize_left(): self.fight = PRIZE
            else:
                self.fight = 0

    def prize_left(self):
        """what of the beaten ship's cargo there is room for"""
        self.prize = [h for h in self.prize if self.room(self.bat['unit'], h[0])]
        self.prize_pick = 0
        return len(self.prize)

    def prize_key(self, k):
        """AMIGA, hunk 86 +$150 (@PICKACARGO): one at a time, or no more"""
        n = len(self.prize)
        if k in ('w', 'x'): self.prize_pick = (self.prize_pick + (1 if k == 'x' else n)) % (n + 1)
        elif k in ('b', 'enter'):
            if self.prize_pick < n:
                g, tons = self.prize.pop(self.prize_pick)
                self.stow(self.bat['unit'], g, min(tons, self.room(self.bat['unit'], g)))
                if self.prize_left(): return
            self.prize = []
            self.fight = 0

    def attack(self, i, x, y):
        b, u = self.bat, self.units[i]
        b.update(end=LOST, fate=GONE, town=NO_TOWN, extra=0, sum=0)
        k, n = self.town_at(x, y), self.village_at(x, y)
        att, dfn, d = self.odds(i, x, y)
        b.update(att=att, dfn=dfn)
        t = None
        if n is not None or d is not None and self.units[d][3] == 4:
            v = self.village[n if n is not None else self.spec[d]]
            tribe = v['tribe']
            t = self.tribe[tribe]
            t['met'] = 1
            if n is not None: v['anger'] += 256
            self.offend(tribe, (5 + self.hard) * (1 if n is None else 6 if v['flags'] & na.CAPITAL else 2))
        won = self.range(1, max(1, att + dfn)) <= att
        foe = self.units[d][3] if d is not None else self.cols[k][2] if k is not None else 4
        if foe < 4 and not (d is not None and self.units[d][2] == PRIVATEER):
            if u[2] == PRIVATEER: self.piracy(foe)              # MANUAL: privateers fly no flag, but rumors travel
            else: self.settle_pact(0, foe, powers.WAR)
        self.moves[i] = 0
        if d is not None and self.is_ship(i) and ATT[u[2]] > ATT[self.units[d][2]]:
            a, e = self.ship_speed(i), self.ship_speed(d)
            if self.range(1, a + e) <= e:
                b['end'] = EVADED
                return
        if not won:
            if d is not None: self.improve(d, dfn, att)
            b['fate'] = self.casualty(i, d) if d is not None else self.beaten(i)
            return
        b['end'] = WON
        if d is not None:
            b['fate'] = self.casualty(d, i)
            if self.improve(i, att, dfn): b['extra'] |= PROMOTED
            return
        if k is not None:                                       # nobody left to fight: the town is ours
            b['town'] = TAKEN
            u[0], u[1] = x, y
            for j, w in enumerate(self.units):
                if w[0] == x and w[1] == y and w[3] != 0: self.casualty(j, i)
            r = self.recs[k]
            self.plunder(k, 0)
            self.cols[k][2] = 0
            if self.rebellion and not self.cuts & 0x2000:       # AMIGA (hunk 86 +$3130, @HOWTOWIN): the first one in the war (TOLD_TO_WIN in src/game.h)
                self.cuts |= 0x2000
                self.box()
            ec.put16(r, ec.R_BELLS, ec.u16(r, ec.R_BELLS) * 2 // 3)
            return
        capital, mission = v['flags'] & na.CAPITAL, v['mission']
        b['town'] = SMALLER if v['size'] > 1 else BURNT
        if v['size'] > 1: v['size'] -= 1
        else: self.lose_village(n)
        if self.improve(i, att, dfn): b['extra'] |= PROMOTED
        if mission & 15 == 0:
            chance = 4 + (4 if mission & na.EXPERT else 0) + (4 if self.has_father(SEPULVEDA) else 0) - (4 if self.has_father(LAS_CASAS) else 0)
            if self.range(0, 12) < chance and self.new_unit(0, u[0], u[1], ec.CONVERT):
                b['extra'] |= JOINED
        if b['town'] == BURNT:
            if mission & 15 == 0:
                self.new_unit(MISSIONARY, x, y, JESUIT if mission & na.EXPERT else FREE)
            b['sum'] = self.loot(na.LEVEL[tribe], capital)
            if b['sum'] and not self.new_unit(TREASURE, x, y, b['sum']): b['sum'] = 0
            if capital:
                if t['anger'] > 15: self.offend(tribe, 15 - t['anger'])
                for w in self.village:
                    if w['tribe'] == tribe: w['anger'] = 0
                b['extra'] |= BOWED

    def beaten(self, i):
        """by the people of a town or village, who capture nobody"""
        fate = self.hurt(i)
        if fate is not None: return fate
        self.lose_unit(i)
        return GONE

    def hurt(self, i):
        """soldiers lose their horses or muskets, a gun is damaged: None when that is not what happens"""
        u, less = self.units[i], {DRAGOON: SOLDIER, CONT_CAVALRY: CONT_ARMY, CAVALRY: REGULAR, SOLDIER: MISSIONARY if self.spec[i] == JESUIT else COLONIST, CONT_ARMY: COLONIST}
        if u[2] in less:
            u[2] = less[u[2]]
            self.moves[i] = min(self.moves[i], self.full_moves(i))
            return DEMOTED
        if u[2] == ARTILLERY and not self.flag[i] & HURT:
            self.flag[i] |= HURT
            return DAMAGED

    def lose_village(self, n, mine=True):
        v = self.village[n]
        for i, u in enumerate(self.units):
            if u[3] == 4 and self.spec[i] == n: self.remove_unit(i)
        t = self.tribe[v['tribe']]
        v['x'] = v['y'] = 255
        self.vils[n] = (255, 255) + tuple(self.vils[n][2:])
        v['mission'] = na.NONE
        if mine: self.burned = min(255, self.burned + 1)
        self.count[v['tribe']] -= 1
        left = self.count[v['tribe']]
        if left:
            t['herds'] -= t['herds'] // (left + 1)
            t['horses'] -= t['horses'] // (left + 1)

    def loot(self, level, capital, ours=True):
        """WINDOWS: in hundreds of gold"""
        cortes, n = ours and self.has_father(CORTES), 0
        if level < 2:
            if self.range(0, 2 if level else 6) == 0 or capital or cortes:
                n = self.range(3, 8) if level else self.range(2, 4)
            if capital: n *= 2
            return n + (n >> 1 if cortes else 0)
        if level == 2:
            return ((self.range(4, 10) if capital else self.range(2, 6)) + (6 if cortes else 0)) * 10
        return ((25 if capital else 16) + (10 if cortes else 0)) * (self.range(0, 4) + 2)

    def takes(self, ship, i):
        """TABLE, and @LOSTCITY: treasure needs all six holds of a galleon, anybody else one"""
        return self.free_holds(ship) > (5 if self.units[i][2] == TREASURE else 0)

    def cash(self, i, pct):
        n = self.spec[i] * (100 - pct)
        self.gold += n
        self.haul = dict(self.haul, pct=pct, sum=(self.haul['sum'] if self.fight == CASHED else 0) + n)
        self.fight = CASHED
        self.lose_unit(i)
        return True

    def treasure_home(self, i):
        """treasure has come to a port, or to Europe: True when it is sold, or the King offers to take it.  AMIGA (hunk 47 +$CFA, hunk 86 +$1BB6): he does when the player has no galleon, and keeps twice the tax, at
        least 50% and 5 more for each level; or when Cortes is in the Congress, for the tax alone; 90% at most.  Who has a galleon takes it himself, and pays the tax there, at most 50% (hunk 63 +$87C).
        In the War of Independence foreign agents buy it, for all it is worth"""
        u = self.units[i]
        if u[2] != TREASURE: return False
        if u[0] == europe.IN_PORT: return self.cash(i, min(50, self.tax))
        if self.town_at(u[0], u[1]) is None or not self.land.coastal(u[0], u[1]): return False
        if self.rebellion: return self.cash(i, 0)
        pct = self.tax
        if not self.has_father(CORTES):
            if any(w[2] == GALLEON and w[3] == 0 for w in self.units): return False
            pct = max(50 + 5 * self.hard, 2 * self.tax)
        self.haul = dict(self.haul, unit=i, pick=0, pct=min(90, pct))
        self.fight = OFFER
        return True

    def treasure_key(self, k):
        if k in ('w', 'x') and self.fight == OFFER: self.haul['pick'] ^= 1
        elif k in ('b', 'enter'):
            if self.fight == OFFER and not self.haul['pick']: self.cash(self.haul['unit'], self.haul['pct'])
            else: self.fight = 0

    # --- orders on the map
    def dig_in(self):
        """'u': the chosen soldier digs in, and is passed over until he is woken: 'u' again with the cursor on him"""
        if self.sel != 255:
            u = self.units[self.sel]
            if not self.is_ship(self.sel) and not self.board[self.sel]:
                self.flag[self.sel] |= FORT
                self.select_next()
        else:
            for i, u in enumerate(self.units):
                if u[3] == 0 and u[:2] == self.cur and self.flag[i] & AWAY:
                    self.flag[i] &= ~AWAY
                    self.sel = i
                    break

    def change_gear(self, i, r, to):
        """a person in the town with record r hands in what he has and takes what a unit of type `to` carries; False, and nothing happens, when that is not there"""
        u, goods = self.units[i], (ec.MUSKETS, ec.HORSES, ec.TOOLS)
        have = [ec.u16(r, ec.R_GOODS + 2 * g) + n for g, n in zip(goods, ec.KIT[u[2]])]
        have[2] -= self.tools_used(i)
        if any(h < n for h, n in zip(have, ec.KIT[to])) or to == MISSIONARY and not r[ec.CHURCH >> 3] >> (ec.CHURCH & 7) & 1: return False
        for g, h, n in zip(goods, have, ec.KIT[to]): ec.put16(r, ec.R_GOODS + 2 * g, h - n)
        u[2], self.work[i] = to, 0
        self.moves[i] = min(self.moves[i], self.full_moves(i))
        return True

    def gear(self):
        """'g' (PORT): the chosen person in one of the player's towns takes up the next trade there is gear for, and hands in what he had"""
        i = self.sel
        if i == 255 or self.units[i][2] > 5 or self.board[i]:
            return
        u = self.units[i]
        k = self.town_at(u[0], u[1])
        if k is None or self.cols[k][2] != 0:
            return
        at = GEAR.index(u[2])
        next(n for n in range(1, 7) if self.change_gear(i, self.recs[k], GEAR[(at + n) % 6]))

    # --- the same by hand, on the town's screen (MANUAL: a colonist takes up the muskets, horses or tools that are dragged to him; the rest PORT)
    @staticmethod
    def with_good(kind, good):
        """what a unit of this type becomes with it, or None"""
        return {ec.TOOLS: 2, ec.MUSKETS: DRAGOON if kind in (SCOUT, DRAGOON) else SOLDIER, ec.HORSES: DRAGOON if kind in (SOLDIER, DRAGOON) else SCOUT}.get(good)

    def outside(self, k):
        """the units outside the gate of town k"""
        return [i for i, u in enumerate(self.units) if u[3] == 0 and u[2] < 12 and not self.board[i] and u[:2] == self.cols[k][:2]]

    def by_hand(self, what, who, good=0):
        """in the open town: 'take' unit who takes the good, 'equip' colonist who leaves with it, 'back' he hands in all he has, 'bless' he becomes a missionary, 'settle' he joins the town, 'wait' he
        goes aboard the next ship that leaves ('stay': or no longer), 'empty' hold number who goes into the warehouse"""
        self.sure = 0
        c = self.colony(self.open)
        r = c.r
        if what == 'wait':
            if self.ship != 255 and self.units[self.ship][2] != 12: self.flag[who] |= SENTRY           # (not aboard a wagon train)
        elif what == 'stay': self.flag[who] &= ~SENTRY
        elif what == 'empty':
            _, g, n = self.holds.pop(who)
            ec.put16(r, ec.R_GOODS + 2 * g, c.stock(g) + n)
        elif what == 'leave':                                   # (the menu of professions: as unit type `good`)
            if self.must_stay(c, good in (SOLDIER, DRAGOON)) or not self.new_unit(0, c.x, c.y, c.spec(who)): return
            c.remove(who)
            self.cols[self.open][3] = c.pop()
            if self.csel >= c.pop(): self.csel = 0
        elif what == 'equip':
            to = self.with_good(0, good)
            if to is None or self.must_stay(c, to == SOLDIER) or c.stock(good) < max(ec.KIT[to]): return
            u = self.new_unit(0, c.x, c.y, c.spec(who))
            if not u: return
            c.remove(who)
            self.cols[self.open][3] = c.pop()
            if self.csel >= c.pop(): self.csel = 0
            self.change_gear(u - 1, r, to)
        elif self.units[who][2] <= 5:
            if what == 'settle':
                if self.can_join(who) is None: return
                c.join(self.spec[who], self.free(self.open), self.units[who][2], self.tools_used(who))
                self.cols[self.open][3] = c.pop()
                self.remove_unit(who)
                if self.sel == who: self.sel = 255
                self.csel = c.pop() - 1
            else:
                to = 0 if what == 'back' else MISSIONARY if what == 'bless' else self.with_good(self.units[who][2], good)
                if to is not None: self.change_gear(who, r, to)

    # --- braves
    def raise_braves(self):
        """WINDOWS: a village that has lost a brave brings up another"""
        for n, v in enumerate(self.village):
            if v['x'] == 255 or not v['flags'] & LACKS_BRAVE:
                continue
            v['growth'] += v['size']
            if v['growth'] < 20:
                continue
            v['growth'] = 0
            v['flags'] &= ~LACKS_BRAVE
            t, kind = self.tribe[v['tribe']], BRAVE
            i = next((i for i, u in enumerate(self.units) if u[3] == 7 and u[2] >= BRAVE and self.spec[i] == n), None)
            if i is None:
                continue
            if t['muskets'] > 0:
                if self.range(0, self.hard) == 0: t['muskets'] -= 1
                kind += 1
            if t['horses'] >= 50:
                t['horses'] -= 50
                kind += 2
            self.units[i][:] = [v['x'], v['y'], kind, 4]
            self.moves[i] = self.full_moves(i)

    # --- the other powers' soldiers
    def keeps_land(self, i):
        """AMIGA (hunk 84 +$248E): a unit that fights, of a European power or the King's, that is dug in on land keeps every other nation from working its square, at war or not; so does a pioneer of the player's"""
        u = self.units[i]
        return bool(self.flag[i] & FORT) and u[3] < 6 and u[3] != 4 and not self.is_ship(i) and (DEF[u[2]] > 1 or u[2] == 2 and u[3] == 0)

    def blockade(self, i):
        """AMIGA (hunk 83 +$5A6A): a soldier who has nothing better to do, alone on his square beside another nation's town, stays there and digs in; he thinks again each turn"""
        u = self.units[i]
        if self.town_at(*u[:2]) is not None or any(w[:2] == u[:2] for j, w in enumerate(self.units) if j != i): return False
        if not any(c[2] not in (7, u[3]) and max(abs(c[0] - u[0]), abs(c[1] - u[1])) < 2 for c in self.cols): return False
        self.flag[i] |= DUG_IN
        return True

    def hold_land(self):
        """whoever works where an enemy has dug in finds something else to do"""
        for i, u in enumerate(self.units):
            if self.keeps_land(i) and u[0] < mv.W: self.clear_square(*u[:2])

    def clear_square(self, x, y):
        """in the towns beside (x, y), whoever is where he may no longer be finds something else to do"""
        for k, c in enumerate(self.cols):
            if max(abs(c[0] - x), abs(c[1] - y)) != 1: continue
            for d in range(8):
                who = self.recs[k][ec.R_FIELD + d]
                if who != ec.NOBODY and not self.free(k)(d): self.colony(k).place(who, self.free(k))

    def rival_turn(self, i):
        """PORT: a soldier or gun of a power at war: True when that decided his turn.  He attacks beside him when the odds are not worse than 1 to 2, or marches on the nearest town of an enemy within MARCH of
        his home; in peace he goes home"""
        u, home, me = self.units[i], self.home[i], self.units[i][3]
        self.flag[i] &= ~DUG_IN
        if WAGON <= u[2] < PRIVATEER and self.spec[i] not in (100, 101): return self.ply(i)          # (nor on an errand: tools/voyages.py)
        if self.is_ship(i): return self.sea_turn(i)
        if u[2] == TREASURE:                            # AMIGA, hunk 83: it makes for their nearest town, and there the whole of it is theirs (the spies report it).  PORT: beside the town is near enough
            towns = [c for c in self.cols if c[2] == me]
            if towns:
                c = min(towns, key=lambda c: max(abs(c[0] - u[0]), abs(c[1] - u[1])))
                if max(abs(c[0] - u[0]), abs(c[1] - u[1])) < 2:
                    self.pay_in(me, 100 * self.spec[i])
                    self.lose_unit(i)
                else: self.march(i, c)
            return True
        if ATT[u[2]] < 2:
            return False
        goal = None
        if self.embattled(me):
            if self.moves[i] >= 3:
                start = self.rnd()
                for n in range(8):
                    x, y = u[0] + mv.DIRS[start + n & 7][0], u[1] + mv.DIRS[start + n & 7][1]
                    if not (1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2) or self.land.is_water(x, y):
                        continue
                    k = self.town_at(x, y)
                    if k is not None and self.at_war(me, self.cols[k][2]) or any(w[0] == x and w[1] == y and self.at_war(me, w[3]) for w in self.units):
                        att, dfn, d = self.odds(i, x, y)
                        if att * 2 >= dfn and att:
                            self.storm(i, x, y, att, dfn, d)
                            return True
            best = 0
            for c in self.cols:
                if self.at_war(me, c[2]) and (me == KING or max(abs(c[0] - home[0]), abs(c[1] - home[1])) <= MARCH):
                    n = max(abs(c[0] - u[0]), abs(c[1] - u[1]))
                    if goal is None or n < best:
                        best, goal = n, (c[0], c[1])
        stay = goal is None or best < 2
        if goal is None and max(abs(u[0] - home[0]), abs(u[1] - home[1])) > 4:
            goal, stay = home, False
        if stay and self.blockade(i): return True
        if goal is None:
            return False
        self.march(i, goal)
        return True

    def storm(self, i, x, y, att, dfn, d):
        """one of them attacks an enemy of his, the player or another power, at (x, y)"""
        k, u = self.town_at(x, y), self.units[i]
        foe = self.units[d][3] if d is not None else self.cols[k][2]
        kind = self.units[d][2] if d is not None else TOWNSMEN
        if foe == 0 and PRIVATEER not in (kind, u[2]): self.betrayed(u[3])
        won = self.range(1, max(1, att + dfn)) <= att
        self.moves[i] = 0
        if self.is_ship(i) and ATT[u[2]] > ATT[kind]:
            a, e = self.ship_speed(i), self.ship_speed(d)
            if self.range(1, a + e) <= e:
                if foe == 0: self.events.append((None, 'evaded', kind))
                return
        if not won:
            if d is not None: self.improve(d, dfn, att)
            if foe == 0: self.events.append((k, 'beaten', kind))
            if d is not None: self.casualty(i, d)
            else: self.beaten(i)
            return
        if d is not None:
            fate = self.casualty(d, i)
            self.improve(i, att, dfn)
            if foe == 0: self.events.append((None, 'shiphit' if self.is_ship(i) and fate == DAMAGED else 'lost', kind))
            return
        u[0], u[1] = x, y                                       # nobody left to fight: the town is theirs
        self.home[i] = x, y
        self.flag[i] |= FORT
        for j, w in enumerate(self.units):
            if w[0] == x and w[1] == y and w[3] != u[3]: self.casualty(j, i)
        r = self.recs[k]
        self.plunder(k, u[3])
        self.cols[k][2] = u[3]
        ec.put16(r, ec.R_BELLS, ec.u16(r, ec.R_BELLS) * 2 // 3)
        if foe == 0: self.events.append((k, 'taken', 0))

    def ply(self, i):
        """PORT: a wagon train or merchant ship of theirs goes from town to town: another every 16 turns"""
        u, n = self.units[i], len(self.cols)
        for k in range(n):
            c = self.cols[((self.turn >> 4) + i + k) % n]
            if c[2] == u[3] and (not self.is_ship(i) or self.land.coastal(*c[:2])):
                self.march(i, c)
                if self.is_ship(i): self.fort_fire(i)
                return True
        return False

    def march(self, i, goal):
        u = self.units[i]
        for _ in range(3):
            dx, dy = goal[0] - u[0], goal[1] - u[1]
            if not self.moves[i] or max(abs(dx), abs(dy)) < 2:
                break
            d = mv.DIRS.index(((dx > 0) - (dx < 0), (dy > 0) - (dy < 0)))
            r = self.rnd() & 3
            self.try_move(i, d + (r == 1) - (r == 2) & 7)

    def raid(self, i, x, y):
        """a brave attacks the people of a power at (x, y)"""
        v = self.village[self.spec[i]]
        tribe = v['tribe']
        t = self.tribe[tribe]
        k = self.town_at(x, y)
        att, dfn, d = self.odds(i, x, y)
        won = self.range(1, max(1, att + dfn)) <= att
        u, forced = self.units[i], False
        if u[2] == BRAVE and d is not None and self.units[d][2] == ARTILLERY:
            won, forced = False, True
        self.moves[i] = anger = 0
        ours = (self.units[d][3] if d is not None else self.cols[k][2]) == 0        # the player's?
        if ours:
            v['anger'] = 0
            if k is not None: self.cut(woodcuts.RAID)
        tell = self.events.append if ours else lambda e: None
        kind = self.units[d][2] if d is not None else TOWNSMEN
        if won and d is not None:
            self.casualty(d, i)
            tell((None, 'lost', kind))
            anger = self.hard // 2 - 5
            if k is None:
                if kind in (DRAGOON, SCOUT) and u[2] in (19, 20):
                    u[2] += 2
                    t['herds'] += 1
                elif kind == SOLDIER and u[2] in (19, 21):
                    u[2] += 1
        elif won:
            r = self.recs[k]
            if r[ec.R_POP] > 1:
                self.colony(k).remove(self.range(0, r[ec.R_POP] - 1))
                self.cols[k][3] = r[ec.R_POP]
                tell((k, 'killed', 0))
                if not ours: self.spies(k, i, tribes.HAVOC)
                anger = self.hard - 10
            else:
                for j in range(len(self.units)):
                    if (self.units[j][0], self.units[j][1]) == (x, y): self.casualty(j, i)
                t['herds'] += ec.u16(r, ec.R_GOODS + 2 * ec.HORSES) > 0
                t['muskets'] += ec.u16(r, ec.R_GOODS + 2 * ec.MUSKETS) > 0
                self.lose_town(k)
                tell((k, 'destroyed', 0))
                if ours: self.cut(woodcuts.FIRE)
                if not ours: self.spies(k, i, tribes.RAZED)
                anger, k = -50, None
        if won and k is not None or not won:
            if not won:
                if d is not None: self.improve(d, dfn, att)
                if k is None: tell((None, 'beaten', kind))
            self.casualty(i, d if d is not None else i, won)
            if not won and k is not None and ours:
                anger = self.sack(k, t, forced)
        if anger and ours:
            self.offend(tribe, anger)

    def spies(self, k, i, what):
        if not self.plea:
            self.plea = tribes.SPIES
            self.wish.update(town=k, v=self.spec[i], say=what, pick=0)

    def sack(self, k, t, forced):
        """WINDOWS: what a raid that was beaten off still does to the town: how much better the tribe feels"""
        c, r = self.colony(k), self.recs[k]
        what = 0
        if self.range(0, 12) - 1 >= 1 + 3 * self.forts(k) or forced:
            what = self.range(1, 4)
            if what == 2 and (self.range(0, 8) > self.hard + 2 or c.has(1)): what = 1
            if what == 4 and c.has(0): what = 1
            if what == 3 and c.has(2): what = 0
            if what == 1 and c.has(0) and self.range(0, 8) > self.hard: what = 0
        if what == 1:
            for n in range(100):
                g = self.range(0, 15)
                if n == 0 and t['herds'] == 0 and c.stock(g) > 52 and self.range(0, 1) == 0: g = ec.HORSES
                if c.stock(g) >= 10:
                    most = c.stock(g) >> 1
                    n = self.range(min(10, most), most)
                    ec.put16(r, ec.R_GOODS + 2 * g, c.stock(g) - n)
                    if g == ec.HORSES:
                        t['herds'] += 1
                        t['horses'] += 25
                    if g == ec.MUSKETS: t['muskets'] += 1 + (n >= 50)
                    self.events.append((k, 'stolen', g))
                    return -4
        elif what == 2:
            for n in range(100):
                b = self.range(0, 41)
                if c.has(b) and b not in SAFE and BASE[b] != 9 and not (r[ec.R_ITEM] < 42 and BASE[b] == BASE[r[ec.R_ITEM]]):
                    while b < 41 and ec.PREV[b + 1] == b and c.has(b + 1): b += 1
                    self.burn(r, b)
                    self.events.append((k, 'burnt', b))
                    return -12
        elif what == 3:
            for i, u in enumerate(self.units):
                if u[3] == 0 and self.is_ship(i) and (u[0], u[1]) == (self.cols[k][0], self.cols[k][1]):
                    self.events.append((k, 'shiphit', u[2]))
                    self.send_home(i, 16)
                    return -16
        elif what == 4:
            people = sum(c[3] for c in self.cols if c[2] == 0)
            most = min(32767, r[ec.R_POP] * min(self.gold, 32767) // (people + 1) + 10)         # (PORT: the original's numbers are 32 bits)
            if most >= 50:
                n = self.range(50, most)
                if self.gold >= n:
                    self.gold -= n
                    self.events.append((k, 'looted', 0))
                    return -8
        self.events.append((k, 'beaten', TOWNSMEN))
        return 0

    @staticmethod
    def burn(r, b):
        if BASE[b] == ec.WAREHOUSE:
            r[ec.R_WAREHOUSES] = max(0, r[ec.R_WAREHOUSES] - 1)
            b = ec.EXPANSION if r[ec.R_WAREHOUSES] else ec.WAREHOUSE
            r[ec.EXPANSION >> 3] &= ~(1 << (ec.EXPANSION & 7))
        r[b >> 3] &= ~(1 << (b & 7))
        for j in range(r[ec.R_POP]):
            if b in WORKS_IN and r[ec.R_FOLK + 2 * j] == WORKS_IN[b]: r[ec.R_FOLK + 2 * j] = ec.IDLE


def mv_holds(t): return europe.HOLDS[t]
