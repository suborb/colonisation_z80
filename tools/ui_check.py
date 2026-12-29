#!/usr/bin/env python3
"""The front end (src/ui.c) on this computer: a random game on the C game and the reference side by side, the C game played by the Next's own keys and by a mouse, the reference given what that ought to mean.
The whole state is compared after each.  It cannot see the paging, nor the arrow and the bar (tools/game_check.py presses the same keys on the emulated Next).
Usage: ui_check.py [first seed] [last seed] [events]"""
import ctypes, random, re, shutil, sys, tempfile
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import play_check, economy as ec, pioneers
from game_ref import mv

CODE = {'LEFT': 1, 'RIGHT': 2, 'UP': 3, 'DOWN': 4, 'ENTER': 13, 'SPACE': 32, 'caps+1': 27, 'caps+o': ord('O'), 'sym+3': ord('3') | 128}
NAME = {v: k for k, v in play_check.game_ref.KEY_DIR.items()}
NO_SPOT, A_PERSON, A_FIELD, A_SHOP, A_GOOD, THE_SHIP, THE_ITEM, THE_TOWN, AN_OUTSIDER, THE_GATE, THE_LINE, A_HOLD = range(12)
PEOPLE, PORT, STORE = 128, 144, 163                       # where the strips of the town's screen begin (src/colony.c)
BAR = 16


GOLD, PORTRAIT, GOODS = 4, *(int(re.search(rf'#define ART_{n} (\d+)', ''.join(f.read_text() for d in ('src', 'build/zxn/data') for f in (play_check.ROOT / d).glob('*.h')))[1]) for n in ('PORTRAIT', 'GOODS'))


