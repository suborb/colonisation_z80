#!/usr/bin/env python3
"""What the King does besides taxes, and the other powers' independence.  The reference for src/king.c (tools/play_check.py, tools/game_check.py).  Tags as in tools/economy.py.  The screens are those of tools/powers.py.
  * AMIGA (hunk 96 +$5F68, @KINGNEWWAR): when the turn times the level and two is 800 or more, and we are at peace with somebody and at war with nobody, he may declare war on one of those we have peace with, in a turn
    without a new tax: a number from 0 to 80, less 20 for each of them, must be no more than the level.  He gives 100 gold for the level and one, 25 more for each point their soldiers in the field are stronger than ours,
    at most 500 for 5 less the level; and a veteran, one more for every 8 points, at most 6 less the level, on the docks in Europe.  Franklin prevents it.
  * AMIGA (hunk 79 +$3A0, hunk 36 +$41E, @KINGFRIGATE): every 8th turn he offers a frigate if we have none and there is a foreign frigate within 5 squares of a town of ours, or another armed ship near more than 3 of them.
    She sails at once, and the tax rises by 10, which can be refused like any other rise.  PORT: 5 squares as the crow flies, where the original wants a way by sea.
  * AMIGA (hunk 79 +$9CE, @OTHERMIGHT, @OTHERLESS, @OTHERGRANTED): a power is free when its rebels (at most 100 count) are 40, and 10 more for each level below the highest; from 20 less on we are told whenever there are more
    than we were last told of, and when there are more than 5 fewer.  It makes peace with everybody.  PORT: how many: the rebels in their towns, and as many per cent of all as 2/5 of the turns after 100, for the
    Congresses that we do not follow; one power a turn.
  * AMIGA (hunk 70 +$260, @SUCCESSION): when we declare our independence the weakest of the others cedes all it has to the next (tools/revolution.py).
  * @KINGMERCY (a lower tax for a unit of his that is lost) is in the game's file, but its program never says it.
  * MANUAL: the score is doubled for independence before any other power's, half as much again after one, a quarter after two (tools/score.py); PORT: nothing after three.  A free power gets no more ships from Europe, and
    its peace lasts until somebody breaks it.
"""
import combat, europe, movement as mv, powers

NEW_WAR, NAVY, CEDED, MIGHT, LESS, GRANTED = range(11, 17)      # self.talk, after those of tools/powers.py
NEAR = 5                                        # squares from a town: a foreign warship there
FRIGATE_TAX = 10
UTRECHT = 109                                   # 1600
FIRST_WAR = 800


class King:
    def king_start(self):
        # bits: the powers that are free; how many rebels power 1 was last said to have; the succession is over (bit 0), the country the King was last at war with (from bit 1) and his weddings (from bit 4); powers 2 and 3
        self.crown = [0] * 5
        self.shown = 0, 0

    def is_free(self, n): return self.crown[0] >> n & 1
    def folk_of(self, n): return min(255, sum(c[3] for c in self.cols if c[2] == n))

    def king_turn(self):
        """after the powers have talked, if none has"""
        if self.turn >= UTRECHT and not self.rebellion and not self.folk_of(0): self.going = 0          # MANUAL: without a town the game ends from 1600 on
        if self.talk or self.rebellion: return
        self.next_free(self.turn & 3) or self.offer_navy() or self.sends_to_war()

    def tell_king(self, what, them, n=0, third=0):
        self.talk, self.them, self.reply, self.demand, self.matter['third'] = what, them, 0, n, third
        return True

    def offer_navy(self):
        if self.turn & 7 or any(u[2:4] == [combat.FRIGATE, 0] for u in self.units): return False
        near = 0
        for c in self.cols:
            if c[2] == 0:
                kinds = {u[2] for u in self.units if 0 < u[3] < 4 and u[2] in (combat.PRIVATEER, combat.FRIGATE) and max(abs(u[0] - c[0]), abs(u[1] - c[1])) <= NEAR}
                near += 4 if combat.FRIGATE in kinds else len(kinds)
        return near > 3 and self.tell_king(NAVY, 0)

    def sends_to_war(self):
        pacts = self.pact[:3]
        friends = [n for n in (1, 2, 3) if pacts[n - 1] == powers.PEACE and not self.is_free(n)]
        if self.turn * (self.hard + 2) < FIRST_WAR or self.tax_turn() or self.has_father(powers.FRANKLIN) or not friends or any(pacts[n - 1] == powers.WAR and not self.is_free(n) for n in (1, 2, 3)): return False
        if self.rnd() % (81 - 20 * len(friends)) > self.hard: return False
        while (n := self.rnd() & 3) not in friends: pass
        more = max(0, min(255, self.might(n, True)) - min(255, self.might(0, True)))
        gold = min(500 * (5 - self.hard), 100 * (self.hard + 1) + 25 * more)
        men = min(6 - self.hard, more // 8 + 1)
        self.settle_pact(0, n, powers.WAR)
        self.gold += gold
        for _ in range(men): self.new_unit(combat.SOLDIER, europe.IN_PORT, 0, combat.VETERAN)
        return self.tell_king(NEW_WAR, n, gold, men)

    def cede(self, weak, strong):
        """as we declare our independence"""
        self.crown[2] |= 1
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
        self.tell_king(CEDED, weak, 0, strong)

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
        for_it = min(100, sum(c[3] * self.colony(k).sons() for k, c in enumerate(self.cols) if c[2] == n) // 100 + people * min(100, 2 * (self.turn - 100) // 5) // 100)
        need, at = 40 + 10 * (4 - self.hard), [0, 1, 3, 4][n]
        self.shown = people, need
        if for_it >= need:
            self.crown[0] |= 1 << n
            self.at_peace(n)
            return self.tell_king(GRANTED, n)
        last = self.crown[at]
        if for_it >= need - 20 and for_it > last: what = MIGHT
        elif for_it + 5 < last: what = LESS
        else: return False
        self.crown[at] = for_it
        return self.tell_king(what, n, for_it)

    def answer_king(self):
        """the player has read it, or answered"""
        if self.talk == NAVY and not self.reply:
            self.new_unit(combat.FRIGATE, europe.TO_AMERICA, 1)
            self.raise_tax(FRIGATE_TAX)
