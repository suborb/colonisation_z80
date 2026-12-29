#!/usr/bin/env python3
"""The map as src/view.c draws it against tools/terrain.py square(), which has the rules of the Amiga's own program:
    python3 tools/map_check.py              every square of America and of some new worlds, with all of it seen and with holes
    python3 tools/map_check.py X Y FILE     America's 16 by 11 squares from (X, Y) on as a PNG, twice the size"""
import ctypes, random, sys, tempfile
from pathlib import Path
import newland, play_check, terrain
W, H = 58, 72
DATA = play_check.DATA


def world(c, name, n): return (ctypes.c_uint8 * n).in_dll(c, name)


def compare(c, what):
    t, res, seen, plow, road = world(c, 'terrain_map', W * H), world(c, 'resource_map', W * H // 2), *(world(c, n, W * H // 8) for n in ('seen_bits', 'plow_bits', 'road_bits'))
    road[:] = bytes(W * H // 8)
    bit = lambda b, x, y: b[(y * W + x) >> 3] >> ((y * W + x) & 7) & 1
    log, n = (ctypes.c_int * 2 * 64).in_dll(c, 'square_log'), ctypes.c_int.in_dll(c, 'nsquare')
    flat = bytes(t)
    for y in range(H):
        for x in range(W):
            n.value = 0
            c.draw_square(0, 0, x, y, y * W + x, 0, 0)
            got = [(('tile', 'sprite', 'piece')[log[i][0]], log[i][1]) for i in range(n.value)]
            want = terrain.square(flat, W, H, x, y, lambda a, b: bit(seen, a, b), res[(y * W + x) >> 1] >> 4 * (x + y * W & 1) & 15, bit(plow, x, y))
            assert got == want, f'{what}, square ({x}, {y}), terrain {flat[y * W + x]:#x}: C {got}, reference {want}'
    return sum(1 for v in flat if v & 0x40 and terrain.is_water(v))


def picture(x0, y0, name):
    from PIL import Image
    atlas = b''.join((DATA / f'atlas_{n}.bin').read_bytes() for n in range(3))
    pal, t, res = ((DATA / f).read_bytes() for f in ('palette.pal', 'terrain.bin', 'resource_map.bin'))
    colour = [tuple(v * 255 // 7 for v in (pal[2 * i] >> 5, pal[2 * i] >> 2 & 7, (pal[2 * i] & 3) << 1 | pal[2 * i + 1] & 1)) for i in range(256)]
    im = Image.new('RGB', (256, 176))
    px = im.load()
    for ty in range(11):
        for tx in range(16):
            x, y = x0 + tx, y0 + ty
            for kind, n in terrain.square(t, W, H, x, y, lambda a, b: True, res[(y * W + x) >> 1] >> 4 * (x + y * W & 1) & 15, False):
                a, b, w, h, at = (0, 0, 16, 16, n * 256) if kind != 'piece' else (*atlas[5 * 8192 + 6 * n:][:4], 5 * 8192 - 0xC000 + int.from_bytes(atlas[5 * 8192 + 6 * n + 4:][:2], 'little'))
                for i in range(w * h):
                    v = atlas[at + i]
                    if v != 0xE3 or kind == 'tile': px[tx * 16 + a + i % w, ty * 16 + b + i // w] = colour[v]
    im.resize((512, 352), 0).save(name)


def main():
    rnd = random.Random(1)
    with tempfile.TemporaryDirectory(prefix='colon_map_') as tmp:
        c = ctypes.CDLL(str(play_check.build(tmp)))
        c.congress_start(); c.start_game(); c.natives_start()
        nc, nv = (ctypes.c_uint8.in_dll(c, n) for n in ('nc', 'nv'))
        nc.value = nv.value = 0                             # (a town has the roads of its neighbours)
        seen, plow = world(c, 'seen_bits', W * H // 8), world(c, 'plow_bits', W * H // 8)
        worlds = [('America', None)] + [(f'new world {n}', n) for n in range(6)]
        for name, n in worlds:
            if n is not None:
                kind = world(c, 'world_kind', 5)
                kind[:] = [1] + [rnd.randrange(3) for _ in range(4)]
                ctypes.c_uint16.in_dll(c, 'rng').value = rnd.randrange(1, 65536)
                c.make_world()
                nc.value = nv.value = 0
            for holes in (0, .05, .5):
                seen[:] = bytes(255 if not holes else sum((rnd.random() > holes) << i for i in range(8)) for _ in range(W * H // 8))
                plow[:] = bytes(rnd.randrange(256) & rnd.randrange(256) for _ in range(W * H // 8))
                mouths = compare(c, name)
            assert mouths, f'{name} has no river that reaches the sea'
    print(f'{len(worlds)} worlds, {len(worlds) * 3 * W * H} squares: src/view.c draws what the Amiga\'s rule says')


if __name__ == '__main__':
    picture(int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]) if len(sys.argv) > 3 else main()
