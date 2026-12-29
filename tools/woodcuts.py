"""The woodcuts: a picture for the first time something happens (src/woodcut.c).
  * WINDOWS (the Amiga's program and WoodCutENG.txt): each is shown once, to the player only, and waits for a key.  Fourteen are listed; no call shows the twelfth, COLONY DESTROYED.
  * SAVE: the word at 0x9A has bit n - 1 for woodcut n.
  * Which: land next to a ship; a colony founded; a tribe met (the Aztecs and the Inca have their own); the Pacific sighted; a village entered; the Fountain of Youth; a ship in Europe with cargo; another power met;
    a raid on a colony; a colony burnt; independence.
  * SAVE: the Pacific's squares (the mask's 0x20) are the water with no land to the west of it in its row, but for the edge of the map (1309 of 1309 in Colony00, 01 and 04, and no other).
  * PORT: it is sighted from a square next to it.  A raid comes before the fire it ends with."""
import movement as mv
import sav

LAND, TOWN, NATIVES, AZTEC, INCA, PACIFIC, VILLAGE, FOUNTAIN, CARGO, POWERS, RAID, FIRE, FREEDOM = range(13)
NUMBER = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 13, 11, 14]            # the Amiga's (as tools/portraits.py CUTS)
SAVED = 0x9A


def start_cuts(d):
    word = d[SAVED] | d[SAVED + 1] << 8                         # (little endian in every save)
    return sum(1 << i for i, n in enumerate(NUMBER) if word >> n - 1 & 1)


class Woodcuts:
    def woodcuts_start(self, seen): self.cuts, self.due, self.names = seen, 0, 0

    def cut(self, n):
        if not self.cuts >> n & 1:
            self.cuts |= 1 << n
            self.due |= 1 << n
            self.names += n == LAND                 # (its name is asked for)

    def cuts_shown(self):
        """how many the player is shown now, each until he presses a key; and what he is asked to name (src/fame.c), where Enter keeps the name there is"""
        n, self.due, self.names = self.due.bit_count() + self.names, 0, 0
        return n

    def sights(self, x, y, ship):
        """from where a unit of the player's is"""
        t = self.land.t
        water = lambda a, b: mv.is_water(t[b * mv.W + a])
        rows = range(max(1, y - 1), min(mv.H - 2, y + 1) + 1)
        if ship and not self.cuts >> LAND & 1 and any(not water(a, b) for b in rows for a in range(max(1, x - 1), min(mv.W - 2, x + 1) + 1)): self.cut(LAND)
        if not self.cuts >> PACIFIC & 1 and any(all(water(a, b) for a in range(1, max(1, x - 1) + 1)) for b in rows): self.cut(PACIFIC)
