#!/usr/bin/env python3
"""The War of Independence.  The reference for src/revolution.c (tools/play_check.py, tools/game_check.py).  Tags as in tools/economy.py.
  * TABLE (the game's messages): half the colonists must support it (TOOTORY); declaring it ends the turn (DECLARE); whoever is in Europe or on the ocean is seized (SEIZURE), and nobody sails there again (EUROPENOTLEAVE);
    foreign colonies cannot be attacked (NOWARSDURINGREV) nor new ones founded (NOCOLONIESEITHER); angry tribes get muskets and horses from the King (INDIANGRUDGE); veterans become the Continental Army, those in
    towns on the first turn and others when they win (MOBILIZE, CONTINENTAL); enough liberty bells bring help from another power (CONSIDER, INTERVENTION); our troops have the land's help when they attack the King's outside a
    town (AMBUSHHINT); the war is won when the King holds no town and has lost most of his ground forces (HOWTOWIN), lost when he holds every port or nine tenths of the people (LOSING1, LOSING3).
  * MANUAL ("Continental Army Muster"): only where most are for us, and more the more they are.  TABLE (CANTMOBILIZE): a man taken from his work needs 50 muskets.  PORT: how many: of the people, (percent - 40) / 60.
  * TABLE (KINGMOBILIZE, TORYUPRISING): the King's army grows in the war too, and loyalists take up arms.  PORT: by one every 8 turns; and one man one turn in four, near a town where most are against us.
  * MANUAL ("Blockading Harbors"): his men-o-war attack our ships (tools/combat.py sea_turn).  PORT: up to PATROL stay for that.
  * SAVE: the King's army at the start of a game, by difficulty: here 31 regulars, 15 cavalry, 14 guns and 8 men-o-war (0x6A in the file).
  * PORT, the original's figures are not known: every second turn of the war up to 6 of his units land within 2 squares of one of the player's ports, taken at random, as
    long as a man-o-war is left to bring them.  He gives up when less than half of his ground forces are left.  They march and attack as the rivals' soldiers do
    (tools/combat.py rival_turn), but on any town.  The other powers
    stay out of it: their units go home and their towns stand still, which also makes room for the King's in the table of units.  there are no more fathers.  The war must be won in 50 turns after the game's last ordinary one.
  * AMIGA: who joins us (find_allies, help_lands) and sneak attacks (piracy, plot, betrayed).  PORT: that our own fort does not fire on those who have secretly dropped the treaty, nor theirs on us, and that they do not come to talk.
"""
import combat, economy as ec, europe, movement as mv, powers
import woodcuts

KING = 5                                        # the nation of his units, and of the towns he takes
REGULAR, CONT_CAVALRY, CAVALRY, CONT_ARMY, MAN_O_WAR = 6, 7, 8, 9, 18
TORIES = 32                                     # a village's flags: its tribe is with the King
FORCE = [REGULAR, CAVALRY, combat.ARTILLERY, MAN_O_WAR]
FORCE0 = [31, 15, 14, 8]
WAVE = [0, 1, 0, 2, 0, 1]                       # what lands: which of FORCE, or the next of which some are left
HELP = 100                                      # next_father, while another power considers it
SECRET = 1                                      # self.until: at war with us, and we do not know it yet
MAJORITY = 50
PEACE_ENDS, WAR_ENDS = 508, 608                 # the last turn: the falls of 1799 and 1849 (@SOONRETIRING0, @SOONRETIRING1)
NOT_YET, WAR, WON, LOST = range(4)              # self.rebellion
ROOM = 152
PATROL = 4                                      # so many men-o-war stay in American waters
MILITIA = 50                                    # Tories rise where fewer are for us


