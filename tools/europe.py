#!/usr/bin/env python3
"""Europe: the market, immigration, the docks, ships' voyages and the King's taxes.  The Python reference that src/europe.c is tested against (tools/europe_check.py,
tools/game_check.py).  Tags as in tools/economy.py: TABLE, SAVE, WINDOWS, PORT.  The market, the crosses and the immigration threshold are confirmed on the Amiga game by
tools/save_pair_check.py (one turn, nothing traded).

`Europe` is a part of game_ref.Game: it works on the game's units, spec, moves, board, home, cols and rnd()."""
import json
import struct
from pathlib import Path
import economy
import woodcuts

ROOT = Path(__file__).resolve().parent.parent
RULES = json.loads((ROOT / 'build/rules.json').read_text())
DIFFICULTY = 2                  # SAVE: Conquistador

# TABLE (@CARGO; the meaning of the columns is WINDOWS): start price from-to, lowest, highest, what a buyer pays on top, how readily it rises and falls (hundreds of drift),
# the drift of each turn, and the shift that makes a sale of 1 ton move the drift more
CARGO = [[v for k, v in row.items() if k != 'name'] for row in RULES['CARGO'][:16]]
PRICE_MIN, PRICE_MAX, SPREAD, UP, DOWN, DRIFT, SHIFT = ([c[n] for c in CARGO] for n in range(2, 9))
HOLDS = [u['cargo'] for u in RULES['UNIT']]                     # TABLE
WAGON, SHIPS = 12, range(13, 19)

# where a unit is when it is not on the map (its x; its y is the turns left)
TO_EUROPE, IN_PORT, TO_AMERICA = 240, 241, 242
MAX_HOLDS = 64                  # PORT: holds with goods in them, in all the player's ships and wagons

# what the docks sell: the three waiting to emigrate, then these
PURCHASE = [(11, 500), (13, 1000), (14, 2000), (15, 3000), (16, 2000), (17, 5000)]                        # WINDOWS: unit type, gold; artillery 100 more each time
TRAIN = [(i, j['price']) for i, j in enumerate(RULES['JOB']) if j['price'] > 0]                             # TABLE
NSHOP = 3 + len(PURCHASE) + len(TRAIN)
SPECIALISTS = [i not in (19, 25, 26, 27, 28) for i in range(29)]
REMAP = {18: 13, 19: 22, 1: 8, 2: 5, 3: 0, 4: 6, 23: 13}        # WINDOWS: nobody emigrates as a teacher, a planter ...
FARES = {20: 2, 24: 3, 22: 5}                                   # the unit a pioneer, missionary, scout comes as (soldiers: see arrive)


def read_power(block):
    """a power's 316 bytes in a save.  SAVE: gold, prices, drift, crosses, threshold, tax (0x01) and recruits (checked by europe_check.py and save_pair_check.py); the layout is the
    Windows version's nation record"""
    return dict(tax=block[1], recruit=list(block[2:5]), recruits=block[6], sons_of_liberty=block[0x19], artillery=struct.unpack_from('<H', block, 0x1e)[0],
                boycott=struct.unpack_from('<H', block, 0x20)[0], gold=struct.unpack_from('<I', block, 0x2A)[0], crosses=struct.unpack_from('<h', block, 0x2e)[0], need=struct.unpack_from('<h', block, 0x30)[0],
                port=(block[0x32], block[0x33]), unrest=block[0] >> 6 & 1,
                price=list(block[0x4C:0x5C]), drift=list(struct.unpack_from('<16h', block, 0x5C)), sold=list(struct.unpack_from('<16i', block, 0xFC)), income=list(struct.unpack_from('<16i', block, 0x7C)))


def start_state(d, info):
    """what Europe starts from: England's block and the world's sales in a save (d, info from sav.load)"""
    import sav, congress, natives, woodcuts
    o = sav.HDR_COLONY0 + info['colonies'] * sav.COLONY_SIZE + info['units'] * sav.UNIT_SIZE
    return dict(read_power(d[o:o + 316]), **congress.read_congress(d[o:o + 316]), natives=natives.read_natives(d, info), cuts=woodcuts.start_cuts(d), base=list(struct.unpack_from('<16h', d, 0x7a)))


