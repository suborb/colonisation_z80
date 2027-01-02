#!/usr/bin/env python3
"""The Aquarius+ build's own part.
  aqplus.py gen     build/aqplus/gen: which 16 KB page each of the program's banks is in (banks.inc), the text's colours and letters, letters.h
  aqplus.py pack    after linking: does it fit, and build/aqplus/sd/colony.dat, the banks one after another as plat_init() reads them
The banks have the Next's numbers, as in src/; the tables of assets/common say 8 KB pages, two to a bank."""
import re, struct, sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ASSETS, OUT = ROOT / 'assets/common', ROOT / 'build/aqplus'
CODE = [25, 24, 23, 31, 33, 34, 35, 36, 37, 38, 39, 40, 41, 6, 43, 12]
DATA = [20, 21, 22, 26, 27, 32, 47, 1, 0, 30]               # 26 and 27: the town's art, packed (pack_art()); 1: the tune that plays, with its player; 0: the sound that plays; 30: the towns' records
DISC = [16, 17, 18, 44, 45, 46, 4, 29, 43]         # read when needed, an 8 KB page at a time: pages.dat
FILES = {b: [f'portraits_{b}.bin'] for b in DISC} | {4: ['music_4.bin'], 29: ['art_3.bin'], 43: ['letters.bin', 'portraits_43.bin']}              # (4, 29 and 43 for the Colonizopedia's texts in them; bank 43 itself has code here)
CUT_PAGE, CUT_PAGES = 96, (ASSETS / 'woodcuts.bin').stat().st_size // 8192 + 3           # tools/portraits.py: the woodcuts are after all those, and then the Amiga's texts (tools/texts.py)
FIRST, MAIN5 = 32, 58                           # the RAM's first page; bank 5's, which is always at $8000 (the bootstrap has the program in pages 56 to 59)
PAGE = {b: FIRST + i + 4 * (i > 23) - (i > 23) for i, b in enumerate(CODE + DATA)} | {5: MAIN5}         # (not 56 to 58)
PICTURE = 61                                    # the picture in the memory, three pages: 256 x 192, a byte a pixel, the Next's colours
CACHE = 2 * 47                                  # the 8 KB page where one from the disc is; in the bank's other half things are unpacked
assert max(PAGE.values()) < PICTURE

# ---- 4 palettes of 16 (red, green, blue, 0 to 7).  The first is the text's: its entry 0 is where the tiles are seen through the text.  A tile may use any one.
# The other three were chosen by trying (all the tiles of America with units and flags, a town, London, an envoy, the full pictures): 5 of 6 tiles are exact, the rest get their nearest colours
PENS = [1, 1, 2, 4, 30, 7, 24, 27, 15, 32, 33, 34, 35, 36, 20, 23]              # the Next's colours in the first
PICTURES = [
    '000 121 124 141 234 310 321 346 421 456 532 553 640 654 667 777',
    '000 010 012 100 121 124 141 210 234 310 321 421 530 532 553 654',
    '000 012 100 123 124 234 310 346 421 456 526 600 654 667 761 777',
]
# while a woodcut or a founding father is on the screen (which have colours of their own, from CUTS and FATHERS on) the three are others: the first of the woodcuts, and all for the fathers and the wood behind them
FATHERS, CUTS = 64, 96
SETS = [PICTURES,
    ['000 554 542 431 321 310 210 100 121 141 234 346 456 654 667 777', *PICTURES[1:]],
    ['431 777 310 113 540 651 321 222 333 210 444 532 100 566 224 643',
     '020 114 532 310 431 600 030 620 321 100 643 210 141 400 200 333',
     '444 141 421 566 321 012 222 210 777 121 010 020 310 100 333 532']]
NOT_FOR_OTHERS = (4, 15)                        # gold and HOT mark things


def palette():
    p = (ASSETS / 'palette.pal').read_bytes()
    return [(p[2 * i] >> 5, p[2 * i] >> 2 & 7, (p[2 * i] & 3) << 1 | p[2 * i + 1] & 1) for i in range(256)]


