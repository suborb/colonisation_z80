#!/usr/bin/env python3
"""What the natives ask of the player, what missionaries do besides founding missions, and the tribes' quarrels with the other powers.  The reference for src/tribes.c (tools/play_check.py, tools/game_check.py).
  * TABLE (the game's messages): @INDIANCITY: a tribe demands goods from a town's stores as reparations: "Man the stockade" or "Hand them over"; (@INDIANGOLD, the same for gold, is in the texts, but the program never asks for it) @INDIANBEGFOOD: a tribe asks for
    food: refuse, or give half of what there is; @INDIANCOMMENT: only a complaint; @INDIANWAR: a tribe declares war.  @INDIANWARPATH, @INDIANWARPATH2: a missionary asks a tribe to attack a power, for gold.
    @INDIANWARFARE: missionaries of another power incite a tribe.  @HERESY0 and 1: a mission denounced: the converts burn it and erect ours, or burn our missionary.  @RAIDWREAK, @INDIANBURNCOLONY2: spies
    report a raid on another power's town.
  * MANUAL: refusing or paying changes how angry they are; a foreign mission makes a village more alarmed at everybody else; Jesuits are better at all of it.
  * SAVE: a village keeps the power whose mission it has (and 16 for an expert).
  * AMIGA: what they ask for when a brave comes to a town, and what the answers do: tools/braves.py.  A mission is denounced against all the tribe thinks of the two powers (hunk 89 +$21CC).  What an incited tribe
    wants depends on how strong it is, how it likes us and our missions there (hunk 89 +$47C2), and it is then as angry as it can be.  Another power's missionaries do that to the player, for its own gold.
  * PORT.  The original counts a missionary of trade 3 as an expert at denouncing; here it is the Jesuit.  Only how angry a tribe is with the player is kept: war with another power lasts as long as 100 points take to
    wear off, 80 turns divided by the villages, and the victim must have a town within 8 squares of one of them.  Their braves raid that power's towns as angry ones raid the player's.
    One turn in 8 the missionaries of a rival come to a village within 8 squares of a town of theirs: they found a mission, denounce another's, or, where they have one, incite the tribe against somebody they are at war with.
    A power at war with a tribe strikes back every 8 turns at its first village within 8 squares of a town of its own, if it has soldiers: their attack (at most 60) against twice the size of the village and the level
    of the tribe, and 2; the village loses a size, or burns."""
import europe, natives
import economy as ec

MISSIONS, WHOM, PRICE, SAID, GOODS, BEG, COMMENT, WAR, SPIES, HERESY, COUNCIL, SMOTE, WAGONS, WELCOME, PIPE, SHUNNED = range(1, 17)          # self.plea: the screens
LINES = {MISSIONS: 3, WHOM: 4, PRICE: 2, GOODS: 2, BEG: 2, WAGONS: 2, WELCOME: 2}
ALREADY, TOO_FAR, TOO_POOR, WARPATH, CONVERTED, BURNT = range(6)                                            # what is said
HAVOC, RAZED = 0, 1                                             # what the spies saw
REACH = 8                                                       # how far from home braves go for a quarrel with another power, and missionaries from their town


