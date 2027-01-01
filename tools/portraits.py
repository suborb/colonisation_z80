#!/usr/bin/env python3
"""The Amiga game's portraits for the Next: the chiefs (Ind<tribe>a<0 at peace, 3 angry>.ss), the mayors (Myr<power>.ss) and the messengers (Mss<n>.ss) and the founding
fathers (CC-<n>.ss), and the woodcuts (WdCut<nn>.ss), as palette entries, cut into strips of
at most 8 KB which are packed with zx0.  mkdata.py calls make(); src/portrait.c draws them.  Which text shows which portrait is read from the Amiga program (hunk 14 +$2EB0 a chief, +$2EF6 a messenger,
+$2F28 a mayor); the King has none there."""
import os, shutil, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import mknext, ss

ROOT = Path(__file__).resolve().parent.parent
BANKS = [44, 45, 46, 47, 16, 17, 18, 43]                           # (Layer 2 is in 9 to 11, the game from 20 on; the first page of 43 is the texts')
CUT_PAGE = 96                           # the woodcuts are seen once each: they are in pages from here on, which are in no bank but in woodcuts.bin, on the disc or at the end of the .nex, and are read one at a time
TEXTS = 86
SCRATCH = 95                            # the last page of bank 47: strips are unpacked there
FATHER_COLOURS = 64                     # where the 32 colours of the founding fathers go in the palette: they have their own, at the end of the Congress backdrop
FATHERS_WIDEST = 112                    # Franklin is 128: he loses some papers
WIDEST = 128                            # the angry Sioux chief is 144: he loses the end of his spear
CUTS = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 13, 11, 14]      # by number (src/game.h CUT_...): a raid before the fire it may end with.  The Amiga never shows the twelfth
CUT_COLOURS = 96
CUT_RGB = {4: (192, 176, 144), 5: (176, 160, 96), 6: (160, 112, 64), 7: (128, 80, 48), 8: (112, 64, 32), 9: (96, 48, 16), 10: (64, 32, 0), 11: (48, 16, 0), 13: (0, 0, 0), 15: (16, 32, 16)}
NAMES = [f'Ind{t}a{m}' for t in range(8) for m in (0, 3)] + [f'Myr{n}' for n in range(4)] + [f'Mss{n}' for n in (1, 2, 3, 4, 0)] + [f'CC-{n:02d}' for n in range(25)] + ['PortL', 'PortR'] + [f'WdCut{n:02d}' for n in CUTS]


