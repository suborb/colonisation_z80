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
PEOPLE, PORT, STORE = 128, 144, 161                       # where the strips of the town's screen begin (src/colony.c)
BAR = 16
AT = int(re.search(r'NAMES_AT (\d+)', (play_check.DATA / 'saves.h').read_text())[1])      # the player's names, in the page of the regions


def defined(name): return int(re.search(rf'#define {name} (\d+)', ''.join(f.read_text() for d in ('src', 'assets/common') for f in (play_check.ROOT / d).glob('*.h')))[1])
EXPERT = re.findall('"(.*?)"', re.search(r'expert_name\[\] = \{(.*?)\}', (play_check.ROOT / 'assets/common/pedia_tab.h').read_text())[1])
SHOPS = [(9, 1, 17), (37, 2, 16), (3, 3, 15), (35, 2, 13), (21, 3, 11), (24, 3, 10), (27, 3, 9), (32, 3, 12), (39, 3, 14)]          # building, tiers, job (colony.c)
GOLD, TRADE, GOODS = 4, defined('PIC_TRADE'), defined('ART_GOODS')


class Player(play_check.Both):
    def __init__(self, lib, seed):
        super().__init__(lib, seed)
        self.seen = Counter()
        self.g.cuts = self.val('cuts_seen', ctypes.c_uint16).value = 0x1FFF         # (woodcut() shows them)
        self.val('options').value |= 48                     # (no hints and prices, which would take a key: tell() looks at them)
        self.frame()
        self.frame()

    was_open = None

    def frame(self):
        self.left()
        waits = self.val('war_waits').value
        self.c.ui_frame()
        if waits and not self.val('war_waits').value:   # independence was declared, and that has been read: the turn ends
            self.g.war_waits = False
            self.g.key('t')
            self.seen['war'] += 1
        while self.c.tale_due() & 255:                  # (one would take a click: tools/text_check.py looks at them)
            self.c.tale_does(13, 255)
            self.val('hint').value = 0
            self.seen['a box'] += 1

    def left(self):
        """PORT: whoever comes out of a town finds the ship there chosen, or the next who waits for orders"""
        g, k = self.g, self.was_open
        self.was_open = g.open
        if k is None or g.open is not None or g.sel != 255 or self.val('viewing').value or g.busy(): return
        x, y = g.cols[k][:2]
        i = g.ship
        if i < len(g.units) and g.units[i][3] == 0 and g.moves[i] and not g.flag[i] & g.PASSED and tuple(g.units[i][:2]) == (x, y): g.sel, g.cur = i, [x, y]
        else: g.select_next()
        self.seen['out of a town: ' + ('nobody' if g.sel == 255 else 'the ship' if g.sel == i else 'the next')] += 1

    def out(self, aboard=False):
        """the chosen colonist is to leave the town"""
        g = self.g
        c = g.colony(g.open)
        x, y = g.cols[g.open][:2]
        why = g.must_stay(c)
        if why == 3: self.seen['a siege'] += 1
        if not why or not aboard and why == 1 and not any(tuple(u[:2]) == (x, y) and u[3] == 0 and 13 <= u[2] <= 18 for u in g.units):
            n = len(g.outside(g.open))
            g.key('o')
            if aboard and len(g.outside(g.open)) > n:
                who = next(i for i in g.outside(g.open) if i not in self.stood)
                g.by_hand('wait', who)
        elif aboard and c.pop() == 1 and not c.level(0): g.sure = 0
        else: g.sure = 0

    def tap(self, code):
        self.val('the_key').value = code
        self.frame()
        self.val('the_key').value = 0
        self.frame()

    def whole(self):
        """a question of which only the lines that have changed were drawn again: it must look like the whole"""
        if not self.val('question_up').value or self.val('naming').value or self.val('menu').value or self.val('title').value: return
        small = self.arr('small', 24 * 65, ctypes.c_char)
        look = lambda: ([bytes(small)[65 * r:65 * r + 64].rstrip(b'\0').replace(b'\0', b' ').rstrip() for r in range(24)], self.gold())
        was = look()
        if self.val('disk').value: self.c.draw_disk()
        else: self.c.draw_map()
        assert look() == was, [(r, a, b) for r, (a, b) in enumerate(zip(was[0], look()[0])) if a != b] or (was[1], self.gold())
        self.seen['a list again'] += 1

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
        if k == 'o' and self.g.open is not None and not self.g.cols[self.g.open][2] and not self.g.claim: self.out()
        else: self.g.key(k)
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
                if self.rnd.random() < .3: self.whole()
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

    def town(self, at=None):
        """a click, or somebody or something carried from one place to another"""
        g, r = self.g, self.rnd
        def place():
            if r.random() < .4: return r.randrange(72), r.randrange(16, 88)
            if r.random() < .8: return r.choice(((r.randrange(160), PEOPLE), (r.randrange(160, 256), PEOPLE), (r.randrange(160, 210), PEOPLE), (r.randrange(30), PEOPLE), (r.randrange(88), PORT), (r.randrange(88, 150), PORT), (r.randrange(256), STORE), (8 * 16 + r.choice((0, 6, 6, 7, 7)) * 16 + 5, STORE)))
            return r.randrange(256), r.randrange(192)
        a = at or place()
        b = place() if not at and r.random() < .6 else a
        (what, who), (to, there) = self.spot(*a), self.spot(*b)
        if THE_ITEM in (what, to): return               # (item())
        rec, pop, chosen = g.recs[g.open], g.cols[g.open][3], what == A_PERSON and who != g.csel
        where = lambda i: next((NAME[d] for d in range(8) if rec[ec.R_FIELD + d] == i), None)
        had, ship = self.val('outsider').value, g.ship
        if what == A_PERSON and (chosen or had != 255) or what == AN_OUTSIDER and who != had or what == THE_SHIP and who != g.ship or what == A_GOOD and (who != g.good or had != 254): g.sure = 0
        self.drag(a, b)
        if what == A_PERSON: self.ref(*['space'] * ((who - g.csel) % pop))
        if what == A_GOOD: self.ref(*['g'] * ((who - g.good) % 16))
        if what == THE_SHIP: g.ship = who
        if what == NO_SPOT and a[0] < 112 and a[1] < 8: g.sure = 0          # (the town's name)
        did = None
        if (what, who) == (to, there):
            if what == A_FIELD: did = 'field', self.ref(NAME[who])
            elif what == A_SHOP: did = 'shop', self.send(who)
            elif what == THE_SHIP and who != ship: did = 'a ship', None
            elif what == A_PERSON and not chosen and had == 255: did = 'jobs', self.jobs(True)
            elif what == THE_SHIP or what == AN_OUTSIDER and who == had: did = self.stand(who), None
        elif what == A_PERSON:
            if to == A_FIELD: did = 'carried to a field', self.ref(NAME[there])
            elif to == A_SHOP: did = 'carried to a shop', self.send(there)
            elif to == A_PERSON and not where(there): did = 'carried to somebody', self.send(rec[ec.R_FOLK + 2 * there])
            elif to in (THE_TOWN, THE_GATE, AN_OUTSIDER): did = 'carried out', self.out()
            elif to in (THE_SHIP, A_HOLD):
                if to == THE_SHIP: g.ship = there
                self.stood, had = set(g.outside(g.open)), g.sure
                self.out(True)
                did = 'carried aboard' if len(g.outside(g.open)) > len(self.stood) else 'cannot leave', None
        elif what == AN_OUTSIDER:
            if to == A_GOOD: did = 'gear back', g.by_hand('back', who)
            elif to in (THE_SHIP, A_HOLD): did = 'waits for a ship', g.by_hand('wait', who)
            elif to == THE_GATE: did = 'waits no longer', g.by_hand('stay', who)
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
        if not did and what == to == NO_SPOT and self.val('menu').value:           # the custom house: its list
            assert g.colony(g.open).has(ec.CUSTOM_HOUSE) and self.menu_text()[0] == 'Which cargos shall we export?'
            did = 'the custom house', self.tap(27)
        self.seen['in a town: ' + (did[0] if did else 'nothing')] += 1
        if not at and what == to and who == there and what in (AN_OUTSIDER, THE_SHIP) and g.open is not None and not self.val('menu').value: self.town(a)      # (once more: the menu)

    def menu_text(self):
        """the lines of the open menu, and nothing beside them"""
        x = self.val('menu_left').value // 4
        return [re.sub(r'\0+', ' ', bytes(self.arr('small', 24 * 65, ctypes.c_char)).decode('latin1')[65 * n + x:65 * n + x + self.val('menu_wide').value // 4]).strip() for n in range(1, 1 + self.val('menu_n').value)]

    def stand(self, i):
        """the menu of somebody outside the gate, or of a ship in port: his orders, and the list of professions or the holds"""
        g, r, ship = self.g, self.rnd, self.g.units[i][2] > 11
        text, pick = self.menu_text(), self.val('menu_pick').value
        assert text[1:] == ['Clear orders (activate)', *(('Sentry', 'Anchor in harbor (fortify)', 'Unload all cargo') if ship else ('Sentry / Board ship', 'Fortify', 'Change profession')), 'No changes'], text
        assert text[0].startswith('Options for ') and pick == (1 if g.flag[i] & 49 else 3), (text, pick, g.flag[i])
        n = r.choice((0, 1, 1, 2, 3, 3, 4, 5))
        if not n: self.tap(27)
        elif r.random() < .5: self.click(self.val('menu_left').value + 40, 8 * n + 12)
        else:
            for _ in range((n - pick) % 5): self.tap(CODE['DOWN'])
            self.tap(13)
        if n == 4 and not ship:
            self.jobs(True)
            return 'jobs, from the menu'
        assert not self.val('menu').value
        if n == 4:
            for k in reversed([k for k, h in enumerate(g.holds) if h[0] == i]): g.by_hand('empty', k)
        elif 0 < n < 4: g.flag[i] = g.flag[i] & ~49 | (0, 16, 1)[n - 1]
        return f'orders {n}'

    def jobs(self, opened=False):
        """the menu of jobs, for the chosen colonist or the one outside: every line of it is what the rules say, and one is taken"""
        g, r = self.g, self.rnd
        c, out = g.colony(g.open), self.val('outsider').value
        rec, out, i = c.r, out if out < 254 else None, g.csel
        if not opened: self.tap(ord('j')) if r.random() < .5 else self.bar('Jobs')
        spec = g.spec[out] if out is not None else c.spec(i)
        at = next((d for d in range(8) if out is None and rec[ec.R_FIELD + d] == i), None)
        free = g.free(g.open)
        def fields(job): return {d: c.field_yield(d, job, spec) for d in range(8) if d == at or rec[ec.R_FIELD + d] == 255 and free(d)}
        def best(job): return max(fields(job).values(), default=0)
        want, now = [], c.job(i) if out is None else None
        for job in range(19):
            if job > 8 and job != now and not (out is None and c.may_teach(i) if job == ec.TEACHER else c.has(ec.JOB_BUILDING[job]) and c.count(job) < ec.MAX_IN_BUILDING): continue
            good, n = (ec.FOOD if job == ec.FISHERMAN else job, best(job)) if job < 9 else ({ec.CARPENTER: ec.HAMMERS, ec.PREACHER: ec.CROSSES, ec.STATESMAN: ec.BELLS}.get(job, job), c.indoor_yield(job, spec))
            want.append((job, '' if job == ec.TEACHER else (f'{fields(job)[at]}/' if job < 9 and at is not None else '') + str(n)))
        kit, had = {1: (50, 0, 0), 2: (0, 0, 100), 4: (50, 50, 0), 5: (0, 50, 0)}, g.units[out][2] if out is not None else 0
        def there(t): return c.has(ec.CHURCH) if t == 3 else all(k <= h or c.stock(q) >= k for k, h, q in zip(kit.get(t, (0, 0, 0)), kit.get(had, (0, 0, 0)), (ec.MUSKETS, ec.HORSES, ec.TOOLS)))
        others = [(19 + k, '') for k, t in enumerate((0, 2, 1, 5, 4, 3)) if (out is not None or c.may_leave()) and there(t)] + ([(253, '')] if out is None and spec < ec.SERVANT and spec != ec.IDLE else [])
        key, val = self.arr('menu_keys', 21), self.val
        got = []
        for _ in range(2):
            text, keys = self.menu_text(), list(key[:val('menu_n').value])
            name = EXPERT[spec if spec < 28 else ec.IDLE]
            name = re.sub('ies$', 'y', re.sub('men$', 'man', name)) if name.endswith(('ies', 'men')) else name.removesuffix('s')
            assert text[0] == f'Select Profession ({name})', (text[0], spec)
            got += [(k, re.search(r'\d+(/\d+)?|$', t)[0] if k < 19 else '') for k, t in zip(keys[1:], text[1:]) if k != 254]
            if 254 not in keys: break
            pages = keys
            if len(got) >= len(want + others): break
            self.click(val('menu_left').value + 30, 8 * keys.index(254) + 12)
        assert got == want + others, f'the jobs: {got}, not {want + others}'
        choice = r.choice(got)[0]
        if choice not in list(key[:val('menu_n').value]): self.click(val('menu_left').value + 30, 8 * list(key[:val('menu_n').value]).index(254) + 12)
        g.sure = 0
        if r.random() < .15: self.tap(27); return
        self.click(val('menu_left').value + 40, 8 * list(key[:val('menu_n').value]).index(choice) + 12)
        if choice == 253:
            assert self.menu_text()[1:] == ['No', 'Yes'], self.menu_text()
            yes = r.random() < .5
            self.click(val('menu_left').value + 40, 28 if yes else 20)
            if yes: self.ref('p', 'p')
        elif choice >= 19:
            kind = (0, 2, 1, 5, 4, 3)[choice - 19]
            if out is None:
                was = [tuple(u) for u in g.units]
                g.by_hand('leave', i, kind)
                out = next((n for n, u in enumerate(g.units) if n >= len(was) or tuple(u) != was[n]), None)
            elif g.units[out][2] != kind: g.by_hand('back', out)
            else: return
            if out is None: return
            for t, good in ((2, ec.TOOLS), (1, ec.MUSKETS), (4, ec.MUSKETS), (5, ec.HORSES), (4, ec.HORSES)):
                if t == kind: g.by_hand('take', out, good)
            if kind == 3: g.by_hand('bless', out)
        else:
            if out is not None:
                pop = g.cols[g.open][3]
                g.by_hand('settle', out)
                if g.cols[g.open][3] == pop: return
            if choice > 8: self.send(choice); self.seen['job: indoors'] += 1; return
            c, i = g.colony(g.open), g.csel
            rec, spec, out = c.r, c.spec(i), None
            at = next((d for d in range(8) if rec[ec.R_FIELD + d] == i), None)
            f = fields(choice)
            if at is None or not f[at]:
                if not max(f.values(), default=0): return
                at = max(f, key=lambda d: (f[d], -d))
                self.ref(NAME[at])
                if g.claim: return
            for _ in range(9):
                if g.colony(g.open).job(i) == choice: break
                self.ref(NAME[at])
        self.seen[f'job: {"outside" if choice > 18 else "a field"}'] += 1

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
        first, building, land, made, shop = len(self.seen), None, [], [], None
        for kind, x, y, n, w in all_:
            person = kind == 3 and TRADE <= n < TRADE + 28 and y + 2 <= PEOPLE
            if kind and not person: continue
            if not kind and not 0 <= n < 255: continue             # (the wood round the holds: a piece of a tile)
            if person: x, y = x + 4 if x else 1 + (y + 2 == PEOPLE), y + 2                      # (art_person())
            h = 16 if person else art[5 * n + 4]
            if person:
                what, who = self.spot(x - 4 if y == PEOPLE and x > 160 else x if y == PEOPLE else x + 1, y + 4)       # (they may stand close: outside by his flag)
                if y == PEOPLE and x > 160:
                    assert what == AN_OUTSIDER and g.units[who][2] == 0, f'nobody is found outside at {x}'
                    self.seen['found: one outside'] += 1
                    continue
                assert what == A_PERSON, f'nobody is found at {x}, {y}, where one is drawn'
                val('csel').value = who
                marks = [(m[1] + 12, m[2] + 10) if m[4] == 24 else (m[1], m[2] - 14) for m in draw() if m[3] == GOLD and m[0] == 2 and (m[4] in (9, 10) or m[4] == 24 and m[2] % 24 == 16)]        # (the top of his square's frame, or the line under him)
                assert (x, y) in marks and len(marks) == 1 + (rec[ec.R_FOLK + 2 * who] != ec.IDLE) and sum(m[1] == PEOPLE for m in marks) == 1, f'the one at {x}, {y} was clicked, and {marks} marked'
                if building and y != PEOPLE: building[1].add(rec[ec.R_FOLK + 2 * who])
                self.seen['found: a person'] += 1
            elif GOODS <= n < GOODS + 16 and y >= STORE:
                for dx, dy in ((0, 0), (15, 0), (0, 26), (15, 26)):
                    assert self.spot((x & ~15) + dx, STORE + 1 + dy) == (A_GOOD, n - GOODS), f'good {n - GOODS} is not found where it is drawn'
                self.seen['found: a good'] += 1
            elif GOODS <= n < GOODS + 19 and x >= 64 and y < PEOPLE:                                 # what a building makes, over the number
                job = shop
                assert job and n - GOODS == {ec.CARPENTER: ec.HAMMERS, ec.PREACHER: ec.CROSSES, ec.STATESMAN: ec.BELLS}.get(job, job), f'good {n - GOODS} at the building of {shop}'
                made.append(job)
            elif GOODS <= n < GOODS + 16 and x < 72 and 16 <= y < 88: land.append((x // 24, (y - 16) // 24, n - GOODS))     # (which square)
            elif GOODS <= n < GOODS + 16: assert self.spot(x + 1, y + 1)[0] == A_HOLD and g.holds[self.val('spot').value][1] == n - GOODS, 'the hold is not found where it is drawn'
            elif x >= 64 and (x, y) != (64, 16):
                shop = next((j for b, t, j in SHOPS if b <= n < b + t), None)
                if building and building[1]: assert building[1] == {building[0]}, building
                what, job = self.spot(x + w - 1, y)         # (its top right corner: nobody stands there)
                building = (job, set()) if what == A_SHOP else None
                if what == A_SHOP: self.seen['found: a building'] += 1
        col = g.colony(g.open)                              # what each square makes is on it, and what the town's own does
        col.compute()
        makes = [(1, 1, good) for n, good in col.square if n]
        for d in range(8):
            if rec[ec.R_FIELD + d] != 255:
                good, n = col.worker_yield(rec[ec.R_FIELD + d])
                if n: makes.append((1 + ec.DIRS[d][0], 1 + ec.DIRS[d][1], good))
        assert set(land) == set(makes), f'on the land: {sorted(land)}, not {sorted(makes)}'
        assert [n for n in (val('cs_farm').value, val('cs_crop').value) if n] == [n for n, _ in col.square]
        self.seen['found: what the land makes'] += len(land)
        busy = {rec[ec.R_FOLK + 2 * i] for i in range(rec[ec.R_POP])} & set(range(9, 18))
        assert set(made) <= set(busy), f'the goods over the buildings: {made}, at work {busy}'
        self.seen['found: what a building makes'] += len(made)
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
        lines = self.menu_text()[:5] if self.val('menu').value else ['', '']        # (nothing to buy: no dialog)
        assert ('Cost to finish' in lines[1]) == bool(cost), f'cost {cost}, dialog {lines}'
        if not cost: return
        g.sure = 0
        assert lines[1].split()[-1] == str(cost) and lines[2].split()[-1] == str(min(had, 60000)), (lines, cost, had)
        yes, how = r.random() < .6, r.random()
        if how < .4: self.click(100, (4 if yes and had >= cost else 3) * 8 + 12)
        elif how < .8:
            if not yes: self.tap(r.choice((3, 4))) if had >= cost else None
            self.tap(13)
        else: yes = self.tap(27)
        if yes: self.ref('$')
        self.seen['bought' if g.gold != had else 'not bought'] += 1

    def customs(self):
        """the list of what the custom house sells: a click on the house, or H; each line taken turns one good on or off"""
        g, r, val = self.g, self.rnd, self.val
        g.recs[g.open][ec.CUSTOM_HOUSE >> 3] |= 1 << (ec.CUSTOM_HOUSE & 7)
        self.arr('page', 8192)[g.open * ec.SIZE:(g.open + 1) * ec.SIZE] = self.arr('rec', ec.SIZE)[:] = list(g.recs[g.open])
        if r.random() < .5: self.tap(ord('h'))
        else: self.click(240, 95)
        for _ in range(r.randrange(1, 6)):
            sold, text = ec.u16(g.recs[g.open], ec.R_CUSTOM), self.menu_text()
            assert len(text) == 17 and text[0] == 'Which cargos shall we export?', text
            assert [t.split()[-1] for t in text[1:]] == ['yes' if sold >> n & 1 else 'no' for n in range(16)], (hex(sold), text)
            n = r.randrange(16)
            if r.random() < .5: self.click(100, 8 * n + 20)
            else:
                while val('menu_pick').value != n + 1: self.tap(4)
                self.tap(13)
            ec.put16(g.recs[g.open], ec.R_CUSTOM, sold ^ 1 << n)
        self.tap(27)
        assert not val('menu').value
        g.sure = 0
        self.seen['what the custom house sells'] += 1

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
        self.click(100, 8 * n + 11)
        self.ref(*['b'] * n)
        self.seen['built from the menu'] += 1



# --- the rest of the player: Europe and the map
def port_fill(p):
    """people on the docks, and ships in port and at sea with cargo and passengers, in both games"""
    g, r = p.g, p.rnd
    def put(kind, x, y, who):
        i = g.new_unit(kind, x, y, who)
        assert i == p.c.new_unit(kind, x, y, who) & 255
        return i
    for kind in [r.choice((0, 0, 1, 2, 3, 4, 5, 11)) for _ in range(r.randrange(8))]: put(kind, 241, 0, r.choice((19, 19, 3, 20, 24, 27)))
    for _ in range(r.randrange(4)):
        x = r.choice((241, 241, 240, 242))
        i = put(r.choice((13, 14, 15, 16, 17)), x, x != 241, 28)
        for _ in range(r.randrange(4) if i else 0):
            if g.free_holds(i - 1):
                good, tons = r.randrange(16), r.choice((20, 100))
                g.stow(i - 1, good, tons); p.c.stow(i - 1, good, tons)
    g.gold = p.val('gold', ctypes.c_uint32).value = r.choice((0, 100, 200, 900, 5000, 70000))
    g.boycott = p.val('boycott', ctypes.c_uint16).value = r.choice((0, 0, 1 << r.randrange(16), 1 << 8 | 1 << 14 | 1 << 15))
    p.command('space')
    p.seen['Europe: filled'] += 1


DOCK_MENU_AT = 41
A_PASSENGER, THE_SEA = A_HOLD + 1, A_HOLD + 2
def port_at(p, x, y):
    p.val('px').value, p.val('py').value = x, y + BAR
    return p.c.port_spot(), p.val('spot').value


def europe(p):
    """a click, or somebody or something carried from one place to another"""
    import europe as eu
    g, r = p.g, p.rnd
    val = p.val
    def place():
        return r.choice(((r.randrange(256), r.randrange(16, 104)), (r.randrange(256), r.randrange(161, 192)), (r.randrange(256), r.randrange(161, 192)), (r.randrange(160, 256), r.randrange(141, 161)),
                         (r.randrange(160, 200), r.randrange(141, 161)), (r.randrange(80, 160), r.randrange(110, 136)), (r.randrange(84, 156), r.randrange(136, 161)), (r.randrange(80), r.randrange(104, 161))))
    a = place()
    if r.random() < .15:                                # the one who is chosen already
        a = next(((x, 150) for x in range(160, 256) if port_at(p, x, 150) == (AN_OUTSIDER, val('outsider').value)), a)
    b = place() if r.random() < .5 else a
    (what, who), (to, there) = port_at(p, *a), port_at(p, *b)
    had = val('outsider').value
    if what in (AN_OUTSIDER, A_PASSENGER): assert who in (g.on_docks() if what == AN_OUTSIDER else [i for i, s in enumerate(g.board) if s == g.ship + 1]), (what, who)
    p.drag(a, b)
    did = None
    if what == A_GOOD: g.good = who
    if what == THE_SHIP: g.ship = who
    if what == A_SHOP:
        if (what, who) == (to, there): did = shop(p, who)
    elif (what, who) == (to, there):
        if what == AN_OUTSIDER:
            lines = [l for l in eu.DOCK if g.dock_can(who, l)] + ['nothing']
            shown = p.menu_text()[:len(lines)]
            words = dict(board='Board', stay='Stay', front='Go to the front', arm='Arm', sell_arms='Sell the muskets', tools='Equip: 100 tools', sell_tools='Sell the tools', horses='Equip: 50 horses',
                         sell_horses='Sell the horses', bless='Bless', unbless='No longer', nothing='No changes')
            assert all(s.startswith(words[l]) for s, l in zip(shown, lines)), (shown, lines)
            assert all(s.split()[-1] == str(g.deal_price(l)) for s, l in zip(shown, lines) if l in eu.DEALS), (shown, lines, g.price)
            n = r.randrange(len(lines))
            if r.random() < .6: p.click(200, 8 * n + 12)
            else:
                for _ in range(n): p.tap(4)
                p.tap(13)
            if lines[n] != 'nothing': g.dock_do(who, lines[n])
            did = 'menu ' + lines[n], None
        else: did = 'chosen', None
    elif what == A_GOOD:
        if to == AN_OUTSIDER:
            deal = {15: 'arm', 14: 'tools', 8: 'horses'}.get(who)
            did = ('equipped' if deal and g.dock_can(there, deal) == 1 else 'not equipped'), deal and g.dock_do(there, deal)
        elif to in (THE_SHIP, A_HOLD, A_PASSENGER):
            if to == THE_SHIP: g.ship = there
            did = ('no trade', None) if g.boycott >> who & 1 else ('bought', p.ref('l'))
    elif what == AN_OUTSIDER:
        if to == A_GOOD:
            deals = ['sell_horses'] if there == 8 and g.dock_can(who, 'sell_horses') else ['sell_arms'] if there == 15 and g.dock_can(who, 'sell_arms') else ['sell_arms', 'sell_tools', 'sell_horses']
            for d in deals: g.dock_do(who, d)
            did = 'sells his gear', None
        elif to in (THE_SHIP, A_HOLD, A_PASSENGER):
            if to == THE_SHIP: g.ship = there
            did = 'goes aboard', g.go_aboard(who)
    elif what == A_PASSENGER and to in (THE_GATE, AN_OUTSIDER): did = 'goes ashore', g.go_aboard(who)
    elif what == A_HOLD and who != 255 and to == A_GOOD: did = 'a hold sold', g.sell_one(who)
    elif what == THE_SHIP and to == A_GOOD: did = 'all sold', g.sell_all()
    elif what == THE_SHIP and to == THE_SEA: did = 'sails', p.ref('t')
    p.seen['Europe: ' + (did[0] if did else 'nothing')] += 1


def shop(p, which):
    """the menu that Recruit, Purchase or Train opens: the list and what it costs, and somebody taken from it, or not"""
    import europe as eu
    g, r = p.g, p.rnd
    first, last = ((0, 3), (3, 9), (9, eu.NSHOP))[which]
    text = p.menu_text()
    assert p.val('menu').value and [int(t.split()[-1]) for t in text[1:last - first + 1]] == [g.shop(n)[2] for n in range(first, last)], (which, text)
    n = r.randrange(first, last)
    if r.random() < .2:
        p.tap(27)
        return 'nobody', None
    if r.random() < .6: p.click(p.val('menu_left').value + 30, 8 * (n - first) + 20)
    else:
        for _ in range(n - first): p.tap(4)
        p.tap(13)
    assert not p.val('menu').value
    g.entry = n
    return ('recruited', 'bought', 'trained')[which], p.ref('b')


def port_pictures(p):
    """whoever and whatever is drawn is found where it is drawn"""
    g = p.g
    for i in g.on_docks(): assert any(port_at(p, x, 150) == (AN_OUTSIDER, i) for x in range(160, 256)), f'unit {i} on the docks is not to be found'
    for i in g.ships_at(241, 0):
        if i == g.ship: assert any(port_at(p, x, 120) == (THE_SHIP, i) for x in range(80, 160)), f'ship {i} is not to be found'
    p.val('ndrawn', ctypes.c_int).value = 0
    p.c.draw_europe()
    drawn = p.arr('drawn', 4096 * 5, ctypes.c_int)
    for q in range(p.val('ndrawn', ctypes.c_int).value):
        kind, x, y, n, _ = drawn[5 * q:5 * q + 5]
        if kind or not GOODS <= n < GOODS + 16: continue
        if y >= 161: assert port_at(p, x, y) == (A_GOOD, n - GOODS), f'good {n - GOODS} is not found where it is drawn'
        else:
            what, h = port_at(p, x + 2, y)
            assert what == A_HOLD and g.holds[h][1] == n - GOODS and g.holds[h][0] == g.ship, 'the hold is not found where it is drawn'
            p.seen['Europe: found a hold'] += 1
    p.seen['Europe: pictures'] += 1


def other_keys(p):
    """the keys that no single command stands for"""
    g, r = p.g, p.rnd
    if g.in_europe:
        k = r.choice('rptac')
        p.tap(ord(k))
        if k == 'a':
            if g.ship != 255: g.sell_all()
        elif k == 'c': assert not g.on_docks() or p.val('outsider').value in g.on_docks()
        else: shop(p, 'rpt'.index(k))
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
    if word == 'Trade' and not (g.sel != 255 and 12 <= g.units[g.sel][2] <= 18): first = 'The trade routes'            # (only ships and wagon trains can begin one)
    p.bar(word)
    text = bytes(p.arr('bar', 64, ctypes.c_char)).split(b'\0')[0].decode()
    at = f'|{text}|'.index(f'|{word}|')
    line = p.menu_text()[0]
    assert line.startswith(first), f'the menu {word} begins with {line!r}'
    p.tap(27)
    p.seen['menu ' + word] += 1
    p.bar('Orders') if r.random() < .5 else p.tap(ord('o') | 128)
    lines = p.menu_text()
    want = dict(Wait='space', Fortify='u')
    n = next((n for n, l in enumerate(lines) for w in want if l.startswith(w)), None)
    pick = [n for n, l in enumerate(lines) if any(l.startswith(w) for w in want)]
    if not pick:
        p.tap(27)
        return
    n = r.choice(pick)
    if r.random() < .5: p.click(100, 8 * n + 12)
    else:
        for _ in range(n): p.tap(4)
        p.tap(13)
    p.ref(next(k for w, k in want.items() if lines[n].startswith(w)))
    p.seen['menu: ' + lines[n][:8]] += 1


def woodcut(p):
    """one or two come up over whatever there is; a key or a click takes each away, and nothing else happens"""
    g, r = p.g, p.rnd
    which = r.sample(range(1 if g.sure else 0, 13), r.randint(1, 2))     # (the first, the land, asks for a name: never over a question in a town)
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
        lines = p.menu_text()
        n = next(n for n, l in enumerate(lines) if l.startswith('Find a town'))
        p.click(40, 8 * n + 12)
        lines = p.menu_text()
        assert lines[0].startswith('Where the heck is'), lines[0]
        ours = [i for i, c in enumerate(g.cols) if c[2] == 0]
        if not ours or r.random() < .2: p.tap(27)
        else:
            n = r.randrange(min(len(ours), 19))
            if r.random() < .5: p.click(40, 8 * (n + 1) + 12)
            else:
                for _ in range(n): p.tap(4)
                p.tap(13)
            c = g.cols[ours[n]]
            assert 0 <= c[0] - v('vx') < 16 and 0 <= c[1] - v('vy') < 11, 'the town is not in the view'
            if g.sel == 255: g.cur = c[:2]
            was = None
    if was: assert was == (v('vx'), v('vy'), v('curx'), v('cury')), 'the view has moved'
    p.seen[f'far map {what}'] += 1


def names(p):
    """what is to be named: letters, the key that takes one back, Enter or not; or the pages at the end"""
    g, r, val = p.g, p.rnd, p.val
    bit = val('naming').value & -val('naming').value
    p.button(0); p.frame(); p.frame()
    if bit == 8:
        p.tap(13) if r.random() < .5 else p.click(100, 100)
        assert not val('naming').value & 8
        p.seen['the picture of victory'] += 1
        return
    at, room = {1: (AT, 23), 2: (AT + 24, 23), 4: (AT + 48 + 16 * val('name_col').value, 15)}[bit]
    page = p.arr('regions', 8192)
    text = lambda: bytes(page[at:at + room + 1]).split(b'\0')[0].decode()
    line = lambda: bytes(p.arr('name_line', 24)).split(b'\0')[0].decode()
    was, now, typed = text(), line(), False
    assert now and (not was or was == now), (was, now)
    if r.random() < .6:
        for n in range(r.randrange(1, 30)):
            k = r.choice('abcdefghijklmnopqrstuvwxyz   AZ059') if r.random() < .85 else 8
            if k == 8: now = now[:-1]
            else:
                if not typed: now = ''
                if len(now) < room: now += k.upper() if not now or now[-1] == ' ' else k
            typed = True
            p.tap(k if k == 8 else ord(k))
            assert line() == now, f'{line()!r}, not {now!r}'
            if r.random() < .05: p.click(r.randrange(256), r.randrange(192))
    esc = r.random() < .2
    p.tap(27 if esc else 13)
    assert not val('naming').value & bit
    want = now.rstrip(' ') if typed and not esc and now.strip(' ') else was
    assert text() == want, f'the name is {text()!r}, not {want!r}'
    p.seen[f'named {bit}' + (': kept' if want == was else '')] += 1


def cargo(p):
    """a wagon or a ship in a town of the player's is loaded and unloaded from the map"""
    g, r = p.g, p.rnd
    ours = [k for k, c in enumerate(g.cols) if c[2] == 0]
    if not ours: return
    k = r.choice(ours)
    x, y = g.cols[k][:2]
    rec = g.recs[k]
    n = g.new_unit(r.choice((12, 13, 14, 15)), x, y, 19)
    assert n == (p.c.new_unit(g.units[n - 1][2], x, y, 19) & 255 if n else 0)
    if not n: return
    g.sel = p.val('sel').value = n - 1
    for _ in range(r.randrange(4)):
        q = r.randrange(16)
        ec.put16(rec, ec.R_GOODS + 2 * q, r.choice((0, 30, 100, 170)))
    p.arr('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = list(rec)
    stock = lambda q: g.colony(k).stock(q)
    for _ in range(r.randrange(1, 6)):
        load = r.random() < .6
        lines = [q for q in range(16) if stock(q) and g.room(g.sel, q)] if load else [i for i, h in enumerate(g.holds) if h[0] == g.sel]
        p.tap(ord('l' if load else 'u'))
        val = p.val('menu').value
        assert bool(val) == bool(lines), f'the menu {val} for {lines}'
        if not lines: continue
        text = p.menu_text()
        want = [stock(q) if load else g.holds[q][2] for q in lines]
        assert text[0].startswith('Select a cargo') and [int(t.split()[-1]) for t in text[1:]] == want, (text, want)
        for _ in range(r.randrange(1, 4)):
            if not lines: break
            n = r.randrange(len(lines))
            p.click(p.val('menu_left').value + 30, 8 * n + 20)
            q = lines[n]
            if load:
                tons = min(100, g.room(g.sel, q), stock(q))
                g.stow(g.sel, q, tons)
                ec.put16(rec, ec.R_GOODS + 2 * q, stock(q) - tons)
                lines = [q for q in range(16) if stock(q) and g.room(g.sel, q)]
            else:
                _, good, tons = g.holds.pop(q)
                ec.put16(rec, ec.R_GOODS + 2 * good, stock(good) + tons)
                lines = [i for i, h in enumerate(g.holds) if h[0] == g.sel]
            p.seen['cargo on the map: ' + ('loaded' if load else 'unloaded')] += 1
        if p.val('menu').value: p.tap(27)


def retire(p):
    """No, and the game goes on; Yes: the score, the hall of fame with him in it, and the program begins again"""
    val, r = p.val, p.rnd
    files, lens = p.arr('files', 160000), p.arr('file_len', 4, ctypes.c_int)
    lens[3] = 0
    for yes in (False, True):
        p.bar('Game')
        p.click(40, 8 * next(n for n, l in enumerate(p.menu_text()) if l == 'Retire') + 12)
        assert p.menu_text() == ['Do you really want to quit?', 'No', 'Yes'], p.menu_text()
        p.click(p.val('menu_left').value + 30, 28 if yes else 20)
        assert bool(val('naming').value) == yes
    p.frame(); p.frame()
    p.tap(13)
    assert val('naming').value == 32
    for n in range(r.randrange(1, 8)):                          # (others before him)
        p.frame(); p.frame()
        shown = bytes(p.arr('small', 24 * 65, ctypes.c_char)).decode('latin1').replace('\0', ' ')
        assert 'HALL OF FAME' in shown and not val('off_screen', ctypes.c_int).value
        d = bytes(files[120000:120000 + lens[3]])
        assert len(d) == 192 and d[:4] == b'HALL'
        rates = [int.from_bytes(d[32 + 32 * i + 29:][:2], 'little') for i in range(5) if d[32 + 32 * i]]
        assert rates == sorted(rates, reverse=True) and len(rates) == min(n + 1, 5), rates
        assert p.g.score()[-1] in rates or len(rates) == 5
        again = val('restarts', ctypes.c_int).value
        p.tap(13)
        assert val('restarts', ctypes.c_int).value == again + 1
        val('gold', ctypes.c_uint32).value = p.g.gold = r.randrange(300000)
        val('naming').value = 32
    val('naming').value = 0                                     # (here it only counts: the game goes on)
    p.c.draw_map(); p.frame()
    p.seen['retired'] += 1


def play(a):
    lib, seed, count = a
    copy = f'{lib}.{seed}.so'
    shutil.copy(lib, copy)
    p = Player(copy, seed)
    g, r = p.g, p.rnd
    for n in range(count):
        while p.val('naming').value:
            try: names(p)
            except Exception as e:
                import traceback; traceback.print_exc()
                print(f'seed {seed}, event {n}, a name'); return False, p.seen
        if g.turn > g.last_turn and g.scoring: break       # (then comes the hall of fame)
        asks = g.asked or g.choosing or g.declaring or g.sailing or g.plea or g.visit or g.fight or g.talk or g.envoy or g.claim or g.barter or g.rumor or g.disk or g.orders
        calm = not asks and g.turn <= g.last_turn and not g.scoring and not g.in_congress and g.aim == 255
        what, before = '', Counter(p.seen)
        if calm and r.random() < .04: p.gift(); p.frame(); g.look(); p.c.look()
        try:
            if not g.title and r.random() < .02: what = 'woodcut'; woodcut(p)
            elif r.random() < (.2 if g.open is not None else .05 if g.in_europe else .5):
                what = 'command ' + (k := r.choice('wedcxzaq' + 'ttbbbgluspoln' + 'e' * 3 + 'wx') if r.random() < .8 else r.choice(('space', 'enter', 'enter')))
                if k in 'glst' and asks: continue
                p.command(k)
            elif g.asked:
                what, pay = 'tax', r.random() < .5
                p.click(50, 13 * 8 + 4 if pay else 15 * 8 + 4)
                p.ref('enter' if pay else 'b')
            elif asks or g.scoring:
                if g.turn > g.last_turn and g.scoring: break
                what = 'row'
                p.pick_row()
            elif not calm: p.command(r.choice(('enter', 'b')))
            elif g.open is not None:
                if g.cols[g.open][2]: p.command('enter')
                elif r.random() < .06: what = 'fill'; p.fill()
                elif r.random() < .15: what = 'jobs'; p.jobs()
                elif r.random() < .1: what = 'item'; p.item()
                elif r.random() < .06: what = 'customs'; p.customs()
                elif r.random() < .15: what = 'buy'; p.buy()
                elif r.random() < .1: what = 'pictures'; p.pictures()
                elif r.random() < .1: what = 'keys'; other_keys(p)
                else: what = 'town'; p.town()
            elif g.in_europe:
                what = 'europe'
                [europe, other_keys, port_fill, port_pictures][r.choices(range(4), (75, 15, 6, 4))[0]](p)
            elif r.random() < .1: what = 'menus'; menus(p)
            elif r.random() < .1: what = 'leaves'; leaves(p)
            elif r.random() < .1: what = 'far map'; far_map(p)
            elif r.random() < .06: what = 'cargo'; cargo(p)
            elif r.random() < .02: what = 'retiring'; retire(p)
            else: what = 'map'; map_mouse(p)
        except Exception as e:
            import traceback; traceback.print_exc()
            print(f'seed {seed}, event {n}, {what}'); return False, p.seen
        p.left()
        g.look(); p.c.look()                    # (a screen that is drawn again looks round too)
        now = [k for k in p.seen if p.seen[k] != before[k]]
        if p.differs(f'seed {seed}, event {n}, {what}, {now}'): return False, p.seen
        if p.val('off_screen', ctypes.c_int).value: print(f'seed {seed}, {what}: drawn off the screen'); return False, p.seen
    return True, p.seen


def pairs(lib):
    """PORT: two arrows together are a diagonal: every way two of them can go down and up again, a frame or more apart"""
    c = ctypes.CDLL(lib)
    the_key, arrows = (ctypes.c_uint8.in_dll(c, n) for n in ('the_key', 'the_arrows'))
    c.new_key.restype = ctypes.c_uint8
    def played(frames, both=1):
        told = []
        for held in frames + [0] * 12:
            arrows.value, the_key.value = held, next((k for k in (4, 3, 2, 1) if held >> k - 1 & 1), 0)
            k = c.new_key(both)
            if k: told.append(k)
        return told
    ok, n = True, 0
    def want(frames, keys, both=1):
        nonlocal ok, n
        n += 1
        got = played(frames, both)
        if got != keys: ok = False; print(f'arrows {frames}, both {both}: {got}, not {keys}')
    for v, h, both in ((4, 1, '7'), (4, 2, '9'), (8, 1, '1'), (8, 2, '3')):
        for a, b in ((v, h), (h, v)):
            one, two = a.bit_length(), b.bit_length()
            for t in range(1, 21): want([a] * t, [one]); want([a] * t, [one], 0)             # one alone: once, however long
            for gap in range(5):
                for t in range(1, 12):
                    for end in range(4): want([a] * gap + [a | b] * t + [a] * end, [ord(both)]); want([a] * gap + [a | b] * t + [b] * end, [ord(both)])
            for gap in range(5, 12): want([a] * gap + [a | b] * 9 + [a] * 3, [one, ord(both)])         # the second came late
            want(([a] * 9 + [a | b] * 3) * 3 + [a] * 9, [one] + [ord(both)] * 3)            # one held, the other again and again
            want([a] * 3 + [0] * 2 + [b] * 3, [one, two])
    print(f'{n} ways to press one arrow or two: ' + ('each does what it ought to' if ok else 'FAILED'))
    return ok


def main(first=1, last=8, count=1500):
    seen, ok = Counter(), True
    with tempfile.TemporaryDirectory(prefix='colon_ui_') as tmp:
        lib = str(play_check.build(tmp))
        ok = pairs(lib)
        with ProcessPoolExecutor(4) as x:
            for good, s in x.map(play, [(lib, s, count) for s in range(first, last + 1)]):
                ok &= good
                seen += s
    print('the front end does what it ought to' if ok else 'FAILED', dict(sorted(seen.items())))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main(*map(int, sys.argv[1:])))
