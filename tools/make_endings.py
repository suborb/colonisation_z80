#!/usr/bin/env python3
"""Saved games from which the end of the game can be played: python3 tools/make_endings.py <folder>.  The same file works on the Next and the Aquarius+.

They are made with the C code itself, built for this computer as tools/play_check.py does: a game in the settled America is built up, and saved by src/disk.c.  Each is then loaded in a new copy of the program and played
to its end beside the reference, which has to agree all the way."""
import ctypes, sys, tempfile
from pathlib import Path
import play_check as pc, game_ref, economy as ec, movement as mv, revolution as R, combat as cb, woodcuts

KEY = {d: k for k, d in game_ref.KEY_DIR.items()}
SHOWN = 1 | 2 | 4                               # the options a new game begins with
# town: how many live there
PEOPLE = {10: 8, 11: 9, 12: 8, 13: 9, 14: 6, 15: 8, 16: 9, 17: 7, 18: 6, 21: 8, 36: 5}


class Stage(pc.Both):
    """the two games, and what is changed in the reference copied to the C game"""
    def __init__(self, lib, turn):
        super().__init__(lib, 1)
        self.first = None                               # who is to move when the game is loaded
        g = self.g
        g.hard, g.realm, g.turn, g.rng = 1, 0, turn, 4711
        self.val('options').value = SHOWN
        self.c.name_nations()

    def town(self, k, people, sons):
        g, r, c = self.g, self.g.recs[k], self.g.colony(k)
        r[0] |= 3 | 1 << ec.DOCKS
        for n in (ec.ARMORY, ec.WAREHOUSE, ec.EXPANSION, ec.STABLE, ec.PRESS, ec.CHURCH): r[n >> 3] |= 1 << (n & 7)
        r[ec.R_WAREHOUSES] = 2
        trades = (ec.FARMER, ec.FISHERMAN, ec.STATESMAN, ec.CARPENTER, ec.LUMBERJACK, ec.GUNSMITH, ec.BLACKSMITH, ec.PREACHER)
        while c.pop() < people: c.join(trades[c.pop() % 8], g.free(k))
        for i in sorted(range(c.pop()), key=lambda i: c.spec(i) != ec.STATESMAN)[:3 if people > 6 else 2]:      # (they ring the bells)
            c.leave_field(i)
            r[ec.R_FOLK + 2 * i] = ec.STATESMAN
        left = {ec.CARPENTER: 1, ec.PREACHER: 1}
        for i in range(c.pop()):                        # those without a field
            if c.job(i) == ec.IDLE:
                job = next((j for j, n in left.items() if n), None)
                if job: r[ec.R_FOLK + 2 * i] = job; left[job] -= 1
        for good, n in ((ec.FOOD, 150), (ec.LUMBER, 100), (ec.ORE, 50), (ec.HORSES, 100), (ec.TOOLS, 100), (ec.MUSKETS, 150)): ec.put16(r, ec.R_GOODS + 2 * good, n)
        ec.put16(r, ec.R_BELLS, sons * ec.u16(r, ec.R_BELLS_CAP) // 100)
        r[ec.R_STATUS] = r[ec.R_STATUS] & ~3 | (ec.ST_MAJORITY if sons >= 50 else 0)
        g.cols[k][3] = c.pop()

    def unit(self, kind, x, y, spec=28, nation=0, flag=0):
        g = self.g
        i = g.new_unit(kind, x, y, spec) - 1
        g.units[i][3], g.flag[i] = nation, flag
        g.moves[i] = g.full_moves(i)
        return i

    def push(self):
        """the reference's state into the C game"""
        g, a, v, n = self.g, self.arr, self.val, len(self.g.units)
        v('nu').value, v('turn').value, v('rng', ctypes.c_uint16).value = n, g.turn, g.rng
        a('setup', 66)[0], a('setup', 66)[1] = g.hard, g.realm
        for i, u in enumerate(g.units):
            for name, x in zip(('ux', 'uy', 'utype', 'unation', 'uhx', 'uhy', 'uspec', 'umoves', 'uboard', 'uflag', 'uwork'), (*u, *g.home[i], g.spec[i], g.moves[i], g.board[i], g.flag[i], g.work[i])): a(name, 200)[i] = x
        for k, c in enumerate(g.cols): a('cnation', 64)[k], a('cpop', 64)[k] = c[2], c[3]
        a('seen_bits', 522)[:] = g.seen
        a('page', 8192)[:len(g.recs) * ec.SIZE] = b''.join(map(bytes, g.recs))
        a('cause', 7)[:] = [g.rebellion, g.going, g.levy] + g.force
        a('aid', 7)[:] = [g.ally, g.hirer] + g.aid + [g.plots]
        v('gold', ctypes.c_uint32).value, v('tax').value, v('rebels').value, v('liberty', ctypes.c_int16).value = g.gold, g.tax, g.rebels, g.liberty
        if not g.events: v('ev_count').value = v('ev_kind').value = 0
        v('cuts_seen', ctypes.c_uint16).value, v('cuts_due', ctypes.c_uint16).value = g.cuts, g.due
        v('sel').value = 255 if g.sel is None else g.sel
        v('curx').value, v('cury').value = g.cur

    def same(self, where): assert not self.differs(where), where

    def calm(self, keys):
        """the keys, and an answer to whatever is asked"""
        for k in keys:
            self.key(k)
            for _ in range(60):
                g = self.g
                if not (g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.visit or g.fight == 2): break
                self.key('enter' if g.asked else 'b')
            self.same(f'after {k}')

    def select(self, i):
        for _ in range(200):
            if self.g.sel == i: return True
            self.calm(['space'])
        return False

    def save(self):
        """as from the menu, into the first slot: the file"""
        g = self.g
        g.sel, g.due = 255, 0
        if self.first is None: g.select_next()
        else: g.sel, g.flag[self.first] = self.first, 0
        if g.sel != 255: g.cur = list(g.units[g.sel][:2])
        self.push()
        self.c.center_on(*g.cur) if hasattr(self.c, 'center_on') else None
        self.same('before the game is saved')
        self.c.open_disk()
        self.val('disk_pick').value = 1
        self.c.disk_key(ctypes.c_uint16(pc.KEYS['b']))
        assert self.val('disk_said').value == 1, 'it was not saved'
        self.val('disk').value = 0
        n = self.arr('file_len', 5, ctypes.c_int)[0]
        return bytes(self.arr('files', 200000)[:n])


def settle(s, sons, soldiers, guns):
    """towns, people and an army"""
    g = s.g
    g.seen[:] = bytes([255] * len(g.seen))
    for i in range(3): g.lose_unit(i)               # (the ship on her first voyage)
    for k, n in PEOPLE.items():
        s.town(k, n, sons)
        x, y = g.cols[k][:2]
        for i in range(soldiers): s.unit(cb.DRAGOON if i & 1 else cb.SOLDIER, x, y, cb.VETERAN, flag=0 if i & 1 else cb.FORT)
        for _ in range(guns): s.unit(cb.ARTILLERY, x, y, flag=cb.FORT)
    g.gold, g.tax, g.rebels = 5000, 30, sons
    g.cuts = 0x1FFF & ~(1 << woodcuts.FREEDOM)      # (no pictures of first meetings)
    g.cur = list(g.cols[13][:2])


def before(lib):
    """1776: most people are for independence, there are soldiers and guns in every town, and the King's army is small"""
    s = Stage(lib, 461)
    settle(s, 70, 2, 1)
    s.g.force = [12, 4, 4, 4]
    s.push()
    return s


def declared(s):
    g = s.g
    s.push(); s.same('before the war')
    assert g.ready()
    s.calm(['l', 't', 'x', 'b'])
    assert g.rebellion == R.WAR


def land_beside(g, k):
    x, y = g.cols[k][:2]
    return [(x + dx, y + dy) for dx, dy in mv.DIRS if g.beach(x + dx, y + dy) and not any(u[:2] == [x + dx, y + dy] for u in g.units)]


def king_goes(g):
    for i, u in enumerate(g.units):
        if u[3] == R.KING: g.lose_unit(i)


def nearly_won(lib):
    """two of the King's regulars are left, beside Philadelphia or whatever town it is; nobody is to come"""
    s = before(lib)
    declared(s)
    g = s.g
    king_goes(g)
    g.force, g.levy, g.events = [0, 0, 0, 0], 1, []
    for k, c in enumerate(g.cols):
        if c[2] == 0: g.recs[k][ec.R_STATUS] |= R.RISEN          # (no loyalists rise)
    k = max((k for k, c in enumerate(g.cols) if c[2] == 0), key=lambda k: len(land_beside(g, k)))
    for x, y in land_beside(g, k)[:2]: s.unit(R.REGULAR, x, y, nation=R.KING)
    s.first = min([s.unit(R.CONT_CAVALRY, *g.cols[k][:2], cb.VETERAN) for _ in range(4)])
    for i, u in enumerate(g.units): g.moves[i] = g.full_moves(i)
    g.cur = list(g.cols[k][:2])
    s.push()
    return s


def nearly_lost(lib):
    """the King holds every port but one, and his army stands before that"""
    s = before(lib)
    declared(s)
    g = s.g
    king_goes(g)
    ports = [k for k, c in enumerate(g.cols) if c[2] == 0]
    last = max(ports, key=lambda k: len(land_beside(g, k)))
    for k in ports:
        for i, u in enumerate(g.units):
            if u[3] == 0 and u[:2] == g.cols[k][:2] and (k != last or u[2] != cb.SOLDIER): g.lose_unit(i)
        if k != last:
            g.cols[k][2] = R.KING
            s.unit(R.REGULAR, *g.cols[k][:2], nation=R.KING, flag=cb.FORT)
    for i, u in enumerate(g.units):
        if u[3] == 0 and u[:2] != g.cols[last][:2]: g.lose_unit(i)
    for x, y in land_beside(g, last)[:3]:
        s.unit(R.CAVALRY, x, y, nation=R.KING)
        s.unit(cb.ARTILLERY, x, y, nation=R.KING)
    g.recs[last][0] &= ~7
    g.force, g.levy, g.aid, g.events = [6, 2, 2, 2], 2, [0] * 4, []
    g.cur = list(g.cols[last][:2])
    s.push()
    return s


def retires(lib):
    """the spring of 1799, in peace"""
    s = Stage(lib, 507)
    settle(s, 40, 1, 1)
    s.push()
    return s


def too_late(lib):
    """the spring of 1849: the war has gone on too long"""
    s = before(lib)
    declared(s)
    g = s.g
    g.turn, g.force, g.events = R.WAR_ENDS - 1, [20, 6, 6, 4], []
    s.push()
    return s


def almost_half(lib):
    """1770: nearly half are for independence, and more each turn"""
    s = Stage(lib, 449)
    settle(s, 47, 2, 1)
    s.g.force = [16, 6, 5, 4]
    s.push()
    return s


def win(s, turns=12):
    g = s.g
    for _ in range(turns):
        for i, u in sorted(enumerate(g.units), key=lambda x: x[0] < (s.first or 0)):
            if g.rebellion != R.WAR: break
            if u[3] != 0 or g.moves[i] < 3 or cb.ATT[u[2]] < 2 or g.flag[i] & 1: continue
            d = next((d for d in range(8) if g.can_attack(i, d) and any(w[3] == R.KING and w[:2] == [u[0] + mv.DIRS[d][0], u[1] + mv.DIRS[d][1]] for w in g.units)), None)
            if d is not None and s.select(i): s.calm([KEY[d], 'x', 'b'])
        s.calm(['t'])
        if g.rebellion != R.WAR: return
    raise AssertionError(f'not won in {turns} turns')


def wait(turns):
    def run(s):
        for _ in range(turns):
            if s.g.turn > s.g.last_turn: break
            s.calm(['t'])
    return run


def half(s):
    for _ in range(30):
        if s.g.ready(): return
        s.calm(['t'])


SETS = {'war': ((before, lambda s: declared(s)), (nearly_won, win), (nearly_lost, wait(12))), 'other': ((almost_half, half), (retires, wait(3)), (too_late, wait(3)))}


def main(folder):
    with tempfile.TemporaryDirectory(prefix='colon_end_') as tmp:
        lib, n = pc.build(tmp), 0
        def copy():
            nonlocal n
            n += 1
            p = Path(tmp) / f'end{n}.so'
            p.write_bytes(lib.read_bytes())
            return p
        for name, games in SETS.items():
            (Path(folder) / name).mkdir(parents=True, exist_ok=True)
            for slot, (make, play) in enumerate(games, 1):
                s = make(copy())
                data = s.save()
                # a new copy of the program, which knows nothing but the file
                s.c = ctypes.CDLL(str(copy()))
                page = (pc.DATA / 'colonies.bin').read_bytes()
                s.arr('page', 8192)[:len(page)] = page
                s.c.congress_start(); s.c.start_game(); s.c.natives_start()
                s.arr('files', 200000)[:len(data)], s.arr('file_len', 5, ctypes.c_int)[0] = data, len(data)
                s.c.open_disk()
                s.val('disk_pick').value = pc.SLOTS + 1
                s.c.disk_key(ctypes.c_uint16(pc.KEYS['b']))
                assert s.val('disk').value == 0, 'it was not loaded'
                s.same(f'{make.__name__}, loaded')
                was = s.g.turn
                play(s)
                g = s.g
                (Path(folder) / name / f'colony{slot}.sav').write_bytes(data)
                print(f'{name}/colony{slot}.sav: {make.__name__}, turn {was}; played to turn {g.turn}: war {g.rebellion}, going {g.going}, {"over" if g.turn > g.last_turn else "not over"}, {g.rebels}% rebels, score {g.score()}')


if __name__ == '__main__': main(sys.argv[1])