LINES = 15734.26                                # a second; a sample goes out at every second one


def table(name, file): return [int(x) for x in re.search(rf'{name}\[\] = \{{(.*?)\}}', (ASSETS / file).read_text(), re.S)[1].split(',')]


def few_squares(px, w, near, most=40):
    """The sky and the hills over a town, with only `most` different squares of 8 x 8 (they had 62): those that are most alike become the same.  A full town needs more tiles than there are."""
    cut = [bytes(px[(y * 8 + j) * w + x * 8 + i] for j in range(8) for i in range(8)) for y in range(4) for x in range(w // 8)]
    far = {}
    for i, a in enumerate(kinds := sorted(set(cut))):
        for b in kinds[:i]: far[a, b] = far[b, a] = sum(error(near[p], near[q]) for p, q in zip(a, b) if p != q)
    n, sets = Counter(cut), [[k] for k in kinds]
    cost = lambda a, b: max(far[p, q] for p in a for q in b) * min(sum(n[p] for p in a), sum(n[q] for q in b)) ** .5
    while len(sets) > most:
        i, j = min(((i, j) for i in range(len(sets)) for j in range(i)), key=lambda t: cost(sets[t[0]], sets[t[1]]))
        sets[j] += sets.pop(i)
    now = {k: min(s, key=lambda a: sum(n[b] * far.get((a, b), 0) for b in s)) for s in sets for k in s}
    out = bytearray(px)
    for i, k in enumerate(cut):
        for j in range(8): at = (i // (w // 8) * 8 + j) * w + i % (w // 8) * 8; out[at:at + 8] = now[k][8 * j:8 * j + 8]
    return bytes(out)


def victory(most=400):
    """The picture of victory for the tiles, of which there are some 420 for a screen; the whole picture (tools/screens.py) needs 500.  Without its left column and the lowest two lines, and then squares that are all but
    the same become the same, the most alike first."""
    whole = (ASSETS / 'pictures.bin').read_bytes()[49152:]              # (the picture from 24, 8 on, 208 x 146 with a line round it; all the rest is wood, the same again every 32 x 24)
    px, left, h = bytearray(b''.join(whole[(168 + y % 24) * 256:(169 + y % 24) * 256] for y in range(192))), 32, 144
    for y in range(h): px[(8 + y) * 256 + left - 1:(8 + y) * 256 + left + 201] = whole[(8 + y) * 256 + 23:(8 + y) * 256 + 24] + whole[(8 + y) * 256 + 32:(8 + y) * 256 + 233]
    for y, old in ((7, 7), (8 + h, 154)): px[y * 256 + left - 1:y * 256 + left + 201] = whole[old * 256 + 31:old * 256 + 233]
    n, near = Counter(), palette()
    at = [(x, y) for y in range(8, 8 + h, 8) for x in range(left, left + 200, 8)]
    cut = lambda x, y: bytes(px[(y + j) * 256 + x + i] for j in range(8) for i in range(8))
    squares = {p: cut(*p) for p in at}
    n.update(squares.values())
    kinds, err = sorted(n), [[error(a, b) for b in near] for a in near]
    mean = {k: [sum(near[c][i] for c in k) / 64 for i in range(3)] for k in kinds}
    pairs = sorted((sum(err[p][q] for p, q in zip(a, b)), a, b) for i, a in enumerate(kinds) for b in kinds[:i] if 64 * error(mean[a], mean[b]) < 150)
    count, now, kept = len({cut(x, y) for y in range(0, 192, 8) for x in range(0, 256, 8)}), {}, set()
    for _, a, b in pairs:
        if count <= most: break
        if n[a] > n[b] or a in kept: a, b = b, a
        if a in kept or a in now or b in now: continue
        now[a] = b; kept.add(b); count -= 1
    assert count <= most
    for (x, y), k in squares.items():
        for j in range(8): px[(y + j) * 256 + x:(y + j) * 256 + x + 8] = now.get(k, k)[8 * j:8 * j + 8]
    return bytes(px)


def pack_art(g):
    """The town's art, 80 KB at a byte a pixel, in two banks: half a byte a pixel, one after another without regard to lines, the high half first; 0 is transparent, 1 to 15 a colour of the picture's palette.
    Each bank ends with 16 palettes of 16 of the Next's colours; before that, in the first, art_at: for each of the eight pages where its pictures' list is, and those: where a picture begins in the page, the
    greatest first; where it is here in half bytes, bit 15 the second bank; its palette times 16"""
    art, tab, near = b''.join((ASSETS / f'art_{i}.bin').read_bytes() for i in range(5)), table('art_tab', 'art.h'), palette()
    items = {}
    for i in range(0, len(tab), 5):
        page, lo, hi, w, h = tab[i:i + 5]
        at = (page - 52 << 13) + lo + 256 * hi
        items[page - 52, lo + 256 * hi] = few_squares(art[at:at + w * h], w, near) if (w, h) == (192, 34) else art[at:at + w * h]
    colours = {}
    for k, px in items.items():
        n = Counter(px); n.pop(0xE3, None)
        keep = [c for c, _ in n.most_common(15)]
        colours[k] = {c: c if c in keep else min(keep, key=lambda q: error(near[c], near[q])) for c in n}
    pals, of = [], {}
    for k in sorted(items, key=lambda k: -len(set(colours[k].values()))):
        want = set(colours[k].values())
        fits = [p for p in pals if len(p | want) <= 15]
        p = min(fits, key=lambda p: len(p | want)) if fits else set()
        if not fits: pals.append(p)
        p |= want; of[k] = p
    assert len(pals) <= 16, len(pals)
    order = [[0xE3] + sorted(p) for p in pals]
    first = 0x3F00 - 16 - 5 * len(items)
    room, banks, where = [first, 0x3F00], [bytearray(), bytearray()], {}
    for k in sorted(items, key=lambda k: -len(items[k])):
        b = next(b for b in (1, 0) if len(banks[b]) + (len(items[k]) + 1) // 2 <= room[b])
        n = next(i for i, p in enumerate(pals) if p is of[k])
        half = [0 if c == 0xE3 else order[n].index(colours[k][c]) for c in items[k]] + [0]
        where[k] = 2 * len(banks[b]) | b << 15, n << 4
        banks[b] += bytes(x << 4 | y for x, y in zip(half[::2], half[1::2]))
    lists, at = b'', []
    for page in range(8):
        at.append(0xC000 + first + 16 + len(lists))
        for p, off in sorted((k for k in items if k[0] == page), reverse=True): lists += struct.pack('<HHB', off, *where[p, off])
        assert (page, 0) in items
    tables = struct.pack('<8H', *at) + lists
    pal = b''.join(bytes(p).ljust(16, b'\0') for p in order).ljust(256, b'\0')
    for b in (0, 1):
        body = bytes(banks[b])
        (g / f'art_{b}.bin').write_bytes((body.ljust(first, b'\0') + tables if b == 0 else body).ljust(0x3F00, b'\0') + pal)
    return 0xC000 + first


def tunes():
    """music.dat: the packed tunes; and where each is and its length"""
    data, rows = b''.join((ASSETS / f'music_{n}.bin').read_bytes().ljust(16384, b'\0') for n in (3, 4)), []
    at = [(p - 6 << 13) + o for p, o in zip(table('tune_page', 'music.h'), table('tune_at', 'music.h'))]
    ends = {a: b for a, b in zip(sorted(at), sorted(at)[1:] + [len(data)])}
    for a in at:
        n = ends[a] - a
        if a < 16384 < a + n: n = 16384 - a                     # (the last of the first bank)
        rows.append((a, n))
    return data, rows


def error(a, b): return sum(w * (x - y) ** 2 for w, x, y in zip((3, 4, 2), a, b))


FLAGS = range(32, 38)                           # (src/game.h: FLAG_COLOUR_0)
def cost(i, least): return min(255, least * (5 if i in FLAGS else 1))           # what it costs a tile to have the Next's colour i as far off as that: a flag says who it is, and is only 9 pixels


def palettes(n=0): return [[palette()[i] for i in PENS]] + [[tuple(map(int, c)) for c in p.split()] for p in SETS[n]]
def nearest(pals): return [[min((error(c, q), n) for n, q in enumerate(p)) for c in palette()] for p in pals]
def shown(p): return b''.join(bytes([gr << 4 | b, r]) for c in p for r, gr, b in [[x * 15 // 7 for x in c]])
def steps(c): return sum((v >= t) << k for k, (v, t) in enumerate(zip([c[1]] * 4 + [c[0]] * 2 + [c[2]] * 2, (1, 3, 4, 6, 2, 5, 2, 5))))           # a colour in 8 bits: how many differ is how far two are apart


def tables(pals):
    """by the Next's colour: which palettes have it; by palette, how far off it is, and which entry it is, times 16 (target/aqplus/tiles.asm: T_EXACT, T_ERROR, T_LEFT)"""
    near = nearest(pals)
    return bytes(sum(1 << p for p in range(4) if near[p][c][0] == 0) for c in range(256)) + b''.join(bytes(cost(c, near[p][c][0]) for c in range(256)) for p in range(4)), \
        b''.join(bytes(near[p][c][1] << 4 for c in range(256)) for p in range(4))


def gen():
    g = OUT / 'gen'; g.mkdir(parents=True, exist_ok=True)
    row = lambda v: '        defb    ' + ', '.join(map(str, v)) + '\n'
    pal = palette()
    ink = [n for n in range(1, 16) if PENS[n] not in NOT_FOR_OTHERS]
    pens = [PENS.index(i, 1) if i in PENS else min(ink, key=lambda n: error(pal[i], pal[PENS[n]])) for i in range(256)]
    pals = palettes()
    assert all(len(p) == 16 for p in pals)
    s = '; made by tools/aqplus.py\n'
    for b, p in PAGE.items(): s += f'        SECTION BANK_{b}\n        org     ${p:02X}0000 + ${0x8000 if b == 5 else 0xC000:04X}\n'
    (g / 'banks.inc').write_text(s)
    where = lambda p: PAGE[p >> 1] | (p & 1) << 7 if p >> 1 in PAGE and p >> 1 not in DISC and p >> 1 != 5 and p != CACHE else 0x40 | 2 * DISC.index(p >> 1) + (p & 1) if p >> 1 in DISC else 0x40 | 2 * len(DISC) if p == CACHE else 0x40 | 2 * len(DISC) + 1 + p - CUT_PAGE if p >= CUT_PAGE else 0
    assert 2 * len(DISC) + 1 + CUT_PAGES <= 64
    t = '; made by tools/aqplus.py\npage_of:                                ; where each of the Next\'s 8 KB pages is: the page here, +$80 its upper half; $40 on, the number in pages.dat; 0 nowhere\n' + row(where(p) for p in range(CUT_PAGE + CUT_PAGES))
    t += 'dat_pages:                              ; what is in colony.dat\n' + row([PAGE[b] for b in CODE + DATA + [5]] + [0])
    t += 'palettes:                               ; green and blue, red\n' + ''.join(row(shown(p)) for p in pals)
    t += 'pen_of:                                 ; the text\'s colour for each of the Next\'s\n' + row(pens)
    art_at = pack_art(g)
    (g / 'pages.inc').write_text(f'        defc    ART_AT = {art_at}\n        defc    ART_PAGE = {PAGE[26]}\n        defc    TUNE_PAGE = {PAGE[1]}\n        defc    SOUND_PAGE = {PAGE[0]}\n        defc    PICTURE = {PICTURE}\n        defc    CACHE = {PAGE[CACHE >> 1]}\n        defc    TILES = {PAGE[32]}\n        defc    ATLAS = {PAGE[20]}\n        defc    SETS = {PAGE[30]}\n        defc    FATHERS = {FATHERS}\n        defc    CUTS = {CUTS}\n        defc    WHITE_PEN = {PENS.index(2)}\n        defc    BAR_PEN = {PENS.index(23)}\n        defc    SEA_PEN = {pals[1].index((1, 2, 4))}\n        defc    LAND_PEN = {pals[1].index((1, 2, 1))}\n')
    (g / 'colours.inc').write_text('colour8:\n' + ''.join(row(steps(c) for c in p) for p in pals) + 'bits8:\n' + row(bin(n).count('1') for n in range(256)))
    other = [min((min(255, error(p[0], q)), n) for n, q in enumerate(p) if n) for p in pals]      # a sprite's colour 0 is not to be seen: which one there is for it, and how far off that is
    with open(g / 'colours.inc', 'a') as f: f.write('slide_ink:\n' + row(n for _, n in other) + 'slide_cost:\n' + row(e for e, _ in other))
    first, left = tables(pals)
    sets = b''.join(a + b + b''.join(shown(p) for p in q) + bytes(steps(c) for p in q for c in p) for q in map(palettes, range(len(SETS))) for a, b in [tables(q)])
    (g / 'records.bin').write_bytes((ASSETS / 'art_4.bin').read_bytes()[:8192] + sets); assert len(sets) == 3 * 2496
    (g / 'tiles.bin').write_bytes((first + bytes(3 * 256) + left + bytes(v >> 4 for v in left)).ljust(8192, b'\0'))           # (target/aqplus/tiles.asm says what is where)
    (g / 'tables.inc').write_text(t)
    entries = re.findall(r'defw    (\d+)\n\s+defb    (\d+), (\d+)\n\s+defw    (\d+)', (ASSETS / 'sound_tab.inc').read_text())
    (g / 'sound.inc').write_text('; made by tools/aqplus.py\n'
        + 'snd_tab:                                ; where each sound is in colony.snd (three bytes), how many samples of it for each that goes out, times 256, its length\n'
        + ''.join(f'        defw    {lo}\n        defb    {hi}\n        defw    {round(875000 / int(wait) / (LINES / 2) * 256)}, {n}\n' for lo, hi, wait, n in entries)
        + 'tune_tab:                               ; where each tune is in music.dat, its length\n' + ''.join(f'        defw    {a}, {n}\n' for a, n in tunes()[1]))
    font = (ROOT / 'target/zxn/font_4x8.bin').read_bytes()             # four pixels wide: each twice as wide in 80 columns
    wide = lambda v: sum(3 << 2 * b for b in range(4) if v >> 4 + b & 1)
    chars = bytes(8 * 32) + bytes(wide(v) for v in font[:768])
    (g / 'chars.bin').write_bytes(chars.ljust(2048, b'\0'))
    (g / 'letters.h').write_text('/* made by tools/aqplus.py: the letters are the text layer\'s, all as wide */\nstatic const uint8_t letter_w[192] = { ' + ', '.join('0' if i % 96 == ord('{') - 32 else '4' for i in range(192)) + ' };\n')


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
    (sd / 'pages.dat').write_bytes(b''.join((ASSETS / f).read_bytes() for b in DISC for f in FILES[b]) + (ASSETS / 'portraits_47.bin').read_bytes() + (ASSETS / 'woodcuts.bin').read_bytes() + (ASSETS / 'texts.bin').read_bytes())
    (sd / 'music.dat').write_bytes(tunes()[0]); (sd / 'colony.snd').write_bytes((ASSETS / 'colony.snd').read_bytes())
    (sd / 'picture0.dat').write_bytes((ASSETS / 'pictures.bin').read_bytes()[:49152]); (sd / 'picture1.dat').write_bytes(victory())
    for name, left in rows:
        if left < 1000: print(f'  {left:6} bytes left: {name}' + ('  <-- DOES NOT FIT' if left < 0 else ''))
    print(f'  {rows[-1][1]:6} bytes left: {rows[-1][0]}; colony.dat {len(data)} bytes')
    sys.exit(any(left < 0 for _, left in rows))


if __name__ == '__main__': {'gen': gen, 'pack': pack}[sys.argv[1]]()
