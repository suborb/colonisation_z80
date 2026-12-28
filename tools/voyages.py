#!/usr/bin/env python3
"""The rivals' ships from Europe: settlers who found new towns, and in a war soldiers who land beside an enemy's port.  The reference for src/voyages.c (tools/play_check.py, tools/game_check.py).
All of it is PORT: the original's ships carry real passengers between Europe, towns and beaches, planned by a long routine; here a ship has an errand (its specialty) and a goal (its home), and is gone when that is done.
  * Every 16 turns a power with room in the unit table and no ship on an errand sends one: at war to an enemy's coastal town, else to the best of 40 squares taken at random, as long as there are fewer than 48 towns.
  * A site is where the player could found (tools/game_ref.py can_found), on the coast, 3 squares from any town and 2 from any village; it is rated by the land round it, prime resources counting double.
  * A ship with settlers costs its power 600 gold, one with soldiers 800 (tools/rivals.py): no gold, no ship.
  * Settlers sail at the crown's expense while their power has fewer towns than one for every 16 turns gone by, up to 8: so it grows in a new game as the powers of the saved games have.
    One without a town, as at the start, tries every 4 turns until turn 50, and then stays away.
  * A site that can be sailed to straight from the sea lane comes before any that cannot: ships do not find their way round a continent.
  * The ship starts on the sea lane nearest its goal and steers straight for it, to either side when something is in the way; after 30 turns it gives up.  Sunk, it takes everybody with it.
  * Settlers found a town of one, with a soldier dug in.  Two veterans land on free squares beside the ship within 2 of the port, and attack from the next turn on (tools/combat.py rival_turn).
"""
import combat, movement as mv

SETTLERS, TROOPS = 100, 101             # the specialty of a ship on an errand
MERCHANTMAN, GALLEON = 14, 15
TOWNS, TRIES, PATIENCE, EVERY, UNITS_LEFT = 48, 40, 30, 16, 20
VETERAN = 21
FIRST = 50                              # a power without a town sends no ship after that
CHARTER = 8
COMMISSION = 700                        # what a warship costs them
EASY = 30                               # more than any land is worth: rate_site is 24 at most
FARE = {SETTLERS: 600, TROOPS: 800}


def apart(ax, ay, bx, by): return max(abs(ax - bx), abs(ay - by))


