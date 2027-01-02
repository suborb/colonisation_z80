#!/usr/bin/env python3
"""The War of Independence.  The reference for src/revolution.c (tools/play_check.py, tools/game_check.py).  Tags as in tools/economy.py.
  * TABLE (the game's messages): half the colonists must support it (TOOTORY); declaring it ends the turn (DECLARE); whoever is in Europe or on the ocean is seized (SEIZURE), and nobody sails there again (EUROPENOTLEAVE);
    foreign colonies cannot be attacked (NOWARSDURINGREV) nor new ones founded (NOCOLONIESEITHER); angry tribes get muskets and horses from the King (INDIANGRUDGE); veterans become the Continental Army, those in
    towns on the first turn and others when they win (MOBILIZE, CONTINENTAL); enough liberty bells bring help from another power (CONSIDER, INTERVENTION); our troops have the land's help when they attack the King's outside a
    town (AMBUSHHINT); the war is won when the King holds no town and has lost most of his ground forces (HOWTOWIN), lost when he holds every port or nine tenths of the people (LOSING1, LOSING3).
  * MANUAL ("Continental Army Muster"): only where most are for us, and more the more they are.  TABLE (CANTMOBILIZE): a man taken from his work needs 50 muskets.  PORT: how many: of the people, (percent - 40) / 60.
  * MANUAL ("Blockading Harbors"): his men-o-war attack our ships (tools/combat.py sea_turn).
  * AMIGA (hunk 54 +$2B68; the save agrees): his army at the start of a game, by the level: 15 regulars and 8 more for each, 5 cavalry and 5, 2 guns and 6, 2 men-o-war and 3.
  * AMIGA (hunk 70): where and how he lands (target, expedition), the loyalists (uprising), who joins the Continental Army (mobilise).  His army does not grow in the war: the message that it does (KINGMOBILIZE) is never
    told.  When his ships are all here one goes back for more men; PORT: that takes until the next turn that 4 divides, and if he has none left he builds one (the program was meant to, but never comes to it).
  * AMIGA (hunk 79 +$5FA): he gives up when he holds no town, has fewer than 4 units to send (his cavalry counts for one, and so do his guns) and none here, or fewer than 8 if he has held a town; loyalists do not count.
    PORT: his men march and attack as the rivals' soldiers do (tools/combat.py rival_turn), but on any town.  The other powers
    stay out of it: their units go home and their towns stand still, which also makes room for the King's in the table of units.  There are no more fathers.  The war must be won in 50 turns after the game's last ordinary one.
  * AMIGA: who joins us (find_allies, help_lands) and sneak attacks (piracy, plot, betrayed).  PORT: that our own fort does not fire on those who have secretly dropped the treaty, nor theirs on us, and that they do not come to talk.
"""
import combat, economy as ec, europe, movement as mv, powers
import woodcuts

KING = 5                                        # the nation of his units, and of the towns he takes
REGULAR, CONT_CAVALRY, CAVALRY, CONT_ARMY, MAN_O_WAR = 6, 7, 8, 9, 18
TORIES = 32                                     # a village's flags: its tribe is with the King
FORCE = [REGULAR, CAVALRY, combat.ARTILLERY, MAN_O_WAR]
FORCE0 = [31, 15, 14, 8]
HELP = 100                                      # next_father, while another power considers it
SECRET = 1                                      # self.until: at war with us, and we do not know it yet
MAJORITY = 50
PEACE_ENDS, WAR_ENDS = 508, 608                 # the last turn: the falls of 1799 and 1849 (@SOONRETIRING0, @SOONRETIRING1)
NOT_YET, WAR, WON, LOST = range(4)              # self.rebellion
ROOM = 152
DEAD = 7                                        # game_ref.DEAD
RISEN = 8                                       # economy.R_STATUS: loyalists have taken up arms there


