#!/usr/bin/env python3
"""Land that belongs to the natives: what they say when the player farms it, clears its forest or builds a road on it, and what it costs.  The reference for the end of src/pioneer.c
(tools/play_check.py, tools/game_check.py).
  * WINDOWS: whose land it is as in tools/pioneers.py: within the reach of the nearest village, on the same land mass, not bought or settled.  They object once they have met us.
  * WINDOWS: the price (village_bribe): the tribe's level, twice the difficulty, 6 and what it has sold already, less the distance and half of what England's people are short of 10; at least 1;
    twice that for a prime resource; times 65, times 1 to 4 by the tribe's anger, half as much again near a capital; and half of the whole.
  * WINDOWS: leave it, pay, or take it.  A field that was taken angers the tribe once, by 5 and the difficulty, twice that at 2 squares and three times beside the village, and double for a prime
    resource; then the square counts as settled.  A road or clearing that was not paid for angers it when it is finished (tools/pioneers.py).  A pioneer who is told to leave it has used up his turn.
  * WINDOWS: colonists who find work for themselves do not go to such land.  SAVE: the squares the Amiga's colonies work in the start position are all settled.
  * TABLE (the Colonizopedia): with Peter Minuit in the Congress nobody asks for payment.  PORT: and nobody is angry (in the Windows version clearing and roads still anger them).
  * PORT: the other powers work such land without a word, as nobody counts what the tribes hold against them, and they have no gold.
"""
import economy as ec
import europe
import natives as na

FIELD, CLEARING, ROADWAY = 1, 2, 3
LEAVE, PAY, TAKE = range(3)
MINUIT = 2
PEOPLE = range(6)                       # unit types


class Land:
    def land_start(self):
        self.claim, self.claim_say, self.claim_price, self.claim_dir = 0, LEAVE, 0, 0
        self.sold_land = [0] * 8                # by tribe

    def whose_land(self, x, y):
        """(village, distance), or None"""
        from pioneers import REACH
        if self.has_father(MINUIT) or not (0 <= x < self.land.w and 0 <= y < self.land.h) or self.land.is_water(x, y) or self.land.bit(self.land.bought, x, y):
            return None
        best, v = 99, None
        for n, w in enumerate(self.village):
            d = na.dist(w['x'] - x, w['y'] - y)
            if w['x'] != 255 and d <= best and self.region[w['y'] * self.land.w + w['x']] == self.region[y * self.land.w + x]:
                best, v = d, n
        return (v, best) if v is not None and best <= REACH[na.LEVEL[self.village[v]['tribe']]] else None

    def claimed(self, x, y):
        w = self.whose_land(x, y)
        return w if w and self.tribe[self.village[w[0]]['tribe']]['met'] else None

    def land_price(self, x, y, v, dist):
        w = self.village[v]
        t = w['tribe']
        people = sum(c[3] for c in self.cols if c[2] == 0) + sum(u[3] == 0 and u[2] in PEOPLE for u in self.units)
        n = na.LEVEL[t] + 2 * europe.DIFFICULTY + 6 - dist + self.sold_land[t] - max(0, (10 - people) >> 1)
        n = max(1, n * 2 if self.land.resource(x, y) else n) * 65
        n *= 1 + min(3, self.tribe[t]['anger'] // 25)
        if w['flags'] & na.CAPITAL: n += n >> 1
        return n >> 1

    def object(self, kind, x, y, d=0):
        """they come to us about it: True, or False when it is not their land"""
        w = self.claimed(x, y)
        if w is None:
            return False
        self.claim, self.claim_at, self.claim_who, self.claim_dir, self.claim_say = kind, (x, y), w, d, LEAVE
        self.claim_price = self.land_price(x, y, *w)
        return True

    def settle_land(self, x, y):
        self.land.bought = bytearray(self.land.bought)
        at = y * self.land.w + x
        self.land.bought[at >> 3] |= 1 << (at & 7)

    def claim_key(self, k):
        if k in ('w', 'x'):
            step = 1 if k == 'x' else 2
            self.claim_say = (self.claim_say + step) % 3
            if self.claim_say == PAY and self.gold < self.claim_price: self.claim_say = (self.claim_say + step) % 3
        elif k in ('b', 'enter'):
            kind, self.claim = self.claim, 0
            (x, y), (v, dist) = self.claim_at, self.claim_who
            t = self.village[v]['tribe']
            if self.claim_say == PAY:
                self.gold -= self.claim_price
                self.sold_land[t] = min(127, self.sold_land[t] + 1)
            elif self.claim_say == TAKE and kind == FIELD:
                self.offend(t, (5 + europe.DIFFICULTY) * (3 if dist <= 1 else 2 if dist == 2 else 1) << bool(self.land.resource(x, y)))
            if self.claim_say == PAY or self.claim_say == TAKE and kind == FIELD:
                self.settle_land(x, y)
            if kind == FIELD:
                if self.claim_say != LEAVE:
                    self.colony(self.open).order_field(self.csel, self.claim_dir, self.free(self.open))
                return
            if self.claim_say == LEAVE:
                self.moves[self.sel] = 0
            else:
                self.begin(self.sel, 8 if kind == ROADWAY else 4)
            self.select_next()
