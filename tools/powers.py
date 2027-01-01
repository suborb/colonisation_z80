#!/usr/bin/env python3
"""Peace and war between the four European powers.  The reference for src/powers.c (tools/play_check.py, tools/game_check.py); the attacks themselves are in tools/combat.py (rival_turn, storm).
  * WINDOWS (negotiate_europe): strangers offer peace.  They never turn hostile before turn 100 less 10 a difficulty level, nor when Franklin is in the Congress, nor when the player is three times as strong.  After that
    they demand gold when they are the stronger (more difficulty, more gold; twice as much to end a war), or when the player leads the powers from turn 80 on; refusing, or being too poor, means war.
    Whatever is agreed holds for 16 turns.
  * WINDOWS (is_enemy, negotiate_ai): the rivals are at peace with each other until turn 40, and while both are small; then a much stronger one may go to war.
  * PORT: two powers talk when a unit of one is within 2 squares of a town of the other; one pair of powers a turn, so there is never more than one question.  Strength is the attack of the soldiers and guns ashore.
    Among the rivals "much stronger" is half as strong again, and then it is a toss of a coin.
  * TABLE (the game's messages): what else they come with.  @SIEGES: withdraw your soldiers from beside our towns; @PIRACY: withdraw your privateers (both to Europe); @APOSTATES: cancel your treaty with a power
    they fight, @HEATHEN: join us against a tribe; @WANTSTUFF: goods as reparations; @GIVECASH: they pay to be spared; @MERCENARIES: soldiers for hire.  @MEEKNESS: they request, or demand.
  * PORT, as the figures are not in the files: a power at peace with us that could demand gold takes up our soldiers beside its towns first, then our privateers at sea, then a treaty; refusing is war (for the
    privateers: half the time).  Otherwise it asks for goods as often as for gold, when some town of ours has 40 tons of something (not food): half of it, at most 100 tons.  One that cannot demand anything, at
    peace: requests about a treaty or a tribe, which may be refused; or, half the time when we have 5000 gold (MANUAL), 3 to 5 veterans for 200 gold each times the difficulty level and one.  At war, when we are
    more than three times as strong: a quarter of their purse, at most 1000.
"""
import combat, europe
import economy as ec
import woodcuts

STRANGERS, PEACE, WAR = range(3)
OFFER, DEMAND, DECLARED, PIRATES, SIEGE, HEATHENS, APOSTATES, STUFF, CASH, MERCS = range(1, 11)       # self.talk: the screens
PAIRS = [(0, 1), (0, 2), (0, 3), (1, 2), (1, 3), (2, 3)]
TRUCE = 16
NEVER = 65535
FRANKLIN = 19
CLOSE = 2


def pair(a, b):
    a, b = sorted((a, b))
    return a + b if a else b - 1


