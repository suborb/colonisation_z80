#!/usr/bin/env python3
"""The Aquarius+ version in its emulator without a window (tools/aqemu): plays build/aqplus/sd by keys and mouse and reads the text on the screen.
  aq_check.py [name ...]     `make aqplus` first"""
import re, shutil, subprocess, sys, tempfile
from collections import Counter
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
        self.t, self.lines, self.dat, self.looks, self.card, self.files = 390, [], dat, [], {}, {}           # card: files put there before (None: taken away); files: what the game has written
        self.key('enter', 60); self.lines.append(f'{self.t} type run "colony.aqx"'); self.t += 250

    def key(self, name, wait=40):                       # 'x', 'ctrl x' or 'shift x'
        *held, k = name.split()
        for h in held: self.lines.append(f'{self.t} down {KEYS[h]}'); self.t += 2
        self.lines.append(f'{self.t} key {KEYS[k]}'); self.t += 6
        for h in held: self.lines.append(f'{self.t} up {KEYS[h]}')
        self.t += wait

    def click(self, x, y, wait=40, button=1):           # in the pixels of the 320 x 200 screen
        for b, n in ((0, 4), (button, 4), (0, wait)): self.lines.append(f'{self.t} mouse {x} {y} {b}'); self.t += n

    def look(self): self.lines += [f'{self.t} peek 22 0 2000', f'{self.t} peek {aqplus.PAGE[1]} {0x3800} 2000']; self.looks += ['text', 'letters']        # (what is on the screen; the letters from 128 on are cut by the pointer: which ones they are is in the memory)
    def shot(self, name): self.lines.append(f'{self.t} shot {name}')
    def var(self, name, n=1):
        a = symbol(name); assert a < 0xC000, f'{name} is in a code bank'
        self.lines.append(f'{self.t} peek {56 + (a >> 14)} {a & 0x3FFF} {n}'); self.looks.append('bytes')

    def poke(self, name, *values, at=0):
        a = symbol(name) + at; assert a < 0xC000, f'{name} is in a code bank'
        self.lines.append(f'{self.t} poke {aqplus.MAIN5 if a >= 0x8000 else 56 + (a >> 14)} {a & 0x3FFF} ' + ' '.join(map(str, values)))

    def picture(self):
        """the picture in the memory, the video RAM, and how many squares found no tile of their own"""
        a = symbol('_tiles_short')
        for page, n in [(aqplus.PICTURE + i, 16384) for i in range(3)] + [(20, 16384)]:
            self.lines.append(f'{self.t} peek {page} 0 {n}'); self.looks.append('bytes')
        self.lines.append(f'{self.t} peek {56 + (a >> 14)} {a & 0x3FFF} 2'); self.looks.append('bytes')
        self.var('_tiles_set')

    def run(self):
        """what each look() and var() saw: a screen as 25 lines, the bytes of a variable"""
        with tempfile.TemporaryDirectory() as d:
            sd, script = Path(d) / 'sd', Path(d) / 'script'
            shutil.copytree(SD, sd); (Path(d) / 'profile').mkdir()
            if not self.dat: (sd / 'colony.dat').unlink()
            for f, b in self.card.items(): (sd / f).write_bytes(b) if b is not None else (sd / f).unlink()
            script.write_text('\n'.join(self.lines + [f'{self.t} exit']) + '\n')
            r = subprocess.run([EMU, sd, Path(d) / 'profile', script], capture_output=True, text=True, timeout=400)
            self.files = {f.name: f.read_bytes() for f in sd.iterdir() if f.name.endswith(('.sav', '.new'))}
        seen = [bytes.fromhex(m) for m in re.findall(r'^\d+ \d+:\w+ ([0-9A-F ]+)$', r.stdout, re.M)]
        assert r.returncode == 0 and len(seen) == len(self.looks), r.stderr or 'the emulator stopped'
        whole = lambda n: bytes(b if a > 127 else a for a, b in zip(seen[n], seen[n + 1]))
        lines = lambda v: [''.join(chr(c) if 32 <= c < 127 else ' ' for c in v[80 * i:80 * i + 80]) for i in range(25)]
        return [lines(whole(n)) if k == 'text' else v for n, (k, v) in enumerate(zip(self.looks, seen)) if k != 'letters']


def settled(s, hints=False):
    """America with its towns, from the title; without the beginners' hints, unless they are asked for"""
    s.click(100, 96, 150)
    for _ in range(3): s.key('enter', 80)
    if not hints: s.poke('_options', 39)                    # (src/game.h: 7, and NO_HINTS)


def has(screen, *words):
    text = '\n'.join(screen)
    for w in words: assert w in text, f'"{w}" is not on the screen:\n' + '\n'.join(l.rstrip() for l in screen if l.strip())


def left_of(video): return 4 if all(video[y * 128:y * 128 + 2] == bytes((128, 0)) for y in range(1, 25)) else 0          # the picture's first column: in the middle, or beside the panel


