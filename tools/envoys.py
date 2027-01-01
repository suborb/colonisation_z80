#!/usr/bin/env python3
"""The player's scouts at the towns of the other European powers, and the Foreign Affairs report.  The reference for src/envoy.c (tools/play_check.py, tools/game_check.py).
  * TABLE (the game's messages): @SCOUTCOLONY: meet the mayor, infiltrate the town, attack it, or nothing.  @PEACEMANLY ...: with a mayor whose power is at peace with us: go in peace; withdraw your forces; what are your lives
    worth; an alliance.  @WITHDRAW, @MAYBEWITHDRAW (for a price: pay, "withdraw or perish", never mind), @NOTWITHDRAW, @NOTHINGWITHDRAW; @GIFTS, @THREATS, @PROVOKE; @NOCONTACT, @ALREADYSMITE, @SMITEEUROPE (for a price), @UNFORTUNATE.
    @LOSTOURSCOUTS: a scout may be caught, and @LOSTTHEIRSCOUTS: his 50 horses go to the town.  @NOMAYORSDURINGREV, @FOREIGNNOTAVAIL: not in the War of Independence.
  * MANUAL: a mayor's mood depends on how strong the two powers are; first there may be peace to make or tribute to pay (tools/powers.py parley).  The report says who is at war with whom; with de Witt also each power's towns, people,
    average town, and military, naval and merchant strength.  TABLE (Colonizopedia): seasoned scouts do all this more safely.
  * PORT, as the figures are not in the files: strength is the attack of the soldiers and guns ashore.  Forces next to our towns go home (to their nearest town) for nothing when we are more than twice as strong as they, for
    50 gold a unit, times the difficulty and one, when we are more than half as strong, else not at all; "withdraw or perish" works when we are the stronger, and is war when not.  A gift (a quarter of what they have, 50 to 1000) comes
    when we are more than twice as strong, once in 16 turns, and buys them peace that long; a weaker player who threatens risks war (1 in 4).  War on another costs 250 for each difficulty level and one, and 50 for
    each point the enemy is the stronger; it lasts 16 turns at least.  A scout is caught 5 times in 16, a seasoned one 2.  One visit takes the scout's turn.  Merchant strength is the holds of the cargo ships.
  * TABLE (@SMITEINDIANS): they fight a tribe too, for gold.  PORT: one with a village within 8 squares of a town of theirs, for 100 gold times its level and one, times the difficulty and one; it lasts 20 turns
    (tools/tribes.py smite)."""
import combat, europe, natives, powers, tribes
import economy as ec
import movement as mv

GATES, CAUGHT, MAYOR, WHOM, PRICE, COST, REPLY, REPORT, TRIBE = range(1, 10)            # self.envoy: the screens
LINES = {GATES: 4, MAYOR: 4, WHOM: 4, PRICE: 2, COST: 3}
(WITHDRAWN, NOT_WITHDRAWN, NOTHING_THERE, LAUGHED, GIFT, ALREADY, NO_CONTACT, TOO_POOR, PROVOKED, SMITTEN, BE_GONE, NO_TRIBES) = range(12)              # what they reply
DE_WITT = 4
SCOUT, SEASONED = 5, 22


