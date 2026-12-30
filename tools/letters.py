#!/usr/bin/env python3
"""The Amiga game's own letters (Fonts/fontintr/9, an AmigaOS font: what its menus and messages are written in) and the wood behind them (WoodTile.ss), for src/wood.c.
make() writes letters.bin: for each of two sets, the Amiga's and the small ones of target/zxn/font_4x8.bin, 96 characters from 32 on of ROWS bytes, a line of pixels each, the first in bit 7; and letters.h: how wide each is."""
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ROWS = 9


def amiga(path):
    """[(width, [a line of pixels as a byte] * ROWS)] for the characters 32 to 127"""
    d = path.read_bytes()
    assert struct.unpack_from('>I', d)[0] == 0x3F3 and struct.unpack_from('>I', d, 24)[0] in (0x3E9, 0x3EA), 'not a font file'
    b = d[32:]                                              # the one hunk; the TextFont in it is after the DiskFontHeader's 58 bytes, and what it says of itself after 20 more
    high, _, _, wide, base, _, _, lo, hi, data, modulo, loc, space, kern = struct.unpack_from('>HBBHHHHBBIHIII', b, 78)
    assert high == ROWS and lo == 32 and hi >= 127
    out = []
    for i in range(96):
        at, w = struct.unpack_from('>HH', b, loc + 4 * i)
        w = min(w, 8)                                       # (only the slash has nine)
        assert struct.unpack_from('>h', b, kern + 2 * i)[0] == 0
        out.append((struct.unpack_from('>h', b, space + 2 * i)[0], [sum((b[data + y * modulo + (at + x >> 3)] >> (7 - (at + x & 7)) & 1) << 7 - x for x in range(w)) for y in range(ROWS)]))
    return out


def small():
    d = (ROOT / 'target/zxn/font_4x8.bin').read_bytes()
    return [(4, [v & 0xF0 for v in d[8 * i:8 * i + 8]] + [0]) for i in range(96)]


def make(out):
    sets = [amiga(ROOT / 'poc/amiga/Colonization/Fonts/fontintr/9'), small()]
    for s in sets: s[ord('{') - 32] = 0, s[ord('{') - 32][1]                              # (it takes no room: it only turns the white on and off, src/wood.c)
    (out / 'letters.bin').write_bytes(b''.join(bytes(rows) for s in sets for _, rows in s).ljust(8192, b'\0'))     # (a page: the rest is for tools/pedia.py)
    (out / 'letters.h').write_text('/* made by tools/letters.py: how many pixels to the next letter, in the Amiga\'s set and in the small one */\nstatic const uint8_t letter_w[192] = {\n    '
                                   + ', '.join(str(w) for s in sets for w, _ in s) + '\n};\n')
