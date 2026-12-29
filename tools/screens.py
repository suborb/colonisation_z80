#!/usr/bin/env python3
"""Pictures that fill the screen: 256 x 192 palette entries each, at the end of the .nex, after the sounds (tools/sounds.py: attach()), from where target/zxn/letters.asm reads them.
0: the Amiga's title (OpenMenu.pik, 160 x 170), at the right on its wood; the menu goes at the left.  1: its picture of victory (Win.pik, 208 x 146), the same."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
W, H = 256, 192
LIGHT, DARK = 24, 27                    # two of the wood's own browns, for a frame
PICTURES = [('OpenMenu', 160, 170, 94, 10), ('Win', 208, 146, 24, 8)]          # name, size, and where it goes


def wood():
    idx, px = ((ROOT / f'build/next/WoodTile.{e}').read_bytes() for e in ('idx', 'bin'))
    w, h, at = idx[5], idx[6], idx[2] | idx[3] << 8 | idx[4] << 16
    assert (w, h) == (32, 24)
    return [bytes(px[at + (y % h) * w:at + (y % h) * w + w]) * (W // w) for y in range(H)]


def screen(name, w, h, left, top):
    pik = (ROOT / f'build/unpacked/{name}.pik').read_bytes()
    rows = [bytearray(r) for r in wood()]
    for y in range(-1, h + 1):
        rows[top + y][left - 1], rows[top + y][left + w] = DARK, LIGHT
        for x in range(w):
            rows[top + y][left + x] = DARK if y < 0 else LIGHT if y == h else sum((pik[p * 8000 + y * 40 + x // 8] >> (7 - x % 8) & 1) << p for p in range(5))
    return b''.join(rows)


def make(): return b''.join(screen(*p) for p in PICTURES)


if __name__ == '__main__':
    import sys
    from PIL import Image
    pal = (ROOT / 'build/zxn/data/palette.pal').read_bytes()
    rgb = [((v >> 5) * 255 // 7, (v >> 2 & 7) * 255 // 7, ((v & 3) << 1 | l) * 255 // 7) for v, l in zip(pal[::2], pal[1::2])]
    d = make()
    im = Image.new('RGB', (W, H * len(PICTURES)))
    im.putdata([rgb[v] for v in d])
    im.resize((2 * W, 2 * im.height), 0).save(sys.argv[1])