class Tribes:
    def tribes_start(self):
        self.plea = 0
        self.wish = dict(town=0, v=0, pick=0, say=0, sum=0, good=0, who=0, foe=0, first=0, x=0, y=0, unit=0, mood=0, worth=0)
        self.foe = [0] * 8                                      # whom each tribe is at war with: the power + 4 for each turn left
        self.mad = 0                                            # a bit for each tribe that has declared war

    def temper(self, n, delta):
        v = self.village[n]
        self.offend(v['tribe'], delta)
        v['anger'] = 0 if delta < 0 else v['anger'] + 32

    def town_near(self, power, n, reach=REACH):
        v = self.village[n]
        return any(c[2] == power and max(abs(c[0] - v['x']), abs(c[1] - v['y'])) <= reach for c in self.cols)

    def wagon_load(self):
        """the player's wagon train at a['x'], a['y']: its first hold"""
        a = self.wish
        for i, u in enumerate(self.units):
            if u[2] == 12 and u[3] == 0 and u[:2] == [a['x'], a['y']]:
                for h in self.holds:
                    if h[0] == i: return h

    def missionary(self, n):
        self.plea = MISSIONS
        self.wish.update(v=n, pick=0)

    def welcome(self, n, x, y):
        self.plea, self.mood[self.village[n]['tribe']] = WELCOME, 2
        self.wish.update(v=n, pick=0, x=x, y=y, sum=self.count[self.village[n]['tribe']])

    def smoke(self, no):
        """AMIGA (hunk 94 +$1B4, +$45A): peace; or they are 100 angrier (the French: 50), which is war.  Until then (PORT: the question comes when the braves have moved) they do nothing.
        PORT: the land we stand on is a gift, as they say: no tribe calls it its own any more (on the Amiga nothing comes of it)"""
        a, t = self.wish, self.village[self.wish['v']]['tribe']
        if no:
            self.plea = SHUNNED
            self.mad |= 1 << t
            self.offend(t, 50 if self.power_of(0) == 1 else 100)
        else:
            self.plea = PIPE
            self.settle_land(a['x'], a['y'])

    def incite(self, power, tribe):
        self.foe[tribe] = power + 4 * max(5, min(60, 80 // max(1, self.count[tribe])))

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
            won = self.denounce(n, p, False)
            if m & 15 == 0: self.plea, a['say'] = HERESY, int(won)
        else:
            start = self.rnd()
            for j in range(4):
                foe = start + j & 3
                if foe != p and self.at_war(p, foe) and self.town_near(foe, n):
                    if foe: self.incite(foe, t)
                    else:
                        price = self.price_of_war(p, n, False)
                        if self.tribe[t]['anger'] >= 75 or not self.tribe[t]['met'] or self.purse[p] < price: return
                        self.purse[p] -= price
                        self.offend(t, 100)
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
        if self.plea in (GOODS, BEG, COMMENT):                  # (is there still what they want?)
            k, g = a['town'], a['good'] if self.plea == GOODS else 0
            stock = ec.u16(self.recs[k], ec.R_GOODS + 2 * g)
            if self.cols[k][2] != 0 or self.plea != COMMENT and not stock: self.plea = 0
            elif self.plea != COMMENT: a['sum'] = min(a['sum'], stock)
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
            a['who'] = v['mission'] & 15
            won = self.denounce(n, 0, self.expert_preacher())
            self.remove_unit(self.nat['unit'])
            self.reply_to(CONVERTED if won else BURNT)
        elif was == MISSIONS and pick == 1: self.plea = WHOM
        elif was == WHOM and pick < 3:
            a['foe'] = pick + 1
            if self.foe[v['tribe']] and self.foe[v['tribe']] & 3 == a['foe']: self.reply_to(ALREADY)
            elif not any(w['tribe'] == v['tribe'] and w['x'] != 255 and self.town_near(a['foe'], j) for j, w in enumerate(self.village)): self.reply_to(TOO_FAR)
            else:
                a['sum'] = self.price_of_war(0, n, self.expert_preacher())
                self.plea = PRICE
        elif was == PRICE and pick == 0:
            if self.gold < a['sum']: self.reply_to(TOO_POOR)
            else:
                self.gold -= a['sum']
                self.incite(a['foe'], v['tribe'])
                self.reply_to(WARPATH)
        elif was == GOODS:
            if pick: self.hands_over()
            else: v['anger'] += 128
        elif was == BEG: self.begged(pick)
        elif was == WELCOME: self.smoke(pick)
        if was == WAGONS:                               # AMIGA: handed over it soothes them, by its price; a wagon train that gets away makes the village half as angry again as it can bear
            h = self.wagon_load()
            if pick: v['anger'] += 128
            elif h and h[1] == a['good']:
                self.holds.remove(h)
                self.temper(n, -1 - self.bid(h[1]) * h[2] // 25)
            else: self.temper(n, -1)
