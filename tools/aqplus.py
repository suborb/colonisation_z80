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
DATA = [26, 27, 28, 29, 30, 32, 42, 43, 47]
FIRST, MAIN5 = 32, 58                           # the RAM's first page; bank 5's, which is always at $8000 (the bootstrap has the program in pages 56 to 59)
PAGE = {b: FIRST + i for i, b in enumerate(CODE + DATA)} | {5: MAIN5}
NBANKS = 48

# ---- the text layer: 16 colours, out of the Next's palette: these entries exactly, the others as the nearest
PENS = [1, 2, 4, 30, 7, 24, 27, 15, 32, 33, 34, 35, 36, 3, 38, 23]
NOT_FOR_OTHERS = (4, 15)                        # gold and HOT mark things
UNITS = 'co so pi mi dr sc re cc ca ar tr gu wa cv me ga pr fr mw br ab mb mw'.split()          # by unit type
TRADE = 'co'


def palette():
    p = (ZXN / 'palette.pal').read_bytes()
    return [(p[2 * i] >> 5, p[2 * i] >> 2 & 7, (p[2 * i] & 3) << 1 | p[2 * i + 1] & 1) for i in range(256)]


def nearest(rgb, pal, among=range(16)):
    return min(among, key=lambda n: sum(w * (a - b) ** 2 for w, a, b in zip((3, 6, 1), rgb, pal[PENS[n]])))


def looks(pal, pen):
    """how each atlas picture is shown until there are tiles: its colours (ink, paper; 255: the paper stays) and two letters"""
    atlas = b''.join((ZXN / f'atlas_{n}.bin').read_bytes() for n in range(3))
    def mean(n):
        px = [pal[v] for v in atlas[256 * n:256 * n + 256] if v != 0xE3]
        return [sum(c[k] for c in px) / max(1, len(px)) for k in range(3)]
    fill = [n for n in range(16) if n not in NOT_FOR_OTHERS]
    white, black = PENS.index(2), PENS.index(1)
    out = []
    for n in range(160):
        c = nearest(mean(n), pal, fill)
        if n < 12: out.append((black, c if n > 8 else nearest(mean(n), pal, [p for p in fill if PENS[p] not in (3, 33, 30)]), '  '))         # (land is not blue)
        elif n < 28: out.append((white, 255, '/\\'))
        elif n < 44: out.append((black, 255, 'nn'))
        elif n < 60: out.append((PENS.index(36), 255, '%%'))
        elif n == 60: out.append((black, black, '  '))
        elif n < 76: out.append((PENS.index(33), 255, '~~'))
        elif n == 76: out.append((PENS.index(27), 255, '=='))
        elif n < 92: out.append((PENS.index(33), 255, '~~'))
        elif n == 92: out.append((black, white, '[]'))
        elif n < 97: out.append((black, white, '/\\'))
        elif n < 120: out.append((white, black, UNITS[n - 97]))
        elif n == 120: out.append((black, white, '??'))
        elif n < 125: out.append((black, 255, '  '))
        else: out.append((white, black, TRADE if n < 153 else UNITS[n - 152] if n < 158 else 'gu'))
    return [((ink << 4 | paper & 15, paper == 255), text) for ink, paper, text in out]


def gen():
    g = OUT / 'gen'; g.mkdir(parents=True, exist_ok=True)
    row = lambda v: '        defb    ' + ', '.join(map(str, v)) + '\n'
    pal = palette()
    pens = [PENS.index(i) if i in PENS else nearest(pal[i], pal, [n for n in range(16) if n not in NOT_FOR_OTHERS]) for i in range(256)]
    pens[8] = pens[2]
    s = '; made by tools/aqplus.py\n'
    for b, p in PAGE.items(): s += f'        SECTION BANK_{b}\n        org     ${p:02X}0000 + ${0x8000 if b == 5 else 0xC000:04X}\n'
    (g / 'banks.inc').write_text(s)
    t = '; made by tools/aqplus.py\npage_of:                                ; the page of each of the Next\'s banks; 0: not here\n' + row(PAGE.get(b, 0) for b in range(NBANKS))
    t += 'dat_pages:                              ; what is in colony.dat\n' + row([PAGE[b] for b in CODE + DATA + [5]] + [0])
    t += 'text_palette:                           ; green and blue, red\n' + row(v for i in PENS for r, gr, b in [[c * 15 // 7 for c in pal[i]]] for v in (gr << 4 | b, r))
    t += 'pen_of:                                 ; the text\'s colour for each of the Next\'s\n' + row(pens)
    art = [int(v) for v in re.search(r'art_tab\[\] = \{([^}]*)\}', (ZXN / 'art.h').read_text())[1].split(',')]
    wood = 5 * int(re.search(r'ART_WOOD (\d+)', (ZXN / 'art_ids.h').read_text())[1])
    t += f'        defc    WOOD_PAGE = {art[wood]}\n        defc    WOOD_AT = {art[wood + 1] + 256 * art[wood + 2]}\n        defc    WOOD_LEN = {art[wood + 3] * art[wood + 4]}\n'
    t += f'        defc    WHITE_PEN = {PENS.index(2)}\n        defc    WOOD_PEN = {PENS.index(24)}\n        defc    BAR_PEN = {PENS.index(23)}\n'
    t += 'looks:                                  ; ink and paper, 1: the paper stays, two letters\n' + ''.join(row([a, int(k), ord(x[0]), ord(x[1])]) for (a, k), x in looks(pal, pens))
    (g / 'tables.inc').write_text(t)
    font = (ROOT / 'target/zxn/font_4x8.bin').read_bytes()             # four pixels wide: each twice as wide in 80 columns
    wide = lambda v: sum(3 << 2 * b for b in range(4) if v >> 4 + b & 1)
    chars = bytes(8 * 32) + bytes(wide(v) for v in font[:768])
    chars = bytearray(chars.ljust(2048, b'\0')); chars[127 * 8:128 * 8] = b'\xff' * 5 + bytes(3)          # 127: a flag
    (g / 'chars.bin').write_bytes(chars)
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
    for name, left in rows:
        if left < 1000: print(f'  {left:6} bytes left: {name}' + ('  <-- DOES NOT FIT' if left < 0 else ''))
    print(f'  {rows[-1][1]:6} bytes left: {rows[-1][0]}; colony.dat {len(data)} bytes')
    sys.exit(any(left < 0 for _, left in rows))


if __name__ == '__main__': {'gen': gen, 'pack': pack}[sys.argv[1]]()