class Powers:
    def powers_start(self):
        self.pact, self.until = [STRANGERS] * 6, [0] * 6
        self.talk = self.them = self.reply = self.demand = 0
        self.matter = dict(firm=0, third=0, town=0, good=0, village=0)

    def at_war(self, a, b): return 0 in (a, b) and 5 in (a, b) or a != b and a < 4 and b < 4 and self.pact[pair(a, b)] == WAR
    def pact_with(self, n): return self.pact[pair(0, n)] if 0 < n < 4 else STRANGERS
    def embattled(self, n): return any(self.at_war(n, m) for m in range(4))

    def settle_pact(self, a, b, what):
        self.pact[pair(a, b)] = what
        self.until[pair(a, b)] = self.turn + TRUCE

    def close(self, a, b):
        return any({u[3], c[2]} == {a, b} and max(abs(u[0] - c[0]), abs(u[1] - c[1])) <= CLOSE for u in self.units if u[3] < 4 for c in self.cols if c[2] < 4)

    def powers_turn(self):
        p = self.turn % 6
        a, b = PAIRS[p]
        if self.turn < self.until[p] or p < 3 and self.secret(p + 1) or not self.close(a, b):
            return
        self.negotiate(p, a, b)

    def parley(self, b):
        """a scout of the player's has gone to one of their mayors (tools/envoys.py): the same, but that a peace that still holds is not talked about"""
        if not self.secret(b) and (self.turn >= self.until[b - 1] or self.pact[b - 1] != PEACE): self.negotiate(b - 1, 0, b)

    def negotiate(self, p, a, b):
        power, people, towns = [0] * 4, [0] * 4, [0] * 4
        for u in self.units:
            if u[3] < 4 and u[2] < 13 and combat.ATT[u[2]] > 1: power[u[3]] += combat.ATT[u[2]]
        for c in self.cols:
            if c[2] < 4:
                people[c[2]] += c[3]
                towns[c[2]] += 1
        if a:
            strong, weak = max(power[a], power[b]), min(power[a], power[b])
            war = self.turn >= 40 and max(people[a], people[b]) >= 8 and strong * 2 > weak * 3 and self.rnd() & 1
            war = WAR if war else PEACE
            if self.pact[p] != war: self.events.append((None, 'rivals at war' if war == WAR else 'rivals at peace', a * 4 + b))        # TABLE (@DECLAREWAR, @SIGNTREATY)
            self.settle_pact(a, b, war)
            return
        self.cut(woodcuts.POWERS)
        war, more = self.pact[p] == WAR, max(0, power[b] - power[0])
        leads = self.turn >= 80 and towns[0] > 3 and people[0] > max(people[1:])
        self.them, self.reply = b, 0
        if not (more or leads) or power[0] > 3 * power[b] or self.has_father(FRANKLIN) or not war and self.turn < 100 - 10 * self.hard:
            if self.pact[p] == PEACE: return self.friendly(b)
            self.talk = OFFER
            n = min(1000, self.purse[b] >> 2) // 50 * 50
            if war and n and power[0] > 3 * power[b]: self.talk, self.demand = CASH, n
            return
        if self.pact[p] == PEACE and self.grievance(b): return
        if self.wants_stuff(): return
        n = min(400, (more * 2 if war else more) * (self.hard + 1) >> 3) * 50
        if leads: n = max(n, self.hard * 200 + 100)
        if n > self.gold:
            n = self.gold // 50 * 50 if self.gold >= 300 and n < 2 * self.gold else 0
        self.demand = n
        if n:
            self.talk = DEMAND
        else:
            if not war: self.talk = DECLARED
            self.settle_pact(0, b, WAR)

    def besieging(self, b):
        """the player's soldiers and guns beside a town of theirs, but not in a town"""
        return [i for i, u in enumerate(self.units) if u[3] == 0 and u[2] < 13 and combat.ATT[u[2]] > 1 and not self.board[i] and self.town_at(u[0], u[1]) is None
                and any(c[2] == b and max(abs(c[0] - u[0]), abs(c[1] - u[1])) == 1 for c in self.cols)]

    def pirates(self): return [i for i, u in enumerate(self.units) if u[3] == 0 and u[2] == combat.PRIVATEER and u[0] < europe.TO_EUROPE and self.town_at(u[0], u[1]) is None]

    def treaty_with_foe(self, b):
        third = next((c for c in (1, 2, 3) if c != b and self.at_war(b, c) and self.pact_with(c) == PEACE), 0)
        if third: self.talk, self.matter['third'] = APOSTATES, third
        return third

    def grievance(self, b):
        self.matter['firm'] = 1
        if self.besieging(b): self.talk = SIEGE
        elif self.pirates(): self.talk = PIRATES
        else: return self.treaty_with_foe(b)
        return True

    def friendly(self, b):
        self.matter['firm'] = 0
        if self.treaty_with_foe(b): return
        for n, v in enumerate(self.village):
            foe = self.foe[v['tribe']]
            if v['x'] != 255 and foe and foe & 3 == b and not self.mad >> v['tribe'] & 1:
                self.talk, self.matter['village'] = HEATHENS, n
                return

    def hirelings(self):
        """AMIGA (hunk 70 +$1F18): in the war, one turn in three when no help is on its way, the strongest power offers 2 to 4 infantry and one cavalry or gun, if we could pay (third: the infantry - 2, and 8 for a gun)"""
        if self.talk or self.rebellion != 1 or self.next_father != 100 and self.aid[3] or self.range(0, 2): return
        n = self.range(0, (4 - self.hard) // 2)
        cost = (200 * self.hard + 600 + 100 * self.range(0, 6)) * (n + 4)
        n += 8 * self.range(0, 1)
        if self.gold >= cost: self.talk, self.them, self.reply, self.demand, self.matter['third'] = MERCS, self.hirer, 0, cost, n

    def wants_stuff(self):
        most = 39
        for k, c in enumerate(self.cols):
            for g in range(1, 16) if c[2] == 0 else ():
                n = ec.u16(self.recs[k], ec.R_GOODS + 2 * g)
                if n > most: most, self.matter['town'], self.matter['good'] = n, k, g
        if most < 40 or self.rnd() & 1: return False
        self.talk, self.demand = STUFF, min(100, most >> 1)
        return True

    def ship_home(self, who):
        for i in who:
            for j, u in enumerate(self.units):
                if j == i or self.board[j] == i + 1:
                    u[0], u[1], self.moves[j], self.board[j] = europe.IN_PORT, 0, 0, 0
                    self.flag[j] &= ~combat.FORT

    def talk_key(self, k):
        if k in ('w', 'x'):
            if self.talk != DECLARED: self.reply ^= 1
        elif k in ('b', 'enter'):
            if self.talk > MERCS: self.answer_king()
            elif self.talk != DECLARED:
                self.settled()
            self.talk = 0

    def settled(self):
        m, them, no = self.matter, self.them, self.reply
        war = no
        if self.talk in (HEATHENS, MERCS) or self.talk == APOSTATES and not m['firm']: war = 0
        elif self.talk == PIRATES and no: war = self.rnd() & 1
        self.settle_pact(0, them, WAR if war else PEACE)
        if no: return
        if self.talk in (DEMAND, MERCS): self.gold -= self.demand
        if self.talk == DEMAND: self.pay_in(them, self.demand)
        elif self.talk == SIEGE: self.ship_home(self.besieging(them))
        elif self.talk == PIRATES: self.ship_home(self.pirates())
        elif self.talk == HEATHENS: self.temper(m['village'], 100)
        elif self.talk == APOSTATES: self.settle_pact(0, m['third'], WAR)
        elif self.talk == STUFF:
            r, at = self.recs[m['town']], ec.R_GOODS + 2 * m['good']
            ec.put16(r, at, ec.u16(r, at) - self.demand)
        elif self.talk == CASH:
            self.gold += self.demand
            self.purse[them] -= self.demand
        elif self.talk == MERCS:
            mine = [k for k, c in enumerate(self.cols) if c[2] == 0]
            k = max(mine, key=lambda k: self.cols[k][3])        # (PORT: the original draws a port by lot, and shows their ship)
            for kind in [combat.ARTILLERY if m['third'] & 8 else combat.CONT_CAVALRY] + [combat.CONT_ARMY] * ((m['third'] & 7) + 2):
                self.new_unit(kind, *self.cols[k][:2], combat.VETERAN)
