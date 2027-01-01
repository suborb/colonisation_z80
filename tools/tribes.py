#!/usr/bin/env python3
"""What the natives ask of the player, what missionaries do besides founding missions, and the tribes' quarrels with the other powers.  The reference for src/tribes.c (tools/play_check.py, tools/game_check.py).
  * TABLE (the game's messages): @INDIANCITY: a tribe demands goods from a town's stores as reparations: "Man the stockade" or "Hand them over"; @INDIANGOLD: the same for gold; @INDIANBEGFOOD: a tribe asks for
    food: refuse, or give some of what there is; @INDIANCOMMENT: only a complaint; @INDIANWAR: a tribe declares war.  @INDIANWARPATH, @INDIANWARPATH2: a missionary asks a tribe to attack a power, for gold.
    @INDIANWARFARE: missionaries of another power incite a tribe.  @HERESY0 and 1: a mission denounced: the converts burn it and erect ours, or burn our missionary.  @RAIDWREAK, @INDIANBURNCOLONY2: spies
    report a raid on another power's town.
  * MANUAL: refusing or paying changes how angry they are; a foreign mission makes a village more alarmed at everybody else; Jesuits are better at all of it.
  * SAVE: a village keeps the power whose mission it has (and 16 for an expert).
  * PORT, as the figures are not in the files.  A brave who comes to a town but would not bring a gift asks instead, one a turn: half of what the town has most of, at most 50 tons; without 20 tons of anything, gold
    (25 for each level of the tribe and of difficulty, at most a quarter of the treasury); with under 100 gold he only complains.  A friendly tribe short of food begs 1 time in 4 where there are 100 tons: a
    quarter, 25 to 100.  Refusing angers the tribe and the village, giving soothes both.  Inciting costs 100 gold for each level of the tribe and of difficulty and 10 for each point of anger, half for an
    expert; an angry tribe does not listen, and the victim must have a town within 8 squares of one of its villages.  It lasts 20 turns: their braves raid that power's towns as angry ones raid the player's.  A
    denunciation works 8 times in 16, 4 more for an expert, 4 fewer against one.  One turn in 8 the missionaries of a rival come to a village within 8 squares of a town of theirs: they found a mission, denounce
    another's, or, where they have one, incite the tribe against somebody they are at war with; against the player that makes it angrier.
    A power at war with a tribe strikes back every 8 turns at its first village within 8 squares of a town of its own, if it has soldiers: their attack (at most 60) against twice the size of the village and the level
    of the tribe, and 2; the village loses a size, or burns."""
import europe, natives
import economy as ec

MISSIONS, WHOM, PRICE, SAID, GOODS, MONEY, BEG, COMMENT, WAR, SPIES, HERESY, COUNCIL, ASKS, BEGS, SMOTE, WAGONS = range(1, 17)         # self.plea: the screens; ASKS and BEGS are decided when the turn ends
LINES = {MISSIONS: 3, WHOM: 4, PRICE: 2, GOODS: 2, MONEY: 2, BEG: 2, WAGONS: 2}
NOT_LISTEN, ALREADY, TOO_FAR, TOO_POOR, WARPATH, CONVERTED, BURNT = range(7)                                            # what is said
HAVOC, RAZED = 0, 1                                             # what the spies saw
REACH = 8                                                       # how far from home braves go for a quarrel with another power, and missionaries from their town
LASTS = 20                                                      # turns


