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
  * PORT, the original's figures are not known: his army grows by one every 16 turns (KINGBUY); every second turn of the war up to 6 of his units land within 2 squares of one of the player's ports, taken at random, as
    long as a man-o-war is left to bring them.  He gives up when less than half of his ground forces are left.  They march and attack as the rivals' soldiers do
    (tools/combat.py rival_turn), but on any town.  The other powers
    stay out of it: their units go home and their towns stand still, which also makes room for the King's in the table of units.  France helps, after six times the bells of a first father, with FRIENDS; there are no more fathers.  The war must be won in 50 turns after the game's last ordinary one.
"""
import combat, economy as ec, europe, movement as mv, powers
import woodcuts

KING = 5                                        # the nation of his units, and of the towns he takes
REGULAR, CONT_CAVALRY, CAVALRY, CONT_ARMY, MAN_O_WAR = 6, 7, 8, 9, 18
FORCE = [REGULAR, CAVALRY, combat.ARTILLERY, MAN_O_WAR]
FORCE0 = [31, 15, 14, 8]
WAVE = [0, 1, 0, 2, 0, 1]                       # what lands: which of FORCE, or the next of which some are left
FRIENDS = [CAVALRY, CAVALRY, combat.ARTILLERY, combat.ARTILLERY, REGULAR, REGULAR, MAN_O_WAR]
HELP = 100                                      # next_father, while France considers it
HELP_BELLS = 6
MAJORITY = 50
GRUDGE = 50                                     # the anger of a tribe that sides with the King
PEACE_ENDS, WAR_ENDS = 508, 608                 # the last turn: the falls of 1799 and 1849 (@SOONRETIRING0, @SOONRETIRING1)
NOT_YET, WAR, WON, LOST = range(4)              # self.rebellion
ROOM = 152
PATROL = 4                                      # so many men-o-war stay in American waters
MILITIA = 50                                    # Tories rise where fewer are for us


class Revolution:
    def revolution_start(self):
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
        for n in range(3):                              # (the pairs of powers with the player: tools/powers.py)
            self.pact[n], self.until[n] = powers.PEACE, powers.NEVER
        for i, u in enumerate(self.units):
            if 0 < u[3] < 4: self.lose_unit(i)
            elif u[3] == 0 and u[0] >= 240: self.lose_unit(i)
        for t in self.tribe:
            if t['met'] and t['anger'] >= GRUDGE:
                t['muskets'] += 2
                t['horses'] += 50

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
        if not self.rebellion:
            if self.turn & 15 == 0: self.force[self.turn >> 4 & 3] += 1
            return
        if self.joined == HELP:
            self.joined = 255
            self.friends()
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

    def friends(self):
        """to the biggest port"""
        ports = self.ports()
        if ports:
            k = max(ports, key=lambda k: self.cols[k][3])
            for kind in FRIENDS: self.new_unit(kind, *self.cols[k][:2])
            self.events.append((k, 'friends', 0))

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