def right(seen, where=None):
    """does every square of the screen show what is in the picture, in the palette that does it best?  (`seen`: the six things of picture()).  How many do not do it exactly, and how many had to share.  `where`: gets the squares that are wrong"""
    a, b, c, v, short, which = seen
    px, near = a + b + c, aqplus.nearest(aqplus.palettes(which[0]))
    inexact = wrong = 0
    left = left_of(v)
    for sq in range(768):
        x, y = sq % 32 * 8, sq // 32 * 8
        want = [px[(y + j) * 256 + x + i] for j in range(8) for i in range(8)]
        lo, hi = v[(y // 8 + 1) * 128 + (x // 8 + left) * 2:][:2]
        t, p = lo | (hi & 1) << 8, hi >> 4 & 3
        has = [n for q in v[t * 32:t * 32 + 32] for n in (q >> 4, q & 15)]
        cost = [sum(aqplus.cost(w, near[k][w][0]) for w in want) for k in range(4)]
        inexact += min(cost) > 0
        bad = cost[p] != min(cost) or any(has[i] != near[p][want[i]][1] for i in range(64))
        wrong += bad
        if bad and where is not None: where.append((sq % 32, sq // 32))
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
    s.picture(); s.click(148, 100, 60); s.picture(); s.key('esc', 60); s.key('e', 80); s.picture(); s.key('esc', 60); s.key('ctrl 6', 60); s.picture()
    seen = s.run(); said = []
    for i in range(0, len(seen), 6):
        inexact, wrong, short = right(seen[i:i + 6]); said.append(inexact)
        assert not wrong and not short, f'picture {i // 6}: {wrong} squares are wrong, {short} without a tile'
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
    for i in range(0, len(seen), 6):
        inexact, wrong, short = right(seen[i:i + 6])
        v = seen[i + 3]; used.append(len({(v[p], v[p + 1] & 1) for y in range(1, 25) for p in range(y * 128, y * 128 + 80, 2)}))
        bad.append(wrong)
        assert short or not wrong, f'{wrong} squares are wrong'
        last = short
    return f'{len(used)} views; tiles in use: {min(used)} to {max(used)}; squares that show one like theirs: {bad}; in all {last}'


def traced(s, name):
    """what the sound chips were given, from now on: read after run()"""
    s.lines.append(f'{s.t} trace {name}')


def heard(name): return [(int(t), int(p, 16), int(v)) for t, p, v in (l.split() for l in Path(name).read_text().splitlines())]


def sound():
    """each sound effect: every sample that tools/sounds.py unpacks at the rate it goes out here, two lines apart; then silence.  And one in the place of another"""
    import sounds
    s = Session(); s.click(100, 96, 100); at = symbol('_noise'); GAP = 345
    packed = (aqplus.ASSETS / 'colony.snd').read_bytes()
    entries = [tuple(map(int, m)) for m in re.findall(r'defw    (\d+)\n\s+defb    (\d+)\n\s+defw    (\d+), (\d+)', (ROOT / 'build/aqplus/gen/sound.inc').read_text())]
    with tempfile.TemporaryDirectory() as d:
        traced(s, f'{d}/a')
        begin = []
        for n in list(range(len(entries))) + [7, 1]:
            begin.append(s.t); s.lines.append(f'{s.t} poke {56 + (at >> 14)} {at & 0x3FFF} {n}'); s.t += GAP if n != 7 or len(begin) < 20 else 60
        s.look(); s.run()
        dac = [(t, v) for t, p, v in heard(f'{d}/a') if p == 0xEC]
    worst, whole = 0, 0
    for i, n in enumerate(list(range(len(entries))) + [7, 1]):
        got = [x for x in dac if begin[i] * 262 <= x[0] < (begin[i + 1] if i + 1 < len(begin) else 1 << 30) * 262]
        got = got[next(j for j, (x, y) in enumerate(zip(got, got[1:])) if y[0] - x[0] > 100) + 1:]           # (it is read from the card)
        lo, hi, step, size = entries[n]
        mine, now, k = sounds.unpack(packed[(hi << 16) + lo:][:size]), 128, 0
        want, part = [], 0
        while k < len(mine):
            part += step; k += part >> 8; part &= 255
            if k: now = mine[min(k, len(mine)) - 1]
            want.append(max(0, min(255, 2 * now - 128)))         # (twice as loud as on the Next: sound.asm)
        cut = i == len(entries)
        assert cut and 6000 < len(got) or len(got) >= len(want), f'sound {n}: {len(got)} samples of {len(want)}'
        m = min(len(got), len(want))
        bad = next((j for j in range(m) if got[j][1] != want[j]), None)
        assert bad is None or cut and bad > m - 300, f'sound {n}: sample {bad} of {len(want)} is {got[bad][1]}, not {want[bad]}'
        assert cut or got[-1][1] == 128 and len(got) - len(want) < 900, f'sound {n} does not end well: {len(got)} samples of {len(want)}, the last {got[-1][1]}'
        gaps = Counter(b[0] - a[0] for a, b in zip(got, got[1:m])); whole += sum(gaps.values()); worst += sum(c for g, c in gaps.items() if not 1 <= g <= 3)
    assert worst < 60, f'{worst} of {whole} samples come at a wrong time'
    return f'{len(entries)} sounds, {whole} samples; {worst} more than a line early or late'


def tune():
    """the title's tune for a minute: in each frame the AYs have what the stream says, and it is 50 of its frames a second"""
    import music
    s = Session()
    with tempfile.TemporaryDirectory() as d:
        s.lines.append(f'{s.t - 200} trace {d}/a'); s.t += 3600
        s.look(); s.run()
        ay = heard(f'{d}/a')
    data, _ = music.one(3); want = music.decode(data)
    regs, chosen, ticks, last = {0xF6: [0] * 16, 0xF8: [0] * 16}, {}, [], None
    for t, p, v in ay:
        if p == 0xEC: continue
        if p in (0xF7, 0xF9):
            if p == 0xF7 and v == 0 or (last is not None and t - last > 100): ticks.append((t, {k: r[:] for k, r in regs.items()}))
            chosen[p - 1] = v; last = t
        else: regs[p][chosen[p]] = v
    # the state after a tick is there when the next begins
    def state(r): return [(r[k][8 + c] & 15, (r[k][2 * c] | r[k][2 * c + 1] << 8) if r[k][8 + c] else 0) for k in (0xF6, 0xF8) for c in range(3)]
    seen = [(t, state(r)) for t, r in ticks]
    frames = [[(v, p if v else 0) for v, p, _ in f] for f in zip(*want)]
    first = next(i for i in range(len(seen)) if seen[i + 1:i + 61] and [x for _, x in seen[i:i + 60]] == frames[:60])
    n = next((k for k in range(min(len(seen) - first, len(frames))) if seen[first + k][1] != frames[k]), min(len(seen) - first, len(frames)))
    assert n > 2500 or n == len(frames), f'{n} frames of the tune, then {seen[first + n][1]}, not {frames[n]}'
    pace = (n - 1) * 262 * 60 / (seen[first + n - 1][0] - seen[first][0])
    assert 49.5 < pace < 50.5, pace
    return f'{n} frames, {pace:.1f} a second'


def saving():
    """a game is saved, goes on, and is loaded again; the file, on another card, is loaded from the title; a second save takes the first's place; one with a wrong byte is refused"""
    def slot(s, line):                                  # of the Game menu's first: 1 to 8 save, 9 to 16 load
        s.key('ctrl g'); s.key('enter', 60)
        for _ in range(line): s.key('down', 30)
        s.key('enter', 120); s.look(); s.key('enter', 80)
    def sail(s, way): s.key(way, 80)                    # the caravel
    def state(s):
        for v, n in (('_turn', 1), ('_gold', 4), ('_nu', 1), ('_ux', 256), ('_uy', 256), ('_terrain_map', 4176), ('_seen_bits', 522)): s.var(v, n)
    s = Session(); settled(s); sail(s, 'left')
    state(s); slot(s, 1); sail(s, 'up'); state(s); slot(s, 9); state(s); slot(s, 10)
    r = s.run(); one = s.files['colony1.sav']
    before, saved, later, loaded, back, none = r[:7], r[7], r[8:15], r[15], r[16:23], r[23]
    assert later[3:5] != before[3:5] and back == before, 'what is loaded is not what was saved'
    assert set(s.files) == {'colony1.sav'} and one[:4] == b'COLN' and one[5] == before[0][0], s.files.keys()
    nu = before[2][0]
    t = Session(); t.card = {'colony1.sav': one}; t.click(100, 124, 100); t.look()          # (the title's Load a game)
    t.key('down', 30); t.key('enter', 200); t.look(); t.key('enter', 80); state(t); sail(t, 'up'); slot(t, 1)
    q = t.run(); has(q[0], 'Load 1')
    assert q[2:9] == before, 'on another card it is not the same'
    assert t.files['colony1.sav'][:8] == one[:8] and t.files['colony1.sav'] != one and len(t.files['colony1.sav']) == len(one)
    bad = bytearray(one); bad[3000] ^= 1
    u = Session(); u.card = {'colony1.sav': bytes(bad)}; settled(u); state(u); slot(u, 9); state(u)
    w = u.run(); assert w[:7] == w[8:], 'a damaged game was taken'
    return f'{len(one)} bytes, {nu} units'


def menus():
    s = Session(); s.look(); settled(s); s.look()
    s.key('ctrl g'); s.look(); s.key('esc')
    s.click(54, 4); s.look(); s.key('esc'); s.look()
    a, b, c, d, e = s.run()
    has(a, 'Start a Game in', 'America already', 'Use the arrows, then press Enter')
    has(b, 'Game|View|Orders|Reports|Trade|Pedia|Europe|Wait|Next turn', '1492', 'Caravel', 'Moves 4')
    has(c, 'Retire', 'Declare independence'); has(d, 'Sail to Europe', 'shift G')
    assert b == e, 'the map is not as it was after two menus'


def under():
    """a menu leaves none of the letters that were under it: Recruit, Purchase and Train in Europe"""
    s = Session(); settled(s); s.key('e', 120)
    for k in 'rpt': s.key(k, 90); s.look(); s.key('esc', 90)
    recruit, purchase, train = s.run()
    has(recruit, 'Whom shall we recruit?'); has(purchase, 'What shall we purchase?'); has(train, 'Which skill, of the University?')
    for seen, bad in ((recruit, ('grant', 'ondon', 'RScout')), (purchase, ('PMerchantman',)), (train, ('PurchOre',))):
        for b in bad: assert not any(b in l for l in seen), f'{b} shows through a menu'


ARROW = '#... ## ### #### ##### ###### ####### ######## ######## ##### ##.### #..### ....### ....### .....#'.split()        # (the solid pixels, by line)


def cut_out(seen, shapes, said, solid, where):
    """what is seen of the letters is what they are, without the pixels `solid`; how many of their lines are cut"""
    cut = 0
    for c in range(2000):
        for j in range(8):
            over = sum(3 << 6 - 2 * i for i in range(4) if (c % 80 * 4 + i, c // 80 * 8 + j) in solid)
            whole = shapes[said[c] * 8 + j]; assert shapes[seen[c] * 8 + j] == whole & ~over, f'{where}: the letter in row {c // 80}, column {c % 80}'
            cut += whole & over > 0
    return cut


def letters_seen(s): s.lines += [f'{s.t} peek 22 0 2000', f'{s.t} peek 21 0 2048', f'{s.t} peek {aqplus.PAGE[1]} {0x3800} 2000']; s.looks += ['bytes'] * 3


def pointer():
    """the letters are over the pointer, a sprite: under it they are without what the arrow covers, and nowhere else; and whole again when it has gone"""
    at = [(60, 2), (271, 93), (277, 171), (3, 3), (318, 90), (262, 190), (269, 101), (100, 100)]
    s = Session(); settled(s); s.key('c', 60)
    for x, y in at: s.lines.append(f'{s.t} mouse {x} {y} 0'); s.t += 12; letters_seen(s)
    r = s.run()
    cut = sum(cut_out(*r[3 * n:3 * n + 3], {(x + i, y + j) for j, l in enumerate(ARROW) for i, c in enumerate(l) if c == '#'}, f'pointer at {x}, {y}') for n, (x, y) in enumerate(at))
    assert cut > 30, cut
    return f'{cut} lines of letters cut'


def dragged():
    """the same for what is dragged, which is there instead of the arrow: a good in Europe; and the arrow again after it"""
    at = [(60, 20), (70, 27), (91, 28), (106, 26), (149, 25), (121, 52), (130, 100), (270, 53), (46, 188), (37, 19)]
    s = Session(); settled(s); s.key('e', 120)
    s.lines.append(f'{s.t} mouse 200 184 0'); s.t += 8; s.lines.append(f'{s.t} mouse 200 184 1'); s.t += 50               # (all of Europe is drawn again when a good is chosen)
    for x, y in at: s.lines.append(f'{s.t} mouse {x} {y} 1'); s.t += 12; letters_seen(s); s.lines.append(f'{s.t} peek 20 {506 * 32} 128'); s.looks.append('bytes')
    s.lines.append(f'{s.t} mouse 60 20 0'); s.t += 30; letters_seen(s)
    r = s.run(); cut = 0
    for n, (x, y) in enumerate(at):
        t = r[4 * n + 3]; assert any(t), 'nothing is dragged'
        solid = {(max(x - 8, 32) + i, y - 8 + j) for j in range(16) for i in range(16) if t[(j // 8 * 2 + i // 8) * 32 + j % 8 * 4 + i % 8 // 2] >> (0 if i & 1 else 4) & 15}
        cut += cut_out(*r[4 * n:4 * n + 3], solid, f'dragged to {x}, {y}')
    assert cut > 20, cut            # (or there was nothing to see)
    assert cut_out(*r[-3:], {(60 + i, 20 + j) for j, l in enumerate(ARROW) for i, c in enumerate(l) if c == '#'}, 'the arrow after it')
    return f'{cut} lines of letters cut'


def moves():
    """the others' moves are shown at the end of a turn, unless the Options menu says not; the units go where they would have gone"""
    def turn(shown):
        s = Session(); settled(s); s.key('ctrl g'); [s.key('down') for _ in range(3)]; s.key('enter'); s.look()             # (the fourth line)
        for _ in range(3): s.key('enter'); s.key('down')
        s.look()
        if shown:
            for _ in range(3): s.key('up'); s.key('enter')
        else: [s.key('up') for _ in range(3)]
        s.key('esc', 100); s.key('n', 1)
        for _ in range(40): s.t += 15; s.var('_turn')
        s.var('_ux', 160); s.var('_uy', 160); s.var('_options')
        menu, off, *turns, x, y, options = s.run()
        rows = lambda t: [l.split()[-1] for l in (l[:64] for l in t) if 'Moves ' in l or 'Slide ' in l]
        assert (rows(menu), rows(off)) == (['on'] * 3 + ['off'], ['off'] * 4), (rows(menu), rows(off))
        assert options[0] & 7 == (7 if shown else 0), options
        return turns.index(next(t for t in turns if t[0] == 2)) * 15, x, y
    (long, *there), (short, *same) = turn(True), turn(False)
    assert there == same, 'the moves differ'
    assert long > short + 60, (long, short)
    print(f'  the first turn: {long} frames with the moves shown, {short} without')


def town():
    s = Session(); settled(s); s.click(86, 82, 60); s.look(); s.key('b'); s.look(); s.key('esc'); s.key('esc', 80); s.look()
    a, b, c = s.run()
    has(a, 'Exit|Build|Buy|Jobs', 'Georgetown', 'Population 1', 'No ship or wagon here'); has(b, 'Cost to finish', 'Never mind'); has(c, '1492')


def clicks():
    """in a full town only what has changed is drawn again: the screen is the same as when all of it is (after a menu)"""
    import economy as ec
    s = Session(); settled(s); s.click(86, 82, 90)
    jobs = [0, 8, 17, 16, 13, 9, 9, 10, 14, 15, 12]
    s.poke('_rec', len(jobs), at=ec.R_POP); s.poke('_rec', *(v for j in jobs for v in (j, 19)), at=ec.R_FOLK); s.poke('_rec', 0, 255, 1, 255, 255, 255, 255, 255, at=ec.R_FIELD)
    s.poke('_rec', *[255] * 6)                                                  # (every building)
    def both(): s.picture(); s.look(); s.key('c', 80); s.key('esc', 120); s.picture(); s.look()
    steps = [('g',), ('right',), ('right', 'right'), ('right', 'g'), ('left',) * 6, ('up',) + ('right',) * 4]
    for keys in steps:
        for k in keys: s.key(k, 60)
        both()
    r = s.run()
    for i, keys in enumerate(steps):
        a, b = r[14 * i:14 * i + 7], r[14 * i + 7:14 * i + 14]
        n = sum(x != y for p, q in zip(a[:3], b[:3]) for x, y in zip(p, q))
        assert not n, f'after {keys} {n} pixels are not as they ought to be'
        assert a[6] == b[6], f'after {keys}: ' + '; '.join(f'{x.strip()} -> {y.strip()}' for x, y in zip(a[6], b[6]) if x != y)
    assert len({bytes(r[14 * i + 1]) + bytes(r[14 * i + 2]) for i in range(len(steps))}) == len(steps), 'the clicks change nothing'


def port():
    """the same in Europe: ships, people and goods chosen, bought, sold, armed, put aboard, by mouse and by key"""
    s = Session(); settled(s); s.var('_nu'); n = s.run()[0][0]
    s = Session(); settled(s)
    for i, (kind, spec) in enumerate(((14, 19), (13, 19), (0, 19), (0, 2), (0, 24))):
        for name, v in dict(ux=241, uy=0, utype=kind, uspec=spec, unation=0, uboard=0, uflag=0).items(): s.poke(f'_{name}', v, at=n + i)
    s.poke('_nu', n + 5); s.poke('_gold', 136, 19, 0, 0); s.key('e', 120)
    def drag(a, b):
        for (x, y), held, n in ((a, 0, 4), (a, 1, 50), (b, 1, 20), (b, 0, 90)): s.lines.append(f'{s.t} mouse {x} {y} {held}'); s.t += n
    good = lambda i: (32 + 16 * i + 8, 184); ship = lambda i: (32 + 84 + 18 * i + 8, 128); hold = lambda i: (32 + 84 + 12 * i + 5, 158); man = lambda i: (32 + 160 + 2 + 13 * i + 6, 158)
    steps = dict(rum=lambda: s.click(*good(9), 60), muskets=lambda: s.click(*good(15), 60), ship=lambda: s.click(*ship(1), 60), first=lambda: s.click(*ship(0), 60), buy=lambda: drag(good(13), ship(0)), key=lambda: s.key('l', 90), next=lambda: s.key('right', 60),
                 sell=lambda: drag(hold(0), good(13)), arm=lambda: drag(good(15), man(0)), aboard=lambda: drag(man(1), ship(0)), who=lambda: s.key('c', 60), all=lambda: s.key('a', 90))
    for go in steps.values(): go(); s.picture(); s.look(); s.key('r', 60); s.key('esc', 150); s.picture(); s.look()           # (after a menu all of it is drawn)
    r = s.run(); seen = []
    for i, name in enumerate(steps):
        a, b = r[14 * i:14 * i + 7], r[14 * i + 7:14 * i + 14]; has(a[6], 'London'); seen.append((a[0], a[1], a[2], tuple(a[6])))
        d = [(p % 256, p // 256 + 64 * k) for k in range(3) for p, (x, y) in enumerate(zip(a[k], b[k])) if x != y]
        assert not d, f'after {name} {len(d)} pixels are not as they ought to be, from {min(d)} to {max(d)}'
        assert a[6] == b[6], f'after {name}: ' + '; '.join(f'{x.strip()} -> {y.strip()}' for x, y in zip(a[6], b[6]) if x != y)
    still = [n for n, a, b in zip(list(steps)[1:], seen, seen[1:]) if a == b]; assert not still, f'{still} change nothing'


GEORGETOWN, UNITS = (47, 41), 101                       # in America: where it is, and how many units there are at the start
def busy(s, people, outside, ships):
    """Georgetown with every building, so many people in it and outside, and so many ships and wagons in port, the first two laden"""
    import economy as ec
    units = [(0, 19), (1, 24), (2, 20), (5, 19), (4, 19), (11, 19)][:outside] + [(14, 0), (12, 0), (15, 0)][:ships]
    for n, (kind, spec) in enumerate(units):
        for a, v in zip(('_ux', '_uy', '_utype', '_uspec', '_unation', '_uboard', '_uflag', '_umoves', '_uwork'), (*GEORGETOWN, kind, spec, 0, 0, 0, 3, 32 if kind == 2 else 0)): s.poke(a, v, at=UNITS + n)
    s.poke('_nu', UNITS + len(units))
    if ships > 1:
        for n, (i, good, tons) in enumerate(((0, 5, 100), (0, 9, 40), (0, 15, 100), (1, 0, 100))):
            for a, v in zip(('_hold_ship', '_hold_good', '_hold_tons'), (UNITS + outside + i, good, tons)): s.poke(a, v, at=n)
        s.poke('_nhold', 4)
    s.click(86, 82, 90)
    jobs = [0, 0, 8, 17, 17, 16, 13, 13, 9, 9, 10, 14, 15, 5, 12][:people]
    s.poke('_rec', len(jobs), at=ec.R_POP); s.poke('_rec', *(v for i, j in enumerate(jobs) for v in (j, j if i % 2 else 19)), at=ec.R_FOLK)
    s.poke('_rec', 0, 1, 2, 13, 255, 255, 255, 255, at=ec.R_FIELD); s.poke('_rec', *[255] * 6)
    s.poke('_rec', *(v for n in (120, 60, 2, 0, 40, 30, 55, 100, 80, 10, 30, 0, 20, 100, 110, 250) for v in (n, 0)), at=ec.R_GOODS)
    s.key('right', 90); s.key('left', 150)


def tables(tiles, video):
    """what tiles.asm knows of the tiles is so: each is counted as often as it is on the screen, and is in the list of its sum, once"""
    word = lambda low, high, i: tiles[low + i] | tiles[high + i] << 8
    on = Counter(video[y * 128 + 2 * x] | (video[y * 128 + 2 * x + 1] & 1) << 8 for y in range(1, 25) for x in range(40))
    listed = {}
    for s in range(256):
        t, n = word(0x600, 0x700, s), 0
        while t:
            assert t not in listed, f'tile {t} is in two lists, or a list has no end'
            listed[t] = s; t = word(0x1000, 0x1200, t)
    for t in range(512):
        if 128 <= t < 132: continue                     # black, the bar, the little map's sea and land
        used = word(0x1400, 0x1600, t)
        assert used == on[t], f'tile {t} is counted {used} times and there {on[t]} times'
        assert (listed.get(t) == tiles[0x1800 + t]) if used else t not in listed, f'tile {t} is not in the list of its sum'


def panel():
    """the panel beside the map: what it says, a click on its little map, the tiles' tables after all sorts of screens"""
    s = Session(); settled(s); s.look(); a = symbol('_seen_bits')
    s.lines.append(f'{s.t} poke {aqplus.MAIN5} {a & 0x3FFF} ' + ' '.join(['255'] * 522)); s.key('c', 90)
    seen = lambda: (s.picture(), s.lines.append(f'{s.t} peek {aqplus.PAGE[32]} 8192 8192'), s.looks.append('bytes'))
    seen(); s.click(256 + 3 + 12, 8 + 20, 200); seen(); s.var('_vx'); s.var('_vy')
    for go in ('e', 'ctrl g', 'ctrl 6', 'z'): s.key(go, 120); s.key('esc', 150)
    s.click(86, 82, 120); s.key('esc', 150); s.key('c', 150); seen(); s.look()
    r = s.run(); first = [l[64:] for l in r[0]]; r, x, y = r[1:15] + r[17:], r[15][0], r[16][0]
    has(first, 'Spring 1492', 'Gold 0', 'Tax 0%', 'Population 11', 'Caravel', 'Moves 4')
    assert (x, y) == (12 - 8, 20 - 5), f'the click on the little map went to {x}, {y}'
    for i in range(0, 21, 7):
        assert not left_of(r[i + 3]); _, wrong, short = right(r[i:i + 6]); assert short or not wrong, f'{wrong} squares are wrong'
        tables(r[i + 6], r[i + 3])


def harbour():
    """towns with ships in port and people outside: where there are not enough tiles it is the sky and the roofs before it that are simpler, and nothing else; and the way back to the map is open"""
    said = []
    for people, outside, ships in ((7, 1, 1), (12, 2, 2), (15, 6, 3)):
        s = Session(); settled(s); busy(s, people, outside, ships); s.look(); s.picture(); s.key('esc', 120); s.look(); s.picture()
        r = s.run(); where = []
        has(r[0], 'Georgetown', f'Population {people}'); has(r[7], '1492'); right(r[1:7], where)
        assert all(x >= 8 and 2 <= y < 8 for x, y in where), f'{people} people, {ships} ships: wrong at {[p for p in where if p[0] < 8 or not 2 <= p[1] < 8]}'
        assert not right(r[8:14])[1], 'the map is wrong after the town'
        said.append(len(where))
    return f'squares of the sky that are not exact: {said}'


def hints():
    """the first town and Europe are explained, once"""
    s = Session(); settled(s, hints=True)
    def there(go): go(); s.look(); s.key('esc', 80); s.look(); s.key('esc', 80); go(); s.look(); s.key('esc', 80); s.look()       # (Esc answers the hint, then leaves)
    there(lambda: s.click(86, 82, 90)); there(lambda: s.key('e', 90))
    r = s.run()
    town, port = 'On the Colony Screen', 'The European Status Screen'
    shown = [(any(town in l for l in x), any(port in l for l in x)) for x in r]
    assert shown == [(True, False)] + [(False, False)] * 3 + [(False, True)] + [(False, False)] * 3, shown


def letters():
    """a menu that is closed leaves no letters: in a town and over the map"""
    def tried(start, menus):
        s = Session(); settled(s); start(s); s.look()
        for m in menus: s.key(m, 70) if isinstance(m, str) else s.click(*m, 70); s.look(); s.key('esc', 90); s.look()
        first, *r = s.run()
        for m, up, after in zip(menus, r[::2], r[1::2]):
            assert up != first, f'{m} opens nothing'
            assert after == first, f'after {m}: ' + '; '.join(f'{a.strip()} -> {b.strip()}' for a, b in zip(first, after) if a != b)
        return len(menus)
    n = tried(lambda s: s.click(86, 82, 90), ['j', 'c', 'b', 'j'])
    n += tried(lambda s: s.key('v', 60), ['ctrl g', 'ctrl v', 'ctrl o', 'ctrl r', 'ctrl t', 'ctrl p'])
    return f'{n} menus'


def reports():
    s = Session(); settled(s)
    for k in '23456789': s.key(f'ctrl {k}', 60); s.look(); s.key('enter' if k == '8' else 'esc', 60)
    s.look()
    *r, last = s.run()
    assert len({'\n'.join(x) for x in r}) == 8, 'two reports are the same'
    has(last, 'Game|View')


def europe():
    s = Session(); settled(s); s.key('e', 80); s.look()
    for k in 'rpt': s.key(k, 60); s.look(); s.key('esc', 60)
    s.key('esc', 60); s.look()
    a, r, p, t, b = s.run()
    has(a, 'London', 'Recruit', 'Press Enter for: '); has(r, 'Whom shall we recruit?', '164'); has(p, 'Frigate                   5000'); has(t, 'Which skill', 'Missionary'); has(b, 'Game|View')


def amounts():
    """with Shift it is asked how much: 30 tons are bought, 12 of them sold, and Esc buys nothing"""
    s = Session(); settled(s); s.var('_nu'); n = s.run()[0][0]
    s = Session(); settled(s)
    for name, v in dict(ux=241, uy=0, utype=14, uspec=19, unation=0, uboard=0, uflag=0).items(): s.poke(f'_{name}', v, at=n)
    s.poke('_nu', n + 1); s.poke('_gold', 8, 7, 0, 0); s.poke('_cur_good', 9); s.key('e', 80)             # (1800 gold, and rum)
    def typed(*keys):
        for k in keys: s.key(k, 60); s.look()
        for v in ('_nhold', '_hold_tons', '_naming'): s.var(v)
        return len(keys)
    typed('shift l', '3', '0', 'enter'); typed('shift u', '1', '2', 'enter'); typed('shift l', '4', 'esc')
    r = s.run()
    has(r[0], 'How much Rum', 'should be', 'Amount: 100_'); has(r[2], 'Amount: 30_'); has(r[7], 'should be sold', 'Amount: 30_'); assert not any('{' in l for x in (r[0], r[7]) for l in x)
    got = [tuple(b[0] for b in r[i:i + 3]) for i in (4, 11, 17)]
    assert got == [(1, 30, 0), (1, 18, 0), (1, 18, 0)], got


def news():
    """thirty turns: what they bring is told on the planks, and the town it is about is one key away"""
    s = Session(); settled(s)
    for _ in range(30): s.key('n', 240); s.look(); s.key('down', 30); s.key('enter', 80); s.look(); s.key('esc', 60); s.key('c', 60)
    seen = s.run(); told = [i for i in range(0, len(seen), 2) if any('News of the colonies' in l for l in seen[i])]
    assert told, 'no news in thirty turns'
    there = [i for i in told if any('Exit|Build' in l or 'Exit|Sail' in l for l in seen[i + 1])]
    assert there == told, (told, there)
    return f'{len(told)} turns with news'


def turns():
    s = Session(); settled(s)
    for _ in range(50): s.key('n', 240); s.key('enter', 30)       # (time for the others' moves; some are taken by the tribes' welcomes)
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
    """a new game: the two pages about the nation, and the leader's name with a capital, the apostrophe and a letter taken back"""
    s = Session()
    for _ in range(5): s.key('enter', 100); s.look()
    for k in ('shift o', "'", 'shift b', 'x', 'back', 'e'): s.key(k, 20)
    s.look()
    r = s.run(); has(r[0], 'Difficulty'); has(r[1], 'nation'); has(r[2], 'The Age of Expansion', 'the Old World.'); has(r[3], 'To reflect the great flow')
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
    a, b, c = s.run(); has(a, '1492 '); assert a != b and a == c, 'the map does not come back'


def no_file():
    s = Session(dat=False); s.look()
    has(s.run()[0], 'colony.dat could not be read')


def palettes():
    """a woodcut and the founding fathers have their own; the map after them has the usual ones"""
    s = Session(); settled(s); s.key('n', 400)                 # (the others' moves are shown)
    def see(): s.look(); s.picture()
    see(); s.key('enter', 100); see()
    for k in ('down', 'down', 'up'): s.key(k, 60); see()
    for _ in range(5): s.key('enter', 100); see()
    seen = s.run(); said = []
    for i in range(0, len(seen), 7):
        text, own = '\n'.join(seen[i]), seen[i + 6][0]
        inexact, wrong, short = right(seen[i + 1:i + 7])
        assert not wrong, f'picture {i // 7}: {wrong} squares are wrong, {short} without a tile, palettes {own}'
        assert own == (2 if 'Founding Father shall' in text else 1 if 'MEETING' in text else own if 'Turn' not in text else 0), (own, text)
        said.append((own, inexact))
    assert {o for o, _ in said} == {0, 1, 2} and said[-1][0] == 0, said
    return f'which palettes, and squares with a near colour: {said}'


def silent():
    """without the files of the sounds and the tunes the game goes on"""
    s = Session(); s.card = {'colony.snd': None, 'music.dat': None}; settled(s); a = symbol('_noise')
    s.lines.append(f'{s.t} poke {56 + (a >> 14)} {a & 0x3FFF} 1'); s.t += 60; s.key('ctrl g'); s.look()
    has(s.run()[0], 'Save or load a game')


def arrows():
    """two arrows together are a diagonal, one alone is not"""
    s = Session(); settled(s)
    def see(): s.var('_curx'); s.var('_cury')
    for name, v in (('_sel', 255), ('_viewing', 1), ('_curx', 30), ('_cury', 40)):              # the cursor alone, in the middle of the map
        a = symbol(name); s.lines.append(f'{s.t} poke {56 + (a >> 14)} {a & 0x3FFF} {v}')
    s.t += 20; see()
    for keys in ('up right', 'right down', 'down left', 'left up', 'up', 'left'): s.key(keys, 60); see()
    at = [v[0] for v in s.run()]; at = list(zip(at[::2], at[1::2]))
    went = [(c - a, d - b) for (a, b), (c, d) in zip(at, at[1:])]
    assert went == [(1, -1), (1, 1), (-1, 1), (-1, -1), (0, -1), (-1, 0)], went


def victory():
    """a war that is all but won (endings/war/colony2.sav): the picture comes before what is said of it, with a tile for every square, and the score names a honour"""
    s = Session(); s.card = {'colony1.sav': (ROOT / 'endings/war/colony2.sav').read_bytes()}
    s.click(100, 124, 100); s.key('down', 20); s.key('enter', 200)
    for way in '899': s.key(way, 60); s.key('down', 20); s.key('enter', 150); s.key('enter', 80)
    s.key('n', 0); looks = 110
    for _ in range(looks): s.look(); s.t += 5
    s.t += 200; s.picture(); s.key('enter', 200); s.look(); s.key('enter', 200); s.look()
    r = s.run(); before, seen, said, score = r[:looks], r[looks:looks + 6], r[-2], r[-1]
    assert not any('annihilated' in l for b in before for l in b), 'what is said of the victory flashes up before its picture'
    inexact, wrong, _ = right(seen)
    assert not wrong, f'the picture of victory: {wrong} squares are wrong'
    has(said, 'Royal Expeditionary Force annihilated!'); has(score, 'Independence:  doubled', 'give your name to', 'CONTINENT!:')
    return f'squares with a near colour: {inexact}'


CASES = dict(amounts=amounts, victory=victory, arrows=arrows, letters=letters, news=news, palettes=palettes, silent=silent, saving=saving, sound=sound, tune=tune, pictures=pictures, america=america, menus=menus, under=under, pointer=pointer, dragged=dragged, moves=moves, town=town, reports=reports, europe=europe, hints=hints, clicks=clicks, port=port, harbour=harbour, panel=panel, turns=turns, names=names, again=again, pedia=pedia, zoom=zoom, no_file=no_file)


def one(name):
    try: return name, True, CASES[name]() or ''
    except (AssertionError, subprocess.TimeoutExpired) as e: return name, False, str(e)


if __name__ == '__main__':
    with ThreadPoolExecutor(4) as pool: done = list(pool.map(one, sys.argv[1:] or CASES))
    for name, ok, what in done: print(f'{name}: {"as it ought to be" if ok else "WRONG"}' + (f' ({what})' if what else ''))
    sys.exit(not all(ok for _, ok, _ in done))