class Revolution:
    def revolution_start(self):
        self.aid, self.hirer, self.ally, self.plots = [0] * 4, 0, 0, 0     # what the ally can still send: foot, horse, guns, ships
        self.arms = 0                                   # the King's money for them
        self.rebellion, self.going, self.levy, self.force, self.warned = NOT_YET, 1, 0, list(FORCE0), None      # (levy: has the war begun, 1, and has he held a town of ours, more)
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
                self.war_waits = True                   # (the turn ends when he has read of it: tools/game_ref.py act(), tools/play_check.py key())

    def declare(self):
        self.rebellion, self.levy = WAR, 0           # (levy: rally(), on the first turn)
        self.tax = self.boycott = self.liberty = 0
        self.next_father = HELP
        self.find_allies()
        for _ in range(3): self.box()                   # (it has begun; how to fight it; who may help)
        for n in range(3):                              # (the pairs of powers with the player: tools/powers.py)
            self.pact[n], self.until[n] = powers.PEACE, powers.NEVER
        for i, u in enumerate(self.units):
            if 0 < u[3] < 4: self.lose_unit(i)
            elif u[3] == 0 and u[0] >= 240:             # AMIGA (hunk 70 +$1CC, @SEIZURE): the King's navy takes the ships at sea
                if self.is_ship(i): self.box()
                self.lose_unit(i)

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
            self.levy = 1
            self.mobilise()

    def mobilise(self):
        """the Continental Army: in towns with a rebel majority veterans join, more where more are for us; first the soldiers there, then townsmen who are veterans, for 50 muskets each"""
        for k, c in enumerate(self.cols):
            if c[2] != 0: continue
            town = self.colony(k)
            if town.sons() < MAJORITY: continue
            most = left = max(1, min(c[3] // 2, c[3] * (town.sons() - 50) // 50))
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

    def beach(self, x, y):
        """is it land, outside every town and village?"""
        return 1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2 and not self.land.is_water(x, y) and self.town_at(x, y) is None and self.village_at(x, y) is None

    def uprising(self):
        """AMIGA (hunk 70 +$740, @TORYUPRISING), a turn when the King has no ship or no men to send: once in each town, first where the Tories are most and the guard is least"""
        if not self.range(0, self.hard + 1) or self.slot() >= ROOM: return
        most, at = 0, None
        for k, c in enumerate(self.cols):
            if c[2] != 0: continue
            town = self.colony(k)
            if town.r[ec.R_STATUS] & RISEN: continue
            n = (100 - town.sons()) * 2 * town.pop() // 100 + self.hard + 1 - sum(combat.DEF[u[2]] for u in self.units if u[:2] == c[:2] and u[3] == 0)
            if n <= most: continue
            round_it = [(c[0] + dx, c[1] + dy) for dx, dy in mv.DIRS if self.beach(c[0] + dx, c[1] + dy)]
            if any(u[3] == KING and tuple(u[:2]) in round_it for u in self.units) or all(self.blocked_for(KING, *s) for s in round_it): continue
            most, at = n, k
        if at is None: return
        self.recs[at][ec.R_STATUS] |= RISEN
        x, y = self.cols[at][:2]
        while most and self.slot() < ROOM:
            for dx, dy in mv.DIRS:
                if most and self.slot() < ROOM and self.beach(x + dx, y + dy) and not self.blocked_for(KING, x + dx, y + dy):
                    i = self.come(combat.SOLDIER, x + dx, y + dy)
                    if most & 1 and self.range(0, self.hard + 1): self.spec[i] = combat.VETERAN
                    if most % 3 == 0 and self.range(0, self.hard + 1): self.units[i][2] = combat.DRAGOON
                    most -= 1
        self.events.append((at, 'tories', 0))
        self.box(first=True)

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
        if self.force[0]:
            if not self.force[3] and self.turn & 3 == 0:
                i = next((i for i, u in enumerate(self.units) if u[3] == KING and u[2] == MAN_O_WAR), None)
                if i is not None: self.lose_unit(i)
                self.force[3] = 1
            if self.force[3]: return self.expedition()
        self.uprising()

    def guard(self, k):
        """AMIGA (hunk 70 +$69A): how many of his men town k is worth: for its muskets, who stands there and its fort, less those he has beside it"""
        town, c = self.colony(k), self.cols[k]
        n = (town.stock(ec.MUSKETS) + 50) // 100 + 1
        n += sum(self.strength(i, combat.DEF) // 16 for i, u in enumerate(self.units) if u[:2] == c[:2] and u[3] == 0 and not self.is_ship(i))
        n = [n, n, n * 3 // 2, 2 * n][self.forts(k)]
        n -= sum(u[3] == KING and u[2] != MAN_O_WAR and max(abs(u[0] - c[0]), abs(u[1] - c[1])) == 1 for u in self.units)
        return min(255, max(0, n))

    def target(self):
        """AMIGA (hunk 70 +$A72): (the port he goes for, its guard), or None: where the Tories are most and the fighting men fewest, if he has enough for it; else if he has enough for a ship's six; else the first"""
        ports = []
        for k in self.ports()[:10]:
            c, sons = self.cols[k], self.colony(k).sons()
            men = sum(u[:2] == c[:2] and u[3] == 0 and combat.DEF[u[2]] > 1 and not self.is_ship(i) for i, u in enumerate(self.units))
            ports.append((max((125 - sons) * c[3] - 75 * men, 100 - sons), k))
        ports = [(k, self.guard(k)) for _, k in sorted(ports, reverse=True)]
        foot, horse, guns = self.force[:3]
        for some in (False, True):
            for k, guard in ports:
                need = max(1, guard)
                most = 1 if foot >= horse + guns else max(1, need >> 3)
                if foot + min(horse, most) + min(guns, most) >= (min(need, 6) if some else need): return k, guard
        return ports[0] if ports else None

    def expedition(self):
        """AMIGA (hunk 70 +$A72): each turn that he has a ship: she takes the square of the sea beside the port with the most land to step on, and whoever is there (one where a man-o-war of ours or our friends' lies only if need be); 3 to 6 men land from her, beside the port, on empty squares
        first, and if there are none on those with the fewest of ours or the natives', who are lost.  PORT: the land is that beside both, not all there is round her; cavalry and guns do not come without infantry, and no more than there is room for"""
        few, goal, best, sea = sum(self.force) < 5, self.target(), 0, None
        if goal:
            (tx, ty), guard = self.cols[goal[0]][:2], goal[1]
            near = lambda x, y: [(x + dx, y + dy) for dx, dy in mv.DIRS if self.beach(x + dx, y + dy) and max(abs(x + dx - tx), abs(y + dy - ty)) < 2]
            for dx, dy in mv.DIRS:
                x, y = tx + dx, ty + dy
                if not self.land.bit(self.land.ocean, x, y): continue
                n = len(near(x, y))
                if n and any(u[:2] == [x, y] and u[2] == MAN_O_WAR and u[3] != KING for u in self.units): n = 1
                if n > best: best, sea = n, (x, y)
        if sea is None:
            if few: self.force = [0] * 4                # (they stay at home)
            return
        most = max(1, guard >> 3)
        if self.force[0] > 1: most = min(most, 2)
        if self.force[0] >= self.force[1] + self.force[2]: most = 1
        left, came, taking, least = max(3, min(6, guard)), [0, 0, 0], False, 99
        if self.slot() >= ROOM - 1: return              # (PORT: no room for more units)
        self.seize(*sea)
        ship = self.come(MAN_O_WAR, *sea)               # (she is there first: hunk 70 +$EE2)
        self.force[3] -= 1
        while left:
            placed = seen = False
            for x, y in near(*sea):
                if not left or self.slot() >= ROOM: continue
                there, kind = [u[3] for u in self.units if u[:2] == [x, y] and u[3] != DEAD], 0
                if KING in there:
                    kind = next((n for n in (1, 2) if came[n] < most and self.force[n]), 0)
                    came[kind] += 1
                elif not taking:
                    if len(there) < least: least, seen = len(there), True
                    continue
                elif len(there) > least: continue
                if not self.force[kind]: continue
                self.seize(x, y)
                self.come(FORCE[kind], x, y)
                self.force[kind] -= 1
                left, placed = left - 1, True
            if placed: taking, least = False, 99
            elif taking or not seen: break
            else: taking = True
        self.fort_fire(ship)
        self.events.append((goal[0], 'invasion', 0))
        self.box(first=True)

    def seize(self, x, y):
        """AMIGA (hunk 70 +$56A, @SEIZURESEA, @SEIZURELAND): whoever is on a square he lands on is lost"""
        for i, u in enumerate(self.units):
            if u[:2] == [x, y] and u[3] not in (KING, DEAD):
                if u[3] == 0 and not self.board[i]:
                    self.events.append((None, 'seized', u[2]))
                    self.box()
                self.lose_unit(i)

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
        weak, n, self.hirer = sorted((1, 2, 3), key=lambda n: 3 * ours(n, range(13, 19)) + 2 * sum(c[2] == n for c in self.cols) + folk(n))
        if not self.crown[2] & 1 and any(c[2] == weak for c in self.cols): self.cede(weak, n)          # (hunk 70 +$260; PORT: not when it has no town)
        h = 4 - self.hard
        ships = (ours(n, (16, 17)) + h // 2 + 4) // 2
        guns = min(2 * ships, ((self.might(n) + 1) // 32 + h // 2 + 4) // 2)
        horse = min(2 * ships, ((min(255, self.might(n, True)) + 1) // 16 + h // 2 + 2) // 2)
        self.ally, self.aid = n, [min(6 * ships - guns - horse, (folk(n) // 10 + h + 5) // 2), horse, guns, ships]

    def help_lands(self):
        """AMIGA (hunk 70 +$1230): each turn a man-o-war brings at most 2 cavalry, 2 guns and for the rest infantry, to one of our ports, the bigger the likelier; not if the way is barred"""
        if self.next_father == HELP or not self.aid[3] or self.slot() > 152: return
        ports = self.ports()
        if not ports: return
        n = self.rnd() << 8
        n = (n | self.rnd()) % sum(self.cols[k][3] for k in ports)
        for k in ports:
            c = self.cols[k]
            if n < c[3]: break
            n -= c[3]
        sea = [(c[0] + dx, c[1] + dy) for dx, dy in mv.DIRS if self.land.bit(self.land.ocean, c[0] + dx, c[1] + dy) and not self.blocked_for(0, c[0] + dx, c[1] + dy)]
        if not sea: return
        horse, guns = min(2, self.aid[1]), min(2, self.aid[2])
        foot = min(self.aid[0], 6 - horse - guns)
        self.aid = [self.aid[0] - foot, self.aid[1] - horse, self.aid[2] - guns, self.aid[3] - 1]
        self.box(first=True)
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
            self.box(first=True)

    def warn(self):
        """AMIGA (hunk 79 +$7D4, @WARN1 to 3), after tide(): what we are told when the war is nearly lost: fewer than 3 ports, 80% of the people with the King, fewer than 3 towns; the last that is so, and its number.
        PORT: the original says it every turn, we when it is another than the last time"""
        was, self.warned = self.warned, None
        if self.rebellion != WAR: return
        ours, his = (sum(c[3] for c in self.cols if c[2] == n) for n in (0, KING))
        towns, part = sum(c[2] == 0 for c in self.cols), (his + 1) * 100 // (ours + his + 2)
        if len(self.ports()) < 3: self.warned = 'ports', len(self.ports())
        if part >= 80: self.warned = 'people', part
        if towns < 3: self.warned = 'towns', towns
        if self.warned and self.warned != was: self.box()

    def tide(self):
        """how the war stands, when everybody has moved"""
        if self.rebellion != WAR:
            return
        ours, his = (sum(c[3] for c in self.cols if c[2] == n) for n in (0, KING))
        if his: self.levy = 2
        here = sum(u[3] == KING and u[2] in FORCE[:3] for u in self.units)
        if not self.ports() or his >= 9 * ours + 8 or self.turn >= WAR_ENDS:
            self.rebellion, self.going = LOST, 0
        elif not his and here < (8 if self.levy > 1 else 1) and self.force[0] + (self.force[1] > 0) + (self.force[2] > 0) < 4:
            self.rebellion, self.going = WON, 0
            self.names += 1                             # (a picture)
