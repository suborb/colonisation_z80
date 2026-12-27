#!/usr/bin/env python3
"""Play the whole C game (src/*.c, compiled for this computer without its pictures) and the Python reference (tools/game_ref.py) side by side: the same random keys, and the whole state
compared after every one.  Now and then both are given gold, goods, a new price or a ship moved to the sea lane, so that trade, voyages and the docks come up often.
It also checks that no code bank calls another.  What it cannot see: 16 bit overflows and the paging (tools/game_check.py plays on the emulated Next for that).
Usage: play_check.py [games] [keys] [first seed]"""
import ctypes, random, re, subprocess, sys, tempfile
from collections import Counter
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import congress, economy as ec, europe as eu, natives as na, game_check, game_ref

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'build/zxn/data'
INPUT = dict(terrain_map='terrain.bin', resource_map='resource_map.bin', road_bits='road.bin', ocean_bits='ocean.bin', scenario='scenario.bin', colony_names='names.bin', regions='regions.bin')
STUBS = '''#include <stdint.h>
#include <string.h>
uint8_t page[8192], code_bank;
void plat_init(void) {} void plat_frame(void) {} uint16_t plat_keys(void) { return 0; } void plat_clear(uint8_t c) {}
void plat_tile(uint8_t x, uint8_t y, uint8_t n) {} void plat_sprite(uint8_t x, uint8_t y, uint8_t n) {} void plat_quad(uint8_t x, uint8_t y, uint8_t n) {}
void plat_flag(uint8_t x, uint8_t y, uint8_t c) {} void plat_cursor(uint8_t x, uint8_t y, uint8_t c) {} void plat_blit(uint8_t x, uint8_t y, const uint8_t *d) {}
char screen[24][33]; int off_screen;
void plat_char(uint8_t c, uint8_t r, uint8_t ch, uint8_t i, uint8_t p) { if (c > 31 || r > 23) off_screen++; else screen[r][c] = ch; }
void plat_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c) {}
void plat_code(uint8_t b) { code_bank = b; }
extern const uint8_t regions[];
void plat_peek(uint8_t p, uint16_t off, uint8_t *dest, uint16_t len) { memcpy(dest, (p == 64 ? regions : page) + off, len); }
void plat_poke(uint8_t p, uint16_t off, const uint8_t *src, uint16_t len) { memcpy(page + off, src, len); }
'''
KEYS = dict(w=1, e=2, d=4, c=8, x=16, z=32, a=64, q=128, space=0x100, t=0x200, b=0x400, enter=0x800, s=0x1000, g=0x2000, l=0x4000, u=0x8000)

BANK = dict(economy='A', world='B', europe='B', congress='C', visit='C', natives='D')         # the code bank each file is in


def build(tmp):
    tmp = Path(tmp)
    arrays = ''.join(f'const uint8_t {n}[{len((DATA / f).read_bytes())}] = {{{",".join(map(str, (DATA / f).read_bytes()))}}};\n' for n, f in INPUT.items())
    (tmp / 'stubs.c').write_text(STUBS + arrays)
    objs, syms = [], {}
    for name, src in [('stubs', tmp / 'stubs.c')] + [(n, ROOT / f'src/{n}.c') for n in ('game', 'economy', 'world', 'europe', 'congress', 'natives', 'visit', 'names')]:
        o = tmp / f'{name}.o'
        if name == 'natives':                               # (only its variables: its functions' names are too common)
            src = tmp / 'natives.c'
            src.write_text(re.sub(r'^static (u?int\d+_t [^();]*;)', r'\1', (ROOT / 'src/natives.c').read_text(), flags=re.M).replace('static uint8_t anger_by(', 'uint8_t anger_by(').replace('static void colony_worths(', 'void colony_worths('))
        # `static` is taken away so that the state can be read; __smallc is z88dk's
        flags = ['-Dstatic=', '-Dmain=game_main'] if name in ('game', 'europe', 'congress') else []
        subprocess.run(['cc', '-c', '-fPIC', '-O1', '-w', '-D__smallc=', *flags, f'-I{ROOT}/src', f'-I{DATA}', '-o', str(o), str(src)], check=True)
        objs.append(str(o))
        nm = [l.split() for l in subprocess.run(['nm', str(o)], capture_output=True, text=True, check=True).stdout.splitlines()]
        syms[name] = {l[-1] for l in nm if l[-2] == 'T'}, {l[-1] for l in nm if l[-2] == 'U'}
    for a, b in ((a, b) for a in BANK for b in BANK if BANK[a] != BANK[b]):
        crossed = syms[a][1] & syms[b][0]
        main_code = {'_' + n for n in re.findall(r'^\w+ \*?(\w+)\(', (ROOT / f'src/{b}.c').read_text().split('#pragma codeseg BANK_')[0], re.M)}
        crossed -= main_code | {n[1:] for n in main_code}
        assert not crossed, f'{a}.c calls {b}.c, which is in the other code bank: {crossed}'
    subprocess.run(['cc', '-shared', '-o', str(tmp / 'game.so'), *objs], check=True)
    return tmp / 'game.so'


