#!/usr/bin/env python3
"""Run build/zxn/colonisation.nex headless in JNext and check the Layer 2 screen against a model made from the data files.
    JNEXT=/Applications/jnext.app/Contents/MacOS/jnext python3 tools/zxn_check.py
Three runs: the first view, then after a few keys, then at the map's west edge.  JNext shows Layer 2 at 2x from (64, 64) and drops keys closer than ~40 frames.
The screen is searched for the view that best matches, so a view that moved by an unexpected amount is reported, not just failed."""
import os, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image
import terrain

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'build/zxn/data'
NEX = ROOT / 'build/zxn/colonisation.nex'
JNEXT = os.environ.get('JNEXT', '/Applications/jnext.app/Contents/MacOS/jnext')
MAP_W, MAP_H, VIEW_W, VIEW_H = 58, 72, 16, 11            # the map is the top 176 lines; the bottom two rows of characters are the status line
START = (20, 8)
TRANSPARENT = 0xE3
FLAG_COLOUR_0 = 32


def palette():
    d = (DATA / 'palette.pal').read_bytes()
    out = []
    for i in range(256):
        r, g, b = d[2 * i] >> 5, (d[2 * i] >> 2) & 7, ((d[2 * i] & 3) << 1) | (d[2 * i + 1] & 1)
        out.append((r, g, b))
    return out


PAL = palette()
ATLAS = b''.join((DATA / f'atlas_{n}.bin').read_bytes() for n in range(3))
RESOURCE = (DATA / 'resource_map.bin').read_bytes()
TERRAIN = (DATA / 'terrain.bin').read_bytes()
OVERLAY = (DATA / 'overlay.bin').read_bytes()
_cells = {}


