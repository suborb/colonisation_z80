#!/usr/bin/env python3
"""The Aquarius+ version in its emulator without a window (tools/aqemu): plays build/aqplus/sd by keys and mouse and reads the text on the screen.
  aq_check.py [name ...]     `make aqplus` first"""
import re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import aqplus

ROOT = Path(__file__).resolve().parent.parent
EMU, SD = ROOT / 'build/aqemu/aqemu', ROOT / 'build/aqplus/sd'
MAP = (ROOT / 'build/aqplus/colony.map').read_text()
KEYS = {c: 4 + i for i, c in enumerate('abcdefghijklmnopqrstuvwxyz')} | {c: 30 + i for i, c in enumerate('1234567890')} \
    | dict(enter=40, esc=41, space=44, right=79, left=80, down=81, up=82, shift=225, ctrl=224, back=42) | {"'": 52}


def symbol(name): return int(re.search(rf'^{name}\s+= \$([0-9A-F]+) ;', MAP, re.M)[1], 16) & 0xFFFF


class Session:
    def __init__(self, dat=True):
        self.t, self.lines, self.dat, self.looks = 390, [], dat, []
        self.key('enter', 60); self.lines.append(f'{self.t} type run "colony.aqx"'); self.t += 250

    def key(self, name, wait=40):                       # 'x', 'ctrl x' or 'shift x'
        *held, k = name.split()
        for h in held: self.lines.append(f'{self.t} down {KEYS[h]}'); self.t += 2
        self.lines.append(f'{self.t} key {KEYS[k]}'); self.t += 6
        for h in held: self.lines.append(f'{self.t} up {KEYS[h]}')
        self.t += wait

    def click(self, x, y, wait=40, button=1):           # in the pixels of the 320 x 200 screen
        for b, n in ((0, 4), (button, 4), (0, wait)): self.lines.append(f'{self.t} mouse {x} {y} {b}'); self.t += n

    def look(self): self.lines += [f'{self.t} peek 22 0 2000']; self.looks.append('text')
    def shot(self, name): self.lines.append(f'{self.t} shot {name}')
    def var(self, name, n=1):
        a = symbol(name); assert a < 0xC000, f'{name} is in a code bank'
        self.lines.append(f'{self.t} peek {56 + (a >> 14)} {a & 0x3FFF} {n}'); self.looks.append('bytes')

    def picture(self):
        """the picture in the memory, the video RAM, and how many squares found no tile of their own"""
        a = symbol('_tiles_short')
        for page, n in [(aqplus.PICTURE + i, 16384) for i in range(3)] + [(20, 16384)]:
            self.lines.append(f'{self.t} peek {page} 0 {n}'); self.looks.append('bytes')
        self.lines.append(f'{self.t} peek {56 + (a >> 14)} {a & 0x3FFF} 2'); self.looks.append('bytes')

    def run(self):
        """what each look() and var() saw: a screen as 25 lines, the bytes of a variable"""
        with tempfile.TemporaryDirectory() as d:
            sd, script = Path(d) / 'sd', Path(d) / 'script'
            shutil.copytree(SD, sd); (Path(d) / 'profile').mkdir()
            if not self.dat: (sd / 'colony.dat').unlink()
            script.write_text('\n'.join(self.lines + [f'{self.t} exit']) + '\n')
            r = subprocess.run([EMU, sd, Path(d) / 'profile', script], capture_output=True, text=True, timeout=100)
        seen = [bytes.fromhex(m) for m in re.findall(r'^\d+ \d+:\w+ ([0-9A-F ]+)$', r.stdout, re.M)]
        assert r.returncode == 0 and len(seen) == len(self.looks), r.stderr or 'the emulator stopped'
        return [[''.join(chr(c) if 32 <= c < 127 else ' ' for c in v[80 * i:80 * i + 80]) for i in range(25)] if k == 'text' else v for k, v in zip(self.looks, seen)]


def settled(s):
    """America with its towns, from the title"""
    s.click(100, 96, 150)
    for _ in range(3): s.key('enter', 80)


def has(screen, *words):
    text = '\n'.join(screen)
    for w in words: assert w in text, f'"{w}" is not on the screen:\n' + '\n'.join(l.rstrip() for l in screen if l.strip())