class Both:
    def __init__(self, lib, seed):
        self.c = c = ctypes.CDLL(str(lib))
        self.g = game_check.new_game()
        self.rnd = random.Random(seed)
        page = (DATA / 'colonies.bin').read_bytes()
        self.arr('page', 8192)[:len(page)] = page
        c.congress_start(); c.start_game(); c.natives_start()
        self.g.rng = self.rnd.randrange(1, 65536)
        self.val('rng', ctypes.c_uint16).value = self.g.rng
        self.g.turn = self.val('turn').value = self.rnd.choice((1, self.rnd.randint(1, 150)))
        self.toward = None                              # the way to the village a unit has been put beside
        self.bound = None                               # the port a ship has been put beside

    def val(self, n, t=ctypes.c_uint8): return t.in_dll(self.c, n)
    def arr(self, n, k, t=ctypes.c_uint8): return (t * k).in_dll(self.c, n)

    def key(self, k):
        self.g.key(k)
        self.c.game_key(ctypes.c_uint16(KEYS[k]))

    def gift(self):
        """change something in both"""
        g, r = self.g, self.rnd
        what = r.randrange(15)
        if what >= 11:
            if g.open is None and not g.in_europe and not g.in_congress:
                self.native_gift()
            return
        if what == 10 and g.open is None:               # every town full of rebels
            for k, c in enumerate(g.cols):
                if c[2] == 0:
                    g.recs[k][ec.R_BELLS:ec.R_BELLS + 2] = g.recs[k][ec.R_BELLS_CAP:ec.R_BELLS_CAP + 2]
                    self.arr('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])
            if r.random() < .5:
                g.liberty = self.val('liberty', ctypes.c_int16).value = g.freedom_level() - 1
            return
        if what == 8:                                   # nearly enough bells
            g.liberty = self.val('liberty', ctypes.c_int16).value = max(0, g.freedom_level() - r.randint(1, 60))
            return
        if what == 9 and g.open is None:                # a town with a custom house, or converts
            k = r.choice([k for k, c in enumerate(g.cols) if c[2] == 0])
            g.recs[k][2] |= 4
            g.recs[k][ec.R_FOLK + 1] = r.choice((27, 27, 4, 16, 17))
            self.arr('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])
            return
        if what == 7:                                   # some history of trade
            i = r.randrange(16)
            g.sold[i] = self.arr('sold', 16, ctypes.c_int32)[i] = r.randint(-3000, 9000)
            return
        if what == 0:
            g.gold = self.val('gold', ctypes.c_uint32).value = r.choice((0, 90, 700, 3000, 20000, 150000))
        elif what == 1:
            i = r.randrange(16)
            g.price[i] = r.randint(eu.PRICE_MIN[i], eu.PRICE_MAX[i])
            self.arr('price', 16)[i] = g.price[i]
        elif what == 2:
            g.tax = self.val('tax').value = r.randrange(76)
        elif what == 6:                                 # what the rest of the world has of a good
            i = r.choice((r.randrange(1, 13), 4))
            g.base[i] = self.arr('base', 16, ctypes.c_int16)[i] = r.choice((-3000, 40, 300, 800, 2500, 12000, 25000))
        elif what == 3 and g.open is None:
            k = r.choice([k for k, c in enumerate(g.cols) if c[2] == 0])
            at = ec.R_GOODS + 2 * r.randrange(16)
            ec.put16(g.recs[k], at, r.choice((30, 100, 199)))
            self.arr('page', 8192)[k * ec.SIZE + at:k * ec.SIZE + at + 2] = bytes(g.recs[k][at:at + 2])
        elif g.open is None and not g.in_europe:        # a ship of the player's to the sea lane, or beside one of his ports
            ships = [i for i, u in enumerate(g.units) if u[3] == 0 and u[2] in eu.SHIPS and u[0] < 240]
            if not ships:
                return
            i = r.choice(ships)
            if what == 4:
                at = [(x, y) for y in range(1, 71) for x in range(1, 57) if g.terrain[y * 58 + x] & 31 == 26 and not g.blocked_for(0, x, y)]
            else:
                port = {(c[0] + dx, c[1] + dy): c[:2] for c in g.cols if c[2] == 0 for dx, dy in game_ref.mv.DIRS
                        if g.land.bit(g.land.ocean, c[0] + dx, c[1] + dy) and not g.blocked_for(0, c[0] + dx, c[1] + dy)}
                at = list(port)
            if not at:
                return
            at = r.choice(at)
            for j, u in enumerate(g.units):
                if j == i or g.board[j] == i + 1:
                    u[:2] = at
                    self.arr('ux', 160)[j], self.arr('uy', 160)[j] = at
            g.sel = self.val('sel').value = i
            if what == 5:                               # (with points to sail in on)
                g.moves[i] = self.arr('umoves', 160)[i] = 6
                self.bound = tuple(port[at])

    def probe_anger(self):
        """who troubles each village, with towns of random sizes and soldiers moved close to some, also over water; then everything is put back"""
        g, r = self.g, self.rnd
        page, xy = self.arr('page', 8192), [self.arr(n, m) for n, m in (('cx', 64), ('cy', 64), ('ux', 160), ('uy', 160))]
        was = [c[:] for c in g.cols], [x[:] for x in g.recs], [u[:] for u in g.units], bytes(page), [list(a) for a in xy]

        def near():
            while True:
                v = r.choice(g.village)
                x, y = v['x'] + r.randint(-5, 5), v['y'] + r.randint(-5, 5)
                if 1 <= x <= 56 and 1 <= y <= 70 and not any((w['x'], w['y']) == (x, y) for w in g.village) and not any(c[:2] == [x, y] for c in g.cols + g.units):
                    return x, y
        for k, c in enumerate(g.cols):
            if r.random() < .5:
                c[:2] = xy[0][k], xy[1][k] = near()
            g.recs[k][ec.R_POP] = r.choice((1, 3, 6, 9, 20))
            page[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])
        for i, u in enumerate(g.units):
            if u[3] < 4 and u[2] in na.ATTACK and r.random() < .3:
                u[:2] = xy[2][i], xy[3][i] = near()
        self.c.colony_worths()
        got = []
        for n in range(len(g.village)):
            by = self.c.anger_by(n) & 255
            got.append((None if by == 255 else by, self.val('n_strength', ctypes.c_int16).value))
        want = [g.anger_by(n) for n in range(len(g.village))]
        g.cols, g.recs, g.units = was[:3]
        page[:] = was[3]
        for a, b in zip(xy, was[4]):
            a[:] = b
        return got, want

    def native_gift(self):
        """a unit of the player's beside a village, a tribe's temper, or a mission"""
        g, r = self.g, self.rnd
        n = r.randrange(len(g.village))
        v, t = g.village[n], g.village[n]['tribe']
        if r.random() < .5:
            g.tribe[t]['anger'] = self.arr('t_anger', 8, ctypes.c_int16)[t] = r.choice((0, 10, 24, 30, 49, 55, 74, 80, 99))
            v['anger'] = self.arr('v_anger', 64, ctypes.c_int16)[n] = r.choice((0, 5, 40, 70, 130, 200))
        if r.random() < .2:
            v['mission'] = self.arr('v_mission', 64)[n] = r.choice((0, 16, 255))
        if r.random() < .3:
            v['flags'] |= r.choice((2, 8))
            self.arr('v_flags', 64)[n] = v['flags']
        mine = [i for i, u in enumerate(g.units) if u[3] == 0 and u[0] < 240 and not g.board[i]]
        if not mine or r.random() < .1:
            return
        i, sea = r.choice(mine), r.random() < .35
        if g.units[i][2] in eu.SHIPS and any(b == i + 1 for b in g.board):
            return
        at = [(d, v['x'] - dx, v['y'] - dy) for d, (dx, dy) in enumerate(game_ref.mv.DIRS)]
        at = [(d, x, y) for d, x, y in at if 1 <= x <= 56 and 1 <= y <= 70 and not g.blocked_for(0, x, y) and (g.land.bit(g.land.ocean, x, y) if sea else not g.land.is_water(x, y))
              and not any(c[:2] == [x, y] for c in g.cols)]
        if not at:
            return
        d, x, y = r.choice(at)
        kind, who = (r.choice((13, 14)) if sea else r.choice((0, 0, 1, 2, 3, 5, 5, 12, 12, 12, 12, 11))), r.choice((28, 28, 28, 25, 26, 27, 22, 24, 4))
        g.units[i][:3], g.spec[i], g.moves[i], g.sel = [x, y, kind], who, 6, i
        for name, value in (('ux', x), ('uy', y), ('utype', kind), ('uspec', who), ('umoves', 6)):
            self.arr(name, 160)[i] = value
        self.val('sel').value = i
        room = eu.HOLDS[kind]
        g.holds = [h for h in g.holds if h[0] != i]
        if sea:
            g.tribe[t]['met'] = self.arr('t_met', 8)[t] = r.choice((1, 1, 1, g.tribe[t]['met']))
        for _ in range(min(room, r.randrange(4))):
            if len(g.holds) < 60:
                g.holds.append([i, r.randrange(16), r.choice((100, 100, 50, 25, 7))])
        if r.random() < .25 and any(h[0] == i for h in g.holds):      # they have refused the first load before
            v['refused'] = self.arr('v_refused', 64)[n] = next(h[1] for h in g.holds if h[0] == i)
        self.val('nhold').value = len(g.holds)
        for k, h in enumerate(g.holds):
            for name, value in zip(('ship', 'good', 'tons'), h):
                self.arr('hold_' + name, 64)[k] = value
        self.toward = d

    def probe_party(self):
        """what the King's question offers, with random stocks, trade and boycotts and some towns moved inland; then everything is put back.  Play alone seldom gets there"""
        g, r = self.g, self.rnd
        page, cx, cy, sold = self.arr('page', 8192), self.arr('cx', 64), self.arr('cy', 64), self.arr('sold', 16, ctypes.c_int32)
        boycott = self.val('boycott', ctypes.c_uint16)
        party = [self.val(n) for n in ('party_good', 'party_col')]
        was = [c[:] for c in g.cols], [x[:] for x in g.recs], g.sold[:], g.boycott, bytes(page), [p.value for p in party]
        inland = next((x, y) for y in range(2, 70) for x in range(2, 56) if not g.land.is_water(x, y) and not g.land.coastal(x, y))
        goods = r.sample(range(16), r.randint(1, 8))
        for k, c in enumerate(g.cols):
            if c[2] == 0:
                if r.random() < .5:
                    c[:2] = cx[k], cy[k] = inland
                for n in goods:
                    ec.put16(g.recs[k], ec.R_GOODS + 2 * n, r.choice((0, 50, 100, 150)))
                page[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])
        g.sold = [r.randint(-3000, 3000) for _ in range(16)]
        sold[:] = g.sold
        g.boycott = boycott.value = r.randrange(65536) & r.randrange(65536)
        want, found = g.party(1), self.c.find_party() & 255
        got = (1, party[0].value, party[1].value) if found else None
        g.cols, g.recs, g.sold, g.boycott = was[:4]
        for k, c in enumerate(g.cols):
            cx[k], cy[k] = c[:2]
        page[:], sold[:], boycott.value = was[4], g.sold, g.boycott
        for p, v in zip(party, was[5]):
            p.value = v
        return got, want

    def state(self):
        g, n, k = self.g, len(self.g.units), len(self.g.cols)
        i16, i32 = ctypes.c_int16, ctypes.c_int32
        v = lambda name, t=ctypes.c_uint8: self.val(name, t).value
        a = lambda name, m, t=ctypes.c_uint8: list(self.arr(name, m, t))
        u = lambda f: [x[f] for x in g.units]
        yield 'turn', v('turn'), g.turn
        yield 'units', v('nu'), n
        yield 'colonies', v('nc'), k
        yield 'selected', v('sel'), g.sel
        yield 'random', v('rng', ctypes.c_uint16), g.rng
        for name, f in (('ux', 0), ('uy', 1), ('utype', 2), ('unation', 3)):
            yield name, a(name, n), u(f)
        yield 'spec', a('uspec', n), g.spec
        yield 'moves', a('umoves', n), g.moves
        yield 'aboard', a('uboard', n), g.board
        yield 'colony pop', a('cpop', k), [c[3] for c in g.cols]
        yield 'records', bytes(self.arr('page', 8192)[:k * ec.SIZE]), b''.join(map(bytes, g.recs))
        yield 'open', v('open_col'), 255 if g.open is None else g.open
        yield 'in Europe', v('in_europe'), int(g.in_europe)
        yield 'cursor', [v('curx'), v('cury')], g.cur
        if g.open is not None or g.in_europe:
            yield 'ship', v('cur_ship'), g.ship
        yield 'good, entry', (v('cur_good'), v('entry')), (g.good, g.entry)
        yield 'holds', list(zip(*(a(f'hold_{x}', v('nhold')) for x in ('ship', 'good', 'tons')))), [tuple(h) for h in g.holds]
        yield 'gold', v('gold', ctypes.c_uint32), g.gold
        yield 'price', a('price', 16), g.price
        yield 'drift', a('drift', 16, i16), g.drift
        yield 'sold', a('sold', 16, i32), g.sold
        yield 'base', a('base', 16, i16), g.base
        yield 'crosses, need', (v('crosses', i16), v('need', i16)), (g.crosses, g.need)
        yield 'docks', a('recruit', 3) + [v('recruits'), v('artillery'), v('unrest')], g.recruit + [g.recruits, g.artillery, g.unrest]
        yield 'tax, rebels', (v('tax'), v('rebels')), (g.tax, g.rebels)
        yield 'boycott', v('boycott', ctypes.c_uint16), g.boycott
        yield 'the King asks', (v('tax_rise'), v('party_good'), v('party_col')) if v('tax_rise') else None, g.asked
        yield 'fathers', int.from_bytes(bytes(a('father_bits', 4)), 'little'), g.fathers
        yield 'bells, next, joined', (v('liberty', i16), v('next_father'), v('joined')), (g.liberty, g.next_father, g.joined)
        yield 'choosing', (v('choosing'), v('pick'), v('in_congress')), (g.choosing, g.pick, int(g.in_congress))
        if g.choosing & 1:
            yield 'candidates', a('cand', v('ncand')), g.cand
        for name in ('flags', 'size', 'mission', 'growth', 'refused', 'sold', 'bought', 'anger'):
            yield 'villages: ' + name, a('v_' + name, len(g.village), i16 if name == 'anger' else ctypes.c_uint8), [w[name] for w in g.village]
        for name in ('muskets', 'herds', 'horses', 'calm', 'anger'):
            yield 'tribes: ' + name, a('t_' + name, 8, i16), [t[name] for t in g.tribe]
        yield 'tribes: met', a('t_met', 8), [t['met'] for t in g.tribe]
        yield 'tribes: drift', a('t_drift', 128, i16), [n for t in g.tribe for n in t['drift']]
        yield 'visit', v('visit'), g.visit
        if g.visit:
            n = g.nat
            yield 'visit: who, line', (v('n_unit'), v('n_vil'), v('n_pick'), v('n_lines')), (n['unit'], n['v'], n['pick'], n['n'])
            if g.visit in (na.SELL, na.BUY):
                yield 'visit: price', (v('n_price', i16), v('n_limit', i16), v('n_good'), v('n_tons')), (n['price'], n['limit'], n['good'], n['tons'])
            if g.visit == na.SELL:
                yield 'visit: offer', (v('n_kind'), v('n_round'), v('n_mood', i16)), (n['kind'], n['round'], n['mood'])
            if g.visit == na.BUY_WHICH:
                yield 'visit: goods', a('n_offer', 3), g.offer
            if g.visit == na.SAID:
                yield 'visit: said', (v('n_said'), v('n_arg')), (n['said'], n['arg'])
                if n['said'] in (na.NO_NEED, na.EMPTY, na.CHIEF_BORED, na.CHIEF_GUIDES, na.CHIEF_TALES, na.CHIEF_GIFT):
                    yield 'visit: wants', a('n_wants', 3), g.wants
        yield 'port', [v('port_x'), v('port_y')], list(g.port)
        yield 'events', v('ev_count'), len(g.events)
        yield 'text off the screen', v('off_screen', ctypes.c_int), 0
        yield 'code bank', v('code_bank'), 0


