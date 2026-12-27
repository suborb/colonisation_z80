#!/usr/bin/env python3
"""Convert decoded Amiga .ss sheets to ZX Next Layer 2 (8bpp) assets.

Output per sheet (build/next/):
  <name>.bin  concatenated sprite pixels, 8bpp, row-major, no header
  <name>.idx  u16 count, then count x 10-byte entries (little-endian):
                off24  offset into .bin
                w8 h8  size in pixels
                flags8 bit0 = has transparent pixels
                x16 y16 position hint from the original sheet
palette.pal   256 x 2 bytes (Amiga 0-31, nation flag colours 32-35, transparent 0xE3), Next 9-bit format (byte0 = RRRGGGBB, byte1 = 0000000B)
assets.json   manifest
Transparent pixels are written as TRANSPARENT (0xE3); palette[0xE3] is magenta (R7 G0 B7),
which is the Next's default global transparency colour (8-bit RRRGGGBB = 0xE3).
"""
import json, struct, sys
from pathlib import Path
import ss

TRANSPARENT = 0xE3
# Our own colours (not the Amiga's), in the spare slots after the Amiga's 32, for the small flags on the map: one for each of the four powers by the
# save's nation number, then three that tell apart the tribes of one village level (src/game.c draws flag n in palette entry NATION_COLOUR_BASE + n - 1)
NATION_COLOUR_BASE = 32
NATION_COLOURS = [(0xcc, 0x22, 0x22),   # 1 England: red
                  (0x22, 0x66, 0xff),   # 2 France: blue
                  (0xff, 0xdd, 0x22),   # 3 Spain: yellow
                  (0xff, 0x77, 0x11),   # 4 Netherlands: orange
                  (0x22, 0xaa, 0x44),   # 5 first tribe of a level: green
                  (0xaa, 0x44, 0xcc),   # 6 second: purple
                  (0xdd, 0xdd, 0xdd)]   # 7 third: white


def rgb333(c):
    """Amiga colours are 4-bit doubled (0x99); convert nibble -> 3 bit with rounding."""
    return tuple((v // 17 * 7 + 7) // 15 for v in c)


def build_palette():
    base = ss.load_palette()
    ents = [(0, 0, 0)] * 256
    for i, c in enumerate(base):
        ents[i] = rgb333(c)
    for i, c in enumerate(NATION_COLOURS):
        ents[NATION_COLOUR_BASE + i] = rgb333(c)
    ents[TRANSPARENT] = (7, 0, 7)
    out = bytearray()
    for r, g, b in ents:
        out += bytes([(r << 5) | (g << 2) | (b >> 1), b & 1])
    return bytes(out), ents


def quantise_lookup(base):
    """Map each Amiga RGB triple -> palette index (exact; palette is built from these)."""
    return {tuple(c): i for i, c in reversed(list(enumerate(base)))}


def pack_sheet(sprites, lut):
    blob = bytearray()
    idx = bytearray(struct.pack('<H', len(sprites)))
    meta = []
    for img, (ex, ey, w, h), _pos in sprites:
        px = img.load()
        flags = 0
        off = len(blob)
        for y in range(img.height):
            for x in range(img.width):
                r, g, b, a = px[x, y]
                if a == 0:
                    blob.append(TRANSPARENT); flags |= 1
                else:
                    blob.append(lut[(r, g, b)])
        assert img.width < 256 and img.height < 256
        idx += struct.pack('<I', off)[:3] + bytes([img.width, img.height, flags]) + struct.pack('<HH', ex, ey)
        meta.append(dict(off=off, w=img.width, h=img.height, x=ex, y=ey, transparent=bool(flags & 1)))
    return bytes(blob), bytes(idx), meta


if __name__ == '__main__':
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    dst.mkdir(parents=True, exist_ok=True)
    pal_bytes, _ = build_palette()
    (dst / 'palette.pal').write_bytes(pal_bytes)
    base = ss.load_palette()
    lut = quantise_lookup(base)
    manifest = dict(palette='palette.pal', transparent=TRANSPARENT, sheets={})
    total = 0
    for f in sorted(src.glob('*.ss')):
        sp = ss.decode_sheet(f.read_bytes(), base)
        blob, idx, meta = pack_sheet(sp, lut)
        (dst / f'{f.stem}.bin').write_bytes(blob)
        (dst / f'{f.stem}.idx').write_bytes(idx)
        manifest['sheets'][f.stem] = dict(count=len(meta), bytes=len(blob), sprites=meta)
        total += len(blob)
    (dst / 'assets.json').write_text(json.dumps(manifest, indent=1))
    print(f"{len(manifest['sheets'])} sheets, {total} bytes of pixel data")
