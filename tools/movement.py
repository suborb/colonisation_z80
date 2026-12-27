#!/usr/bin/env python3
"""Movement rules: a Python reference to be ported to C.  Every rule is tagged KNOWN (game tables, Pedia/message text, or verified against the saves)
or ASSUMED (the PC game's rules as remembered).  Movement points are counted in thirds so that roads (1/3) are exact.

Scope: adjacency, which squares a unit may enter, what a step costs, moves per turn, shortest paths, the way to Europe.  Combat, natives' land,
fortifying, orders and cargo are elsewhere (not yet written)."""
import heapq
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RULES = json.loads((ROOT / 'build/rules.json').read_text())
W, H = 58, 72

# KNOWN (verified on every map in the saves): the game's ocean and continent regions are 8-neighbour connected, so a step may be diagonal, including
# between two squares that touch only at a corner (tools/movement.py check below reproduces the saved region numbers exactly).
DIRS = [(0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)]

THIRD = 3                      # movement is counted in thirds of a point, so one whole point is 3 units
# unit types (the PC list, tools/sav.py UNIT_TYPES): 13-18 are ships, the rest move on land.  KNOWN: the unit table's moves column (NamesENG @UNIT).
SHIPS = range(13, 19)
UNIT_MOVES = [row['moves'] for row in json.loads((ROOT / 'build/rules.json').read_text())['UNIT']]
MAGELLAN_BONUS = 1             # KNOWN: Pedia: with Magellan in the Congress, naval vessels' movement allowance is increased by one

# terrain move cost: the first number of each terrain row in NamesENG (the user's 1998 sketch labels it "move cost": plains 1, forests 2, hills 2, mountains 3)
_COST = {}
for sec in ('UNFORESTED', 'FORESTED', 'OTHER'):
    for r in RULES[sec]:
        _COST[(sec, r[0])] = r[1]
BASE = ['Tundra', 'Desert', 'Plains', 'Prairie', 'Grassland', 'Savannah', 'Marsh', 'Swamp']
FOREST = ['Boreal', 'Scrub', 'Mixed', 'Broadleaf', 'Conifer', 'Tropical', 'Wetland', 'Rain']
RIVER_OR_ROAD_COST = 1         # ASSUMED (PC game): a step along a road, or along a river, costs 1/3 of a movement point


def is_water(v): return (v & 31) in (25, 26)
def is_sealane(v): return (v & 31) == 26
def has_river(v): return (v >> 5) in (2, 3, 6)


def terrain_cost(v):
    """movement cost in whole points of entering a square with terrain byte v (KNOWN: the table)"""
    k, feat = v & 31, v >> 5
    if k in (25, 26):
        return _COST[('OTHER', 'Ocean' if k == 25 else 'Sea Lane')]
    if k == 24:
        return _COST[('OTHER', 'Arctic')]
    if feat == 5:
        return _COST[('OTHER', 'Mountains')]
    if feat in (1, 3):
        return _COST[('OTHER', 'Hills')]
    return _COST[('FORESTED', FOREST[k & 7])] if k & 8 else _COST[('UNFORESTED', BASE[k & 7])]


