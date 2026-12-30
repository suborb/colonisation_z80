#!/usr/bin/env python3
"""The Aquarius+ build's own part (docs/AQUARIUS.md).
  aqplus.py gen     build/aqplus/gen: which 16 KB page each of the program's banks is in (banks.inc), the text's colours and letters, letters.h
  aqplus.py pack    after linking: does it fit, and build/aqplus/sd/colony.dat, the banks one after another as plat_init() reads them
The banks have the Next's numbers, as in src/; the tables of assets/zxn say 8 KB pages, two to a bank."""
import re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ZXN, OUT = ROOT / 'assets/zxn', ROOT / 'build/aqplus'
CODE = [25, 24, 23, 31, 33, 34, 35, 36, 37, 38, 39, 40, 41, 6]
DATA = [20, 21, 22, 26, 27, 28, 29, 30, 32, 42, 43, 47]
DISC = [12, 13, 14, 15, 16, 17, 18, 19, 44, 45, 46, 4]         # read when needed, an 8 KB page at a time: pages.dat
FILES = {b: f'portraits_{b}.bin' for b in DISC} | {4: 'music_4.bin'}
FIRST, MAIN5 = 32, 58                           # the RAM's first page; bank 5's, which is always at $8000 (the bootstrap has the program in pages 56 to 59)
PAGE = {b: FIRST + i + 4 * (i > 23) - (i > 23) for i, b in enumerate(CODE + DATA)} | {5: MAIN5}         # (not 56 to 58)
PICTURE = 61                                    # the picture in the memory, three pages: 256 x 192, a byte a pixel, the Next's colours
CACHE = 2 * 47                                  # the 8 KB page where one from the disc is; in the bank's other half things are unpacked
assert max(PAGE.values()) < PICTURE

# ---- 4 palettes of 16 (red, green, blue, 0 to 7).  The first is the text's: its entry 0 is where the tiles are seen through the text.  A tile may use any one.
# The other three were chosen by trying (all the tiles of America with units and flags, a town, London, an envoy, the full pictures): 5 of 6 tiles are exact, the rest get their nearest colours
PENS = [1, 1, 2, 4, 30, 7, 24, 27, 15, 32, 33, 34, 35, 36, 38, 23]              # the Next's colours in the first
PICTURES = [
    '000 121 124 141 234 310 321 346 421 456 532 553 640 654 667 777',
    '000 010 012 100 121 124 141 210 234 310 321 421 530 532 553 654',
    '000 012 100 123 124 234 310 346 421 456 526 600 654 667 761 777',
]
NOT_FOR_OTHERS = (4, 15)                        # gold and HOT mark things


def palette():
    p = (ZXN / 'palette.pal').read_bytes()
    return [(p[2 * i] >> 5, p[2 * i] >> 2 & 7, (p[2 * i] & 3) << 1 | p[2 * i + 1] & 1) for i in range(256)]


def error(a, b): return sum(w * (x - y) ** 2 for w, x, y in zip((3, 4, 2), a, b))


