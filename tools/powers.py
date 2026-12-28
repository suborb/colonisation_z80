#!/usr/bin/env python3
"""Peace and war between the four European powers.  The reference for src/powers.c (tools/play_check.py, tools/game_check.py); the attacks themselves are in tools/combat.py (rival_turn, storm).
  * WINDOWS (negotiate_europe): strangers offer peace.  They never turn hostile before turn 100 less 10 a difficulty level, nor when Franklin is in the Congress, nor when the player is three times as strong.  After that
    they demand gold when they are the stronger (more difficulty, more gold; twice as much to end a war), or when the player leads the powers from turn 80 on; refusing, or being too poor, means war.
    Whatever is agreed holds for 16 turns.
  * WINDOWS (is_enemy, negotiate_ai): the rivals are at peace with each other until turn 40, and while both are small; then a much stronger one may go to war.
  * PORT: two powers talk when a unit of one is within 2 squares of a town of the other; one pair of powers a turn, so there is never more than one question.  Strength is the attack of the soldiers and guns ashore.
    Among the rivals "much stronger" is half as strong again, and then it is a toss of a coin.
"""
import combat, europe

STRANGERS, PEACE, WAR = range(3)
OFFER, DEMAND, DECLARED = 1, 2, 3               # self.talk: the screens
PAIRS = [(0, 1), (0, 2), (0, 3), (1, 2), (1, 3), (2, 3)]
TRUCE = 16
FRANKLIN = 19
CLOSE = 2


def pair(a, b):
    a, b = sorted((a, b))
    return a + b if a else b - 1


class Powers:
    def powers_start(self):
        self.pact, self.until = [STRANGERS] * 6, [0] * 6
        self.talk = self.them = self.reply = self.demand = 0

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
        if self.turn < self.until[p] or not self.close(a, b):
            return
        self.negotiate(p, a, b)

    def parley(self, b):
        """a scout of the player's has gone to one of their mayors (tools/envoys.py): the same, but that a peace that still holds is not talked about"""
        if self.turn >= self.until[b - 1] or self.pact[b - 1] != PEACE: self.negotiate(b - 1, 0, b)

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
            self.settle_pact(a, b, WAR if war else PEACE)
            return
        war, more = self.pact[p] == WAR, max(0, power[b] - power[0])
        leads = self.turn >= 80 and towns[0] > 3 and people[0] > max(people[1:])
        self.them, self.reply = b, 0
        if not (more or leads) or power[0] > 3 * power[b] or self.has_father(FRANKLIN) or not war and self.turn < 100 - 10 * europe.DIFFICULTY:
            if self.pact[p] != PEACE:
                self.talk = OFFER
            return
        n = min(400, (more * 2 if war else more) * (europe.DIFFICULTY + 1) >> 3) * 50
        if leads: n = max(n, europe.DIFFICULTY * 200 + 100)
        if n > self.gold:
            n = self.gold // 50 * 50 if self.gold >= 300 and n < 2 * self.gold else 0
        self.demand = n
        if n:
            self.talk = DEMAND
        else:
            if not war: self.talk = DECLARED
            self.settle_pact(0, b, WAR)

    def talk_key(self, k):
        if k in ('w', 'x'):
            if self.talk != DECLARED: self.reply ^= 1
        elif k in ('b', 'enter'):
            if self.talk != DECLARED:
                self.settle_pact(0, self.them, WAR if self.reply else PEACE)
                if self.talk == DEMAND and not self.reply:
                    self.gold -= self.demand
                    self.pay_in(self.them, self.demand)
            self.talk = 0
