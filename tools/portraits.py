#!/usr/bin/env python3
"""The Amiga game's portraits for the Next: the chiefs (Ind<tribe>a<0 at peace, 3 angry>.ss), the mayors (Myr<power>.ss) and the messengers (Mss<n>.ss), as palette entries, cut into strips of
at most 8 KB which are packed with zx0.  mkdata.py calls make(); src/portrait.c draws them.  Which text shows which portrait is read from the Amiga program (hunk 14 +$2EB0 a chief, +$2EF6 a messenger,
+$2F28 a mayor); the King has none there."""
import os, shutil, subprocess, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BANK0, BANKS = 43, 4
SCRATCH = 2 * (BANK0 + BANKS) - 1       # the last page: strips are unpacked there
WIDEST = 128                            # the angry Sioux chief is 144: he loses the end of his spear
NAMES = [f'Ind{t}a{m}' for t in range(8) for m in (0, 3)] + [f'Myr{n}' for n in range(4)] + [f'Mss{n}' for n in (1, 2, 3, 4, 0)]


def pixels(name):
    idx, px = ((ROOT / 'build/next' / f'{name}.{e}').read_bytes() for e in ('idx', 'bin'))
    w, h = idx[5], idx[6]
    cut = max(0, w - WIDEST)
    return w - cut, h, b''.join(px[y * w + cut:(y + 1) * w] for y in range(h))


def zx0():
    return shutil.which('z88dk-zx0') or str(Path(os.environ.get('Z88DK', Path.home() / 'z88dk')) / 'bin/z88dk-zx0')


def make(out):
    strips, head = [], []
    with tempfile.TemporaryDirectory() as tmp:
        for name in NAMES:
            w, h, px = pixels(name)
            rows, first = 8192 // w, len(strips)
            for y in range(0, h, rows):
                f = Path(tmp) / f'{len(strips)}'
                f.write_bytes(px[y * w:(y + rows) * w])
                subprocess.run([zx0(), '-f', str(f), f'{f}.zx0'], check=True, capture_output=True)
                strips.append(((min(rows, h - y)), Path(f'{f}.zx0').read_bytes()))
            head.append((w, h, first, len(strips) - first))
    pages = [bytearray() for _ in range(2 * BANKS - 1)]
    where = [None] * len(strips)
    for n in sorted(range(len(strips)), key=lambda n: -len(strips[n][1])):              # the largest first, each where it fits
        p = next((p for p in range(len(pages)) if len(pages[p]) + len(strips[n][1]) <= 8192), None)
        assert p is not None, 'the portraits do not fit in their banks'
        where[n] = (2 * BANK0 + p, len(pages[p]), strips[n][0])
        pages[p] += strips[n][1]
    blob = b''.join(bytes(p.ljust(8192, b'\0')) for p in pages)
    inc = '; made by tools/portraits.py\n'
    for b in range(BANKS):
        (out / f'portraits_{b}.bin').write_bytes(blob[16384 * b:16384 * (b + 1)])
        inc += f'        SECTION BANK_{BANK0 + b}\n        BINARY "build/zxn/data/portraits_{b}.bin"\n\n'
    (out / 'portraits.inc').write_text(inc)
    (out / 'portraits.h').write_text(
        f'/* made by tools/portraits.py */\n#define SCRATCH_PAGE {SCRATCH}\n'
        'static const uint8_t face_tab[] = {           /* width, height, first strip, strips */\n    ' + ', '.join(f'{a}, {b}, {c}, {d}' for a, b, c, d in head) + '\n};\n'
        'static const uint8_t strip_page[] = { ' + ', '.join(str(w[0]) for w in where) + ' };\n'
        'static const uint16_t strip_at[] = { ' + ', '.join(str(w[1]) for w in where) + ' };\n'
        'static const uint8_t strip_rows[] = { ' + ', '.join(str(w[2]) for w in where) + ' };\n')
    return len(NAMES), sum(map(len, pages))