# what can be done with somebody on the docks: @ARMOPTIONS, and the rules of the Amiga's program (hunk 96, $3a60).  Each deal: from which unit type to which, the good, its tons, bought (1) or sold
DEALS = dict(arm=({0: 1, 5: 4}, 15, 50, 1), sell_arms=({1: 0, 4: 5}, 15, 50, 0), tools=({0: 2}, 14, 100, 1), sell_tools=({2: 0}, 14, 100, 0), horses=({0: 5, 1: 4}, 8, 50, 1), sell_horses=({4: 1, 5: 0}, 8, 50, 0))
DOCK = ('board', 'stay', 'front', *DEALS, 'bless', 'unbless')
STAYS = 1                                                       # self.flag (combat.FORT): does not board the next ship
CONVERT, JESUIT = 27, 24


def sign(n): return (n > 0) - (n < 0)


class Europe:
    def europe_start(self, s):
        for k in ('gold', 'tax', 'recruit', 'recruits', 'artillery', 'crosses', 'need', 'price', 'drift', 'sold', 'income', 'base', 'unrest', 'boycott'):
            setattr(self, k, list(s[k]) if isinstance(s[k], list) else s[k])
        self.port = list(s['port'])                             # where a ship comes back to the New World: where the last one left it
        self.asked = None                                       # the King has raised the tax by [0]: pay, or throw good [1] of colony [2] into the sea?
        self.rebels = 0                                         # Sons of Liberty in all the colonies, percent
        self.holds = []                                         # [ship, good, tons], in the order they were filled
        self.ship = 255                                         # the ship chosen on the Europe or colony screen,
        self.good = 0                                           # the good chosen there,
        self.entry = 0                                          # and the entry of the docks' list
        self.in_europe = False                                  # the Europe screen is open

    def bid(self, g): return max(0, self.price[g] - 1)          # WINDOWS: what Europe pays ...
    def ask(self, g): return self.price[g] + SPREAD[g]          # ... and asks
    def year(self): return 1492 + self.turn if self.turn < 108 else 1600 + (self.turn - 108) // 2      # SAVE (our turn 1 is the save's 0: right as a turn ends)
    def rand(self, n): return self.rnd() % n                    # 0 .. n - 1

    def adjust_prices(self, only=-1):
        """WINDOWS.  Each good's price moves by 1 when its drift passes 100 times how readily it moves.  Rum, cigars, cloth and coats are pulled towards the share each has of
        their joint sales, and so, weakly, are sugar, tobacco, cotton and furs"""
        sold = [b + max(0, s) for b, s in zip(self.base, self.sold)]
        self.base = [b - (s >> 7) for b, s in zip(self.base, sold)]
        def pull(goods, total, vol, more, strength):
            total = max(1, total)
            for g in goods:
                if only in (-1, g):
                    target = total * 3 // max(1, vol(g)) + more(g)
                    self.drift[g] += sign(self.price[g] - target) * ((UP[g] + DOWN[g]) // 2) * strength
        pull(range(9, 13), sum(sold[9:13]), lambda g: sold[g], lambda g: 0, 100)
        furs = lambda g: sold[g] >> (g == 4)
        pull(range(1, 5), sum(map(furs, range(1, 5))), furs, lambda g: ((self.year() < 1700) + (self.year() < 1600)) if g == 4 else 0, 1)        # (furs: +1 until 1700)
        for g in range(16):
            if only not in (-1, g):
                continue
            step = DRIFT[g] * 2 if self.realm == 3 and DRIFT[g] < 0 else DRIFT[g]             # (the Dutch: tools/start.py)
            self.drift[g] += step
            if self.drift[g] <= -100 * UP[g]:
                self.drift[g] += 100 * UP[g]
                self.price[g] += self.price[g] < PRICE_MAX[g]
            if self.drift[g] >= 100 * DOWN[g]:
                self.drift[g] -= 100 * DOWN[g]
                self.price[g] -= self.price[g] > PRICE_MIN[g]
            if only >= 0:
                self.drift[g] -= step

    # --- people
    def fill_docks(self, pool):
        """WINDOWS: who takes a place among the three waiting to emigrate"""
        if not pool:
            if self.rand(15) < 2: return 28 if self.has_father(20) else 26              # (20: Brewster)
            if self.rand(10) < 2: return 28 if self.has_father(20) else 25
            if self.rand(8) < 2: return 28
        if all(SPECIALISTS[r] for r in self.recruit):
            return 28
        for _ in range(100):
            r = self.rnd() & 31                                  # (PORT: our generator, not the original's checksum)
            if r < 25:
                r = REMAP.get(r, r)
                if r not in self.recruit:
                    break
        else:
            r = 28
        return r

    def arrive(self, who):
        """somebody of specialty `who` is on the docks.  WINDOWS: a soldier is a dragoon one time in seven"""
        kind = FARES.get(who, 0)
        if who == 21:
            kind = 1 if self.rand(7) else 4
        return self.new_unit(kind, IN_PORT, 0, who)

    def emigrate(self, n):
        """WINDOWS: the one the player chose"""
        self.arrive(self.recruit[n])
        self.recruit[n] = self.fill_docks(False)

    def recruit_price(self):                                     # WINDOWS
        price = (self.hard + self.recruits) * 20 + 140
        return max(10, price - (price - max(100, price // 5)) * self.crosses // (self.need + 1))

    def shop(self, n):
        """(kind, what, price) of entry n of the docks' list"""
        if n < 3:
            return 'recruit', self.recruit[n], self.recruit_price()
        if n < 3 + len(PURCHASE):
            t, p = PURCHASE[n - 3]
            return 'buy', t, p + (100 * self.artillery if t == 11 else 0)
        return ('train', *TRAIN[n - 3 - len(PURCHASE)])

    def shop_buy(self, n):
        kind, what, price = self.shop(n)
        if price > self.gold or len(self.units) >= 160:
            return
        self.gold -= price
        if kind == 'buy':
            self.artillery += what == 11
            self.new_unit(what, IN_PORT, 0, 28)
            return
        self.arrive(what)
        if kind == 'recruit':
            self.crosses = 0
            self.recruit[n] = self.fill_docks(False)
            self.recruits = min(180, self.recruits + 1)

    # --- the holds.  A colonist takes a hold, like up to 100 tons of one good
    def free_holds(self, ship):
        return max(0, HOLDS[self.units[ship][2]] - sum(h[0] == ship for h in self.holds) - sum(6 if self.units[i][2] == 10 else 1 for i, b in enumerate(self.board) if b == ship + 1))         # (a treasure fills its galleon)

    def room(self, ship, good):
        return sum(100 - n for s, g, n in self.holds if (s, g) == (ship, good)) + (100 if self.free_holds(ship) and len(self.holds) < MAX_HOLDS else 0)

    def stow(self, ship, good, tons):
        """(no more than room())"""
        for h in self.holds:
            if h[:2] == [ship, good]:
                n = min(tons, 100 - h[2])
                h[2] += n
                tons -= n
        if tons:
            self.holds.append([ship, good, tons])

    def take_hold(self, ship, but=0):
        """empty the ship's first hold, passing over the goods in the bit mask `but`: (good, tons), tons 0 when it has none"""
        for k, h in enumerate(self.holds):
            if h[0] == ship and not but >> h[1] & 1:
                del self.holds[k]
                return h[1], h[2]
        return 0, 0

    def earn(self, g, n):                                        # WINDOWS: n tons sold in Europe
        gross = self.bid(g) * n
        self.drift[g] += (n << SHIFT[g]) >> (self.realm == 3)
        self.sold[g] += n
        gross -= gross * self.tax // 100
        gross >>= 1 if self.rebellion else 0            # (MANUAL: smugglers pay half)
        self.gold += gross
        self.income[g] += gross                         # WINDOWS (the Economic Adviser's)

    def sell_hold(self, ship):                                   # WINDOWS
        g, n = self.take_hold(ship, self.boycott)
        if n:
            self.earn(g, n)
            self.adjust_prices(g)

    def buy_goods(self, ship, g):                                # WINDOWS; PORT: as many tons as there is room and gold for, at most 100
        n = min(100, self.room(ship, g), self.gold // self.ask(g))
        if n:
            self.gold -= n * self.ask(g)
            self.income[g] -= n * self.ask(g)
            self.drift[g] -= (n << SHIFT[g]) >> (self.realm == 3)
            self.sold[g] -= n
            self.stow(ship, g, n)
            self.adjust_prices(g)

    # --- the docks (the Amiga's program)
    def on_docks(self): return [i for i, u in enumerate(self.units) if u[3] == 0 and u[0] == IN_PORT and u[2] not in SHIPS and not self.board[i]]
    def deal_price(self, what): return (self.ask if DEALS[what][3] else self.bid)(DEALS[what][1]) * DEALS[what][2]

    def dock_can(self, i, what):
        """0 no, 1 yes, 2 if there were gold for it (the Amiga shows it in grey)"""
        t, who = self.units[i][2], self.spec[i]
        if what in ('board', 'stay'): return int((what == 'board') == bool(self.flag[i] & STAYS))
        if what == 'front': return int(self.on_docks()[0] != i)
        if what == 'bless': return int(t == 0 and who != CONVERT)
        if what == 'unbless': return int(t == 3 and who != JESUIT)
        to, good, _, buys = DEALS[what]
        if t not in to or self.boycott >> good & 1 or buys and who == CONVERT: return 0
        return 2 if buys and self.gold < self.deal_price(what) else 1

    def dock_do(self, i, what):
        if self.dock_can(i, what) != 1: return
        if what in ('board', 'stay'): self.flag[i] ^= STAYS
        elif what == 'front':                                   # the others move up; they board in this order
            row = [j for j in self.on_docks() if j <= i]
            has = [(self.units[j][2], self.spec[j], self.flag[j], self.work[j]) for j in row]
            for j, h in zip(row, has[-1:] + has[:-1]): self.units[j][2], self.spec[j], self.flag[j], self.work[j] = h
            self.work[row[0]] = 0
        else:
            if what in DEALS:
                to, good, tons, buys = DEALS[what]
                gold, moved = self.deal_price(what), (tons << SHIFT[good]) >> (self.realm == 3)
                self.gold += -gold if buys else gold            # (untaxed, though the adviser's figures count the tax; and the price itself stays until the turn is over)
                self.income[good] += -gold if buys else gold * (100 - self.tax) // 100
                self.drift[good] += -moved if buys else moved
                self.sold[good] += -tons if buys else tons
                self.units[i][2] = to[self.units[i][2]]
            else: self.units[i][2] = 3 if what == 'bless' else 0
            self.work[i] = 0

    def go_aboard(self, i):
        """PORT: into the chosen ship at once, or back to the docks"""
        if self.board[i]: self.board[i] = 0
        elif self.ship != 255 and self.free_holds(self.ship):
            self.board[i] = self.ship + 1
            self.flag[i] &= ~STAYS

    def sell_one(self, n):
        _, g, tons = self.holds[n]
        if self.boycott >> g & 1: return
        del self.holds[n]
        self.earn(g, tons)
        self.adjust_prices(g)

    def sell_all(self):                                          # @EUROPESHIPOPTIONS: the last hold first
        for n in reversed(range(len(self.holds))):
            if self.holds[n][0] == self.ship: self.sell_one(n)

    # --- voyages
    def ships_at(self, x, y):
        return [i for i, u in enumerate(self.units) if u[3] == 0 and WAGON <= u[2] <= 18 and u[0] == x and (x >= 240 or u[1] == y)]

    def next_ship(self, x, y):
        """the next of the player's ships and wagons there after the chosen one, 255 if there is none"""
        s = self.ships_at(x, y)
        self.ship = next((i for i in s if i > self.ship), s[0] if s else 255)

    def voyage(self, ship, where):
        """WINDOWS: one turn, but one time in ten two, for a nation with three ships or more"""
        slow = self.rand(100) >= 89
        turns = 2 if slow and sum(u[3] == 0 and u[2] in SHIPS for u in self.units) >= 3 and not self.has_father(5) else 1                 # (5: Magellan)
        for i, u in enumerate(self.units):
            if i == ship or self.board[i] == ship + 1:
                u[0], u[1] = where, turns
                self.moves[i] = 0

    def sail_to_europe(self, ship):
        self.port = self.units[ship][:2]
        self.voyage(ship, TO_EUROPE)

    def sail_to_america(self, ship):
        """whoever is on the docks boards, as long as there is a hold free, but those who were told to stay"""
        for i, u in enumerate(self.units):
            if u[0] == IN_PORT and u[2] not in SHIPS and not self.board[i] and not self.flag[i] & STAYS and self.free_holds(ship) > 0:
                self.board[i] = ship + 1
        self.voyage(ship, TO_AMERICA)

    def landfall(self, ship):
        """where a ship comes out of the ocean: the square the last one left by, or one beside it; None when others are in the way"""
        for dx, dy in [(0, 0), (0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)]:
            x, y = self.port[0] + dx, self.port[1] + dy
            if 0 <= x < 58 and 0 <= y < 72 and self.land.bit(self.land.ocean, x, y) and not self.blocked_for(0, x, y):
                return x, y

    def ships_turn(self):
        for i in range(len(self.units)):
            u = self.units[i]
            if u[3] != 0 or u[2] not in SHIPS or u[0] not in (TO_EUROPE, TO_AMERICA):
                continue
            if u[1] > 1:
                turns, at = u[1] - 1, u[0]
            elif u[0] == TO_EUROPE:
                turns, at = 0, IN_PORT
                self.events.append((None, 'port', u[2]))
                self.flag[i] &= ~2                              # (repaired)
                if any(h[0] == i for h in self.holds): self.cut(woodcuts.CARGO)
            else:
                at, turns = self.landfall(i) or (TO_AMERICA, 1)
            for j, v in enumerate(self.units):
                if j == i or self.board[j] == i + 1:
                    v[0], v[1] = at, turns
                    if at == IN_PORT:
                        self.board[j] = 0
                        self.flag[j] &= ~STAYS
                        self.treasure_home(j)
                    elif at < 240:
                        self.moves[j] = self.full_moves(j)

    def threshold(self, people, units):                          # WINDOWS; the 2/3 is England's advantage
        n = (people + units) * 2 + 8
        return n if self.realm else n * 2 // 3

    # --- a turn: before the colonies' (SAVE: the crosses of Colony09 say so)
    def europe_turn(self):
        self.adjust_prices()
        if self.rebellion:                                      # (nobody crosses the ocean)
            return
        mine = [i for i, u in enumerate(self.units) if u[3] == 0]
        waiting = sum(self.units[i][0] == IN_PORT and self.units[i][2] not in SHIPS for i in mine)
        people = sum(c[3] for c in self.cols if c[2] == 0)
        self.need = self.threshold(people, len(mine))
        self.crosses = max(0, self.crosses + (-2 * waiting if self.unrest and waiting else 2))
        if self.crosses > self.need and len(self.units) < 160:
            self.crosses = 0
            if self.has_father(20):                              # Brewster: the player chooses (tools/congress.py)
                self.choosing |= 2
                self.pick = 0
            else:
                n = self.rand(3)
                who = self.recruit[n]
                self.recruit[n] = self.fill_docks(self.turn & 3 == 0)
                self.arrive(who)
                self.unrest = 1
                self.events.append((None, 'emigrant', who))
        self.ships_turn()

    def taxes(self):
        """AMIGA (hunk 96 +$62A6), and WINDOWS: from turn 30 on, every so many turns (tax_turn), the King may change the tax, each time for a reason of its own: a victory of his (less), a wedding (1), a war (2), a
        Navigation Act (3 or 4), a Stamp Act (5 to 8).  PORT: he does it after the colonies' turn, and the player answers when the turn is over; he has 14 weddings at most, not 30"""
        people = sum(c[3] for c in self.cols if c[2] == 0)
        if not self.tax_turn() or not people or self.rebellion:
            return
        score = (self.rnd() << 8 | self.rnd()) % 1000 + 1 - 5 * self.tax + people + min(self.gold // 100, 1000) + self.turn // 30 + 10 * self.rebels
        if score < 100:
            by = -min(self.tax, 2 + self.rand(4))
        elif score < 650 and self.crown[2] >> 4 < 14:
            by = 1
            self.crown[2] += 16
        elif score < 950:
            by = 2
            while (land := self.rnd() & 7) == self.crown[2] >> 1 & 7: pass
            self.crown[2] = self.crown[2] & 0xF1 | land << 1
        elif score < 1100:
            by = 3 + self.rand(2)
        else:
            by = 5 + self.rand(4)
        self.raise_tax(by)

    def tax_turn(self):
        """AMIGA: every 18 turns, after 1600 15, after 1700 12, after 1750 9; and 2 fewer for each level above Conquistador, 2 more for each below"""
        y = self.year()
        return self.turn >= 30 and self.turn % (18 - 3 * ((y > 1600) + (y > 1700) + (y > 1750)) - 2 * (self.hard - 2)) == 0

    def raise_tax(self, by):
        was, self.tax = self.tax, min(75, self.tax + by)
        if self.tax != was:
            self.events.append((None, 'tax', self.tax))
            if self.tax > was:
                self.asked = self.party(self.tax - was)

    def party(self, rise):
        """WINDOWS: what the colonists could throw into the sea rather than pay: of the goods in the ports' warehouses and not boycotted yet, the one in the middle of what has been
        traded with Europe; from the port with the most of it"""
        most, where = [0] * 16, [None] * 16
        for k, c in enumerate(self.cols):
            if c[2] == 0 and self.land.coastal(*c[:2]):
                for g in range(16):
                    n = self.colony(k).stock(g)
                    if n > most[g] and not self.boycott >> g & 1:
                        most[g], where[g] = n, k
        value = [abs(n) // 100 >> {15: 2, 8: 2, 14: 1, 0: 1}.get(g, 0) for g, n in enumerate(self.sold)]
        total = sum(v for v, n in zip(value, most) if n)
        for g in range(16):
            if most[g]:
                total -= value[g]
                if total <= 0:
                    return rise, g, where[g]
        return None

    def answer(self, k):
        """the player pays, or holds the party.  WINDOWS: up to 100 tons are lost, as many bells rung, the tax is as before and Europe will not trade the good"""
        if k == 'b':
            rise, g, col = self.asked
            c = self.colony(col)
            n = min(100, c.stock(g))
            self.tax -= rise
            economy.put16(c.r, economy.R_GOODS + 2 * g, c.stock(g) - n)
            economy.put16(c.r, economy.R_BELLS, min(economy.u16(c.r, economy.R_BELLS_CAP), economy.u16(c.r, economy.R_BELLS) + n))    # (PORT: no more than there can be)
            self.boycott |= 1 << g
            self.events.append((col, 'party', g))
        elif k != 'enter':
            return
        self.asked = None

    # --- the Europe screen (PORT)
    def open_europe(self):
        self.in_europe, self.ship = True, 255
        self.next_ship(IN_PORT, 0)

    def europe_key(self, k):
        if k in ('enter', 's'):
            self.in_europe = False
        elif k == 'space':
            self.next_ship(IN_PORT, 0)
        elif k in ('a', 'd'):
            self.good = (self.good + (1 if k == 'd' else 15)) % 16
        elif k == 'g':
            self.good = (self.good + 1) % 16
        elif k in ('w', 'x'):
            self.entry = (self.entry + (1 if k == 'x' else NSHOP - 1)) % NSHOP
        elif k == 'b':
            self.shop_buy(self.entry)
            if self.ship == 255:
                self.next_ship(IN_PORT, 0)
        elif k == 'l' and self.boycott >> self.good & 1:         # WINDOWS: the back taxes end a boycott
            if self.gold >= self.ask(self.good) * 500:
                self.gold -= self.ask(self.good) * 500
                self.boycott &= ~(1 << self.good)
        elif self.ship == 255:
            return
        elif k == 'l':
            self.buy_goods(self.ship, self.good)
        elif k == 'u':
            self.sell_hold(self.ship)
        elif k == 't':
            self.sail_to_america(self.ship)
            self.ship = 255
            self.next_ship(IN_PORT, 0)