class Envoys:
    def envoys_start(self):
        self.envoy = 0
        self.env = dict(unit=0, town=0, dir=0, pick=0, say=0, sum=0, enemy=0, list=[])

    def muster(self, n): return sum(combat.ATT[u[2]] for u in self.units if u[3] == n and u[2] < 13 and combat.ATT[u[2]] > 1)

    def at_gates(self, i, d):
        """does a step that way take a scout to a foreign town?"""
        u = self.units[i]
        k = self.town_at(u[0] + mv.DIRS[d][0], u[1] + mv.DIRS[d][1])
        if self.rebellion or u[2] != SCOUT or not self.moves[i] or k is None or not 0 < self.cols[k][2] < 4: return False
        self.env.update(unit=i, town=k, dir=d, pick=0)
        self.envoy = GATES
        return True

    def besiegers(self, n):
        """their soldiers and guns beside a town of the player's, but not in a town"""
        return [i for i, u in enumerate(self.units) if u[3] == n and u[2] < 13 and combat.ATT[u[2]] > 1 and not self.board[i] and self.town_at(u[0], u[1]) is None
                and any(c[2] == 0 and max(abs(c[0] - u[0]), abs(c[1] - u[1])) == 1 for c in self.cols)]

    def go_home(self, n):
        for i in self.besiegers(n):
            u = self.units[i]
            c = min((c for c in self.cols if c[2] == n), key=lambda c: max(abs(c[0] - u[0]), abs(c[1] - u[1])))
            u[0], u[1] = self.home[i] = c[0], c[1]

    def reply_with(self, say, n=0):
        self.env.update(say=say, sum=n)
        self.envoy = REPLY

    def others(self): return [n for n in (1, 2, 3) if n != self.cols[self.env['town']][2]]

    def envoy_key(self, k):
        a = self.env
        lines = LINES.get(self.envoy, 1) if self.envoy != TRIBE else len(a['list']) + 1
        if k in ('w', 'x'):
            a['pick'] = (a['pick'] + (1 if k == 'x' else lines - 1)) % lines
        elif k in ('b', 'enter'):
            pick, a['pick'], was, self.envoy = a['pick'], 0, self.envoy, 0
            if was == GATES: self.gates(pick)
            elif was == MAYOR: self.mayor(pick)
            elif was == WHOM:
                if pick == 3: self.envoy = MAYOR
                elif pick == 2: self.which_tribe()
                else: self.whom(self.others()[pick])
            elif was == PRICE:
                them = self.cols[a['town']][2]
                if pick: self.envoy = MAYOR
                elif self.spend(them):
                    if a['enemy'] < 4: self.settle_pact(them, a['enemy'], powers.WAR)
                    else: self.incite(them, a['enemy'] - 4)
                    self.reply_with(SMITTEN)
            elif was == COST: self.cost(pick)
            elif was == TRIBE:
                if pick == len(a['list']): self.envoy = MAYOR
                else:
                    t, them = a['list'][pick], self.cols[a['town']][2]
                    a['enemy'] = 4 + t
                    if self.foe[t] and self.foe[t] & 3 == them: self.reply_with(ALREADY)
                    else:
                        a['sum'] = 100 * (natives.LEVEL[t] + 1) * (self.hard + 1)
                        self.envoy = PRICE
        if not self.envoy and not self.fight and self.open is None and (self.sel == 255 or not self.moves[self.sel]): self.select_next()

    def which_tribe(self):
        them = self.cols[self.env['town']][2]
        self.env['list'] = [t for t in range(8) if any(v['tribe'] == t and v['x'] != 255 and self.town_near(them, n) for n, v in enumerate(self.village))]
        if self.env['list']: self.envoy = TRIBE
        else: self.reply_with(NO_TRIBES)

    def spend(self, them):
        if self.env['sum'] > self.gold:
            self.reply_with(TOO_POOR)
            return False
        self.gold -= self.env['sum']
        self.pay_in(them, self.env['sum'])
        return True

    def gates(self, pick):
        a = self.env
        i, k = a['unit'], a['town']
        if pick == 0:
            self.moves[i] = 0
            self.envoy = MAYOR
            self.parley(self.cols[k][2])
            if not self.talk and self.pact_with(self.cols[k][2]) != powers.PEACE: self.reply_with(BE_GONE)
        elif pick == 1:
            self.moves[i] = 0
            if self.rnd() & 15 < (2 if self.spec[i] == SEASONED else 5):
                self.remove_unit(i)
                r = self.recs[k]
                ec.put16(r, ec.R_GOODS + 2 * ec.HORSES, ec.u16(r, ec.R_GOODS + 2 * ec.HORSES) + 50)
                self.envoy = CAUGHT
            else:
                self.select_next()
                self.open, self.csel, self.ship = k, 0, 255
                self.next_ship(*self.cols[k][:2])
        elif pick == 2 and self.can_attack(i, a['dir']):
            self.ask_fight(i, a['dir'])

    def mayor(self, pick):
        a = self.env
        them = self.cols[a['town']][2]
        mine, theirs = self.muster(0), self.muster(them)
        if pick == 1:
            n = len(self.besiegers(them))
            if not n: self.reply_with(NOTHING_THERE)
            elif mine > 2 * theirs:
                self.go_home(them)
                self.reply_with(WITHDRAWN)
            elif 2 * mine > theirs:
                a['sum'] = min(n, 100) * 50 * (self.hard + 1)
                self.envoy = COST
            else: self.reply_with(NOT_WITHDRAWN)
        elif pick == 2:
            n = min(1000, self.purse[them] >> 2) // 50 * 50
            if self.turn >= self.until[powers.pair(0, them)] and mine > 2 * theirs and n:
                self.purse[them] -= n
                self.gold += n
                self.settle_pact(0, them, powers.PEACE)
                self.reply_with(GIFT, n)
            elif theirs > mine and not self.rnd() & 3: self.provoke(them)
            else: self.reply_with(LAUGHED)
        elif pick == 3: self.envoy = WHOM

    def provoke(self, them):
        self.settle_pact(0, them, powers.WAR)
        self.reply_with(PROVOKED)

    def cost(self, pick):
        them = self.cols[self.env['town']][2]
        if pick == 0:
            if not self.spend(them): return
        elif pick == 2:
            self.envoy = MAYOR
            return
        elif self.muster(0) <= self.muster(them): return self.provoke(them)
        self.go_home(them)
        self.reply_with(WITHDRAWN)

    def whom(self, enemy):
        a = self.env
        them = self.cols[a['town']][2]
        a['enemy'] = enemy
        pact = self.pact[powers.pair(them, enemy)]
        if pact != powers.PEACE: return self.reply_with(ALREADY if pact == powers.WAR else NO_CONTACT)
        a['sum'] = min(400, max(0, self.muster(enemy) - self.muster(them))) * 50 + 250 * (self.hard + 1)
        self.envoy = PRICE

    def report(self):
        """the Foreign Affairs report's figures for each power its towns, people, average town, and military, naval and merchant strength, which de Witt tells;
        AMIGA (hunk 82 +$2DE8): and its rebels, which are known to all"""
        out = []
        for n in range(4):
            towns = [c[3] for c in self.cols if c[2] == n]
            mine = [u[2] for u in self.units if u[3] == n]
            out.append([len(towns), sum(towns), sum(towns) // len(towns) if towns else 0, self.muster(n), sum(combat.ATT[t] for t in mine if 13 <= t < 19), sum(mv_holds(t) for t in mine if 13 <= t < 16),
                        sum(c[3] * self.colony(k).sons() for k, c in enumerate(self.cols) if c[2] == n) // 100])
        return out


def mv_holds(t): return {13: 2, 14: 4, 15: 6}[t]