class Revolution:
    def revolution_start(self):
        self.aid, self.hirer, self.ally, self.plots = [0] * 4, 0, 0, 0     # what the ally can still send: foot, horse, guns, ships
        self.arms = 0                                   # the King's money for them
        self.rebellion, self.going, self.levy, self.force = NOT_YET, 1, 0, list(FORCE0)
        self.declaring = self.liberty_or_death = 0      # the question, and the answer

    @property
    def last_turn(self): return 0 if not self.going else WAR_ENDS if self.rebellion else PEACE_ENDS

    def ports(self): return [k for k, c in enumerate(self.cols) if c[2] == 0 and self.land.coastal(c[0], c[1])]
    def ready(self): return not self.rebellion and self.rebels >= MAJORITY and bool(self.ports())

    def declare_key(self, k):
        if k in ('w', 'x'):
            self.liberty_or_death ^= 1
        elif k in ('b', 'enter'):
            self.declaring = 0
            if self.liberty_or_death:
                self.cut(woodcuts.FREEDOM)
                self.declare()
                self.end_turn()

    def declare(self):
        self.rebellion, self.levy = WAR, 0           # (levy: rally(), on the first turn)
        self.tax = self.boycott = self.liberty = 0
        self.next_father = HELP
        self.find_allies()
        self.box()
        for n in range(3):                              # (the pairs of powers with the player: tools/powers.py)
            self.pact[n], self.until[n] = powers.PEACE, powers.NEVER
        for i, u in enumerate(self.units):
            if 0 < u[3] < 4: self.lose_unit(i)
            elif u[3] == 0 and u[0] >= 240: self.lose_unit(i)

    def grudges(self):
        """AMIGA (hunk 89 +$1AE8), each turn of the war: a tribe of 25 or more may side with the King, once.  He gives it muskets and horses, and it burns our missions.  PORT: muskets for each village or what it has,
        whichever is more; the program takes whichever is less, so that a tribe without any would get none, against its own message"""
        for n, t in enumerate(self.tribe):
            theirs = [v for v in self.village if v['tribe'] == n and v['x'] != 255]
            if not theirs or not t['met'] or t['anger'] < 25 or theirs[0]['flags'] & TORIES: continue
            if self.range(1, 400) > t['anger'] or self.range(0, 10 - 2 * self.hard): continue
            self.offend(n, 100)
            for v in theirs:
                v['flags'] |= TORIES
                if v['mission'] & 15 == 0: v['mission'] = 255
            t['muskets'] = 4 * max(t['muskets'], self.count[n])
            t['herds'] = max(1, min(t['herds'], self.count[n]))
            t['horses'] = 25 * t['herds']
            self.box()

    def kings_army(self):
        """AMIGA (hunk 70 +$1B34): before the war he puts 10 gold aside each turn and 8 for each level of difficulty, twice that from 1600, again from 1700 and from 1750; 1800 buy the unit his army lacks most"""
        if self.rebellion: return
        self.plot()
        self.arms += 10 + 8 * self.hard << (self.turn >= 108) + (self.turn >= 308) + (self.turn >= 408)
        if self.arms < 1800: return
        self.arms -= 1800
        foot, horse, guns, ships = self.force
        n = 3 if (foot + horse + guns + 5) // 10 > ships else 2 if foot // 4 > guns else 1 if (foot + 2) // 3 > horse else 0
        if self.force[n] < 255: self.force[n] += 1

    def rally(self):
        """before the King's ships, in the war: who takes up arms (src/rally.c)"""
        if not self.rebellion: return
        if not self.levy:                               # the first turn
            self.levy = sum(self.force[:3])
            self.mobilise()
        if self.turn & 7 == 0:                          # KINGMOBILIZE
            n = self.turn >> 3 & 3
            self.force[n] += 1
            self.events.append((None, 'reinforced', FORCE[n]))
        self.uprising()

    def mobilise(self):
        """the Continental Army: in towns with a rebel majority veterans join, more where more are for us; first the soldiers there, then townsmen who are veterans, for 50 muskets each"""
        for k, c in enumerate(self.cols):
            if c[2] != 0: continue
            town = self.colony(k)
            if town.sons() < MAJORITY: continue
            most = left = max(1, c[3] * (town.sons() - 40) // 60)
            for i, u in enumerate(self.units):
                if left and u[3] == 0 and u[:2] == c[:2] and self.harden(i): left -= 1
            i = 0
            while left and i < town.pop() and town.pop() > 1 and town.stock(ec.MUSKETS) >= 50 and self.slot() < ROOM:
                if town.spec(i) != combat.VETERAN:
                    i += 1
                    continue
                town.remove(i)
                c[3] = town.pop()
                ec.put16(town.r, ec.R_GOODS + 2 * ec.MUSKETS, town.stock(ec.MUSKETS) - 50)
                self.new_unit(CONT_ARMY, *c[:2], combat.VETERAN)
                left -= 1
            if most > left: self.events.append((k, 'mustered', most - left))

    def uprising(self):
        """TORYUPRISING, one turn in four, near a town taken at random where most are against us: one man"""
        k = self.rnd() % len(self.cols)
        if self.rnd() & 3 or self.cols[k][2] != 0 or self.slot() >= ROOM or self.colony(k).sons() >= MILITIA: return
        for dx, dy in mv.DIRS:
            x, y = self.cols[k][0] + dx, self.cols[k][1] + dy
            if 1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2 and not self.land.is_water(x, y) and not self.blocked_for(KING, x, y):
                self.come(combat.SOLDIER, x, y)
                self.events.append((k, 'tories', 0))
                return

    def harden(self, i):
        """a veteran joins the Continental Army: True if he was one"""
        u = self.units[i]
        if self.spec[i] != combat.VETERAN or u[2] not in (combat.SOLDIER, combat.DRAGOON):
            return False
        u[2] = CONT_ARMY if u[2] == combat.SOLDIER else CONT_CAVALRY
        return True

    def revolution_turn(self):
        """after the rivals' ships"""
        if not self.rebellion: return                   # (his army before the war: kings_army())
        if self.joined == HELP:
            self.joined = 255
            self.box()
        self.help_lands()
        here = 0                                        # men-o-war go back: those that are not needed here, and one when all are here and there are more men to bring
        for i, u in enumerate(self.units):
            if u[3] == KING and u[2] == MAN_O_WAR:
                here += 1
                if here > PATROL or not self.force[3] and any(self.force[:3]):
                    self.lose_unit(i)
                    self.force[3] += 1
        if self.turn & 1 and self.force[3] and sum(self.force[:3]):
            k = self.rnd() % len(self.cols)
            for _ in self.cols:
                if self.cols[k][2] == 0 and self.land.coastal(*self.cols[k][:2]) and self.invade(k):
                    break
                k = (k + 1) % len(self.cols)

    def invade(self, k):
        """a wave near town k: False when there is no place for it"""
        tx, ty = self.cols[k][:2]
        at, landed, tries = self.rnd() % 25, 0, 0
        while landed < 6 and tries < 25 and any(self.force[:3]) and self.slot() < ROOM:
            at, tries = (at + 1) % 25, tries + 1
            x, y = tx - 2 + at % 5, ty - 2 + at // 5
            if not (1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2) or self.land.is_water(x, y) or not self.land.coastal(x, y) or self.blocked_for(KING, x, y):
                continue
            kind = WAVE[landed]
            while not self.force[kind]: kind = (kind + 1) % 3
            self.force[kind] -= 1
            self.come(FORCE[kind], x, y)
            landed, tries = landed + 1, 0
        if not landed:
            return False
        for dx, dy in mv.DIRS:
            x, y = tx + dx, ty + dy
            if self.slot() < 160 and self.land.bit(self.land.ocean, x, y) and not self.blocked_for(KING, x, y):
                self.force[3] -= 1
                self.fort_fire(self.come(MAN_O_WAR, x, y))
                break
        self.events.append((k, 'invasion', 0))
        return True

    def come(self, kind, x, y):
        i = self.new_unit(kind, x, y) - 1
        self.units[i][3], self.moves[i] = KING, 0
        return i

    def might(self, n, afield=False):
        """of a power ashore: 8 for each point of attack, half as much again for veterans"""
        return sum(combat.ATT[u[2]] * (12 if u[2] in (1, 4) and self.spec[i] == combat.VETERAN else 8) for i, u in enumerate(self.units)
                   if u[3] == n and u[2] < 13 and not (afield and self.town_at(u[0], u[1]) is not None))

    def find_allies(self):
        """AMIGA (hunk 70 +$17CA): 3 for each ship of a power, 2 for a town, 1 for each of its people.  The weakest is out of it, the strongest hires out soldiers, the other may join us, when 2000 bells and 1500
        for each level of difficulty have been rung; with what depends on its people, its strength, its frigates and privateers, and the level"""
        folk = lambda n: sum(u[3] == n and u[2] < 10 for u in self.units) + sum(c[3] for c in self.cols if c[2] == n)
        ours = lambda n, kinds: sum(u[3] == n and u[2] in kinds for u in self.units)
        _, n, self.hirer = sorted((1, 2, 3), key=lambda n: 3 * ours(n, range(13, 19)) + 2 * sum(c[2] == n for c in self.cols) + folk(n))
        h = 4 - self.hard
        ships = (ours(n, (16, 17)) + h // 2 + 4) // 2
        guns = min(2 * ships, ((self.might(n) + 1) // 32 + h // 2 + 4) // 2)
        horse = min(2 * ships, ((min(255, self.might(n, True)) + 1) // 16 + h // 2 + 2) // 2)
        self.ally, self.aid = n, [min(6 * ships - guns - horse, (folk(n) // 10 + h + 5) // 2), horse, guns, ships]

    def help_lands(self):
        """AMIGA (hunk 70 +$1230): each turn a man-o-war brings at most 2 cavalry, 2 guns and for the rest infantry, to one of our towns, the bigger the likelier; not if that is not by the sea, or the way is barred"""
        if self.next_father == HELP or not self.aid[3] or self.slot() > 152: return
        people = sum(c[3] for c in self.cols if c[2] == 0)
        if not people: return
        n = self.rnd() << 8
        n = (n | self.rnd()) % people
        for k, c in enumerate(self.cols):
            if c[2] == 0:
                if n < c[3]: break
                n -= c[3]
        sea = [(c[0] + dx, c[1] + dy) for dx, dy in mv.DIRS if self.land.bit(self.land.ocean, c[0] + dx, c[1] + dy) and not self.blocked_for(0, c[0] + dx, c[1] + dy)]
        if not sea: return
        horse, guns = min(2, self.aid[1]), min(2, self.aid[2])
        foot = min(self.aid[0], 6 - horse - guns)
        self.aid = [self.aid[0] - foot, self.aid[1] - horse, self.aid[2] - guns, self.aid[3] - 1]
        self.box()
        self.new_unit(MAN_O_WAR, *sea[0])
        for kind, n in ((combat.CONT_ARMY, foot), (combat.CONT_CAVALRY, horse), (combat.ARTILLERY, guns)):
            for _ in range(n): self.new_unit(kind, *c[:2])

    def secret(self, n): return 0 < n < 4 and self.pact[n - 1] == powers.WAR and self.until[n - 1] == SECRET

    def piracy(self, n):
        """AMIGA (hunk 47 +$42C): a privateer of ours has attacked power n: 1 to 5 times in 101, by the level, it bears us a grudge, if it is as strong as we are"""
        if self.rnd() % 101 <= self.hard and self.might(n) >= self.might(0): self.plots |= 1 << n

    def plot(self):
        """AMIGA (hunk 83 +$721A): who bears us a grudge drops the treaty 1 time in 4, once it has run its time, and does not say so: then his attack is a sneak attack (@SNEAK, hunk 47 +$538)"""
        for n in 1, 2, 3:
            if self.plots >> n & 1 and self.pact[n - 1] == powers.PEACE and self.turn >= self.until[n - 1] and self.rnd() & 3 == 0:
                self.plots &= ~(1 << n)
                self.pact[n - 1], self.until[n - 1] = powers.WAR, SECRET

    def betrayed(self, n):
        if self.secret(n):
            self.until[n - 1] = self.turn + powers.TRUCE
            self.box()

    def tide(self):
        """how the war stands, when everybody has moved"""
        if self.rebellion != WAR:
            return
        ours, his = (sum(c[3] for c in self.cols if c[2] == n) for n in (0, KING))
        left = sum(u[3] == KING and u[2] != MAN_O_WAR for u in self.units)
        if self.force[3] or any(u[3] == KING and u[2] == MAN_O_WAR for u in self.units): left += sum(self.force[:3])
        if not self.ports() or his >= 9 * ours or self.turn >= WAR_ENDS:
            self.rebellion, self.going = LOST, 0
        elif not his and 2 * left < self.levy:
            self.rebellion, self.going = WON, 0
            self.names += 1                             # (a picture)
