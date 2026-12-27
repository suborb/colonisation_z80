#!/usr/bin/env python3
"""A Python reference of the game's rules, to test the C game (src/game.c) against: the same state, the same keys, the same results.  The movement and cost rules are
tools/movement.py's (checked against the saves); this adds what the game does on top: selecting units, boarding ships, blocked squares, the turn.  Keys: 'space' select
the next unit with moves, 't' end turn, 'b' found a colony with the selected colonist, 'w e d c x z a q' move the selected unit N NE E SE S SW W NW."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import movement as mv
import economy

PLAYER = 0
MAXU = 160
MAXC = 64
GROWTH_FOOD = 40        # food a colony must store to gain a colonist.  GAME BALANCE for this simple game (the PC game's 200 is assumed in economy.py)
FOOD_BONUS = 2          # GAME BALANCE: extra food per working colonist, standing in for plowing, prime resources and experts, which are not modelled yet; without it a colonist on
                        # a 2-food square only feeds himself and no colony would ever grow
MAX_TURNS = 60          # the game ends after this many turns; the score is England's total population
DEAD = 7                # nation of a unit that no longer exists (it keeps its slot; it is off the map)
NATIVE = 4              # nation of the natives' units
LEASH_NATIVE = 2        # the computer's land units wander at most this far (Chebyshev) from where they started: natives 2, the European powers 4
LEASH_EURO = 4
SEED = 0xACE1
KEY_DIR = {'w': 0, 'e': 1, 'd': 2, 'c': 3, 'x': 4, 'z': 5, 'a': 6, 'q': 7}


class Game:
    def __init__(self, scenario, terrain, mask):
        nc, nv, nu = scenario[0], scenario[1], scenario[2]
        p = 3
        self.cols = [tuple(scenario[p + 4 * i:p + 4 * i + 4]) for i in range(nc)]; p += 4 * nc            # x, y, nation, population
        self.vils = [tuple(scenario[p + 4 * i:p + 4 * i + 4]) for i in range(nv)]; p += 4 * nv            # x, y, picture, flag
        self.units = [list(scenario[p + 4 * i:p + 4 * i + 4]) for i in range(nu)]                        # x, y, type, nation
        self.cols = [list(c) for c in self.cols]
        self.col_food = [0] * nc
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

    # --- queries
    def blocked_for(self, nation, x, y):
        """closed to a unit of this nation: a colony of another power, a native village (to anyone but the natives), a unit of another nation"""
        return (any((c[0], c[1]) == (x, y) and c[2] != nation for c in self.cols)
                or (nation != NATIVE and any((v[0], v[1]) == (x, y) for v in self.vils))
                or any((u[0], u[1]) == (x, y) and u[3] != nation and u[3] != DEAD for u in self.units))

    def own_ship_at(self, x, y):
        for i, u in enumerate(self.units):
            if (u[0], u[1]) == (x, y) and u[3] == PLAYER and u[2] in mv.SHIPS:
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
                aboard = self.own_ship_at(x, y) if u[3] == PLAYER else 255
                if aboard == 255:
                    return False
        if self.blocked_for(u[3], x, y):
            return False
        cost = self.world.step_cost(u[2], (u[0], u[1]), (x, y))
        self.moves[i] = max(0, self.moves[i] - cost)
        u[0], u[1] = x, y
        if ship:
            for j, other in enumerate(self.units):
                if self.board[j] == i + 1:
                    other[0], other[1] = x, y
        else:
            self.board[i] = 0 if aboard == 255 else aboard + 1
        return True

    def select_next(self):
        n = len(self.units)
        i = n - 1 if self.sel == 255 else self.sel
        for _ in range(n):
            i = (i + 1) % n
            if self.units[i][3] == PLAYER and self.moves[i] > 0:
                self.sel = i
                return
        self.sel = 255

    def ai_turn(self):
        """the computer's units: a random walk (see src/game.c ai_turn)"""
        for i in range(len(self.units)):
            u = self.units[i]
            if u[3] in (PLAYER, DEAD) or self.board[i]:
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
                self.try_move(i, d)

    def end_turn(self):
        self.moves = [mv.UNIT_MOVES[u[2]] * mv.THIRD if u[3] != DEAD else 0 for u in self.units]
        self.colony_turn()
        self.ai_turn()
        self.turn += 1
        self.sel = 255
        self.select_next()

    # --- colonies
    def can_found(self, i):
        u = self.units[i]
        if u[2] != 0 or u[3] != PLAYER or self.board[i] or len(self.cols) >= MAXC:
            return False
        v = self.world.terrain(u[0], u[1])
        if mv.is_water(v) or (v >> 5) == 5 or (v & 31) == 24:           # not at sea, on mountains or arctic (KNOWN: Pedia/messages for sea and mountains)
            return False
        return not any((c[0], c[1]) == (u[0], u[1]) for c in self.cols) and not any((w[0], w[1]) == (u[0], u[1]) for w in self.vils)

    def found(self, i):
        u = self.units[i]
        self.cols.append([u[0], u[1], PLAYER, 1])
        self.col_food.append(0)
        self.world.colonies.add((u[0], u[1]))
        u[0] = u[1] = 255
        u[3] = DEAD
        self.moves[i] = 0
        self.board[i] = 0

    def square_food(self, x, y):
        row = economy.terrain_production(self.terrain[y * mv.W + x])
        return max(row['food'], row['fish'])

    def colony_turn(self):
        """each colonist works one of the eight squares round the colony (the best ones first) and makes the food of its square, eats 2, the surplus is stored; a full
        store brings a new colonist, a negative one starves one"""
        for k, c in enumerate(self.cols):
            if c[2] != PLAYER:
                continue
            vals = sorted((self.square_food(c[0] + dx, c[1] + dy) for dx, dy in mv.DIRS if 0 <= c[0] + dx < mv.W and 0 <= c[1] + dy < mv.H), reverse=True)
            self.col_food[k] += sum(v + FOOD_BONUS for v in vals[:c[3]]) - economy.FOOD_PER_COLONIST * c[3]
            # (a colony with more colonists than squares leaves the extra ones idle: they eat but make nothing)
            if self.col_food[k] >= GROWTH_FOOD:
                self.col_food[k] -= GROWTH_FOOD
                if c[3] < economy.MAX_COLONISTS:
                    c[3] += 1
                if len(self.units) < MAXU:
                    self.units.append([c[0], c[1], 0, PLAYER])
                    self.moves.append(mv.UNIT_MOVES[0] * mv.THIRD)
                    self.board.append(0)
                    self.home.append((c[0], c[1]))
            elif self.col_food[k] < 0:
                self.col_food[k] = 0
                if c[3] > 1:
                    c[3] -= 1

    def key(self, k):
        if self.turn > MAX_TURNS:
            return
        if k == 'b':
            if self.sel != 255 and self.can_found(self.sel):
                self.found(self.sel)
                self.select_next()
        elif k == 'space':
            self.select_next()
        elif k == 't':
            self.end_turn()
        elif k in KEY_DIR and self.sel != 255:
            if self.try_move(self.sel, KEY_DIR[k]) and self.moves[self.sel] == 0:
                self.select_next()
        # (with nothing selected a direction key pans the view, which is not game state)
