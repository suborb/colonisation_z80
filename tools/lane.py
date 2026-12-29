"""The way home: the question at the sea lane (src/lane.c).
  * TABLE (@SAILHOME, @EUROPENOTLEAVE) and WINDOWS (the Amiga's move, hunk 61 +$47E): a ship on the lane that goes on to a lane square east of it, or off the map to the east or the west, is asked whether it sails
    for Europe; "No" and it goes where it was going.  Not on its way somewhere by a standing order.  During the War of Independence it is only told that nobody sails."""
import movement as mv

LANE = 26
SAIL_HOME, NO_WAY_HOME = 1, 2


class Lane:
    def lane_start(self): self.sailing = self.sail_pick = self.sail_dir = 0

    def ask_sail(self, i, d):
        u = self.units[i]
        dx, dy = mv.DIRS[d]
        x, y = u[0] + dx, u[1] + dy
        if u[2] not in mv.SHIPS or not self.moves[i] or self.world.terrain(u[0], u[1]) & 31 != LANE: return False
        if 0 <= x < mv.W and (dx != 1 or not 0 <= y < mv.H or self.world.terrain(x, y) & 31 != LANE): return False
        self.sailing, self.sail_pick, self.sail_dir = NO_WAY_HOME if self.rebellion else SAIL_HOME, 0, d
        return True

    def sail_key(self, k):
        if k in ('w', 'x') and self.sailing == SAIL_HOME:
            self.sail_pick ^= 1
        elif k in ('b', 'enter'):
            goes, self.sailing = self.sailing == SAIL_HOME and not self.sail_pick, 0
            if goes:
                self.sail_to_europe(self.sel)
                self.select_next()
            else: self.step(self.sail_dir)