class Player(play_check.Both):
    def __init__(self, lib, seed):
        super().__init__(lib, seed)
        self.seen = Counter()
        self.g.cuts = self.val('cuts_seen', ctypes.c_uint16).value = 0x1FFF         # (woodcut() shows them)
        self.frame()
        self.frame()

    def frame(self):
        self.c.ui_frame()

    def tap(self, code):
        self.val('the_key').value = code
        self.frame()
        self.val('the_key').value = 0
        self.frame()

    def button(self, b, *at):
        if at: self.val('px').value, self.val('py').value = at[0], at[1] + BAR
        self.val('mouse_b').value = b
        self.frame()

    def click(self, x, y, frames=1, b=1):
        for _ in range(frames): self.button(b, x, y)
        self.button(0)

    def drag(self, a, b):
        self.button(1, *a)
        self.button(1, *b)
        self.button(0)

    def ref(self, *keys):
        for k in keys: self.g.key(k)

    def command(self, k):
        """by the key that gives it"""
        name = self.g.keyboard(k)
        if name is None: return False
        self.seen[name] += 1
        self.g.key(k)
        self.tap(CODE.get(name) or ord(name))
        return True

    # --- lists
    def gold(self): return self.val('gold_top').value, self.val('gold_end').value

    def bar(self, word):
        """a click on a button of the bar"""
        self.frame()                                    # (it is drawn a frame after the screen)
        text = bytes(self.arr('bar', 64, ctypes.c_char)).split(b'\0')[0].decode()
        at = f'|{text}|'.index(f'|{word}|')
        self.click(self.rnd.randrange(4 * at, 4 * (at + len(word))), self.rnd.randrange(-16, 0))

    def pick_row(self):
        g, r = self.g, self.rnd
        row = r.randrange(24)
        first = self.gold()
        n = steps = 0
        if first[0] != 255:
            if r.random() < .8: row = None
            rows = [first]
            for _ in range(80):                         # what the arrows do there: all the way round
                self.tap(CODE['DOWN'])
                if self.gold() == first: break
                rows.append(self.gold())
            else: return                                # (a list that rolls)
            if len({a for a, _ in rows}) < len(rows): return
            if row is None: row = r.randint(*r.choice(rows))
            n = next((i for i, (a, b) in enumerate(rows) if a <= row <= b), None)
        self.click(r.randrange(256), row * 8 + r.randrange(8))
        self.seen['no such line' if n is None else 'a line'] += 1
        if n is not None: self.ref(*['x'] * n, 'b')

    # --- a town
    def spot(self, x, y):
        self.val('px').value, self.val('py').value = x, y + BAR
        return self.c.town_spot(0), self.val('spot').value

    def send(self, job):
        c = self.g.colony(self.g.open)
        def job_now(): return c.r[ec.R_FOLK + 2 * self.g.csel]
        was, sure = bytearray(self.g.recs[self.g.open]), self.g.sure
        for _ in range(12):
            if job_now() == job: return
            self.ref('t')
        self.g.recs[self.g.open][:], self.g.sure = was, sure     # (there is no room for him: he stays)

    def fill(self):
        """a town with a full warehouse, people outside the gate and ships in port, in both games"""
        g, r, k = self.g, self.rnd, self.g.open
        rec, x, y = g.recs[k], *g.cols[k][:2]
        for n in (ec.MUSKETS, ec.HORSES, ec.TOOLS, 0, 5): ec.put16(rec, ec.R_GOODS + 2 * n, r.choice((0, 49, 50, 60, 99, 100, 130, 250)))
        if r.random() < .5: rec[ec.CHURCH >> 3] |= 1 << (ec.CHURCH & 7)
        self.arr('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = list(rec)
        self.c.load_colony(k)
        for kind in [r.choice((0, 0, 1, 2, 2, 3, 4, 5, 11)) for _ in range(r.randrange(8))] + [r.choice((12, 13, 14, 15, 18)) for _ in range(r.randrange(4))]:
            i = g.new_unit(kind, x, y, r.choice((19, 19, 3, 20, 24, 27)))
            assert i == (self.c.new_unit(kind, x, y, g.spec[i - 1]) & 255 if i else 0)
            if i and kind == 2: g.work[i - 1] = self.arr('uwork', 256)[i - 1] = r.randrange(5) << 4
            if i and kind > 11:
                for _ in range(r.randrange(3)):
                    if g.free_holds(i - 1):
                        good, tons = r.randrange(16), r.choice((20, 100))
                        g.stow(i - 1, good, tons); self.c.stow(i - 1, good, tons)
        self.ref('s'); g.sure = 0
        self.tap(ord('s'))

    def town(self):
        """a click, or somebody or something carried from one place to another"""
        g, r = self.g, self.rnd
        def place():
            if r.random() < .4: return r.randrange(48), r.randrange(16, 64)
            if r.random() < .8: return r.choice(((r.randrange(160), PEOPLE), (r.randrange(160, 256), PEOPLE), (r.randrange(160, 210), PEOPLE), (r.randrange(30), PEOPLE), (r.randrange(88), PORT), (r.randrange(88, 150), PORT), (r.randrange(256), STORE), (8 * 16 + r.choice((0, 6, 6, 7, 7)) * 16 + 5, STORE)))
            return r.randrange(256), r.randrange(192)
        a = place()
        b = place() if r.random() < .6 else a
        (what, who), (to, there) = self.spot(*a), self.spot(*b)
        if THE_ITEM in (what, to): return               # (item())
        rec, pop, chosen = g.recs[g.open], g.cols[g.open][3], what == A_PERSON and who != g.csel
        where = lambda i: next((NAME[d] for d in range(8) if rec[ec.R_FIELD + d] == i), None)
        had = self.val('outsider').value
        if what == A_PERSON and (chosen or had != 255) or what == AN_OUTSIDER and who != had or what == THE_SHIP and who != g.ship or what == A_GOOD and (who != g.good or had != 254): g.sure = 0
        self.drag(a, b)
        if what == A_PERSON: self.ref(*['space'] * ((who - g.csel) % pop))
        if what == A_GOOD: self.ref(*['g'] * ((who - g.good) % 16))
        if what == THE_SHIP: g.ship = who
        did = None
        if (what, who) == (to, there):
            if what == A_FIELD: did = 'field', self.ref(NAME[who])
            elif what == A_SHOP: did = 'shop', self.send(who)
            elif what == THE_SHIP: did = 'a ship', None
            elif what == A_PERSON and not chosen and had == 255 and where(who): did = 'next crop', self.ref(where(who))
        elif what == A_PERSON:
            if to == A_FIELD: did = 'carried to a field', self.ref(NAME[there])
            elif to == A_SHOP: did = 'carried to a shop', self.send(there)
            elif to == A_PERSON and not where(there): did = 'carried to somebody', self.send(rec[ec.R_FOLK + 2 * there])
            elif to in (THE_TOWN, THE_GATE, AN_OUTSIDER): did = 'carried out', self.ref('o')
        elif what == AN_OUTSIDER:
            if to == A_GOOD: did = 'gear back', g.by_hand('back', who)
            elif to in (THE_SHIP, A_HOLD): did = 'waits for a ship', g.by_hand('wait', who)
            elif to == A_SHOP and there == 16 and g.units[who][2] != 3: did = 'blessed', g.by_hand('bless', who)
            elif to in (A_FIELD, A_SHOP, A_PERSON, THE_LINE, THE_TOWN):
                g.by_hand('settle', who)
                did = 'comes in' if g.cols[g.open][3] > pop else 'stays out', None
                if did[0] == 'comes in':
                    if to == A_FIELD and rec[ec.R_FIELD + there] == 255: did = 'comes in to a field', self.ref(NAME[there])
                    elif to == A_SHOP: did = 'comes in to a shop', self.send(there)
        elif what == A_GOOD and to in (AN_OUTSIDER, A_PERSON):
            was = len(g.outside(g.open)), g.units[there][2] if to == AN_OUTSIDER else 0
            g.by_hand('take' if to == AN_OUTSIDER else 'equip', there, who)
            did = ('equipped' if to == AN_OUTSIDER else 'leaves equipped') if was != (len(g.outside(g.open)), g.units[there][2] if to == AN_OUTSIDER else 0) else 'no gear', None
        elif what == A_GOOD and to in (THE_SHIP, A_HOLD):
            if to == THE_SHIP: g.ship = there
            did = 'loaded', self.ref('l')
        elif what == A_HOLD and to == A_GOOD:
            if who != 255: did = 'a hold unloaded', g.by_hand('empty', who)
        elif what == THE_SHIP and to == A_GOOD: did = 'unloaded', self.ref('u')
        self.seen['in a town: ' + (did[0] if did else 'nothing')] += 1

    def pictures(self):
        """the hand finds things where they are drawn: every person, building, good and hold on the screen is clicked, and must then be the one that is marked"""
        g, c, val = self.g, self.c, self.val
        art = self.arr('art_tab', 5 * 255)
        def draw():
            val('ndrawn', ctypes.c_int).value = 0
            c.redraw_town()
            return [tuple(self.arr('drawn', 4096 * 5, ctypes.c_int)[5 * i:5 * i + 5]) for i in range(val('ndrawn', ctypes.c_int).value)]
        was = val('csel').value, val('cur_good').value
        val('outsider').value = 255
        rec, all_ = g.recs[g.open], draw()
        first, building = len(self.seen), None
        for kind, x, y, n, w in all_:
            if kind: continue
            h = art[5 * n + 4]
            if PORTRAIT <= n < PORTRAIT + 28:
                what, who = self.spot(x if y == PEOPLE else x + 1, y + 4)               # (they may stand close)
                if y == PEOPLE and x > 160:
                    assert what == AN_OUTSIDER and g.units[who][2] == 0, f'nobody is found outside at {x}'
                    self.seen['found: one outside'] += 1
                    continue
                assert what == A_PERSON, f'nobody is found at {x}, {y}, where one is drawn'
                val('csel').value = who
                marks = [(m[1] * 16 + 1, m[2] * 16) if m[0] == 1 else (m[1], m[2] - (14 if m[4] == 9 else 15)) for m in draw() if m[3] == GOLD and (m[0] == 1 or m[0] == 2 and m[4] in (9, 10))]
                assert (x, y) in marks and len(marks) == 1 + (rec[ec.R_FOLK + 2 * who] != ec.IDLE) and sum(m[1] == PEOPLE for m in marks) == 1, f'the one at {x}, {y} was clicked, and {marks} marked'
                if building and y != PEOPLE: building[1].add(rec[ec.R_FOLK + 2 * who])
                self.seen['found: a person'] += 1
            elif GOODS <= n < GOODS + 16 and y >= STORE:
                for dx, dy in ((0, 0), (15, 0), (0, 26), (15, 26)):
                    assert self.spot(x - 2 + dx, y + dy) == (A_GOOD, n - GOODS), f'good {n - GOODS} is not found where it is drawn'
                self.seen['found: a good'] += 1
            elif GOODS <= n < GOODS + 16: assert self.spot(x + 1, y + 1)[0] == A_HOLD and g.holds[self.val('spot').value][1] == n - GOODS, 'the hold is not found where it is drawn'
            elif x >= 64 and (x, y) != (64, 16):
                if building and building[1]: assert building[1] == {building[0]}, building
                what, job = self.spot(x + w - 1, y)         # (its top right corner: nobody stands there)
                building = (job, set()) if what == A_SHOP else None
                if what == A_SHOP: self.seen['found: a building'] += 1
        for i in g.outside(g.open):
            assert any(self.spot(x, PEOPLE + 5) == (AN_OUTSIDER, i) for x in range(160, 256)), f'unit {i} outside is not to be found'
        for i in g.ships_at(*g.cols[g.open][:2]):
            val('cur_ship').value = i
            assert any(self.spot(x, PORT + 5) == (THE_SHIP, i) for x in range(88)), f'ship {i} is not to be found'
        val('cur_ship').value = g.ship
        val('csel').value, val('cur_good').value = was
        g.sure = 0

    def buy(self):
        """the dialog: what it asks, and that only its last line pays"""
        g, r = self.g, self.rnd
        cost = g.buy_cost()
        if r.random() < .5: g.gold = self.val('gold', ctypes.c_uint32).value = r.choice((cost, max(0, cost - 1), cost + 1, 70000))
        had = g.gold
        ctypes.memset(self.arr('small', 24 * 65, ctypes.c_char), 0, 24 * 65)
        self.tap(ord('b')) if r.random() < .5 else self.bar('Buy')
        lines = [bytes(self.arr('small', 24 * 65, ctypes.c_char)).decode('latin1')[65 * n + 11:65 * n + 35] for n in range(5)]
        assert ('Cost to finish' in lines[1]) == bool(cost), f'cost {cost}, dialog {lines}'
        if not cost: return
        g.sure = 0
        assert lines[1].split()[-1] == str(cost) and lines[2].split()[-1] == str(min(had, 60000)), (lines, cost, had)
        yes, how = r.random() < .6, r.random()
        if how < .4: self.click(100, (4 if yes and had >= cost else 3) * 8 + 4)
        elif how < .8:
            if not yes: self.tap(r.choice((3, 4))) if had >= cost else None
            self.tap(13)
        else: yes = self.tap(27)
        if yes: self.ref('$')
        self.seen['bought' if g.gold != had else 'not bought'] += 1

    def item(self):
        """the menu of buildings: a line of it"""
        g, r = self.g, self.rnd
        c = g.colony(g.open)
        items, was = [c.r[ec.R_ITEM]], c.r[ec.R_ITEM]
        while True:
            c.order_build()
            if c.r[ec.R_ITEM] in items: break
            items.append(c.r[ec.R_ITEM])
        c.r[ec.R_ITEM] = was
        n = r.randrange(len(items))
        g.sure = 0
        if n >= 21: return
        self.tap(ord('c')) if r.random() < .5 else self.click(20, 120)
        self.click(100, 8 * n + 3)
        self.ref(*['b'] * n)
        self.seen['built from the menu'] += 1



# --- the rest of the player: Europe and the map
def europe(p):
    g, r = p.g, p.rnd
    size, rows = 26, 9
    if r.random() < .5:                                 # a line of the docks' list
        top = p.val('shop_top').value
        n = top + r.randrange(rows)
        p.click(r.randrange(256), (n - top + 2) * 8 + r.randrange(8))
        if n == g.entry: p.ref('b')
        else: p.ref(*['x'] * ((n - g.entry) % size))
        p.seen['Europe: a line'] += 1
        return
    good = r.randrange(16)
    a, b = (good % 8 * 32 + r.randrange(32), (168 if good > 7 else 145) + r.randrange(23)), (r.randrange(136, 256), r.randrange(118, 145))
    what = r.choice(('buy', 'sell', 'ship', 'good'))
    if what in ('buy', 'good'): p.ref(*['d'] * ((good - g.good) % 16))
    if what == 'buy': p.drag(a, b); p.ref('l')
    elif what == 'sell': p.drag(b, a); p.ref('u')
    elif what == 'ship': p.click(*b); p.ref('space')
    else: p.click(*a)
    p.seen['Europe: ' + what] += 1


def other_keys(p):
    """the keys that no single command stands for"""
    g, r = p.g, p.rnd
    if g.in_europe:
        k, to = r.choice((('r', 0), ('p', 3), ('t', 9)))
        p.tap(ord(k)); p.ref(*['x'] * ((to - g.entry) % 26))
    else:
        k = r.choice(('LEFT', 'UP'))
        p.tap(CODE[k])
        if k == 'LEFT': p.ref(*['space'] * (g.cols[g.open][3] - 1))
        else: p.ref(*['g'] * 15)
        g.sure = 0
    p.seen['key ' + k] += 1


def leaves(p):
    """a report or the Colonizopedia: opened, leafed through at random and left; nothing in the game may change by it (the comparison after this)"""
    r, leaf = p.rnd, p.val('leaf')
    if r.random() < .6: p.tap(ord(r.choice('245679')) | 128); assert leaf.value, 'no report'
    else:
        p.bar('Pedia')
        for _ in range(n := r.randrange(7)): p.tap(CODE['DOWN'])
        p.tap(13); assert leaf.value, f'no list {n}'
    for _ in range(r.randrange(25)):
        if not leaf.value: break
        if r.random() < .6: p.tap(r.choice((1, 2, 3, 4, 13, 13, 32)))
        else: p.click(r.randrange(256), r.randrange(-16, 192))
        p.seen['leafed'] += 1
    for _ in range(4):
        if leaf.value: p.tap(27)
    assert not leaf.value, 'the way back is not to be found'


def map_mouse(p):
    g, r = p.g, p.rnd
    vx, vy = p.val('vx').value, p.val('vy').value
    ours = [u[:2] for u in g.units if u[3] == 0 and 0 <= u[0] - vx < 16 and 0 <= u[1] - vy < 11]
    towns = [c[:2] for c in g.cols if 0 <= c[0] - vx < 16 and 0 <= c[1] - vy < 11]
    u = g.units[g.sel] if g.sel != 255 else None
    beside = [[u[0] + dx, u[1] + dy] for dx, dy in mv.DIRS] if u else []
    x, y = r.choice(r.choice([a for a in (ours, towns, beside) if a] or [[[vx + r.randrange(16), vy + r.randrange(11)]]])) if r.random() < .8 else [vx + r.randrange(16), vy + r.randrange(11)]
    if not (0 <= x - vx < 16 and 0 <= y - vy < 11): return
    at = (x - vx) * 16 + r.randrange(16), (y - vy) * 16 + r.randrange(16)
    inner = [min(max(x, 1), mv.W - 2), min(max(y, 1), mv.H - 2)]
    kind = r.random()
    if kind < .15:                                      # the right button: what is there?
        p.click(*at, b=2)
        g.sel, g.cur, what = 255, inner, 'look'
    elif kind < .4:                                     # held: go there
        p.click(*at, frames=40)
        what = 'hold'
        if u and not g.board[g.sel]:
            g.aim, g.sel, g.cur = g.sel, 255, inner
            p.ref('b')
            what = 'go there'
    else:
        p.click(*at)
        town = g.town_at(x, y)
        if u and g.moves[g.sel] and [x, y] in beside:
            p.ref(NAME[beside.index([x, y])])
            what = 'a step'
        elif town is not None and g.cols[town][2] == 0:
            g.sel, g.cur = 255, [x, y]
            p.ref('enter')
            what = 'open a town'
        elif [x, y] in ours:
            what = 'a unit'
            was, g.cur, g.sel = g.sel if u and u[:2] == [x, y] else 255, [x, y], 255
            if was == 255: p.ref('u')
            if g.sel == 255:
                n = len(g.units)
                i = next(i % n for i in range((was if was != 255 else n - 1) + 1, 3 * n) if g.units[i % n][3] == 0 and g.units[i % n][:2] == [x, y])
                g.flag[i] &= ~(g.PASSED | pioneers.PLOW | pioneers.ROAD)
                g.sel = i
        else:
            what = 'the view'
            if not u: g.cur = inner
    p.seen['map: ' + what] += 1


def menus(p):
    """an order from the pulled down menus: the same as its key"""
    g, r = p.g, p.rnd
    word, first = r.choice((('Game', 'Save or load'), ('View', 'Move pieces'), ('Reports', 'Terrain information'), ('Pedia', 'Cargo Types'), ('Trade', 'Begin a route')))      # each menu has its own lines, below its word
    p.bar(word)
    text = bytes(p.arr('bar', 64, ctypes.c_char)).split(b'\0')[0].decode()
    at = f'|{text}|'.index(f'|{word}|')
    line = bytes(p.arr('small', 65, ctypes.c_char)).decode('latin1')[at:at + 24]
    assert line[1:].startswith(first), f'the menu {word} begins with {line!r}'
    p.tap(27)
    p.seen['menu ' + word] += 1
    p.bar('Orders') if r.random() < .5 else p.tap(ord('o') | 128)
    lines = [bytes(p.arr('small', 24 * 65, ctypes.c_char)).decode('latin1')[65 * n + 10:65 * n + 34] for n in range(22)]
    want = dict(Wait='space', Fortify='u')
    n = next((n for n, l in enumerate(lines) for w in want if l[1:].startswith(w)), None)
    pick = [n for n, l in enumerate(lines) if any(l[1:].startswith(w) for w in want)]
    if not pick:
        p.tap(27)
        return
    n = r.choice(pick)
    if r.random() < .5: p.click(100, 8 * n + 4)
    else:
        for _ in range(n): p.tap(4)
        p.tap(13)
    p.ref(next(k for w, k in want.items() if lines[n][1:].startswith(w)))
    p.seen['menu: ' + lines[n][1:9]] += 1


def woodcut(p):
    """one or two come up over whatever there is; a key or a click takes each away, and nothing else happens"""
    g, r = p.g, p.rnd
    which = r.sample(range(13), r.randint(1, 2))
    due = p.val('cuts_due', ctypes.c_uint16)
    p.val('cuts_seen', ctypes.c_uint16).value &= ~sum(1 << n for n in which)
    for n in which: p.c.cut(n)
    assert due.value == sum(1 << n for n in which)
    p.frame()
    for n in sorted(which):
        assert not due.value >> n & 1, f'woodcut {n} is still due'
        p.button(0)
        p.tap(r.choice((13, 27, ord('t'), ord('b')))) if r.random() < .5 else p.click(r.randrange(256), r.randrange(192))
        p.frame()
    assert not due.value
    if g.open is not None and not g.claim: g.sure = 0                   # (the town is drawn again: a question on it is forgotten)
    p.seen['woodcuts'] += 1


def far_map(p):
    """the zoomed out map, the hidden terrain and the list of towns: back, or a look somewhere"""
    g, r = p.g, p.rnd
    v = lambda n: p.val(n).value
    was, what = (v('vx'), v('vy'), v('curx'), v('cury')), r.randrange(3)
    if what == 0:
        p.tap(ord('h'))
        p.tap(r.choice((13, 27, ord('t')))) if r.random() < .5 else p.click(r.randrange(256), r.randrange(192))
    elif what == 1:
        p.tap(ord('x'))
        size, wide, high, left, top = 8, 32, 22, 0, 0
        for _ in range(r.randrange(3)):
            p.tap(ord('x'))
            size, wide, high, left, top = {8: (4, 58, 44, 12, 0)}.get(size, (2, 58, 72, 70, 16))
        for _ in range(r.randrange(4)): p.tap(r.choice((1, 2, 3, 4)))
        if r.random() < .5: p.tap(r.choice((13, 27)))
        else:
            p.click(left + r.randrange(wide * size), top + r.randrange(high * size))
            was = None
    else:
        p.bar('View')
        lines = [bytes(p.arr('small', 24 * 65, ctypes.c_char)).decode('latin1')[65 * n + 5:65 * n + 29] for n in range(22)]
        n = next(n for n, l in enumerate(lines) if l[1:].startswith('Find a town'))
        p.click(40, 8 * n + 4)
        lines = [bytes(p.arr('small', 24 * 65, ctypes.c_char)).decode('latin1')[65 * n + 5:65 * n + 29] for n in range(22)]
        assert lines[0].startswith(' Where the heck is'), lines[0]
        ours = [i for i, c in enumerate(g.cols) if c[2] == 0]
        if not ours or r.random() < .2: p.tap(27)
        else:
            n = r.randrange(min(len(ours), 19))
            if r.random() < .5: p.click(40, 8 * (n + 1) + 4)
            else:
                for _ in range(n): p.tap(4)
                p.tap(13)
            c = g.cols[ours[n]]
            assert 0 <= c[0] - v('vx') < 16 and 0 <= c[1] - v('vy') < 11, 'the town is not in the view'
            if g.sel == 255: g.cur = c[:2]
            was = None
    if was: assert was == (v('vx'), v('vy'), v('curx'), v('cury')), 'the view has moved'
    p.seen[f'far map {what}'] += 1


def play(a):
    lib, seed, count = a
    copy = f'{lib}.{seed}.so'
    shutil.copy(lib, copy)
    p = Player(copy, seed)
    g, r = p.g, p.rnd
    for n in range(count):
        asks = g.asked or g.choosing or g.declaring or g.sailing or g.plea or g.visit or g.fight or g.talk or g.envoy or g.claim or g.barter or g.rumor or g.disk or g.orders
        calm = not asks and g.turn <= g.last_turn and not g.scoring and not g.in_congress and g.aim == 255
        what, before = '', Counter(p.seen)
        if calm and r.random() < .04: p.gift(); p.frame(); g.look(); p.c.look()
        try:
            if not g.title and r.random() < .02: what = 'woodcut'; woodcut(p)
            elif r.random() < (.2 if g.open is not None else .5):
                what = 'command ' + (k := r.choice('wedcxzaq' + 'ttbbbgluspoln' + 'e' * 3 + 'wx') if r.random() < .8 else r.choice(('space', 'enter', 'enter')))
                if k in 'glst' and asks: continue
                p.command(k)
            elif g.asked:
                what, pay = 'tax', r.random() < .5
                p.click(50, 13 * 8 + 4 if pay else 15 * 8 + 4)
                p.ref('enter' if pay else 'b')
            elif asks or g.scoring:
                if g.turn > g.last_turn and not g.rebellion: break
                what = 'row'
                p.pick_row()
            elif not calm: p.command(r.choice(('enter', 'b')))
            elif g.open is not None:
                if g.cols[g.open][2]: p.command('enter')
                elif r.random() < .06: what = 'fill'; p.fill()
                elif r.random() < .1: what = 'item'; p.item()
                elif r.random() < .15: what = 'buy'; p.buy()
                elif r.random() < .1: what = 'pictures'; p.pictures()
                elif r.random() < .1: what = 'keys'; other_keys(p)
                else: what = 'town'; p.town()
            elif g.in_europe:
                what = 'europe'
                other_keys(p) if r.random() < .15 else europe(p)
                assert not g.in_europe or p.val('shop_top').value <= g.entry < p.val('shop_top').value + 9, 'the choice is out of sight'
            elif r.random() < .1: what = 'menus'; menus(p)
            elif r.random() < .1: what = 'leaves'; leaves(p)
            elif r.random() < .1: what = 'far map'; far_map(p)
            else: what = 'map'; map_mouse(p)
        except Exception as e:
            import traceback; traceback.print_exc()
            print(f'seed {seed}, event {n}, {what}'); return False, p.seen
        g.look(); p.c.look()                    # (a screen that is drawn again looks round too)
        now = [k for k in p.seen if p.seen[k] != before[k]]
        if p.differs(f'seed {seed}, event {n}, {what}, {now}'): return False, p.seen
        if p.val('off_screen', ctypes.c_int).value: print(f'seed {seed}, {what}: drawn off the screen'); return False, p.seen
    return True, p.seen


def main(first=1, last=8, count=1500):
    seen, ok = Counter(), True
    with tempfile.TemporaryDirectory(prefix='colon_ui_') as tmp:
        lib = str(play_check.build(tmp))
        with ProcessPoolExecutor(4) as x:
            for good, s in x.map(play, [(lib, s, count) for s in range(first, last + 1)]):
                ok &= good
                seen += s
    print('the front end does what it ought to' if ok else 'FAILED', dict(sorted(seen.items())))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main(*map(int, sys.argv[1:])))