def right(seen):
    """does every square of the screen show what is in the picture, in the palette that does it best?  (`seen`: the five things of picture()).  How many do not do it exactly, and how many had to share"""
    a, b, c, v, short = seen
    px, pal = a + b + c, aqplus.palette()
    pals = [[pal[i] for i in aqplus.PENS]] + [[tuple(map(int, x)) for x in q.split()] for q in aqplus.PICTURES]
    near = [[min((aqplus.error(x, q), n) for n, q in enumerate(q4)) for x in pal] for q4 in pals]
    inexact = wrong = 0
    for sq in range(768):
        x, y = sq % 32 * 8, sq // 32 * 8
        want = [px[(y + j) * 256 + x + i] for j in range(8) for i in range(8)]
        lo, hi = v[(y // 8 + 1) * 128 + (x // 8 + 4) * 2:][:2]
        t, p = lo | (hi & 1) << 8, hi >> 4 & 3
        has = [n for q in v[t * 32:t * 32 + 32] for n in (q >> 4, q & 15)]
        cost = [sum(min(255, near[k][w][0]) for w in want) for k in range(4)]
        inexact += min(cost) > 0
        wrong += cost[p] != min(cost) or any(has[i] != near[p][want[i]][1] for i in range(64))
    return inexact, wrong, int.from_bytes(short, 'little')


def pictures():
    """the map while it is scrolled to and fro and turns go by, menus over it, a town, Europe, a report, the title"""
    s = Session(); s.picture(); settled(s); s.picture()
    s.key('v', 20)
    for way in 'left up right down'.split():
        for i in range(12):
            s.key(way, 25)
            if i % 4 == 3: s.picture()
    s.key('ctrl g'); s.picture(); s.key('esc', 60)
    for _ in range(6): s.key('n', 60); s.key('enter', 60)
    s.picture(); s.click(180, 100, 60); s.picture(); s.key('esc', 60); s.key('e', 80); s.picture(); s.key('esc', 60); s.key('ctrl 6', 60); s.picture()
    seen = s.run(); said = []
    for i in range(0, len(seen), 5):
        inexact, wrong, short = right(seen[i:i + 5]); said.append(inexact)
        assert not wrong and not short, f'picture {i // 5}: {wrong} squares are wrong, {short} without a tile'
    return f'{len(said)} pictures; squares with a near colour in each: {said}'


def america():
    """all of America in view, from end to end: where there are more different squares than tiles, some show one that is like them"""
    s = Session(); s.click(100, 96, 150); a = symbol('_seen_bits')
    s.lines.append(f'{s.t} poke {aqplus.MAIN5} {a & 0x3FFF} ' + ' '.join(['255'] * 522))
    s.key('v', 30)
    way = ['left'] * 60 + ['up'] * 40
    for i in range(5): way += ['down'] * 14 + [('right', 'left')[i % 2]] * 50
    for i, k in enumerate(way):
        s.key(k, 25)
        if i % 7 == 6: s.picture()
    seen = s.run(); last = 0; used = []; bad = []; least = 999
    for i in range(0, len(seen), 5):
        inexact, wrong, short = right(seen[i:i + 5])
        v = seen[i + 3]; used.append(len({(v[p], v[p + 1] & 1) for y in range(1, 25) for p in range(y * 128 + 8, y * 128 + 72, 2)}))
        bad.append(wrong)
        assert short or not wrong, f'{wrong} squares are wrong'
        last = short
    return f'{len(used)} views; tiles in use: {min(used)} to {max(used)}; squares that show one like theirs: {bad}; in all {last}'


def menus():
    s = Session(); s.look(); settled(s); s.look()
    s.key('ctrl g'); s.look(); s.key('esc')
    s.click(86, 4); s.look(); s.key('esc'); s.look()
    a, b, c, d, e = s.run()
    has(a, 'Start a Game in', 'America already', 'Enter: do it')
    has(b, 'Game|View|Orders|Reports|Trade|Pedia|Europe|Wait|Next turn', 'Turn 1 ', 'Caravel  moves 4')
    has(c, 'Retire', 'Declare independence'); has(d, 'Sail to Europe', 'shift G')
    assert b == e, 'the map is not as it was after two menus'


def town():
    s = Session(); settled(s); s.click(118, 82, 60); s.look(); s.key('b'); s.look(); s.key('esc'); s.key('esc', 80); s.look()
    a, b, c = s.run()
    has(a, 'Exit|Build|Buy|Jobs', 'Georgetown', 'Population 1', 'No ship or wagon train is here'); has(b, 'Cost to finish', 'Never mind'); has(c, 'Turn 1 ')


def reports():
    s = Session(); settled(s)
    for k in '23456789': s.key(f'ctrl {k}', 60); s.look(); s.key('enter' if k == '8' else 'esc', 60)
    s.look()
    *r, last = s.run()
    assert len({'\n'.join(x) for x in r}) == 8, 'two reports are the same'
    has(last, 'Game|View')


def europe():
    s = Session(); settled(s); s.key('e', 80); s.look(); s.key('esc', 60); s.look()
    a, b = s.run()
    has(a, 'London', 'Recruit', 'Frigate         5000'); has(b, 'Game|View')


def turns():
    s = Session(); settled(s)
    for _ in range(40): s.key('n', 60); s.key('enter', 30)
    s.key('esc'); s.look()
    for v in ('_turn', '_nu', '_nc'): s.var(v)
    s.var('calls_top', 2); s.lines.append(f'{s.t} peek 56 512 3072'); s.looks.append('bytes')
    a, turn, units, towns, top, stack = s.run()
    assert turn[0] > 20, f'only turn {turn[0]}'
    assert int.from_bytes(top, 'little') == symbol('calls'), 'a banked call has not come back'
    free = next((i for i, b in enumerate(stack) if b), len(stack))
    assert free > 1024, f'{free} bytes of the stack left'
    return f'turn {turn[0]}, {units[0]} units, {towns[0]} towns; {3584 - free} bytes of stack used at most'


def names():
    """a new game: the leader's name with a capital, the apostrophe and a letter taken back"""
    s = Session()
    for _ in range(3): s.key('enter', 100); s.look()
    for k in ('shift o', "'", 'shift b', 'x', 'back', 'e'): s.key(k, 20)
    s.look()
    r = s.run(); has(r[0], 'Difficulty'); has(r[1], 'nation')
    has(r[-1], "O'Be")


def again():
    """retire, and the game begins again from its file"""
    s = Session(); settled(s)
    s.key('ctrl g'); s.key('down'); s.key('enter'); s.look(); s.key('down'); s.key('enter', 100)
    for _ in range(4): s.look(); s.key('enter', 300)
    r = s.run(); has(r[0], 'Do you really want to quit?')
    assert any('Start a Game in' in l for x in r[2:] for l in x), 'the title does not come back:\n' + '\n'.join(l.rstrip() for x in r for l in x if l.strip())


def pedia():
    s = Session(); settled(s); s.key('ctrl p'); s.look(); s.key('enter', 80); s.look(); s.key('enter', 80); s.look()
    a, b, c = s.run()
    has(a, 'Cargo Types', 'Founding Fathers'); has(b, 'Trade Goods'); has(c, 'Master Tobacconists', 'tobacco processing')


def zoom():
    s = Session(); settled(s); s.look(); s.key('x', 90); s.look(); s.key('esc', 90); s.look()
    a, b, c = s.run(); has(a, 'Turn 1 '); assert a != b and a == c, 'the map does not come back'


def no_file():
    s = Session(dat=False); s.look()
    has(s.run()[0], 'colony.dat could not be read')


CASES = dict(pictures=pictures, america=america, menus=menus, town=town, reports=reports, europe=europe, turns=turns, names=names, again=again, pedia=pedia, zoom=zoom, no_file=no_file)


def one(name):
    try: return name, True, CASES[name]() or ''
    except AssertionError as e: return name, False, str(e)


if __name__ == '__main__':
    with ThreadPoolExecutor(4) as pool: done = list(pool.map(one, sys.argv[1:] or CASES))
    for name, ok, what in done: print(f'{name}: {"as it ought to be" if ok else "WRONG"}' + (f' ({what})' if what else ''))
    sys.exit(not all(ok for _, ok, _ in done))