def cell(x, y):
    """the 16x16 picture (a list of 256 RGB333 colours) of map square (x, y): base tile, feature, river, what stands on it, its flag.
    Built from the atlas and tools/terrain.py's rules, not from anything the game's C does."""
    base, feat, river = terrain.pictures(TERRAIN, MAP_W, MAP_H, x, y)
    over = OVERLAY[y * MAP_W + x]
    i = y * MAP_W + x
    res = (RESOURCE[i >> 1] >> (4 * (i & 1))) & 15
    coast = tuple(terrain.coast_pieces(TERRAIN, MAP_W, MAP_H, x, y))
    key = (base, feat, river, coast, res, over)
    if key not in _cells:
        img = [None] * 256
        def draw(pic):
            for i in range(256):
                v = ATLAS[pic * 256 + i]
                if v != TRANSPARENT:
                    img[i] = PAL[v]
        draw(base)
        for pic in (feat, river):
            if pic is not None:
                draw(pic)
        for q, piece in enumerate(coast):                    # the coast pieces: 8x8, four to an atlas picture
            if piece is None:
                continue
            base_at = (terrain.PIC_COAST + piece // 4) * 256 + (piece % 4) * 64
            for i in range(64):
                v = ATLAS[base_at + i]
                if v != TRANSPARENT:
                    img[((q >> 1) * 8 + i // 8) * 16 + (q & 1) * 8 + i % 8] = PAL[v]
        if res:
            draw(terrain.PIC_LOST_CITY if res == 14 else terrain.PIC_RESOURCE + res - 1)
        if over:
            draw(terrain.PIC_UNITS + (over & 31) - 1)
            if over >> 5:                               # the flag: 5x5, edge palette entry 1, fill FLAG_COLOUR_0 + nation
                for fy in range(5):
                    for fx in range(5):
                        img[fy * 16 + fx] = PAL[1 if fx in (0, 4) or fy in (0, 4) else FLAG_COLOUR_0 + (over >> 5) - 1]
        _cells[key] = img
    return _cells[key]


def model(vx, vy):
    """the 256x192 picture the game should draw, as 3-bit-per-channel colours"""
    im = Image.new('RGB', (256, 192))
    px = im.load()
    for ty in range(VIEW_H):
        for tx in range(VIEW_W):
            c = cell(vx + tx, vy + ty)
            for i in range(256):
                px[tx * 16 + i % 16, ty * 16 + i // 16] = c[i]
    return im


def to333(c):
    """a screenshot colour -> 3 bits a channel (whatever 8-bit expansion JNext uses, the top 3 bits are the entry's)"""
    return tuple(v >> 5 for v in c)


def run(keys, frame, tmp):
    shot = os.path.join(tmp, 'shot.png')
    cmd = [JNEXT, '--headless', '--load', str(NEX), '--delayed-screenshot', shot, '--delayed-screenshot-frames', str(frame),
           '--delayed-automatic-exit-frames', str(frame + 10)]
    for f, k in keys:
        cmd += ['--delayed-keypress-frames', str(f), k]
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
    im = Image.open(shot).convert('RGB').crop((64, 64, 576, 448)).resize((256, 192), Image.NEAREST)
    out = Image.new('RGB', im.size)
    out.putdata([to333(p) for p in im.get_flattened_data()])
    return out


def diff(a, b, cursor=None):
    """pixels that differ in the map (the status line is text, not part of the model); the square under the map cursor, which the model does not draw, is left out"""
    top = (0, 0, 256, VIEW_H * 16)
    a, b = a.crop(top), b.crop(top)
    if cursor:
        box = (cursor[0] * 16, cursor[1] * 16, cursor[0] * 16 + 16, cursor[1] * 16 + 16)
        for im in (a, b):
            im.paste((0, 0, 0), box)
    return sum(1 for p, q in zip(a.get_flattened_data(), b.get_flattened_data()) if p != q)


CURSOR_START = (28, 13)
STEP = {'d': (1, 0), 'a': (-1, 0), 'x': (0, 1), 'w': (0, -1)}


def pan(view, cursor, moves):
    """where the view and the map cursor end up after these moves: the cursor stays on the map's inner squares and the view follows when it gets within a square of the edge
    (the same as move_cursor in src/game.c)"""
    vx, vy = view
    x, y = cursor
    for m in moves:
        nx, ny = x + STEP[m][0], y + STEP[m][1]
        if nx < 1 or nx > MAP_W - 2 or ny < 1 or ny > MAP_H - 2:
            continue
        x, y = nx, ny
        if x < vx + 1 and vx > 0: vx -= 1
        if x + 2 > vx + VIEW_W and vx < MAP_W - VIEW_W: vx += 1
        if y < vy + 1 and vy > 0: vy -= 1
        if y + 2 > vy + VIEW_H and vy < MAP_H - VIEW_H: vy += 1
    return (vx, vy), (x, y)


def best_view(shot):
    """the (vx, vy) whose model is closest to the screenshot, by square rather than by pixel"""
    px = shot.load()
    best = None
    for vy in range(MAP_H - VIEW_H + 1):
        for vx in range(MAP_W - VIEW_W + 1):
            bad = 0
            for ty in range(VIEW_H):
                for tx in range(VIEW_W):
                    c = cell(vx + tx, vy + ty)
                    if any(px[tx * 16 + i % 16, ty * 16 + i // 16] != c[i] for i in range(0, 256, 5)):
                        bad += 1
                if best and bad >= best[0]:
                    break
            if best is None or bad < best[0]:
                best = (bad, vx, vy)
    return best


def main():
    ok = True
    with tempfile.TemporaryDirectory(prefix='colon_') as tmp:
        a = run([], 80, tmp)
        d = diff(a, model(*START), (CURSOR_START[0] - START[0], CURSOR_START[1] - START[1]))
        print(f'start view {START}: {d} of {256 * VIEW_H * 16} pixels differ' + ('' if d == 0 else '  <-- FAIL'))
        ok &= d == 0
        keys = [(60, 'd'), (110, 'd'), (160, 'd'), (210, 'x'), (260, 'x')]       # with nothing selected D moves the map cursor east, X south, A west (the view follows)
        want, cur = pan(START, CURSOR_START, 'dddxx')
        b = run(keys, 330, tmp)
        d = diff(b, model(*want), (cur[0] - want[0], cur[1] - want[1]))
        if d == 0:
            print(f'after 3 right + 2 down: view {want}, cursor {cur} matches exactly')
        else:
            bad, vx, vy = best_view(b)
            print(f'after 3 right + 2 down: expected {want}, {d} pixels differ; closest view is ({vx},{vy}) with {bad} tiles off  <-- FAIL')
        ok &= d == 0
        # the cursor walking west: 20 presses left (about 45 frames apart, JNext drops closer ones) from the start view
        keys = [(60 + 45 * i, 'a') for i in range(20)]
        want, cur = pan(START, CURSOR_START, 'a' * 20)
        c = run(keys, 60 + 45 * 20 + 60, tmp)
        d = diff(c, model(*want), (cur[0] - want[0], cur[1] - want[1]))
        if d == 0:
            print(f'20 left: view {want} (the map edge, mountains) matches exactly')
        else:
            bad, vx, vy = best_view(c)
            print(f'20 left: expected {want}, {d} pixels differ; closest view is ({vx},{vy}) with {bad} squares off  <-- FAIL')
        ok &= d == 0
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
