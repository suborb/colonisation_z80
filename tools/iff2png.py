#!/usr/bin/env python3
"""Convert Amiga IFF ILBM images to indexed PNG (handles ByteRun1, EHB)."""
import struct, sys
from pathlib import Path
from PIL import Image


def parse(data):
    if data[:4] != b'FORM' or data[8:12] not in (b'ILBM', b'PBM '):
        raise ValueError('not ILBM')
    kind = data[8:12]
    pos, end = 12, 8 + struct.unpack('>I', data[4:8])[0]
    chunks = {}
    while pos + 8 <= min(end, len(data)):
        cid = data[pos:pos + 4]
        size = struct.unpack('>I', data[pos + 4:pos + 8])[0]
        chunks.setdefault(cid, data[pos + 8:pos + 8 + size])
        pos += 8 + size + (size & 1)
    return kind, chunks


def unpack_byterun1(src, n):
    out = bytearray()
    i = 0
    while len(out) < n and i < len(src):
        c = src[i]; i += 1
        if c < 128:
            out += src[i:i + c + 1]; i += c + 1
        elif c > 128:
            out += src[i:i + 1] * (257 - c); i += 1
    return bytes(out)


def convert(path, out):
    kind, ch = parse(Path(path).read_bytes())
    w, h, _, _, nplanes, mask, comp = struct.unpack('>HHhhBBB', ch[b'BMHD'][:11])
    pal = list(ch.get(b'CMAP', b''))
    camg = struct.unpack('>I', ch[b'CAMG'])[0] if b'CAMG' in ch else 0
    ehb = bool(camg & 0x80) or (nplanes == 6 and len(pal) == 96)
    body = ch[b'BODY']
    rowbytes = ((w + 15) // 16) * 2
    planes = nplanes + (1 if mask == 1 else 0)
    if kind == b'PBM ':
        raw = unpack_byterun1(body, w * h) if comp else body
        img = Image.frombytes('P', (w, h), raw[:w * h])
    else:
        raw = unpack_byterun1(body, rowbytes * planes * h) if comp else body
        pix = bytearray(w * h)
        for y in range(h):
            for p in range(nplanes):
                off = (y * planes + p) * rowbytes
                row = raw[off:off + rowbytes]
                for x in range(w):
                    if row[x >> 3] & (0x80 >> (x & 7)):
                        pix[y * w + x] |= 1 << p
        img = Image.frombytes('P', (w, h), bytes(pix))
    if ehb and nplanes == 6:
        pal = pal[:96] + [v >> 1 for v in pal[:96]]
    img.putpalette(pal + [0] * (768 - len(pal)))
    img.save(out)
    return w, h, nplanes


if __name__ == '__main__':
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    dst.mkdir(parents=True, exist_ok=True)
    for f in sorted(src.rglob('*.iff*')):
        if f.suffix == '.info':
            continue
        name = f.relative_to(src).with_suffix('').as_posix().replace('/', '__')
        try:
            w, h, n = convert(f, dst / f'{name}.png')
            print(f'{f.name:40} {w:4}x{h:<4} {n} planes')
        except Exception as e:
            print(f'{f.name:40} FAILED: {e}')