class World:
    """the map as the movement rules see it: terrain and mask layers of a save, the colonies' squares, and the navigable ocean"""
    def __init__(self, terrain, mask, colonies=()):
        self.t, self.m = terrain, mask
        self.colonies = {(c['x'], c['y']) for c in colonies}
        self.ocean = self._navigable_ocean()

    def _flood(self, seeds, ok):
        seen = set(seeds)
        stack = list(seeds)
        while stack:
            x, y = stack.pop()
            for dx, dy in DIRS:
                n = (x + dx, y + dy)
                if 0 <= n[0] < W and 0 <= n[1] < H and n not in seen and ok(*n):
                    seen.add(n)
                    stack.append(n)
        return seen

    def _navigable_ocean(self):
        """KNOWN (Pedia/messages: ships cannot enter inland lakes, and reach Europe through the sea lane): the water connected to the sea lane.
        Matches the saved ocean region numbers (the one big region); the small other water regions are lakes."""
        lane = [(x, y) for y in range(H) for x in range(W) if is_sealane(self.t[y * W + x])]
        return self._flood(lane, lambda x, y: is_water(self.t[y * W + x]))

    def terrain(self, x, y): return self.t[y * W + x]

    def coastal(self, x, y):
        return any((x + dx, y + dy) in self.ocean for dx, dy in DIRS)

    def can_enter(self, unit_type, x, y):
        """may a unit of this type step onto (x, y)?  Ships: navigable ocean, or a coastal colony (ASSUMED: a ship may enter its colonies' harbours).
        Land units: any land square (KNOWN: nothing in the text bars arctic, hills or mountains to walking units).  Native villages, foreign
        units and foreign colonies are contacts or combat, not plain moves: decided by the caller."""
        if not (1 <= x <= W - 2 and 1 <= y <= H - 2) and not (unit_type in SHIPS and (x, y) in self.ocean):
            return False
        v = self.terrain(x, y)
        if unit_type in SHIPS:
            return (x, y) in self.ocean or ((x, y) in self.colonies and self.coastal(x, y))
        return not is_water(v)

    def step_cost(self, unit_type, frm, to):
        """cost in thirds of a movement point of one step.  Ships pay 1 point per square (KNOWN: the ocean and sea lane cost 1 in the table; harbours ASSUMED the same).  Land units pay the terrain's cost;
        ASSUMED (PC): 1/3 when both squares have a road or river, and 1 point to enter a colony."""
        v_to = self.terrain(*to)
        if unit_type in SHIPS:
            return THIRD                # one point a square, harbours included (not the colony square's land cost)
        if to in self.colonies:
            return RIVER_OR_ROAD_COST       # 1/3 of a point (a whole point would be THIRD)
        if frm in self.colonies and self.m[to[1] * W + to[0]] & 8:
            return RIVER_OR_ROAD_COST       # WINDOWS: a town counts as road
        both = lambda f: f(self.m[frm[1] * W + frm[0]], self.terrain(*frm)) and f(self.m[to[1] * W + to[0]], v_to)
        road = both(lambda m, v: m & 8) or both(lambda m, v: has_river(v))
        return RIVER_OR_ROAD_COST if road else terrain_cost(v_to) * THIRD


def moves_per_turn(unit_type, magellan=False):
    """movement points per turn in thirds.  KNOWN: the unit table; Magellan +1 for ships."""
    pts = UNIT_MOVES[unit_type] + (MAGELLAN_BONUS if magellan and unit_type in SHIPS else 0)
    return pts * THIRD


def can_step(points_left, cost):
    """ASSUMED (PC game): a unit with any movement left may make a step even if it costs more than it has; the step uses up what is left."""
    return points_left > 0


def spend(points_left, cost):
    return max(0, points_left - cost)


def reachable_steps(world, unit_type, start):
    """all squares reachable ignoring cost (the connectivity the saved regions describe)"""
    return world._flood([start], lambda x, y: world.can_enter(unit_type, x, y))


def shortest_path(world, unit_type, start, goal, magellan=False):
    """cheapest path as a list of squares and its cost in thirds (Dijkstra over 8 directions), or None.  The cost counts whole steps; turn boundaries are not
    modelled here (see turns_needed)."""
    best = {start: 0}
    prev = {}
    heap = [(0, start)]
    while heap:
        c, cur = heapq.heappop(heap)
        if cur == goal:
            path = [cur]
            while cur in prev:
                cur = prev[cur]
                path.append(cur)
            return path[::-1], c
        if c > best.get(cur, 1 << 30):
            continue
        for dx, dy in DIRS:
            n = (cur[0] + dx, cur[1] + dy)
            if not (0 <= n[0] < W and 0 <= n[1] < H) or not world.can_enter(unit_type, *n):
                continue
            nc = c + world.step_cost(unit_type, cur, n)
            if nc < best.get(n, 1 << 30):
                best[n] = nc
                prev[n] = cur
                heapq.heappush(heap, (nc, n))
    return None


def turns_needed(world, unit_type, path, magellan=False):
    """how many turns a unit takes to walk/sail a path, with the can_step / spend rule above"""
    if len(path) < 2:
        return 0
    per_turn = moves_per_turn(unit_type, magellan)
    turns, left = 1, per_turn
    for a, b in zip(path, path[1:]):
        cost = world.step_cost(unit_type, a, b)
        if not can_step(left, cost):
            turns += 1
            left = per_turn
        left = spend(left, cost)
    return turns


def exits_to_europe(world, x, y):
    """KNOWN (Pedia TERRAIN26): a ship that enters a sea lane square and moves on east or west leaves for Europe.  The sea-lane columns are the map's
    east and west edges (Format.md); returns 'west', 'east' or None for a ship at (x, y)."""
    if not is_sealane(world.terrain(x, y)):
        return None
    return 'west' if x <= 1 else 'east' if x >= W - 2 else None
