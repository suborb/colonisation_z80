#!/usr/bin/env python3
"""Verify build/next assets by reading ONLY the output files, then render a sample map."""
import struct, sys
from pathlib import Path
from PIL import Image
import ss, sav, mknext

NEXT = Path(__file__).resolve().parent.parent / 'build/next'
UNP = NEXT.parent / 'unpacked'


def read_pal():
    d = (NEXT / 'palette.pal').read_bytes()
    out = []
    for i in range(256):
        b0, b1 = d[2 * i], d[2 * i + 1]
        r, g, b = b0 >> 5, (b0 >> 2) & 7, ((b0 & 3) << 1) | (b1 & 1)
        out.append(tuple(round(v * 255 / 7) for v in (r, g, b)))
    return out


def read_sheet(name, pal):
    blob = (NEXT / f'{name}.bin').read_bytes()
    idx = (NEXT / f'{name}.idx').read_bytes()
    n = struct.unpack_from('<H', idx)[0]
    imgs = []
    for i in range(n):
        o = 2 + i * 10
        off = idx[o] | idx[o + 1] << 8 | idx[o + 2] << 16
        w, h, flags = idx[o + 3], idx[o + 4], idx[o + 5]
        im = Image.new('RGBA', (w, h))
        for p in range(w * h):
            v = blob[off + p]
            im.putpixel((p % w, p // w), (0, 0, 0, 0) if v == mknext.TRANSPARENT else (*pal[v], 255))
        imgs.append(im)
    return imgs


def check_all():
    pal = read_pal()
    base = ss.load_palette()
    bad = tot = 0
    for f in sorted(UNP.glob('*.ss')):
        orig = ss.decode_sheet(f.read_bytes(), base)
        got = read_sheet(f.stem, pal)
        assert len(orig) == len(got), f.stem
        for (oi, *_), gi in zip(orig, got):
            assert oi.size == gi.size
            a, b = oi.load(), gi.load()
            for y in range(oi.height):
                for x in range(oi.width):
                    tot += 1
                    ra, rb = a[x, y], b[x, y]
                    if (ra[3] == 0) != (rb[3] == 0):
                        bad += 1
                    elif ra[3] and any(abs(ra[i] - rb[i]) > 18 for i in range(3)):
                        bad += 1  # RGB333 quantisation error is at most ~18/255
    print(f'checked {tot} pixels, {bad} mismatches')
    return bad


def render_map(save, out):
    pal = read_pal()
    tiles = read_sheet('Terrain', pal)[:12]
    d, c = sav.load(save)
    _, ls = sav.layers(d)
    t = ls[0]
    tile_for = {24: 9, 25: 10, 26: 11}
    im = Image.new('RGBA', (sav.W * 16, sav.H * 16))
    for i, v in enumerate(t):
        k = v & 31
        ti = tile_for.get(k, (k & 7) if k < 16 else 2)
        im.alpha_composite(tiles[ti], ((i % sav.W) * 16, (i // sav.W) * 16))
    im.resize((im.width // 2, im.height // 2), Image.NEAREST).save(out)


if __name__ == '__main__':
    bad = check_all()
    if len(sys.argv) > 2:
        render_map(sys.argv[1], sys.argv[2])
    sys.exit(1 if bad else 0)
