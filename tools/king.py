#!/usr/bin/env python3
"""What the King does besides taxes, and the other powers' independence.  The reference for src/king.c (tools/play_check.py, tools/game_check.py).  Tags as in tools/economy.py.  The screens are those of tools/powers.py.
  * TABLE (the game's messages): @KINGNEWWAR: he declares war on a power, ends our peace with it, and gives gold and veteran soldiers; @KINGFRIGATE: he offers a frigate when enemy warships prey on us and we have none;
    @KINGMERCY: he lowers the tax when a unit of his is lost; @SUCCESSION: a power ravaged by war cedes all it has in the New World to another; @OTHERMIGHT, @OTHERLESS, @OTHERGRANTED: the other powers' colonists come to
    support independence, or fewer do, and in the end their King grants it, and they make peace with everybody.
  * MANUAL: Franklin ends the effect of the King's wars here.  The score is doubled for independence before any other power's, half as much again after one, a quarter after two (tools/score.py); PORT: nothing after three.
  * PORT, as the files give no figures: how often (the constants below), how much gold and how many soldiers (less at a higher difficulty), who is chosen; the soldiers come to the biggest town, the frigate waits in Europe
    and is offered at most once in COOL turns; only the loss of that frigate moves the King to mercy.  The succession comes from 1600 on, once half of our people are rebels: the smallest power goes to the biggest.
  * PORT: how many support independence: the rebels in their towns, and as many per cent of all as 2/5 of the turns after 100, for the Congresses that we do not follow; it takes half the people and FOUNDERS more.
    A free power gets no more ships from Europe, and its peace lasts until somebody breaks it.
"""
import combat, europe, movement as mv, powers

NEW_WAR, NAVY, MERCY, CEDED, MIGHT, LESS, GRANTED = range(11, 18)      # self.talk, after those of tools/powers.py
COOL = 30
FOUNDERS = 10
UTRECHT = 109                                   # 1600
FIRST_WAR = 50


class King:
    def king_start(self):
        # bits: the powers that are free; that have been said to be nearly so.  Then: is the succession over, the frigate he gave (number + 1), and when he may offer one again
        self.crown = [0] * 5
        self.shown = 0, 0

    def is_free(self, n): return self.crown[0] >> n & 1
    def folk_of(self, n): return min(255, sum(c[3] for c in self.cols if c[2] == n))

    def king_turn(self):
        """after the powers have talked, if none has"""
        if self.turn >= UTRECHT and not self.rebellion and not self.folk_of(0): self.going = 0          # MANUAL: without a town the game ends from 1600 on
        if self.talk or self.rebellion > 1: return
        if self.next_free(self.turn & 3) or self.rebellion: return
        self.lost_frigate() or self.offer_navy() or self.sends_to_war() or self.succession()

    def tell_king(self, what, them, n=0, third=0):
        self.talk, self.them, self.reply, self.demand, self.matter['third'] = what, them, 0, n, third
        return True

    def lost_frigate(self):
        i = self.crown[3] - 1
        if i < 0 or self.units[i][2:] == [combat.FRIGATE, 0]: return False
        self.crown[3] = 0
        by = min(self.tax, 1 + self.rnd() % 3)
        if not by: return False
        self.tax -= by
        return self.tell_king(MERCY, 0, by)

    def offer_navy(self):
        if self.turn & 3 != 3 or self.turn >> 2 < self.crown[4]: return False
        ours = [u[2] for u in self.units if u[3] == 0 and u[2] in mv.SHIPS]
        if not ours or max(ours) >= combat.PRIVATEER: return False
        if not any(0 < u[3] < 4 and u[0] < 240 and (u[2] == combat.PRIVATEER or u[2] == combat.FRIGATE and self.at_war(0, u[3])) for u in self.units) or self.rnd() & 1: return False
        self.crown[4] = self.turn + COOL >> 2
        return self.tell_king(NAVY, 0)

    def sends_to_war(self):
        if self.turn < FIRST_WAR or self.turn & 15 != 8 or self.has_father(powers.FRANKLIN) or self.rnd() & 3: return False
        n = self.rnd() % 3
        for _ in range(3):
            n = n % 3 + 1
            if self.pact[n - 1] == powers.PEACE and not self.is_free(n) and self.folk_of(n): break
        else: return False
        gold, men = 100 * (5 - self.hard), 3 - (self.hard >> 1)
        self.settle_pact(0, n, powers.WAR)
        self.gold += gold
        k = max((k for k, c in enumerate(self.cols) if c[2] == 0), key=lambda k: self.cols[k][3], default=None)
        for _ in range(men if k is not None else 0): self.new_unit(combat.SOLDIER, *self.cols[k][:2], combat.VETERAN)
        return self.tell_king(NEW_WAR, n, gold, men)

    def succession(self):
        if self.crown[2] or self.turn < UTRECHT or self.rebels < 50 or self.rnd() & 15: return False
        folk = {n: self.folk_of(n) for n in (1, 2, 3)}
        there = [n for n in folk if folk[n] and not self.is_free(n)]
        if len(there) < 2: return False
        weak = min(there, key=lambda n: folk[n])
        strong = max((n for n in there if n != weak), key=lambda n: folk[n])
        self.crown[2] = 1
        for c in self.cols:
            if c[2] == weak: c[2] = strong
        for u in self.units:
            if u[3] == weak: u[3] = strong
        for v in self.village:
            if v['mission'] != 255 and v['mission'] & 15 == weak: v['mission'] += strong - weak
        for t in range(8):
            if self.foe[t] & 3 == weak: self.foe[t] += strong - weak
        self.pay_in(strong, self.purse[weak])
        self.purse[weak] = 0
        self.at_peace(weak)
        return self.tell_king(CEDED, weak, 0, strong)

    def at_peace(self, n):
        for m in range(4):
            if m != n:
                self.settle_pact(n, m, powers.PEACE)
                self.until[powers.pair(n, m)] = powers.NEVER

    def next_free(self, n):
        """does power n become independent?"""
        if not n or self.turn < 100 or self.is_free(n): return False
        people = self.folk_of(n)
        if not people: return False
        for_it = sum(c[3] * self.colony(k).sons() for k, c in enumerate(self.cols) if c[2] == n) // 100 + people * min(100, 2 * (self.turn - 100) // 5) // 100
        need = (people >> 1) + FOUNDERS
        self.shown = people, need
        if for_it >= need:
            self.crown[0] |= 1 << n
            self.at_peace(n)
            return self.tell_king(GRANTED, n)
        near = for_it >= need * 3 >> 2
        if near == self.crown[1] >> n & 1: return False
        self.crown[1] ^= 1 << n
        return self.tell_king(MIGHT if near else LESS, n, for_it)

    def answer_king(self):
        """the player has read it, or answered"""
        if self.talk == NAVY and not self.reply: self.crown[3] = self.new_unit(combat.FRIGATE, europe.IN_PORT, 0)