def gen():
    g = OUT / 'gen'; g.mkdir(parents=True, exist_ok=True)
    row = lambda v: '        defb    ' + ', '.join(map(str, v)) + '\n'
    pal = palette()
    ink = [n for n in range(1, 16) if PENS[n] not in NOT_FOR_OTHERS]
    pens = [PENS.index(i, 1) if i in PENS else min(ink, key=lambda n: error(pal[i], pal[PENS[n]])) for i in range(256)]
    pals = [[pal[i] for i in PENS]] + [[tuple(map(int, c)) for c in p.split()] for p in PICTURES]
    assert all(len(p) == 16 for p in pals)
    s = '; made by tools/aqplus.py\n'
    for b, p in PAGE.items(): s += f'        SECTION BANK_{b}\n        org     ${p:02X}0000 + ${0x8000 if b == 5 else 0xC000:04X}\n'
    (g / 'banks.inc').write_text(s)
    where = lambda p: PAGE[p >> 1] | (p & 1) << 7 if p >> 1 in PAGE and p >> 1 != 5 and p != CACHE else 0x40 | 2 * DISC.index(p >> 1) + (p & 1) if p >> 1 in DISC else 0x40 | 2 * len(DISC) if p == CACHE else 0
    t = '; made by tools/aqplus.py\npage_of:                                ; where each of the Next\'s 8 KB pages is: the page here, +$80 its upper half; $40 on, the number in pages.dat; 0 nowhere\n' + row(where(p) for p in range(96))
    t += 'dat_pages:                              ; what is in colony.dat\n' + row([PAGE[b] for b in CODE + DATA + [5]] + [0])
    t += 'palettes:                               ; green and blue, red\n' + ''.join(row(v for c in p for r, gr, b in [[x * 15 // 7 for x in c]] for v in (gr << 4 | b, r)) for p in pals)
    t += 'pen_of:                                 ; the text\'s colour for each of the Next\'s\n' + row(pens)
    (g / 'pages.inc').write_text(f'        defc    PICTURE = {PICTURE}\n        defc    CACHE = {PAGE[CACHE >> 1]}\n        defc    TILES = {PAGE[32]}\n        defc    ATLAS = {PAGE[20]}\n        defc    WHITE_PEN = {PENS.index(2)}\n        defc    BAR_PEN = {PENS.index(23)}\n')
    two = lambda c: sum((v >> 1) << 2 * k for k, v in enumerate(c))
    (g / 'colours.inc').write_text('colour6:\n' + ''.join(row(two(c) for c in p) for p in pals) + 'bits6:\n' + row(sum((0, 1, 4, 9)[abs(n >> 2 * k & 3)] for k in range(3)) for n in range(64)))
    near = [[min((error(c, q), n) for n, q in enumerate(p)) for c in pal] for p in pals]
    tables = bytes(sum(1 << p for p in range(4) if near[p][c][0] == 0) for c in range(256)) \
        + b''.join(bytes(min(255, near[p][c][0]) for c in range(256)) for p in range(4)) + bytes(3 * 256) \
        + b''.join(bytes(near[p][c][1] << 4 for c in range(256)) for p in range(4)) + b''.join(bytes(near[p][c][1] for c in range(256)) for p in range(4))
    (g / 'tiles.bin').write_bytes(tables.ljust(8192, b'\0'))           # (target/aqplus/tiles.asm says what is where)
    (g / 'tables.inc').write_text(t)
    font = (ROOT / 'target/zxn/font_4x8.bin').read_bytes()             # four pixels wide: each twice as wide in 80 columns
    wide = lambda v: sum(3 << 2 * b for b in range(4) if v >> 4 + b & 1)
    chars = bytes(8 * 32) + bytes(wide(v) for v in font[:768])
    (g / 'chars.bin').write_bytes(chars.ljust(2048, b'\0'))
    (g / 'letters.h').write_text('/* made by tools/aqplus.py: the letters are the text layer\'s, all as wide */\nstatic const uint8_t letter_w[192] = { ' + ', '.join(['4'] * 192) + ' };\n')


def pack():
    s = {m[1]: int(m[2], 16) for m in re.finditer(r'^(\w+)\s+= \$([0-9A-Fa-f]+)', (OUT / 'colony.map').read_text(), re.M)}
    rows = [(f'bank {b}, page {PAGE[b]}', 16384 - s[f'__BANK_{b}_size']) for b in CODE + DATA + [5]]
    rows.append(('main code and variables, below $8000', 0x8000 - s['__BSS_END_tail']))
    assert s['_bar_text'] & 0xFFFF < 0xF000, 'plat_bar() reads the bar from a code bank'
    data = b''
    for b in CODE + DATA + [5]:
        f = OUT / f'colony_BANK_{b}.bin'
        blob = f.read_bytes(); assert len(blob) <= 16384, f
        data += blob.ljust(16384, b'\0')
    sd = OUT / 'sd'; sd.mkdir(exist_ok=True)
    (sd / 'colony.dat').write_bytes(data)
    for f in ('colony.aqx', 'colony.bin'): (sd / f).write_bytes((OUT / f).read_bytes())
    (sd / 'pages.dat').write_bytes(b''.join((ZXN / FILES[b]).read_bytes() for b in DISC) + (ZXN / 'portraits_47.bin').read_bytes())
    for n in range(2): (sd / f'picture{n}.dat').write_bytes((ZXN / 'pictures.bin').read_bytes()[49152 * n:49152 * (n + 1)])
    for name, left in rows:
        if left < 1000: print(f'  {left:6} bytes left: {name}' + ('  <-- DOES NOT FIT' if left < 0 else ''))
    print(f'  {rows[-1][1]:6} bytes left: {rows[-1][0]}; colony.dat {len(data)} bytes')
    sys.exit(any(left < 0 for _, left in rows))


if __name__ == '__main__': {'gen': gen, 'pack': pack}[sys.argv[1]]()
