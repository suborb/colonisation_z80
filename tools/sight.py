"""The hidden map: what the player has seen (src/view.c).
  * MANUAL: only what is round the ship is known at the start; what has been revealed stays visible; other powers and tribes are hidden until they are met; unknown land looks like ocean.
  * SAVE (the fourth map layer's high nibble has a bit for each power): everybody and every town sees the squares next to it (408 of 408 and 1760 of 1760).  Ships see one farther over water (750 of 750, land there
    368 of 386: seen before), scouts one farther over land (814 of 814, water there 91 of 114).  The start is England's bits of the save the scenario is made from.
  * SAVE (the high nibble of a unit's fourth byte): others' units are seen while they are near (558 of 564 next to somebody of the player's); PORT: exactly while their square is in somebody's sight.
  * TABLE (Pedia): de Soto extends every unit's sight, Coronado shows all the towns there are and the land round them.  PORT: by one square, of the unit's own element as above.
  * MANUAL: a chief's tales reveal "vast areas".  PORT: TALES squares round his village.
  * PORT: the outermost squares of the map, which the save never marks, are seen like any other."""
import movement as mv

TALES = 6
LAND, SEA, ALL = 0, 1, 2
SCOUT = 5
DE_SOTO, CORONADO = 7, 6


def start_bits(layer, w, h):
    """England's bits of the save's layer, with the edge of the map beside them"""
    seen = {(i % w, i // w) for i, b in enumerate(layer) if b & 0x10}
    out = bytearray(w * h // 8)
    for i in range(w * h):
        x, y = i % w, i // w
        edge = x in (0, w - 1) or y in (0, h - 1)
        if (x, y) in seen or edge and any((a, b) in seen for a in range(x - 1, x + 2) for b in range(y - 1, y + 2)): out[i >> 3] |= 1 << (i & 7)
    return out


class Sight:
    def sight_start(self, seen):
        self.seen = bytearray(seen)

    def has_seen(self, x, y):
        at = y * mv.W + x
        return self.seen[at >> 3] >> (at & 7) & 1

    def see(self, x, y, r, what):
        t = self.land.t
        for b in range(max(0, y - r), min(mv.H, y + r + 1)):
            for a in range(max(0, x - r), min(mv.W, x + r + 1)):
                at = b * mv.W + a
                if what == ALL or max(abs(a - x), abs(b - y)) <= 1 or mv.is_water(t[at]) == bool(what): self.seen[at >> 3] |= 1 << (at & 7)

    def look(self):
        """after every key"""
        more = bool(self.has_father(DE_SOTO))
        for u in self.units:
            if u[3] == 0 and u[0] < mv.W:
                ship = u[2] in mv.SHIPS
                self.see(u[0], u[1], 1 + (ship or u[2] == SCOUT) + more, SEA if ship or mv.is_water(self.land.t[u[1] * mv.W + u[0]]) else LAND)
                self.sights(u[0], u[1], ship)
        for c in self.cols:
            if c[2] == 0: self.see(c[0], c[1], 1, LAND)

    def sight_father(self, f):
        if f == CORONADO:
            for c in self.cols: self.see(c[0], c[1], 1, ALL)
