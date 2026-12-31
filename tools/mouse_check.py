#!/usr/bin/env python3
"""The mouse on the emulated Next: aimed games played with it alone, from the title screen on, and what must have come of them.
JNext has no mouse when it runs without a window, so a script puts the readings into A straight after the game's IN instructions: all but the ports themselves is tried.
Usage: mouse_check.py [names]"""
import re, subprocess, sys, tempfile, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import game_check as gc, economy

BAR, START = 16, (128, 112)                             # px, py at first
BOOT = 500                                              # a script counts frames from the machine's start, the other options from the program's
FIRST, STEP = 100, 60                                   # the first event, and frames between them
SYMS = {m[1]: int(m[2], 16) for m in re.finditer(r'^_(\w+)\s*= \$([0-9A-F]+)', gc.MAP.read_text(), re.M)}


def script(events):
    """events: ('move', x, y), ('down',), ('up',), ('right',), ('poke', [(variable, index, value) ...]), ('arrows', which, frames), ('shift', is it held), ('key', which); y 0 is the top of the picture below the bar"""
    at = SYMS['plat_mouse']
    page, at = (at >> 16) + (at >> 13 & 1), at & 0xFFFF
    out = ['var mx = 0', 'var my = 0', 'var mb = 255']
    out += [f'on execute {at + off:#x} when nextreg[{0x50 + (at >> 13):#x}] == {page} do set A = {v} end' for off, v in ((5, 'mx'), (12, 'my'), (19, 'mb'))]
    at = SYMS['plat_arrows']                            # (in main code, always in place)
    out += ['var ks = 255', 'var kr = 255', 'var kl = 255'] + [f'on execute {at + off:#x} do set A = {v} end' for off, v in ((8, 'ks'), (14, 'kr'), (23, 'kl'))]
    at = SYMS['plat_shift']
    out += ['var kc = 255', f'on execute {at + 5:#x} do set A = kc end']
    keys = []
    f, cx, cy, (px, py) = BOOT + FIRST, 0, 0, START
    for e, after in zip(events, events[1:] + [('end',)]):
        g = f
        if e[0] == 'move':
            x, y = e[1], e[2] + BAR
            while (px, py) != (x, y):                   # the counters are bytes: no more than half of one at a time
                dx, dy = (max(-60, min(60, d)) for d in (x - px, y - py))
                px, py, cx, cy = px + dx, py + dy, cx + dx & 255, cy - dy & 255
                out.append(f'on frame {g} once do set mx = {cx} set my = {cy} end')
                g += 8
        elif e[0] == 'arrows':                          # held: 1 left, 2 right, 4 up, 8 down
            out.append(f'on frame {f} once do set ks = {254 if e[1] else 255} set kr = {255 - (e[1] >> 1 << 2)} set kl = {255 - (e[1] & 1) * 16} end')
            f += e[2] - STEP
        elif e[0] == 'shift': out.append(f'on frame {f} once do set kc = {255 - e[1]} end')
        elif e[0] == 'key': keys += ['--delayed-keypress-frames', str(f - BOOT), e[1]]
        elif e[0] == 'poke': out.append(f'on frame {f} once do ' + ' '.join(f'set mem[{SYMS[n] + i:#x}] = {v}' for n, i, v in e[1]) + ' end')
        else: out.append(f'on frame {f} once do set mb = {dict(down=253, up=255, right=254)[e[0]]} end')
        f += 10 if after[0] == 'up' and e[0] != 'move' else STEP        # (longer is "go there")
    return '\n'.join(out) + '\n', f - BOOT, keys