class Voyages:
    def send_warship(self, n):
        """PORT: a power with the money, and none at sea, sometimes sends a warship to one of the player's ports: a frigate in a war with him, else a privateer.  True when it does"""
        if self.is_free(n) or self.turn < 60 or self.purse[n] < COMMISSION or self.slot() >= 160 - UNITS_LEFT or any(u[3] == n and self.is_ship(i) and combat.ATT[u[2]] for i, u in enumerate(self.units)) or self.rnd() & 3:
            return False
        k = self.rnd() % len(self.cols)
        for _ in self.cols:
            c = self.cols[k]
            if c[2] == 0 and self.land.coastal(c[0], c[1]):
                at = self.find_lane(c[0], c[1])
                if at is None or self.blocked_for(n, *at): return False
                self.purse[n] -= COMMISSION
                self.units[self.new_unit(combat.FRIGATE if self.at_war(n, 0) else combat.PRIVATEER, *at) - 1][3] = n
                return True
            k = (k + 1) % len(self.cols)
        return False

    def is_site(self, nation, x, y):
        v = self.land.t[y * mv.W + x]
        return not (mv.is_water(v) or v >> 5 == 5 or v & 31 == 24) and self.land.coastal(x, y) and not self.blocked_for(nation, x, y) \
            and not any(apart(c[0], c[1], x, y) < 3 for c in self.cols if c[2] != 7) and not any(apart(v['x'], v['y'], x, y) < 2 for v in self.village if v['x'] != 255)

    def rate_site(self, x, y):
        n = 0
        for dx, dy in mv.DIRS:
            at = (y + dy) * mv.W + x + dx
            if not mv.is_water(self.land.t[at]): n += 1
            if self.land.res[at >> 1] >> (at & 1) * 4 & 15: n += 2
        return n

    def find_lane(self, gx, gy):
        """the sea lane nearest the goal, looked for in wider and wider squares round it"""
        for r in range(1, mv.H):
            for i in range(2 * r + 1):
                for x, y in ((gx - r + i, gy - r), (gx - r + i, gy + r), (gx - r, gy - r + i), (gx + r, gy - r + i)):
                    if 1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2 and self.land.t[y * mv.W + x] & 31 == 26:
                        return x, y

    def clear_way(self, gx, gy):
        """is it all sea, the straight way (as sail() steers) from the nearest sea lane?"""
        at = self.find_lane(gx, gy)
        if at is None: return False
        x, y = at
        while apart(x, y, gx, gy) > 1:
            x, y = x + (gx > x) - (gx < x), y + (gy > y) - (gy < y)
            if not mv.is_water(self.land.t[y * mv.W + x]): return False
        return True

    def send_ship(self, n):
        if self.is_free(n): return                      # (tools/king.py)
        towns = sum(c[2] == n for c in self.cols)
        first, free = not towns, towns < min(self.turn // EVERY + 1, CHARTER)
        if first and self.turn >= FIRST or not free and self.purse[n] < FARE[SETTLERS] or self.slot() >= 160 - UNITS_LEFT or any(u[3] == n and self.spec[i] in (SETTLERS, TROOPS) and self.is_ship(i) for i, u in enumerate(self.units)):
            return
        goal, errand = None, TROOPS
        if self.embattled(n):
            k = self.rnd() % len(self.cols)
            for _ in self.cols:
                c = self.cols[k]
                if self.at_war(n, c[2]) and self.land.coastal(c[0], c[1]):
                    goal = c[0], c[1]
                    break
                k = (k + 1) % len(self.cols)
        if goal is None and len(self.cols) < TOWNS:
            errand, best = SETTLERS, 0
            for _ in range(TRIES):
                x, y = 1 + self.rnd() % (mv.W - 2), 1 + self.rnd() % (mv.H - 2)
                if self.is_site(n, x, y):
                    rate = self.rate_site(x, y) + (EASY if self.clear_way(x, y) else 0)
                    if rate > best: best, goal = rate, (x, y)
        if goal is None:
            return
        start = self.find_lane(*goal)
        if start is None or self.blocked_for(n, *start) or not (free and errand == SETTLERS) and self.purse[n] < FARE[errand]:
            return
        if not (free and errand == SETTLERS): self.purse[n] -= FARE[errand]
        i = self.new_unit(GALLEON if errand == TROOPS else MERCHANTMAN, *start, errand) - 1
        self.units[i][3], self.home[i] = n, goal

    def ashore(self, i):
        """what the ship came for, if it is there: True when it is done, or cannot be"""
        u, (gx, gy), n = self.units[i], self.home[i], self.units[i][3]
        if self.spec[i] == SETTLERS:
            if apart(u[0], u[1], gx, gy) > 1:
                return False
            if len(self.cols) < TOWNS and self.is_site(n, gx, gy):
                self.found_town(gx, gy, n)
                self.put_ashore(i, gx, gy, combat.FORT)
            return True
        k = self.town_at(gx, gy)
        if k is None or not self.at_war(n, self.cols[k][2]):
            return True
        landed = 0
        for dx, dy in mv.DIRS:
            x, y = u[0] + dx, u[1] + dy
            if 1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2 and not self.land.is_water(x, y) and apart(x, y, gx, gy) <= 2 and not self.blocked_for(n, x, y):
                self.put_ashore(i, x, y, 0)
                landed += 1
                if landed == 2: break
        if landed and self.cols[k][2] == 0: self.events.append((k, 'landed', 0))
        return landed > 0

    def put_ashore(self, ship, x, y, flag):
        i = self.new_unit(combat.SOLDIER, x, y, VETERAN) - 1
        if i >= 0:
            self.units[i][3], self.flag[i], self.moves[i] = self.units[ship][3], flag, 0

    def sail(self, i):
        u, goal = self.units[i], self.home[i]
        self.work[i] += 1
        while True:
            if self.work[i] > PATIENCE or self.ashore(i):
                self.lose_unit(i)
                return
            if not self.moves[i]:
                return
            dx, dy = goal[0] - u[0], goal[1] - u[1]
            d = mv.DIRS.index(((dx > 0) - (dx < 0), (dy > 0) - (dy < 0)))
            side = 1 if self.rnd() & 1 else -1
            if not any(self.try_move(i, d + s * side & 7) for s in (0, 1, -1, 2, -2, 3)):
                self.moves[i] = 0
            elif self.fort_fire(i):
                return

    def voyages_turn(self):
        for i in range(len(self.units)):
            if 0 < self.units[i][3] < 4 and self.is_ship(i) and self.spec[i] in (SETTLERS, TROOPS):
                self.sail(i)
        n = self.turn % EVERY
        if 0 < n < 4 or 0 < n % 4 and self.turn < FIRST and not any(c[2] == n % 4 for c in self.cols):
            if not self.send_warship(n % 4): self.send_ship(n % 4)
