#!/usr/bin/env python3
"""The player's ships and wagon trains trade in the towns of the other European powers.  The reference for src/merchant.c (tools/play_check.py, tools/game_check.py).
  * TABLE (the Colonizopedia, the game's messages): only with Jan de Witt in the Congress, and only with a power we have peace with; one cargo at a time, for which they offer some of their goods or gold;
    without a cargo there is no trade.
  * PORT, as the original's figures were not to hand: they give the price in Europe for a ton, half as much again for what they have less than 20 of; no more gold than their power has; goods reckoned at a
    gold more than the price, from what they have over 20 tons of, 10 to 100 tons, of the kind that comes to most.  They want nothing that their warehouse is full of (what goes over the brim spoils, as anywhere).  A bargain uses up the turn's moves.
"""
import economy as ec
import europe
import movement as mv
import powers

DE_WITT = 4
WARES, DEAL, NO_WANT, NO_CARGO, NOT_NOW, FORBIDDEN = range(1, 7)          # barter: the screens
SWAP, CASH, REFUSE = range(3)
KEEP, LEAST = 20, 10


class Merchants:
    def merchants_start(self):
        self.barter = 0
        self.deal = dict(unit=0, town=0, pick=0, good=0, tons=0, cash=0, swap=0, swap_tons=0)

    def wares(self): return [h for h in self.holds if h[0] == self.deal['unit']]

    def enter_market(self, i, d):
        """does a step that way take a trader to a foreign town?"""
        u = self.units[i]
        k = self.town_at(u[0] + mv.DIRS[d][0], u[1] + mv.DIRS[d][1])
        if not self.moves[i] or not europe.WAGON <= u[2] <= 18 or k is None or not 0 < self.cols[k][2] < 4:
            return False
        self.deal.update(unit=i, town=k, pick=0)
        self.barter = NOT_NOW if self.pact_with(self.cols[k][2]) != powers.PEACE else FORBIDDEN if not self.has_father(DE_WITT) else WARES if self.wares() else NO_CARGO
        return True

    def bargain(self, good, tons):
        a, r = self.deal, self.town(self.deal['town'])
        a.update(good=good, tons=tons, cash=0, swap=0, swap_tons=0, pick=0)
        self.barter = NO_WANT
        if r.stock(good) >= r.cap():
            return
        unit = self.price[good]
        if r.stock(good) < KEEP: unit += unit >> 1
        value = unit * tons
        a['cash'] = min(value, self.purse[self.cols[a['town']][2]])
        best = 0
        for g in range(16):
            ask = self.price[g] + 1
            n = min(100, r.stock(g) - KEEP, value // ask)
            if g != good and n >= LEAST and n * ask > best:
                best, a['swap'], a['swap_tons'] = n * ask, g, n
        if a['cash'] or a['swap_tons']:
            self.barter = DEAL
            a['pick'] = SWAP if a['swap_tons'] else CASH

    def barter_key(self, k):
        a = self.deal
        if self.barter == WARES:
            lines = len(self.wares()) + 1
            if k in ('w', 'x'):
                a['pick'] = (a['pick'] + (1 if k == 'x' else lines - 1)) % lines
            elif k in ('b', 'enter'):
                if a['pick'] == lines - 1: self.barter = 0
                else:
                    a['hold'] = a['pick']
                    self.bargain(*self.wares()[a['pick']][1:])
        elif self.barter == DEAL:
            if k in ('w', 'x'):
                while True:
                    a['pick'] = (a['pick'] + (1 if k == 'x' else 2)) % 3
                    if a['pick'] == REFUSE or a['swap_tons' if a['pick'] == SWAP else 'cash']: break
            elif k in ('b', 'enter'):
                if a['pick'] != REFUSE:
                    t, n = self.town(a['town']), self.cols[a['town']][2]
                    at = [j for j, h in enumerate(self.holds) if h[0] == a['unit']][a['hold']]
                    ec.put16(t.r, ec.R_GOODS + 2 * a['good'], t.stock(a['good']) + a['tons'])
                    if a['pick'] == SWAP:
                        ec.put16(t.r, ec.R_GOODS + 2 * a['swap'], t.stock(a['swap']) - a['swap_tons'])
                        self.holds[at][1:] = [a['swap'], a['swap_tons']]
                    else:
                        del self.holds[at]
                        self.purse[n] -= a['cash']
                        self.gold += a['cash']
                    self.moves[a['unit']] = 0
                a['pick'] = 0
                self.barter = WARES if self.wares() else 0
        elif k in ('b', 'enter'):
            a['pick'] = 0
            self.barter = WARES if self.barter == NO_WANT else 0
