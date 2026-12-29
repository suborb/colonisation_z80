#!/usr/bin/env python3
"""Decode Colonization (Amiga) .ss sprite sheets (post-RNC) to RGBA PNGs."""
import struct, sys
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
PAL_FILE = HERE.parent / 'poc/amiga/Colonization/Exe/Viceroy.pal'


# Viceroy.pal has magenta placeholders in the UI slots; these are the in-game
# values read from the palette of a screen capture (poc/colon_pics/sprites.iff).
UI_COLOURS = {0: (0x99, 0x99, 0x99), 1: (0, 0, 0), 2: (0xff, 0xff, 0xff),
              3: (0x33, 0x66, 0xaa), 17: (0xff, 0x44, 0x44), 18: (0, 0, 0),
              19: (0xee, 0xee, 0xcc)}


def load_palette(path=PAL_FILE):
    d = path.read_bytes()
    pal = [tuple(d[i + 1:i + 4]) for i in range(0, 128, 4)]
    for i, c in UI_COLOURS.items():
        pal[i] = c
    return pal


def entries(d):
    n = struct.unpack('>H', d[:2])[0]
    return [struct.unpack('>IHHHH', d[2 + i * 12:14 + i * 12]) for i in range(n)]


def decode_record(d, off, pal):
    w, h, stride, x, y, flag = struct.unpack('>6H', d[off:off + 12])
    ncol, npairs = d[off + 12], d[off + 13]
    pairs = [(d[off + 14 + 2 * i], d[off + 15 + 2 * i]) for i in range(npairs)]
    pos = off + 14 + 2 * npairs
    has_mask = bool(flag & 0x20)
    nstored = ncol + (1 if has_mask else 0) if has_mask else ncol
    psize = stride * h
    planes = [d[pos + i * psize: pos + (i + 1) * psize] for i in range(nstored)]
    mask = planes[-1] if has_mask else None
    img = Image.new('RGBA', (w, h))
    px = img.load()
    for yy in range(h):
        for xx in range(w):
            bi = yy * stride + (xx >> 3)
            bm = 0x80 >> (xx & 7)
            idx = 0
            for dst, (src, mode) in enumerate(pairs):
                if mode == 1:
                    bit = 1 if planes[src][bi] & bm else 0
                elif mode == 2:                     # (2: always on, 3: always off)
                    bit = 1
                else:
                    bit = 0
                idx |= bit << dst
            opaque = (mask[bi] & bm) != 0 if mask else True
            px[xx, yy] = (*pal[idx], 255) if opaque else (0, 0, 0, 0)
    return img, (x, y)


def decode_sheet(data, pal):
    out = []
    for off, ex, ey, w, h in entries(data):
        img, pos = decode_record(data, off, pal)
        out.append((img, (ex, ey, w, h), pos))
    return out


def contact_sheet(sprites, scale=3, cols=12, pad=4):
    cw = max(i.width for i, *_ in sprites) * scale + pad
    ch = max(i.height for i, *_ in sprites) * scale + pad
    rows = (len(sprites) + cols - 1) // cols
    sheet = Image.new('RGBA', (cols * cw, rows * ch), (90, 90, 90, 255))
    for n, (img, *_ ) in enumerate(sprites):
        big = img.resize((img.width * scale, img.height * scale), Image.NEAREST)
        sheet.alpha_composite(big, ((n % cols) * cw + 2, (n // cols) * ch + 2))
    return sheet


if __name__ == '__main__':
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    pal = load_palette()
    dst.mkdir(parents=True, exist_ok=True)
    for f in sorted(src.glob('*.ss')):
        try:
            sp = decode_sheet(f.read_bytes(), pal)
            contact_sheet(sp).save(dst / f'{f.stem}.png')
            print(f'{f.name:14} {len(sp):4} sprites')
        except Exception as e:
            print(f'{f.name:14} FAILED {e!r}')
