#!/usr/bin/env python3
"""A Python reference of the game's rules, to test the C game (src/game.c) against: the same state, the same keys, the same results.  The movement and cost rules are
tools/movement.py's (checked against the saves); this adds what the game does on top: selecting units, boarding ships, blocked squares, the turn.  The colonies are tools/economy.py's.
The keys here are the game's commands by their first letters, not what is pressed on the Next: src/ui.c turns the Next's keys and mouse into them, and keyboard() below says which key gives a command.
Keys: 'space' select the next unit with moves, 't' end turn, 'b' found a colony (or join one) with the selected colonist, 'w e d c x z a q' move the selected unit (or the
map cursor) N NE E SE S SW W NW, 'enter' let go of the unit, or open the colony under the cursor; there 'space' selects the next colonist, a direction sends him to that
square, 't' to the next indoor job, 'b' changes what is being built and 'enter' leaves; 's' the next ship in port, 'g' the next good, 'l' load it, 'u' unload a hold (or: the custom house sells
the good or not).
When the King has raised the tax only 'enter' (pay) and 'b' (the tea party) work.
A ship on the sea lane: 'b' sails to Europe.  's' on the map opens the Europe screen (europe.py europe_key), 'l' the Congress; there may be a question on that (congress.py).
A step towards a native village opens the visit (natives.py); a soldier's, a gun's or a warship's towards others asks whether to attack (combat.py).  'u' digs in, or wakes who is
dug in under the cursor; 'g' gives somebody in a town the next gear.
Outside a town a pioneer clears or plows his square with 'g' and builds a road with 'b' (pioneers.py)."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import movement as mv
import economy
import europe
import congress
import natives
import combat
import pioneers
import rivals
import king
import powers
import disk
import newland
import voyages
import merchants
import lane
import woodcuts
import cities
import revolution
import score
import sight
import envoys
import tribes
import braves
import orders
import start as beginning
import land as native_land

PLAYER = 0
MAXU = 200
MAXC = 64
PER_HAMMER = 10         # gold for a missing hammer, and 2 more a level of difficulty; twice that when there is none yet
KING = revolution.KING # nation of the King's units in the War of Independence
DEAD = 7                # nation of a unit that no longer exists (it keeps its slot; it is off the map)
NATIVE = 4              # nation of the natives' units
LEASH_NATIVE = 2        # the computer's land units wander at most this far (Chebyshev) from where they started: natives 2, the European powers 4
LEASH_EURO = 4
SEED = 0xACE1
KEY_DIR = {'w': 0, 'e': 1, 'd': 2, 'c': 3, 'x': 4, 'z': 5, 'a': 6, 'q': 7}


class Game(europe.Europe, congress.Congress, natives.Natives, combat.Combat, pioneers.Pioneers, rivals.Rivals, powers.Powers, disk.Disk, voyages.Voyages, native_land.Land, merchants.Merchants, cities.Cities, revolution.Revolution, score.Score, sight.Sight, envoys.Envoys, tribes.Tribes, braves.Braves, king.King, orders.Orders, beginning.Start, newland.Newland, woodcuts.Woodcuts, lane.Lane):
    def __init__(self, scenario, terrain, mask, records, land, start, seen, town_names):
        nc, nv, nu = scenario[0], scenario[1], scenario[2]
        p = 3
        self.cols = [tuple(scenario[p + 4 * i:p + 4 * i + 4]) for i in range(nc)]; p += 4 * nc            # x, y, nation, population
        self.vils = [tuple(scenario[p + 4 * i:p + 4 * i + 4]) for i in range(nv)]; p += 4 * nv            # x, y, picture, flag
        self.units = [list(scenario[p + 4 * i:p + 4 * i + 4]) for i in range(nu)]                        # x, y, type, nation (+ 8 * specialty in the scenario)
        self.spec = [u[3] >> 3 for u in self.units]
        for u in self.units:
            u[3] &= 7
        self.cols = [list(c) for c in self.cols]
        terrain, mask = bytearray(terrain), bytearray(mask)                                             # (pioneers change the land)
        land.t = terrain
        self.land = land                                                                                # economy.Land
        self.recs = [bytearray(records[economy.SIZE * i:economy.SIZE * (i + 1)]) for i in range(nc)]        # tools/economy.py's records
        self.cur = [28, 13]                                                                             # the map cursor
        self.sure = 0                                   # 'p' has been pressed once
        self.open, self.csel = None, 0                                                                  # the colony screen: which, and the colonist selected
        self.terrain = terrain
        self.world = mv.World(terrain, mask, [dict(x=c[0], y=c[1]) for c in self.cols])
        self.moves = [mv.UNIT_MOVES[u[2]] * mv.THIRD for u in self.units]
        self.board = [0] * nu
        for i, u in enumerate(self.units):
            if u[2] not in mv.SHIPS and mv.is_water(self.world.terrain(u[0], u[1])):
                for j, s in enumerate(self.units):
                    if s[2] in mv.SHIPS and (s[0], s[1]) == (u[0], u[1]):
                        self.board[i] = j + 1
                        break
        self.home = [(u[0], u[1]) for u in self.units]
        self.rng = SEED
        self.turn = 1
        self.sel = 255
        self.boxed, self.boxes, self.firsts, self.war_waits = False, 0, 0, False
        self.events = []
        self.congress_start(start)                                                                      # tools/congress.py's state
        self.natives_start(start['natives'])                                                            # tools/natives.py's state
        self.combat_start()
        self.pioneers_start()
        self.land_start()
        self.merchants_start()
        self.cities_start()
        self.revolution_start()
        self.score_start()
        self.rivals_start()
        self.powers_start()
        self.king_start()
        self.disk_start()
        self.europe_start(start)                                                                        # tools/europe.py's state
        self.sight_start(seen)
        self.woodcuts_start(start['cuts'])
        self.lane_start()
        self.envoys_start()
        self.tribes_start()
        self.braves_start()
        self.orders_start()
        self.start_start(town_names)

    # --- queries
    def blocked_for(self, nation, x, y):
        """closed to a unit of this nation: a colony of another power, a native village (to anyone but the natives), a unit of another nation"""
        return (any((c[0], c[1]) == (x, y) and c[2] != nation for c in self.cols)
                or (nation != NATIVE and any((v[0], v[1]) == (x, y) for v in self.vils))
                or any((u[0], u[1]) == (x, y) and u[3] != nation and u[3] != DEAD for u in self.units))

    def own_ship_at(self, x, y, who):
        """one of the player's ships with room for him (only the player's land units board)"""
        for i, u in enumerate(self.units):
            if (u[0], u[1]) == (x, y) and u[3] == PLAYER and u[2] in mv.SHIPS and self.takes(i, who):
                return i
        return 255

    def rnd(self):
        """16 bit xorshift (7, 9, 8), as in src/game.c; returns the high byte"""
        x = self.rng
        x ^= (x << 7) & 0xFFFF
        x ^= x >> 9
        x ^= (x << 8) & 0xFFFF
        self.rng = x
        return x >> 8

    # --- the rules
    def try_move(self, i, d):
        u = self.units[i]
        dx, dy = mv.DIRS[d]
        x, y = u[0] + dx, u[1] + dy
        if self.moves[i] == 0 or not (0 <= x < mv.W and 0 <= y < mv.H):
            return False
        ship = u[2] in mv.SHIPS
        aboard = 255
        if ship:
            if not self.world.can_enter(u[2], x, y):
                return False
        else:
            if not (1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2):
                return False
            if mv.is_water(self.world.terrain(x, y)):
                aboard = self.own_ship_at(x, y, i) if u[3] == PLAYER else 255
                if aboard == 255:
                    return False
        if self.blocked_for(u[3], x, y):
            return False
        if ship and u[3] == PLAYER and self.town_at(u[0], u[1]) is not None:        # the sentries of the town come aboard
            for j, other in enumerate(self.units):
                if self.flag[j] & orders.SENTRY and other[:2] == u[:2] and not europe.WAGON <= other[2] <= 18 and self.takes(i, j): self.board[j] = i + 1
        cost = self.world.step_cost(u[2], (u[0], u[1]), (x, y))
        self.moves[i] = max(0, self.moves[i] - cost)
        u[0], u[1] = x, y
        if ship:
            for j, other in enumerate(self.units):
                if self.board[j] == i + 1:
                    other[0], other[1] = x, y
                    if any((c[0], c[1]) == (x, y) for c in self.cols):
                        self.board[j] = 0                       # in port everybody goes ashore
                        self.flag[j] &= ~orders.SENTRY
        else:
            self.board[i] = 0 if aboard == 255 else aboard + 1
        return True

    def village_beside(self, i, d):
        at = self.units[i][0] + mv.DIRS[d][0], self.units[i][1] + mv.DIRS[d][1]
        return next((n for n, v in enumerate(self.vils) if (v[0], v[1]) == at), None)

    PASSED = combat.FORT | orders.SENTRY | orders.ROUTED

    def at_sea(self, i):
        """aboard a ship with no land beside her: he has nowhere to go, and is not asked"""
        x, y = self.units[i][:2]
        return self.board[i] and all(self.land.is_water(x + dx, y + dy) for dx, dy in mv.DIRS if 0 <= x + dx < mv.W and 0 <= y + dy < mv.H)

    def select_next(self):
        n = len(self.units)
        i = n - 1 if self.sel == 255 else self.sel
        for _ in range(n):
            i = (i + 1) % n
            if self.units[i][3] == PLAYER and self.moves[i] > 0 and not self.flag[i] & self.PASSED and not self.at_sea(i):
                self.sel = i
                self.cur = self.units[i][:2]
                return
        self.sel = 255

    def ai_turn(self):
        """the computer's units: a random walk (see src/game.c ai_turn)"""
        i = -1
        while i + 1 < len(self.units):                  # (there may be more of them on the way: treasure)
            i += 1
            u = self.units[i]
            if u[3] in (PLAYER, DEAD) or self.board[i] or self.flag[i] & combat.DUG_IN == combat.FORT:
                continue
            if (self.brave_turn(i) if u[3] == NATIVE else self.rival_turn(i)):
                continue
            ship = u[2] in mv.SHIPS
            leash = LEASH_NATIVE if u[3] == NATIVE else LEASH_EURO
            for _ in range(4 if ship else 3):
                if not self.moves[i]:
                    break
                d = self.rnd() & 7
                if not ship:
                    nx, ny = u[0] + mv.DIRS[d][0], u[1] + mv.DIRS[d][1]
                    if abs(nx - self.home[i][0]) > leash or abs(ny - self.home[i][1]) > leash:
                        continue
                if self.try_move(i, d):
                    if ship and self.fort_fire(i): break
                    if not ship and u[3] in (1, 2, 3) and self.raze_city(*u[:2]): self.rival_finds(i)

    def enough_wagons(self):
        """AMIGA (hunk 93 +$1F8): no more wagon trains than towns"""
        return sum(u[2] == 12 and u[3] == PLAYER for u in self.units) >= sum(c[2] == PLAYER for c in self.cols)

    def full_moves(self, i):
        u = self.units[i]
        return 0 if u[3] == DEAD or u[0] >= 240 or self.flag[i] & 2 and u[2] in mv.SHIPS else (mv.UNIT_MOVES[u[2]] + (u[3] == PLAYER and u[2] in mv.SHIPS and self.has_father(congress.MAGELLAN))) * mv.THIRD              # (none for a unit in Europe or on the ocean)

    def end_turn(self):
        self.events = []
        self.mend()
        self.moves = [self.full_moves(i) for i in range(len(self.units))]
        self.europe_turn()
        self.colony_turn()
        self.taxes()
        self.kings_army()
        self.congress_turn()
        self.raise_braves()
        self.natives_turn()
        if not self.rebellion:                          # (the other powers stay out of the war: tools/revolution.py)
            self.rivals_turn()
            self.voyages_turn()
            self.rival_missions()
            self.smite()
        self.rally()
        self.revolution_turn()
        self.ai_turn()
        self.hold_land()
        self.braves_near()
        self.natives_ask()
        self.tide()
        self.warn()
        if self.rebellion: self.hirelings()
        else: self.powers_turn()
        self.king_turn()
        self.pioneers_turn()
        self.turn += 1
        self.sel = 255
        self.select_next()
        self.at_order, self.end_order = 0, 255

    def can_sail(self, i):
        """a ship on a sea lane square can leave for Europe (WINDOWS: it asks when a ship moves along the lane)"""
        u = self.units[i]
        return u[2] in mv.SHIPS and not self.rebellion and self.world.terrain(u[0], u[1]) & 31 == 26

    # --- colonies
    def can_found(self, i):
        u = self.units[i]
        if u[2] > 5 or self.spec[i] == economy.CONVERT or u[3] != PLAYER or self.board[i] or len(self.cols) >= MAXC or self.rebellion:
            return False
        v = self.world.terrain(u[0], u[1])
        if mv.is_water(v) or (v >> 5) == 5 or (v & 31) == 24:           # not at sea, on mountains or arctic (KNOWN: Pedia/messages for sea and mountains)
            return False
        return not any(max(abs(c[0] - u[0]), abs(c[1] - u[1])) < 2 for c in self.cols) and not any((w[0], w[1]) == (u[0], u[1]) for w in self.vils)

    def colony(self, k):
        c = self.cols[k]
        col = economy.Colony(self.land, c[0], c[1], self.recs[k], c[2] == PLAYER, self.fathers, self.tax)
        col.hard = self.hard
        if c[2] == PLAYER:
            col.expert = self.expert
            col.claimed = lambda d: self.claimed(c[0] + mv.DIRS[d][0], c[1] + mv.DIRS[d][1]) is not None
        return col

    def expert(self, job):
        """is there one anywhere, among any of the four powers' people?"""
        return any(u[3] < 4 and u[2] <= 5 and self.spec[i] == job for i, u in enumerate(self.units)) or any(r[economy.R_FOLK + 1 + 2 * i] == job for r in self.recs for i in range(r[economy.R_POP]))

    def besieged(self, c):
        """AMIGA (hunk 95 +$0): is the enemy stronger than we are, in the town and on the eight squares around it?  The defence strengths (hunk 88 +$44) of all who stand there are added up; a ship
        counts at sea, anybody else on land.  The enemy are the King's men and the powers without a treaty; the natives do not count"""
        ours = theirs = 0
        for i, u in enumerate(self.units):
            if u[0] >= mv.W or max(abs(u[0] - c.x), abs(u[1] - c.y)) > 1 or self.is_ship(i) != self.land.is_water(u[0], u[1]): continue
            if u[3] == PLAYER: ours += self.strength(i, combat.DEF)
            elif u[3] == KING or u[3] < 4 and not (self.pact_with(u[3]) == powers.PEACE or self.secret(u[3])): theirs += self.strength(i, combat.DEF)
        return theirs > ours

    def must_stay(self, c, armed=False):
        """why nobody may leave the town: 0 he may, 1 he is the last, 2 the stockade, 3 a siege.  AMIGA (hunk 95 +$12C, @SIEGE): in a siege only soldiers and dragoons may"""
        return 2 if c.level(0) and c.pop() <= 3 else 3 if not armed and self.besieged(c) else int(c.pop() == 1)

    def more_key(self, k):
        """PORT: on the colony screen 'o' sends the chosen colonist out of the town (as dragging him out does), 'p' twice makes him forget his trade"""
        if self.open is None or self.claim or self.cols[self.open][2] != PLAYER or self.turn > self.last_turn: return
        c = self.colony(self.open)
        if k == 'o':
            was, self.sure = self.sure, 0
            why = self.must_stay(c)
            if why == 1:
                if was != 2: self.sure = 2
                elif not any(u[3] == PLAYER and u[:2] == [c.x, c.y] and self.is_ship(i) for i, u in enumerate(self.units)): self.abandon(c)
            elif not why and self.new_unit(0, c.x, c.y, c.spec(self.csel)):
                c.remove(self.csel)
                self.cols[self.open][3] = c.pop()
                if self.csel >= c.pop(): self.csel = 0
        elif self.sure == 1:
            c.clear_trade(self.csel)
            self.sure = 0
        else:
            self.sure = int(c.spec(self.csel) < economy.SERVANT and c.spec(self.csel) != economy.IDLE)

    def buy(self):
        """MANUAL: gold completes what a town is building, at the end of the turn.  PORT, as no file gives the price: see PER_HAMMER; a ton of tools that is missing costs its price in Europe.
        On the Next it is a dialog (src/ui.c): B, then Enter"""
        if self.open is None or self.claim or self.cols[self.open][2] != PLAYER or self.turn > self.last_turn: return 0
        self.sure = 0
        cost = self.buy_cost()
        if not cost or self.gold < cost: return 0
        r = self.recs[self.open]
        hammers, tools = economy.item_cost(r[economy.R_ITEM])
        self.gold -= cost
        economy.put16(r, economy.R_HAMMERS, max(hammers, economy.u16(r, economy.R_HAMMERS)))
        economy.put16(r, economy.R_GOODS + 2 * economy.TOOLS, max(tools, economy.u16(r, economy.R_GOODS + 2 * economy.TOOLS)))
        return cost

    def buy_cost(self):
        c = self.colony(self.open)
        item = c.r[economy.R_ITEM]
        if item >= economy.NITEMS or item < economy.UNIT_ITEM and c.has(item): return 0
        hammers, tools = economy.item_cost(item)
        have = economy.u16(c.r, economy.R_HAMMERS)
        return max(0, hammers - have) * (PER_HAMMER + 2 * self.hard) * (1 if have else 2) + max(0, tools - c.stock(economy.TOOLS)) * self.price[economy.TOOLS]

    def abandon(self, c):
        """TABLE (@ABANDON): the last colonist leaves, and there is no town any more.  PORT: 'o' twice; not while a ship is in port"""
        k = self.open
        if not self.new_unit(0, c.x, c.y, c.spec(0)): return
        c.remove(0)
        self.cols[k][:] = [255, 254, DEAD, 0]           # (its number is not used again; (255, 255) is where the dead units are)
        self.world.colonies.discard((c.x, c.y))
        self.open = None

    def free(self, k):
        """a function saying whether colony k may work the square in direction d: on the map, not a town or village, not worked by another colony"""
        x0, y0 = self.cols[k][:2]

        def ok(d):
            x, y = x0 + mv.DIRS[d][0], y0 + mv.DIRS[d][1]
            if not (1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2) or any((c[0], c[1]) == (x, y) for c in self.cols) or any((w[0], w[1]) == (x, y) for w in self.vils):
                return False
            return not any(self.recs[j][economy.R_FIELD + e] != economy.NOBODY and (c[0] + mv.DIRS[e][0], c[1] + mv.DIRS[e][1]) == (x, y)
                           for j, c in enumerate(self.cols) if j != k for e in range(8)) and not any(u[:2] == [x, y] and u[3] != self.cols[k][2] and self.keeps_land(i) for i, u in enumerate(self.units))
        return ok

    def remove_unit(self, i):
        self.units[i][0] = self.units[i][1] = 255
        self.units[i][3] = DEAD
        self.moves[i] = self.board[i] = self.flag[i] = self.work[i] = 0

    def step(self, d):
        """the selected unit moves, or cannot"""
        if self.try_move(self.sel, d):
            if self.fort_fire(self.sel):
                self.select_next()
                return
            home = self.treasure_home(self.sel)
            if not self.explore(self.sel) and not home and self.moves[self.sel] == 0: self.select_next()
        elif self.is_ship(self.sel):                        # against the shore: whoever sleeps aboard wakes
            for j in range(len(self.units)):
                if self.board[j] == self.sel + 1: self.flag[j] &= ~orders.SENTRY

    def found(self, i):
        self.cut(woodcuts.TOWN)
        self.names += 1
        x, y = self.units[i][:2]
        who_founds, kind, used = self.spec[i], self.units[i][2], self.tools_used(i)
        self.remove_unit(i)
        self.found_town(x, y, PLAYER, who_founds)
        self.colony(len(self.cols) - 1).hand_in(kind, used)

    def found_town(self, x, y, nation, who_founds=economy.NO_SPECIALTY):
        k = len(self.cols)
        self.raze_city(x, y)
        self.cols.append([x, y, nation, 1])
        self.name_town(k)
        self.recs.append(economy.new_record(self.land.coastal(x, y)))
        self.world.colonies.add((x, y))
        self.clear_square(x, y)                             # whoever worked this square for another colony finds something else to do
        self.colony(k).join(who_founds, self.free(k))

    def can_join(self, i):
        """the player's colony that a colonist, soldier, pioneer, missionary, dragoon or scout stands in and can join, or None"""
        u = self.units[i]
        if u[2] >= len(economy.KIT) or u[3] != PLAYER or self.board[i]:
            return None
        return next((k for k, c in enumerate(self.cols) if (c[0], c[1]) == (u[0], u[1]) and c[2] == PLAYER and c[3] < economy.MAX_COLONISTS), None)

    def slot(self):
        """where a new unit goes: the first slot of the dead (a brave's is kept for his village's next: tools/combat.py raise_braves), or a new one"""
        return next((i for i, u in enumerate(self.units) if u[3] == DEAD and u[2] < combat.BRAVE), len(self.units))

    def new_unit(self, kind, x, y, who=economy.NO_SPECIALTY):
        """0 when there is no room, else its number + 1"""
        i = self.slot()
        if i >= MAXU:
            return 0
        if i == len(self.units):
            for a in (self.units, self.spec, self.moves, self.board, self.flag, self.work, self.home):
                a.append(0)
        self.units[i] = [x, y, kind, PLAYER]
        self.spec[i], self.home[i] = who, (x, y)
        self.board[i] = self.flag[i] = self.work[i] = 0
        self.moves[i] = self.full_moves(i)
        return i + 1

    def colony_turn(self):
        people = rebels = 0
        self.level = self.freedom_level()
        for k, c in enumerate(self.cols):
            if c[2] == PLAYER:
                col = self.colony(k)
                self.events += [(k, *e) for e in col.turn(lambda kind: not (kind == 12 and self.enough_wagons()) and self.new_unit(kind, c[0], c[1]), self.rnd, self.earn)]
                self.crosses += col.net(economy.CROSSES)
                self.ring(col.net(economy.BELLS))
                c[3] = self.recs[k][economy.R_POP]
                people += c[3]
                rebels += c[3] * col.sons()
        self.rebels = rebels // max(1, people)                  # WINDOWS: what the King looks at when he sets the tax

    def move_cursor(self, d):
        x, y = self.cur[0] + mv.DIRS[d][0], self.cur[1] + mv.DIRS[d][1]
        if 1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2:
            self.cur = [x, y]

    def colony_key(self, k):
        self.sure = 0
        c = self.colony(self.open)
        if k == 'enter':
            self.open = None
        elif self.cols[self.open][2] != PLAYER:
            return
        elif k == 'space':
            self.csel = (self.csel + 1) % c.pop()
        elif k == 't':
            c.order_indoors(self.csel)
        elif k == 'b':
            c.order_build()
        elif k in KEY_DIR:
            x, y = (a + b for a, b in zip(self.cols[self.open][:2], mv.DIRS[KEY_DIR[k]]))
            if not (c.would_field(self.csel, KEY_DIR[k], self.free(self.open)) and self.object(native_land.FIELD, x, y, KEY_DIR[k])):
                c.order_field(self.csel, KEY_DIR[k], self.free(self.open))
        elif k == 's':
            self.next_ship(*self.cols[self.open][:2])
        elif k == 'g':
            self.good = (self.good + 1) % 16
        elif k == 'u' and not any(h[0] == self.ship for h in self.holds):       # nothing to unload: does the custom house sell the good?
            if c.has(economy.CUSTOM_HOUSE):
                economy.put16(c.r, economy.R_CUSTOM, economy.u16(c.r, economy.R_CUSTOM) ^ 1 << self.good)
        elif self.ship != 255:                                  # PORT: 100 tons at a time; what the warehouse cannot hold is lost as the turn ends
            g, n = self.good, 0
            if k == 'l':
                n = min(100, c.stock(g), self.room(self.ship, g))
                self.stow(self.ship, g, n)
                n = -n
            elif k == 'u':
                g, n = self.take_hold(self.ship)
            economy.put16(c.r, economy.R_GOODS + 2 * g, c.stock(g) + n)

    def keyboard(self, k):
        """the keys of the Next (the Amiga's: src/ui.c) that give the command k where the game is now, in JNext's names; none when k does nothing there"""
        esc, up_down = 'caps+1', dict(w='UP', x='DOWN')
        pad = dict(w='8', e='9', d='6', c='3', x='2', z='1', a='4', q='7')
        u = self.units[self.sel] if self.sel != 255 else None
        town = lambda x, y: any(c[:2] == [x, y] and c[2] == PLAYER for c in self.cols)
        if self.firsts: return 'ENTER' if k in ('b', 'enter', 'space') else dict(up_down).get(k)
        if self.title and not self.disk: return dict(up_down, b='ENTER', enter=esc).get(k)
        if self.turn > self.last_turn or self.scoring: return dict(b='ENTER', enter='ENTER').get(k)
        if self.asked: return dict(enter='ENTER', b='p').get(k)
        if self.choosing or self.declaring or self.sailing or self.plea or self.visit or self.fight or self.talk or self.envoy or self.claim or self.barter or self.rumor or self.disk:
            return dict(up_down, b='ENTER', enter='ENTER').get(k)
        if self.in_congress: return dict(b='b', g='g', t='t', s='s', enter=esc, l=esc).get(k)
        if self.open is not None:
            if self.cols[self.open][2] != PLAYER: return dict(enter=esc).get(k)
            return dict(pad, enter=esc, space='SPACE', t='i', b='n', s='s', g='g', l='l', u='u', o='o', p='p').get(k)
        if self.in_europe: return dict(up_down, a='LEFT', d='RIGHT', g='RIGHT', b='ENTER', space='SPACE', l='l', u='u', t='s', s=esc, enter=esc).get(k)
        if self.orders: return dict(up_down, b='ENTER', enter=esc).get(k)
        if self.aim != 255: return dict(pad, b='ENTER', enter=esc).get(k)
        if k == 'enter' and self.boxes: return 'ENTER'          # (one of the war's boxes: with a town under the cursor or not)
        if k == 'enter': return 'v' if u else 'ENTER' if town(*self.cur) else None
        if k == 'n': return 'SPACE' if u else None
        if k == 'b' and u:
            if self.can_join(self.sel) is not None: return 'b'
            if u[2] == orders.PIONEER: return None if town(*u[:2]) else 'r'
            return 'b' if self.can_found(self.sel) else 'r' if self.can_sail(self.sel) else None
        if k == 'g' and u:
            if europe.WAGON <= u[2] <= 18: return 'g'
            if u[2] <= 5 and town(*u[:2]): return 'q'
            return 'p' if u[2] == orders.PIONEER else None
        if k in ('b', 'g', 'p'): return None
        return dict(pad, space='w', t='n', s='e', l='sym+3', u='f', o='caps+o').get(k)

    def key(self, k):
        self.act(k)
        if k == 'o' and self.orders: return             # (nobody has moved)
        self.carry_on()
        self.look()

    def box(self, first=False):
        """one of the boxes of the war is to be read (src/tales.c): only tools/game_check.py, whose keys they take, asks for them.  `first`: before any question"""
        if self.boxed:
            self.boxes += 1
            self.firsts += first

    def act(self, k):
        if self.boxes and (self.firsts or not (self.title or self.disk or self.busy() or self.open is not None or self.in_europe)):
            if k in ('b', 'enter', 'space'): self.boxes, self.firsts = self.boxes - 1, max(0, self.firsts - 1)
            if self.war_waits and not self.boxes:
                self.war_waits = False
                self.end_turn()
            return
        if self.title and not self.disk: return self.title_key(k) if k not in ('o', 'p') else None
        if k == 'n' and (self.aim != 255 or self.busy()): return
        if k == 'o' and self.aim == 255 and not self.busy(): return self.open_orders()
        if k in ('o', 'p'): return self.more_key(k)
        if k == '$': return self.buy()
        if self.turn > self.last_turn or self.scoring:
            if k in ('b', 'enter'): self.scoring ^= 1
            return
        if self.asked:
            self.answer(k)
        elif self.choosing:
            self.congress_key(k)
        elif self.declaring:
            self.declare_key(k)
        elif self.sailing:
            self.sail_key(k)
        elif self.plea:                                 # the natives ask for something, or a missionary speaks to them: tools/tribes.py
            self.plea_key(k)
            if not self.plea and not self.visit and (self.sel == 255 or not self.moves[self.sel]):
                self.select_next()
        elif self.visit:
            self.native_key(k)
            if not self.visit:
                self.select_next()
        elif self.fight:
            self.fight_key(k)
            if not self.fight and not self.visit and (self.sel == 255 or not self.moves[self.sel]):
                self.select_next()
        elif self.talk:
            self.talk_key(k)
            if self.sel != 255 and self.units[self.sel][0] >= europe.TO_EUROPE: self.select_next()       # (withdrawn)
            if not self.talk and self.envoy and self.pact_with(self.cols[self.env['town']][2]) != powers.PEACE:
                self.envoy = 0
                self.select_next()
        elif self.envoy:
            self.envoy_key(k)
        elif self.claim:
            self.claim_key(k)
        elif self.barter:
            self.barter_key(k)
            if not self.barter and not self.moves[self.sel]: self.select_next()
        elif self.rumor:
            self.rumor_key(k)
            if not self.rumor and not self.moves[self.sel]: self.select_next()
        elif self.disk:
            self.disk_key(k)
        elif self.in_congress:
            if k == 'b':
                self.in_congress, self.scoring = False, 1
                return
            if k == 'g' and not self.rebellion:
                self.in_congress, self.envoy = False, envoys.REPORT
                return
            if k == 't' and self.ready():
                self.in_congress, self.declaring, self.liberty_or_death = False, 1, 0
                return
            self.in_congress = k not in ('enter', 'l', 's')
            if k == 's': self.open_disk()
        elif self.open is not None:
            self.colony_key(k)
        elif self.in_europe:
            self.europe_key(k)
        elif self.orders:
            self.orders_key(k)
        elif self.aim != 255:
            if k in KEY_DIR: self.move_cursor(KEY_DIR[k])
            else: self.aim_key(k)
        elif k == 's':
            if not self.rebellion: self.open_europe()
        elif k == 'l':
            self.in_congress = True
        elif k == 'enter':
            if self.sel != 255:
                self.cur = self.units[self.sel][:2]
                self.sel = 255
            else:
                self.open = next((i for i, c in enumerate(self.cols) if [c[0], c[1]] == self.cur and c[2] == PLAYER), None)
                self.csel = 0
                self.ship = 255
                if self.open is not None:
                    self.next_ship(*self.cur)
        elif k == 'b':
            if self.sel != 255 and self.units[self.sel][2] != orders.PIONEER and self.can_found(self.sel):
                self.found(self.sel)
                self.select_next()
            elif self.sel != 255 and self.can_join(self.sel) is not None:
                j = self.can_join(self.sel)
                self.colony(j).join(self.spec[self.sel], self.free(j), self.units[self.sel][2], self.tools_used(self.sel))
                self.cols[j][3] = self.recs[j][economy.R_POP]
                self.remove_unit(self.sel)
                self.select_next()
            elif self.sel != 255 and self.can_sail(self.sel):
                self.sail_to_europe(self.sel)
                self.select_next()
            elif self.order_work(self.sel, pioneers.ROAD) and not self.claim:
                self.select_next()
        elif k == 'space':
            self.select_next()
        elif k == 'n':                                  # MANUAL: no orders this turn (the Amiga's Space; 'space' is its W)
            if self.sel != 255: self.moves[self.sel] = 0
            self.select_next()
        elif k == 'u':
            self.dig_in()
        elif k == 'g':
            if self.order_work(self.sel, pioneers.PLOW):
                if not self.claim: self.select_next()
            elif self.sel != 255 and europe.WAGON <= self.units[self.sel][2] <= 18:      # MANUAL: G, go to: here for ships and wagons
                self.menu['edit'] = 0
                self.list_of(orders.TOWNS)
            else:
                self.gear()
        elif k == 't':
            self.end_turn()
        elif k in KEY_DIR and self.sel != 255 and self.at_gates(self.sel, KEY_DIR[k]):
            pass
        elif k in KEY_DIR and self.sel != 255 and self.can_attack(self.sel, KEY_DIR[k]):
            self.ask_fight(self.sel, KEY_DIR[k])
        elif k in KEY_DIR and self.sel != 255 and self.moves[self.sel] and self.village_beside(self.sel, KEY_DIR[k]) is not None:
            self.enter_village(self.sel, self.village_beside(self.sel, KEY_DIR[k]))
        elif k in KEY_DIR and self.sel != 255 and self.enter_market(self.sel, KEY_DIR[k]):
            pass
        elif k in KEY_DIR and self.sel != 255 and self.ask_sail(self.sel, KEY_DIR[k]):
            pass
        elif k in KEY_DIR and self.sel != 255:
            self.step(KEY_DIR[k])
        elif k in KEY_DIR:
            self.move_cursor(KEY_DIR[k])
