#!/usr/bin/env python3
"""The Continental Congress: liberty bells elect founding fathers.  The Python reference that src/congress.c is tested against.  Tags as in tools/economy.py.
What a father does is where it happens: tools/economy.py (Smith, Stuyvesant, Hudson, La Salle, Jefferson, Paine, Bolivar, Penn), tools/europe.py (Magellan, Brewster), tools/natives.py (Coronado, Pocahontas, Brebeuf, las Casas),
game_ref.full_moves (Magellan), and join() below.  tools/combat.py (Cortes, Washington, Revere, Drake, Sepulveda).  The others wait for what they change (land claims, exploration, diplomacy).

`Congress` is a part of game_ref.Game."""
import json
import struct
from pathlib import Path
import economy
import europe
import revolution

RULES = json.loads((Path(__file__).resolve().parent.parent / 'build/rules.json').read_text())
FATHERS = RULES['FATHERS']                                      # TABLE: name, category; WINDOWS: how likely he is to be offered before 1600, before 1700 and after
NAMES = [f[0] if isinstance(f, list) else f['name'] for f in FATHERS]
_num = lambda f: f[1:] if isinstance(f, list) else [v for k, v in f.items() if k != 'name']
CATEGORY = [_num(f)[0] for f in FATHERS]
WEIGHT = [_num(f)[1:4] for f in FATHERS]
NCAT = 5
CATEGORIES = ['Trade', 'Explorer', 'Military', 'Politics', 'Religion']
NONE = 255
(SMITH, FUGGER, MINUIT, STUYVESANT, DE_WITT, MAGELLAN, CORONADO, DE_SOTO, HUDSON, LA_SALLE, CORTES, WASHINGTON, REVERE, DRAKE, JONES, JEFFERSON, POCAHONTAS, PAINE, BOLIVAR,
 FRANKLIN, BREWSTER, PENN, BREBEUF, SEPULVEDA, LAS_CASAS) = range(25)
# what he does (Pedia), in a line of the screen; * for those with nothing to change in this game yet
EFFECT = ['Factories can be built', 'Ends every boycott, unpaid', 'Natives give land for nothing', 'Custom houses can be built', 'Trade with foreign colonies',
          'Ships move 1 more, fast voyages', 'No chief kills your scouts', 'Good news from lost cities', 'Fur trappers make double', 'Stockade in towns of 3 or more',
          'More treasure from conquest', 'Winning soldiers are promoted', 'Townsmen take up muskets', 'Privateers fight half better', 'A frigate, for nothing',
          'Half as many bells again', 'Natives forgive, anger halved', 'More bells, by the tax rate', 'Sons of Liberty 20% stronger', 'Europeans offer peace', 'You choose who emigrates',
          'Preachers: half more crosses', 'All missionaries are experts', 'More natives convert', 'Converts become colonists']


def read_congress(block):
    """SAVE: from a power's 316 bytes.  The bits of `fathers` count up to the byte at 0x14 in every save"""
    n = struct.unpack_from('<h', block, 0x12)[0]
    return dict(fathers=int.from_bytes(block[7:11], 'little'), liberty=struct.unpack_from('<h', block, 0x0c)[0], next_father=NONE if n < 0 else n)
MOST_BELLS = 32000                                              # PORT: no more are counted for the score


class Congress:
    def congress_start(self, s):
        self.fathers, self.liberty, self.next_father = s['fathers'], s['liberty'], s['next_father']
        self.joined = NONE                                      # who has been elected in this colony_turn
        self.cand = []                                          # who can be chosen now,
        self.choosing = 0                                       # 1: who shall join next?  2 (Brewster): who emigrates?  3: both, one after the other
        self.pick = 0                                           # the line chosen
        self.in_congress = False                                # the player is looking at the Congress

    def has_father(self, f): return self.fathers >> f & 1

    def freedom_level(self):
        """WINDOWS: the bells the next father costs"""
        v = (europe.DIFFICULTY * 2 + 6) * 8
        if self.turn >= 108:                                    # from 1600
            v += v >> 1
        if self.rebellion:                                      # (tools/revolution.py: the bells that bring help)
            return v * revolution.HELP_BELLS if self.next_father == revolution.HELP else MOST_BELLS     # (after that they count for the score)
        n = bin(self.fathers).count('1')
        return ((n + 1) * v + 1) >> (n == 0)

    def ring(self, bells):
        """WINDOWS: a colony's bells (what it makes, before the Tories' share is taken off)"""
        self.liberty += bells
        if self.liberty >= self.level:
            if self.next_father != NONE:
                self.joined, self.next_father = self.next_father, NONE
            self.liberty = MOST_BELLS if self.level == MOST_BELLS else 0

    def congress_turn(self):
        """after the colonies' turn.  PORT: who was elected joins now, and the player is asked for the next one now; the original does both between two colonies"""
        if self.rebellion:
            return
        if self.joined != NONE:
            self.join(self.joined)
            self.joined = NONE
        if self.next_father == NONE:
            self.cand = self.candidates()
            if self.cand:
                self.choosing |= 1
                self.pick = 0

    def candidates(self):
        """WINDOWS: one from each category that has anybody left for these times"""
        era, out = int(self.turn >= 108), []
        for cat in range(NCAT):
            left = [f for f in range(25) if CATEGORY[f] == cat and not self.has_father(f)]
            total = sum(WEIGHT[f][era] for f in left)
            if total:
                roll = self.rand(total) + 1
                for f in left:
                    roll -= WEIGHT[f][era]
                    if roll <= 0:
                        out.append(f)
                        break
        return out

    def join(self, f):
        """WINDOWS"""
        self.fathers |= 1 << f
        self.events.append((None, 'father', f))
        if f == FUGGER:
            self.boycott = 0
        elif f == JONES:
            self.new_unit(17, europe.TO_AMERICA, 1)
        elif f == BOLIVAR:
            self.rebels = min(100, self.rebels + 20)
        elif f == BREWSTER:
            self.recruit = [28 if r in (25, 26) else r for r in self.recruit]
        elif f == LAS_CASAS:
            self.spec = [28 if s == 27 and u[3] == 0 and u[2] == 0 else s for s, u in zip(self.spec, self.units)]
        self.sight_father(f)
        self.natives_father(f)                                  # tools/natives.py: Pocahontas, Brebeuf
        if f in (LA_SALLE, LAS_CASAS):
            for k, c in enumerate(self.cols):
                if c[2] == 0:
                    r = self.recs[k]
                    if f == LA_SALLE and r[economy.R_POP] >= 3:
                        r[0] |= 1
                    if f == LAS_CASAS:
                        for i in range(r[economy.R_POP]):
                            if r[economy.R_FOLK + 1 + 2 * i] == 27:
                                r[economy.R_FOLK + 1 + 2 * i] = 28

    def congress_key(self, k):
        """a question on the Congress screen"""
        n = len(self.cand) if self.choosing & 1 else 3
        if k in ('w', 'x'):
            self.pick = (self.pick + (1 if k == 'x' else n - 1)) % n
        elif k in ('b', 'enter'):
            if self.choosing & 1:
                self.next_father = self.cand[self.pick]
                self.choosing &= 2
            else:
                self.emigrate(self.pick)
                self.choosing = 0
                self.youth()                                    # (tools/cities.py)
            self.pick = 0
