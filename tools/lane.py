"""The way home: the question at the sea lane (src/lane.c).
  * TABLE (@SAILHOME, @EUROPENOTLEAVE) and WINDOWS (the Amiga's move, hunk 61 +$47E): a ship on the lane that goes on to a lane square east of it, or off the map to the east or the west, is asked whether it sails
    for Europe; "No" and it goes where it was going.  Not on its way somewhere by a standing order.  During the War of Independence it is only told that nobody sails.
  * TABLE (@LANDFALL, @LANDFALL2 where a river ends) and the Amiga's code (hunk 61 +$150, +$564): a ship that is steered against land where nobody is, with somebody aboard who can still move, asks "Shall we make landfall?"
    Then everybody aboard wakes, and one of them goes ashore there and is the one selected (PORT: the first)."""
import movement as mv

LANE = 26
SAIL_HOME, NO_WAY_HOME, LANDFALL, UP_RIVER = 1, 2, 3, 4
SENTRY = 16                                             # (as in orders.py)


class Lane:
    def lane_start(self): self.sailing = self.sail_pick = self.sail_dir = 0

    def ask_sail(self, i, d):
        u = self.units[i]
        dx, dy = mv.DIRS[d]
        x, y = u[0] + dx, u[1] + dy
        if u[2] not in mv.SHIPS or not self.moves[i]: return False
        if 1 <= x <= mv.W - 2 and 1 <= y <= mv.H - 2 and not mv.is_water(self.world.terrain(x, y)):
            if self.town_at(x, y) is not None or self.blocked_for(0, x, y) or self.passenger(i) is None: return False
            self.sailing, self.sail_pick, self.sail_dir = UP_RIVER if self.world.terrain(x, y) & 0x40 else LANDFALL, 0, d
            return True
        if self.world.terrain(u[0], u[1]) & 31 != LANE: return False
        if 0 <= x < mv.W and (dx != 1 or not 0 <= y < mv.H or self.world.terrain(x, y) & 31 != LANE): return False
        self.sailing, self.sail_pick, self.sail_dir = NO_WAY_HOME if self.rebellion else SAIL_HOME, 0, d
        return True

    def passenger(self, ship): return next((j for j in range(len(self.units)) if self.board[j] == ship + 1 and self.moves[j]), None)

    def sail_key(self, k):
        if k in ('w', 'x') and self.sailing != NO_WAY_HOME:
            self.sail_pick ^= 1
        elif k in ('b', 'enter'):
            if self.sailing >= LANDFALL:
                self.sailing = 0
                if self.sail_pick:
                    for j in range(len(self.units)):
                        if self.board[j] == self.sel + 1: self.flag[j] &= ~SENTRY
                    self.sel = self.passenger(self.sel)
                    self.step(self.sail_dir)
                return
            goes, self.sailing = self.sailing == SAIL_HOME and not self.sail_pick, 0
            if goes:
                self.sail_to_europe(self.sel)
                self.select_next()
            else: self.step(self.sail_dir)