class Tribes:
    def tribes_start(self):
        self.plea = 0
        self.wish = dict(town=0, v=0, pick=0, say=0, sum=0, good=0, who=0, foe=0, first=0, x=0, y=0)
        self.foe = [0] * 8                                      # whom each tribe is at war with: the power + 4 for each turn left
        self.mad = 0                                            # a bit for each tribe that has declared war

    def temper(self, n, delta):
        v = self.village[n]
        self.offend(v['tribe'], delta)
        v['anger'] = 0 if delta < 0 else v['anger'] + 32

    def town_near(self, power, n, reach=REACH):
        v = self.village[n]
        return any(c[2] == power and max(abs(c[0] - v['x']), abs(c[1] - v['y'])) <= reach for c in self.cols)

    def asks(self, what, i, k):
        """a brave has come to a town (tools/natives.py brave_meets)"""
        if self.plea: return
        self.plea = what
        self.wish.update(town=k, v=self.spec[i], pick=0)
        self.moves[i] = 0

    def wagon_load(self):
        """the player's wagon train at a['x'], a['y']: its first hold"""
        a = self.wish
        for i, u in enumerate(self.units):
            if u[2] == 12 and u[3] == 0 and u[:2] == [a['x'], a['y']]:
                for h in self.holds:
                    if h[0] == i: return h

    def brave_at(self, i, x, y):
        """AMIGA (hunk 94 from +$4C0, +$106C): a brave would step onto a wagon train.  When his village is in the mood for it he demands all that is in its first hold"""
        if self.plea: return False
        a, n = self.wish, self.spec[i]
        a.update(x=x, y=y)
        h, v = self.wagon_load(), self.village[n]
        t = self.tribe[v['tribe']]
        if not h or not t['met'] or t['anger'] >= 75: return False
        if v['anger'] >= 128:
            if v['anger'] - 128 > self.range(1, 128): return False
        elif v['anger'] + 4 * max(0, t['anger'] - 25) <= self.range(1, 328): return False
        self.plea = WAGONS
        a.update(v=n, good=h[1], sum=h[2])
        self.moves[i] = 0
        return True

    def missionary(self, n, first):
        self.plea = MISSIONS
        self.wish.update(v=n, pick=0, first=first)

    def incite(self, power, n, turns=LASTS): self.foe[self.village[n]['tribe']] = power + 4 * turns

    # --- the end of a turn
    def rival_missions(self):
        """(before the braves move)"""
        a = self.wish
        if self.rnd() & 7: return
        p = 1 + self.rnd() % 3
        n = self.rnd() % len(self.village)
        v = self.village[n]
        if v['x'] == 255 or not self.town_near(p, n): return
        m, t = v['mission'], v['tribe']
        a.update(who=p, v=n, pick=0)
        if m == natives.NONE:
            v['mission'] = p + (natives.EXPERT if self.rnd() & 3 == 0 else 0)
        elif m & 15 != p:
            won = self.rnd() & 15 < (4 if m & natives.EXPERT else 8)
            if won: v['mission'] = p
            if m & 15 == 0: self.plea, a['say'] = HERESY, int(won)
        else:
            start = self.rnd()
            for j in range(4):
                foe = start + j & 3
                if foe != p and self.at_war(p, foe) and self.town_near(foe, n):
                    if foe: self.incite(foe, n)
                    else: self.temper(n, 8)
                    a['foe'] = foe
                    if self.tribe[t]['met']: self.plea = COUNCIL
                    return

    def smite(self):
        t, a = self.turn & 7, self.wish
        b = self.foe[t] & 3
        n = next((n for n, v in enumerate(self.village) if v['tribe'] == t and v['x'] != 255 and self.town_near(b, n)), None) if self.foe[t] else None
        if n is None: return
        v, att = self.village[n], min(60, self.muster(b))
        if not att or self.rnd() % (att + 2 * v['size'] + 2 * natives.LEVEL[t] + 2) >= att: return
        if v['size'] > 1: v['size'] -= 1
        else:
            self.rival_loots(b, v)
            self.lose_village(n, False)
            if not self.plea:
                self.plea = SMOTE
                a.update(v=n, who=b, pick=0)

    def natives_ask(self):
        """(after the braves have moved) what is it that they ask for?  And who declares war?"""
        a = self.wish
        self.foe = [f - 4 if f >= 8 else 0 for f in self.foe]
        if self.plea in (ASKS, BEGS):
            begs, self.plea = self.plea == BEGS, 0
            r = self.recs[a['town']]
            stock = [ec.u16(r, ec.R_GOODS + 2 * g) for g in range(16)]
            if self.cols[a['town']][2] != 0: pass
            elif begs:
                if stock[0] >= 50: self.plea, a['sum'] = BEG, max(25, min(100, stock[0] // 4))
            else:
                g = stock.index(max(stock))
                if stock[g] >= 20: self.plea, a['good'], a['sum'] = GOODS, g, min(50, stock[g] // 2)
                elif self.gold >= 100: self.plea, a['sum'] = MONEY, min(25 * (natives.LEVEL[self.village[a['v']]['tribe']] + 1) * (self.hard + 1), self.gold // 4)
                else: self.plea = COMMENT
        angry = sum(1 << n for n, t in enumerate(self.tribe) if t['met'] and t['anger'] >= 75 and self.count[n])
        self.mad &= angry
        if not self.plea and angry != self.mad:
            n = next(n for n in range(8) if (angry & ~self.mad) >> n & 1)
            self.mad |= 1 << n
            self.plea = WAR
            a.update(v=next(k for k, v in enumerate(self.village) if v['tribe'] == n), pick=0)

    # --- the answers
    def reply_to(self, say): self.plea, self.wish['say'] = SAID, say

    def expert_preacher(self): return self.spec[self.nat['unit']] == 24 or self.has_father(natives.FATHERS['brebeuf'])

    def plea_key(self, k):
        a = self.wish
        lines = LINES.get(self.plea, 1)
        if k in ('w', 'x'):
            a['pick'] = (a['pick'] + (1 if k == 'x' else lines - 1)) % lines
            return
        if k not in ('b', 'enter'): return
        pick, a['pick'], was, self.plea = a['pick'], 0, self.plea, 0
        n = a['v']
        v, r = self.village[n], self.recs[a['town']]
        t = self.tribe[v['tribe']]
        if was == MISSIONS and pick == 0:
            if v['mission'] == natives.NONE or v['mission'] & 15 == 0: return self.mission(v)
            won = self.rnd() & 15 < 8 + 4 * self.expert_preacher() - (4 if v['mission'] & natives.EXPERT else 0)
            a['who'] = v['mission'] & 15
            if won: v['mission'] = natives.EXPERT if self.expert_preacher() else 0
            self.remove_unit(self.nat['unit'])
            self.reply_to(CONVERTED if won else BURNT)
        elif was == MISSIONS and pick == 1:
            if t['anger'] >= 75: self.reply_to(NOT_LISTEN)
            else: self.plea = WHOM
        elif was == WHOM and pick < 3:
            a['foe'] = pick + 1
            if self.foe[v['tribe']] and self.foe[v['tribe']] & 3 == a['foe']: self.reply_to(ALREADY)
            elif not any(w['tribe'] == v['tribe'] and w['x'] != 255 and self.town_near(a['foe'], j) for j, w in enumerate(self.village)): self.reply_to(TOO_FAR)
            else:
                a['sum'] = 100 * (natives.LEVEL[v['tribe']] + 1) * (self.hard + 1) + 10 * t['anger'] >> int(self.expert_preacher())
                self.plea = PRICE
        elif was == PRICE and pick == 0:
            if self.gold < a['sum']: self.reply_to(TOO_POOR)
            else:
                self.gold -= a['sum']
                self.incite(a['foe'], n)
                self.reply_to(WARPATH)
        elif was in (GOODS, BEG):
            g = a['good'] if was == GOODS else 0
            if pick: ec.put16(r, ec.R_GOODS + 2 * g, ec.u16(r, ec.R_GOODS + 2 * g) - a['sum'])
        elif was == MONEY and pick: self.gold -= a['sum']
        if was == WAGONS:                               # AMIGA: handed over it soothes them, by its price; a wagon train that gets away makes the village half as angry again as it can bear
            h = self.wagon_load()
            if pick: v['anger'] += 128
            elif h and h[1] == a['good']:
                self.holds.remove(h)
                self.temper(n, -1 - self.bid(h[1]) * h[2] // 25)
            else: self.temper(n, -1)
        if was in (GOODS, MONEY): self.temper(n, -4 if pick else 2 * (self.hard + 1))
        elif was == BEG: self.temper(n, -6 if pick else self.hard + 1)