def run(events, tmp, name):
    text, end, keys = script(events)
    js, snap = Path(tmp) / f'{name}.jds', Path(tmp) / f'{name}.jns'
    js.write_text(text)
    subprocess.run([gc.JNEXT, '--headless', '--speed', '1000', '--load', str(gc.nex()), '--script', str(js), *keys, '--delayed-snapshot', str(snap), '--delayed-snapshot-frames', str(end + 60),
                    '--delayed-automatic-exit-frames', str(end + 80)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
    with zipfile.ZipFile(snap) as z: ram, b5 = z.read('mem/ram.bin'), z.read('mem/bank5-vram.bin')
    def mem(name, i=0):
        a = SYMS[name] + i
        if a > 0xFFFF: return ram[gc.RAM_BASE + (a >> 16) * 8192 + (a & 0x3FFF)]
        return b5[a - 0x4000] if a < 0x8000 else ram[gc.RAM_BASE + a]
    mem.ram = ram
    return mem


def click(x, y): return [('move', x, y), ('down',), ('up',)]
def bar(word, beside=''):
    """a click on a button of the bar, wherever src/ui.c has it (on the bar that has `beside` too)"""
    text = next(t for t in re.findall(r'^    "(.*)",?$', (gc.ROOT / 'src/ui.c').read_text(), re.M) if word in t.split('|') and beside in t)
    return click(4 * len(text[:f'|{text}|'.index(f'|{word}|')]) + 6, -9)
def drag(a, b): return [('move', *a), ('down',), ('move', *b), ('up',)]
def shift_drag(a, b, *keys): return [('shift', 1)] + drag(a, b) + [('shift', 0)] + [('key', k) for k in keys]          # (and what is typed when it is asked how much)
def arrows(*held): return [('arrows', h, n) for h, n in held] + [('arrows', 0, STEP)]        # (which, for how many frames)
def right(x, y): return [('move', x, y), ('right',), ('up',)]


AMERICA = click(40, 101)                               # "America already settled": chosen by a click and begun
SHIP = bar('Wait')                                    # WAIT: the first ship is selected
TOWN = click(85, 73)
RECORDS = gc.RAM_BASE + 8192 * int(re.search(r'REC_PAGE (\d+)', (gc.DATA / 'econ.h').read_text())[1])


def field(m):
    """the field where the town's first colonist works"""
    rec = RECORDS + m('open_col') * economy.SIZE + economy.R_FIELD
    return next((d for d in range(8) if m.ram[rec + d] == 0), None)


def muskets(m): return m.ram[RECORDS + m('open_col') * economy.SIZE + economy.R_GOODS + 2 * economy.MUSKETS]


N = len(gc.new_game().units)
# somebody on the docks and a Merchantman in port, and 1800 gold
DOCKS = AMERICA + [('poke', [(n, N + i, v) for i, kind in enumerate((0, 14)) for n, v in (('ux', 241), ('uy', 0), ('utype', kind), ('uspec', 19), ('unation', 0), ('uboard', 0), ('uflag', 0))]
                    + [('nu', 0, N + 2), ('gold', 0, 1800 & 255), ('gold', 1, 1800 >> 8)])] + bar('Europe')
def money(m): return m('gold') + 256 * m('gold', 1)


HOME = gc.new_game().units[0][:2]
# a caravel in the port of the town that TOWN opens, and the soldier who stands there
PORT, SOLDIER = (47, 41), 71
IN_PORT = AMERICA + [('poke', [(n, N, v) for n, v in (('ux', 47), ('uy', 41), ('utype', 13), ('uspec', 19), ('unation', 0), ('uboard', 0), ('uflag', 0), ('umoves', 12))] + [('nu', 0, N + 1)])] + SHIP + TOWN
ABOARD = drag((166, 136), (10, 152))
# the cursor alone, in the middle of the view
LOOK = 30, 40
HINTS = [('poke', [('options', 0, 16)])]                # (the hints are on)
LOOKING = AMERICA + [('poke', [('sel', 0, 255), ('viewing', 0, 1), ('curx', 0, LOOK[0]), ('cury', 0, LOOK[1])])]
CASES = {
    'title': (AMERICA, dict(title=0, turn=1, px=40, py=117)),
    'wait': (AMERICA + SHIP, dict(sel=0)),
    'town': (AMERICA + SHIP + TOWN, dict(sel=255, in_europe=0), lambda m: m('open_col') != 255),
    'leave a town': (AMERICA + SHIP + TOWN + bar('Exit'), dict(open_col=255)),
    'field': (AMERICA + SHIP + TOWN + drag((12, 76), (60, 52)), {}, lambda m: field(m) == 2),        # (he worked in the south west)
    'to a building': (AMERICA + SHIP + TOWN + drag((12, 76), (100, 56)), {}, lambda m: m('open_col') != 255 and field(m) is None),
    'gear back': (AMERICA + SHIP + TOWN + drag((166, 136), (100, 175)), {}, lambda m: muskets(m) == 50),           # (the soldier outside the town: to the warehouse)
    'a new America': (click(40, 34) + click(40, 92) + click(40, 60) + click(100, 100) * 2, dict(title=0, nc=0, turn=1), lambda m: [m('unation', i) for i in range(m('nu'))].count(0) == 3),       # (nobody but the natives and his own three)
    'gear again': (AMERICA + SHIP + TOWN + drag((166, 136), (100, 175)) + drag((245, 175), (166, 136)), {}, lambda m: m('open_col') != 255 and muskets(m) == 0 and m('outsider') < 254),
    'a job': (AMERICA + SHIP + TOWN + bar('Jobs') + click(100, 60), dict(menu=0), lambda m: m('open_col') != 255 and field(m) is not None and m.ram[RECORDS + m('open_col') * economy.SIZE + economy.R_FOLK] == 5),        # (a lumberjack)
    'waits for the ship': (IN_PORT + ABOARD + ABOARD, {}, lambda m: m('uflag', SOLDIER) == 16),
    'and no longer': (IN_PORT + ABOARD + drag((166, 136), (230, 136)), {}, lambda m: m('uflag', SOLDIER) == 0),
    **{f'outside: {name}': (IN_PORT + click(166, 136) + click(166, 136) + click(60, 8 * line + 12), dict(menu=0), lambda m, to=to: m('open_col') != 255 and m('uflag', SOLDIER) == to)
       for name, line, to in (('fortify', 3, 1), ('sentry', 2, 16))},
    'fortified, and awake again': (IN_PORT + click(166, 136) + click(166, 136) + click(60, 36) + click(166, 136) + click(60, 20), dict(menu=0), lambda m: m('open_col') != 255 and m('uflag', SOLDIER) == 0),
    'another profession': (IN_PORT + click(166, 136) + click(166, 136) + click(60, 44), {}, lambda m: m('menu') != 0 and m('menu_n') > 6),
    'a hint in a town': (HINTS + IN_PORT + [('move', 250, 150)] * 3 + click(250, 150), dict(hint=0, tutored=1), lambda m: m('open_col') != 255),
    'a hint in Europe': (HINTS + DOCKS + [('move', 250, 150)] * 3 + click(250, 150), dict(hint=0, in_europe=1), lambda m: m('tutored', 1) == 32),
    'the ship is chosen': (IN_PORT + ABOARD + bar('Exit'), dict(open_col=255, sel=N)),
    'they sail': (IN_PORT + ABOARD + bar('Exit') + click(152, 72), {}, lambda m: [m('ux', N), m('uy', N), m('ux', SOLDIER), m('uy', SOLDIER), m('uboard', SOLDIER)] == [48, 40, 48, 40, N + 1]),
    'the last one stays': (IN_PORT + drag((12, 76), (10, 152)), {}, lambda m: m('open_col') != 255 and field(m) is not None),
    'from his work to the ship': (IN_PORT + drag((166, 136), (60, 52)) + drag((12, 76), (10, 152)), {}, lambda m: m('open_col') != 255 and m('uflag', m('outsider')) == 16 and m('utype', m('outsider')) == 0),       # (the soldier goes in first, for two to be there)
    'a report': (AMERICA + bar('Reports') + click(100, 20), dict(leaf=2, menu=0)),
    'out of a report': (AMERICA + bar('Reports') + click(100, 20) + bar('Back', 'Previous'), dict(leaf=0, menu=0, turn=1)),
    'the pedia': (AMERICA + bar('Pedia') + click(150, 12) + click(20, 20), dict(leaf=8, menu=0, opened=1)),
    'europe': (AMERICA + bar('Europe'), dict(in_europe=1)),
    'a line in europe': (AMERICA + bar('Europe') + click(200, 60) + click(200, 60), dict(in_europe=1, entry=14)),
    'arm somebody in europe': (DOCKS + drag((245, 175), (168, 150)), {}, lambda m: m('utype', N) == 1 and money(m) < 1800),
    'and sell the muskets': (DOCKS + drag((245, 175), (168, 150)) + drag((168, 150), (20, 175)), {}, lambda m: m('utype', N) == 0 and money(m) < 1800),
    'stay on the docks': (DOCKS + click(168, 150) + click(200, 12) + bar('Sail'), dict(menu=0, in_europe=1), lambda m: m('ux', N) == 241 and m('ux', N + 1) == 242),
    'buy and sail': (DOCKS + drag((232, 175), (90, 120)) + drag((90, 120), (60, 130)), dict(nhold=1), lambda m: m('ux', N) == 242 and m('ux', N + 1) == 242 and money(m) < 1800),
    'buy 30': (DOCKS + shift_drag((232, 175), (90, 120), '3', '0', 'ENTER'), dict(nhold=1, hold_tons=30, naming=0, in_europe=1), lambda m: money(m) < 1800),
    'buy none': (DOCKS + shift_drag((232, 175), (90, 120), '3', '0', 'caps+1'), dict(nhold=0, naming=0, in_europe=1), lambda m: money(m) == 1800),
    'sell 10 of 100': (DOCKS + drag((232, 175), (90, 120)) + shift_drag((88, 152), (20, 175), '1', '0', 'ENTER'), dict(nhold=1, hold_tons=90, naming=0)),
    'all, by OK': (DOCKS + drag((232, 175), (90, 120)) + shift_drag((88, 152), (20, 175)) + bar('OK'), dict(nhold=0, naming=0)),
    'load 7 and unload 5': (IN_PORT + drag((166, 136), (100, 175)) + shift_drag((245, 175), (10, 152), '7', 'ENTER') + shift_drag((95, 152), (100, 175), '5', 'ENTER'), dict(nhold=1, hold_tons=2, naming=0), lambda m: m('open_col') != 255),
    'leave europe': (AMERICA + bar('Europe') + bar('Exit'), dict(in_europe=0)),
    'next turn': (AMERICA + bar('Next turn'), dict(turn=2)),
    'menu': (AMERICA + SHIP + bar('Orders'), dict(sel=0), lambda m: m('menu') != 0),
    'menu closed': (AMERICA + SHIP + bar('Orders') + click(20, 150), dict(sel=0, menu=0)),
    'sentry by menu': (AMERICA + SHIP + bar('Orders') + click(100, 20), dict(menu=0), lambda m: m('sel') != 0 and m('uflag', 0) != 0),
    'go there': (AMERICA + SHIP + drag((200, 60), (200, 62)), {}, lambda m: [m('ux'), m('uy')] != HOME),          # (held: the ship sets off)
    **{f'arrows {name}': (LOOKING + arrows(*held), dict(sel=255), lambda m, to=to: (m('curx') - LOOK[0], m('cury') - LOOK[1]) == to) for name, held, to in (
        ('up and left', [(5, 10)], (-1, -1)), ('up and right', [(4, 2), (6, 10), (2, 2)], (1, -1)), ('down and left', [(1, 3), (9, 10), (8, 3)], (-1, 1)), ('down and right', [(10, 30)], (1, 1)),
        ('right', [(2, 30)], (1, 0)), ('up, a tap', [(4, 2)], (0, -1)), ('up, then left', [(4, 10), (0, 10), (1, 10)], (-1, -1)))},
    'look round': (AMERICA + SHIP + right(100, 100), dict(sel=255, viewing=1)),
    'the little map': (LOOKING + click(232, 184), dict(sel=255, curx=12, cury=20, vx=4, vy=15)),              # (at the end of the wood: two squares to a pixel)
    'the little map, a unit chosen': (AMERICA + SHIP + click(241, 199), dict(sel=0, vx=22, vy=45)),           # (below the picture)
    'beside the little map': (AMERICA + SHIP + click(100, 199), dict(sel=0, menu=0, turn=1, mouse_out=8)),
    'back from the strip': (LOOKING + [('move', 100, 205), ('move', 100, 60)], dict(px=100, py=76, mouse_out=0)),
    'a new trade route': (AMERICA + SHIP + [('key', 't')] + click(60, 92), dict(orders=5, o_route=0, o_edit=0)),
    'no strip in a town': (AMERICA + SHIP + TOWN + [('move', 100, 205)], dict(py=207, mouse_out=0)),
}


def one(name, tmp):
    events, want, *more = CASES[name]
    m = run(events, tmp, re.sub(r'\W', '_', name))
    bad = {k: (m(k), v) for k, v in want.items() if m(k) != v}
    if more and not more[0](m): bad['else'] = {k: m(k) for k in ('sel', 'open_col', 'turn', 'context', 'menu')}
    return name, bad


def main(names):
    with tempfile.TemporaryDirectory(prefix='colon_mouse_') as tmp, ThreadPoolExecutor(3) as x:
        got = list(x.map(lambda n: one(n, tmp), names or CASES))
    for name, bad in got: print(f'{name}: ' + (f'(game, wanted) {bad}' if bad else 'as it ought to be'))
    return int(any(b for _, b in got))


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