def harbour():
    """The harbour of the Amiga's Europe screen (Europe.pik), 256 x 59: the two boxes of ships at sea, 40 columns each, the one of the ships in port with its six holds, 12 columns apart from column 84 on
    (small letters fit over them), and the quay"""
    pik = (ROOT / 'build/unpacked/Europe.pik').read_bytes()
    box = list(range(5, 42)) + [72, 73, 74]
    cols = box + box + list(range(147, 320)) + [317, 318, 319]
    return [[sum((pik[p * 8000 + y * 40 + x // 8] >> (7 - x % 8) & 1) << p for p in range(5)) for x in cols] for y in range(119, 178)]


def pixels(name):
    if name.startswith('Port'):
        return 128, 59, b''.join(bytes(row[:128] if name == 'PortL' else row[128:]) for row in harbour())
    if name.startswith('Wd'):
        return woodcut(name)
    if name.startswith('CC'):
        return father(name)
    idx, px = ((ROOT / 'build/next' / f'{name}.{e}').read_bytes() for e in ('idx', 'bin'))
    w, h = idx[5], idx[6]
    cut = max(0, w - WIDEST)
    return w - cut, h, b''.join(px[y * w + cut:(y + 1) * w] for y in range(h))


def woodcut(name):
    """in palette entries from CUT_COLOURS on: the browns are entries 20 to 31, 16 more than in CUT_RGB"""
    d = (ROOT / 'build/unpacked' / f'{name}.ss').read_bytes()
    img = ss.decode_record(d, ss.entries(d)[0][0], [(i, 0, 0) for i in range(32)])[0]
    own, same = list(CUT_RGB), {29: 13, 31: 15, **{20 + k: 4 + k for k in range(8)}}
    return img.width, img.height, bytes(CUT_COLOURS + own.index(same.get(v, v)) for v in img.getchannel('R').tobytes())


def father(name):
    """a founding father, in palette entries from FATHER_COLOURS on"""
    d = (ROOT / 'build/unpacked' / f'{name}.ss').read_bytes()
    img = ss.decode_record(d, ss.entries(d)[0][0], [(i, 0, 0) for i in range(32)])[0]
    img = img.crop((max(0, img.width - FATHERS_WIDEST), 0, img.width, img.height))
    return img.width, img.height, bytes(FATHER_COLOURS + p[0] if p[3] else 0xE3 for p in img.getdata())


def father_palette(pal):
    """the game's palette with the fathers' colours in it"""
    own = (ROOT / 'build/unpacked/Ccbkgd.pik').read_bytes()[-128:]
    for i in range(32):
        c = tuple(own[4 * i + 1:4 * i + 4])
        r, g, b = mknext.rgb333(ss.UI_COLOURS.get(i, c) if c == (255, 82, 255) else c)          # (magenta: not used by them)
        pal = pal[:2 * (FATHER_COLOURS + i)] + bytes([r << 5 | g << 2 | b >> 1, b & 1]) + pal[2 * (FATHER_COLOURS + i) + 2:]
    for i, c in enumerate(CUT_RGB.values()):
        r, g, b = mknext.rgb333(c)
        pal = pal[:2 * (CUT_COLOURS + i)] + bytes([r << 5 | g << 2 | b >> 1, b & 1]) + pal[2 * (CUT_COLOURS + i) + 2:]
    return pal


def zx0():
    return shutil.which('z88dk-zx0') or str(Path(os.environ.get('Z88DK', Path.home() / 'z88dk')) / 'bin/z88dk-zx0')


def make(out):
    strips, head = [], []
    with tempfile.TemporaryDirectory() as tmp:
        for name in NAMES:
            w, h, px = pixels(name)
            rows, first = 8192 // w, len(strips)
            strips += [(min(rows, h - y), px[y * w:(y + rows) * w]) for y in range(0, h, rows)]
            head.append((w, h, first, len(strips) - first))

        def pack(n):
            f = Path(tmp) / str(n)
            f.write_bytes(strips[n][1])
            subprocess.run([zx0(), '-f', str(f), f'{f}.zx0'], check=True, capture_output=True)
            return strips[n][0], Path(f'{f}.zx0').read_bytes()
        with ThreadPoolExecutor(6) as pool: strips = list(pool.map(pack, range(len(strips))))
    numbers = [p for b in BANKS for p in (2 * b, 2 * b + 1) if p not in (SCRATCH, TEXTS)]
    kept, numbers = len(numbers), numbers + list(range(CUT_PAGE, CUT_PAGE + 16))
    cuts = head[-len(CUTS)][2]
    pages = [bytearray() for _ in numbers]
    where = [None] * len(strips)
    for n in sorted(range(len(strips)), key=lambda n: -len(strips[n][1])):              # the largest first, each where it fits
        p = next((p for p in (range(kept, len(pages)) if n >= cuts else range(kept)) if len(pages[p]) + len(strips[n][1]) <= 8192), None)
        assert p is not None, 'the portraits do not fit in their banks'
        where[n] = (numbers[p], len(pages[p]), strips[n][0])
        pages[p] += strips[n][1]
    pages = pages[:kept] + [p for p in pages[kept:] if p]
    page = {n: bytes(p.ljust(8192, b'\0')) for n, p in zip(numbers, pages)}
    (out / 'woodcuts.bin').write_bytes(b''.join(page[CUT_PAGE + n] for n in range(len(pages) - kept)))
    inc = '; made by tools/portraits.py\n'
    for b in BANKS:
        (out / f'portraits_{b}.bin').write_bytes(page.get(2 * b, b'') + page.get(2 * b + 1, b''))
        inc += f'        SECTION BANK_{b}\n        BINARY "assets/common/portraits_{b}.bin"\n\n'
    (out / 'portraits.inc').write_text(inc)
    (out / 'faces.h').write_text(f'/* made by tools/portraits.py */\n#define WOODCUTS {len(NAMES) - len(CUTS)}\n#define HARBOUR {NAMES.index("PortL")}\n')
    (out / 'portraits.h').write_text(
        '/* made by tools/portraits.py */\n'
        'static const uint8_t face_tab[] = {           /* width, height, first strip, strips */\n    ' + ', '.join(f'{a}, {b}, {c}, {d}' for a, b, c, d in head) + '\n};\n'
        'static const uint8_t strip_page[] = { ' + ', '.join(str(w[0]) for w in where) + ' };\n'
        'static const uint16_t strip_at[] = { ' + ', '.join(str(w[1]) for w in where) + ' };\n'
        'static const uint8_t strip_rows[] = { ' + ', '.join(str(w[2]) for w in where) + ' };\n')
    (out / 'palette.pal').write_bytes(father_palette((out / 'palette.pal').read_bytes()))
    return len(NAMES), sum(map(len, pages))