def play(lib, seed, nkeys, seen):
    b = Both(lib, seed)
    r, log = b.rnd, []
    for n in range(nkeys):
        g = b.g
        if r.random() < .05 and not g.asked and not g.choosing and not g.visit:
            b.gift()
        elif r.random() < .1 and g.open is None and not (g.asked or g.choosing or g.visit or g.in_europe or g.in_congress) and b.toward is None and g.turn <= game_ref.MAX_TURNS:
            b.native_gift()
        if g.asked:
            k = r.choice('bbt') if r.random() < .8 else 'enter'
        elif g.choosing or g.in_congress:
            k = r.choice(('w', 'x', 'b', 'enter', 'l', 't'))
        elif g.visit:
            k = r.choice(('w', 'x', 'x', 'b', 'b', 'enter', 't')) if g.nat['pick'] == g.nat['n'] - 1 and g.visit != na.SAID else r.choice(('x', 'b', 'b', 'b', 'enter'))
        elif b.toward is not None and g.sel != 255 and g.open is None and not g.in_europe and not g.in_congress:
            k, b.toward = {v: n for n, v in game_ref.KEY_DIR.items()}[b.toward], None
        elif g.in_europe:
            k = r.choice('lluubbttgwxxxdaaxs') if r.random() < .93 else r.choice(('space', 'enter'))
        elif g.open is not None:
            k = r.choice(('space', 'enter', 's', 'g', 'g', 'l', 'l', 'l', 'u', 't', 'b', r.choice('wedcxzaq')))
        elif b.bound and g.sel != 255:
            d = tuple(p - q for p, q in zip(b.bound, g.units[g.sel]))
            b.bound = None
            k = {game_ref.mv.DIRS[v]: n for n, v in game_ref.KEY_DIR.items()}.get(d, 'space')
        elif g.sel != 255 and g.can_sail(g.sel) and r.random() < .6:
            k = 'b'
        elif g.sel == 255 and r.random() < .4:              # the cursor to one of the player's towns
            c = min((c for c in g.cols if c[2] == 0), key=lambda c: max(abs(c[0] - g.cur[0]), abs(c[1] - g.cur[1])))
            dx, dy = ((p > q) - (p < q) for p, q in zip(c, g.cur))
            k = 'enter' if (dx, dy) == (0, 0) else next(n for n, v in game_ref.KEY_DIR.items() if game_ref.mv.DIRS[v] == (dx, dy))
        else:
            k = r.choice(('t', 't', 's', 'b', 'space', 'l', 'enter', r.choice('wedcxzaq'), r.choice('wedcxzaq')))
        if g.open is None and r.random() < .05:
            got, want = b.probe_party()
            seen['party probes'] += 1
            if got != want:
                print(f'game {seed}, key {n}: the party would be (rise, good, colony) C {got}, reference {want}')
                return False
        if g.open is None and r.random() < .02:
            got, want = b.probe_anger()
            seen['anger probes'] += 1
            if got != want:
                print(f'game {seed}, key {n}: who angers a village and how much (village, C, reference): {[(i, x, y) for i, (x, y) in enumerate(zip(got, want)) if x != y][:4]}')
                return False
        had, before = g.boycott, (g.turn, g.gold, len(g.holds), g.in_europe, len(g.units), sum(map(bool, g.board)))
        b.key(k)
        log.append(k)
        for name, got, want in b.state():
            if got != want:
                if isinstance(want, (list, bytes)) and len(want) == len(got) and len(want) > 4:
                    got, want = zip(*((( i, x), (i, y)) for i, (x, y) in enumerate(zip(got, want)) if x != y))
                print(f'game {seed}, key {n} ({k}), turn {g.turn}: {name}: C {got}, reference {want}\n  last keys {" ".join(log[-12:])}')
                return False
        if g.boycott != had:
            seen['tea party' if g.boycott > had else 'back taxes paid'] += 1
        if g.visit == na.SAID:
            seen[f'said {g.nat["said"]}'] += 1
        elif g.visit:
            seen[f'visit {g.visit}'] += 1
        if g.turn != before[0]:
            seen.update('father ' + congress.NAMES[e[2]].split()[-1] if e[1] == 'father' else e[1] for e in g.events)
        elif before[3]:
            seen['sold' if k == 'u' and g.gold > before[1] else 'bought' if k == 'l' and len(g.holds) > before[2] else 'hired or built' if len(g.units) > before[4] else 'other in Europe'] += 1
        elif sum(map(bool, g.board)) < before[5] and g.sel != 255 and g.units[g.sel][2] in eu.SHIPS:
            seen['landed passengers'] += 1
        elif len(g.holds) > before[2]:
            seen['loaded'] += 1
        elif len(g.holds) < before[2]:
            seen['unloaded'] += 1
        elif k == 'b' and any(u[0] == eu.TO_EUROPE for u in g.units):
            seen['sailed'] += 1
    seen['turns'] += g.turn
    return True


def main(games=12, nkeys=2500, first=1):
    seen = Counter()
    with tempfile.TemporaryDirectory(prefix='colon_play_') as tmp:
        lib = build(tmp)
        for s in range(first, first + games):
            copy = Path(tmp) / f'game{s}.so'                # (a fresh copy each: the state is the library's variables)
            copy.write_bytes(lib.read_bytes())
            if not play(copy, s, nkeys, seen):
                return 1
    print(f'{games} games of {nkeys} random keys: the C game and tools/game_ref.py have the same state after every key\n  ' + ', '.join(f'{k} {v}' for k, v in sorted(seen.items())))
    return 0


if __name__ == '__main__':
    sys.exit(main(*map(int, sys.argv[1:])))
