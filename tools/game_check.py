#!/usr/bin/env python3
"""Play a scripted key sequence on the Python reference (tools/game_ref.py) and on the real game in JNext (headless), then compare the game state: the turn, the
selected unit, and every unit's position, movement points and boarding.  The emulator's memory is read from a .jns snapshot (a zip holding the machine's 2 MB RAM):
the program's variables are in $8000-$BFFF, which is bank 2 = physical RAM at $8000, and the dump's RAM starts at 0x40000 (so address $A518 is at 0x4A518).  Addresses come from the linker map.
    JNEXT=/Applications/jnext.app/Contents/MacOS/jnext python3 tools/game_check.py [keys...]"""
import os, re, subprocess, sys, tempfile, zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import sav, game_ref

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'build/zxn/data'
NEX = ROOT / 'build/zxn/colonisation.nex'
MAP = ROOT / 'build/zxn/colonisation.map'
JNEXT = os.environ.get('JNEXT', '/Applications/jnext.app/Contents/MacOS/jnext')
SAVE = ROOT / 'poc/amiga/Colonization/Exe/Colony04.sav'

DEFAULT_KEYS = ['space', 'a', 'a', 'a', 'a', 'a', 't', 'space', 'w', 'w', 'd', 'd', 't', 'space', 'x', 'z', 'c', 'space', 'e', 'e', 'e', 't',
                'space', 'a', 'a', 'z', 'z', 'z', 't', 'space', 'q', 'q', 'a', 'a', 'a', 'a']
RAM_BASE = 0x40000             # where the Next's RAM starts in the snapshot's ram.bin
GAP = 45                       # frames between key presses: JNext drops keys closer than about 40


def symbols():
    out = {}
    for line in MAP.read_text().splitlines():
        m = re.match(r'(_\w+)\s*= \$([0-9A-Fa-f]+)', line)
        if m:
            out[m.group(1)] = int(m.group(2), 16)
    return out


def run_emulator(keys, tmp):
    snap = os.path.join(tmp, 'state.jns')
    last = 100 + GAP * len(keys)
    cmd = [JNEXT, '--headless', '--load', str(NEX), '--delayed-snapshot', snap, '--delayed-snapshot-frames', str(last + 40),
           '--delayed-automatic-exit-frames', str(last + 60)]
    for i, k in enumerate(keys):
        cmd += ['--delayed-keypress-frames', str(100 + GAP * i), k.upper() if k == 'space' else k]
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    with zipfile.ZipFile(snap) as z:
        return z.read('mem/ram.bin'), z.read('mem/bank5-vram.bin')


def main(keys):
    d, info = sav.load(SAVE)
    _, ls = sav.layers(d, info)
    scenario = (DATA / 'scenario.bin').read_bytes()
    ref = game_ref.Game(scenario, ls[0], ls[1])
    for k in keys:
        ref.key(k)
    sym = symbols()
    with tempfile.TemporaryDirectory(prefix='colon_game_') as tmp:
        sna, bank5 = run_emulator(keys, tmp)
    # $8000-$BFFF is bank 2 (in ram.bin at 0x40000 + address); $4000-$7FFF is bank 5, which the snapshot keeps in its own member: the variables are in bank 5
    def mem(addr, n=1):
        if 0x4000 <= addr < 0x8000:
            return bank5[addr - 0x4000: addr - 0x4000 + n]
        return sna[RAM_BASE + addr: RAM_BASE + addr + n]
    nu = mem(sym['_nu'])[0]
    assert nu > 0 and mem(sym['_nc'])[0] >= 38, f'snapshot does not look like the game (nu = {nu}): wrong address mapping?'
    if nu != len(ref.units):
        print(f'number of units: game {nu}, reference {len(ref.units)}')
    got = dict(turn=mem(sym['_turn'])[0], sel=mem(sym['_sel'])[0])
    bad = []
    if got['turn'] != ref.turn:
        bad.append(f"turn: game {got['turn']}, reference {ref.turn}")
    if got['sel'] != ref.sel:
        bad.append(f"selected unit: game {got['sel']}, reference {ref.sel}")
    nu_game = mem(sym['_nu'])[0]
    ux, uy, mp, bd = (mem(sym[n], nu_game) for n in ('_ux', '_uy', '_umoves', '_uboard'))
    nc = mem(sym['_nc'])[0]
    if nc != len(ref.cols):
        bad.append(f'number of colonies: game {nc}, reference {len(ref.cols)}')
    cxs, cys, cn, cp = (mem(sym[n], nc) for n in ('_cx', '_cy', '_cnation', '_cpop'))
    cf = [int.from_bytes(mem(sym['_cfood'] + 2 * i, 2), 'little', signed=True) for i in range(nc)]
    for i, c in enumerate(ref.cols[:nc]):
        if (cxs[i], cys[i], cn[i], cp[i], cf[i]) != (c[0], c[1], c[2], c[3], ref.col_food[i]):
            bad.append(f'colony {i}: game (x, y, nation, pop, food) {(cxs[i], cys[i], cn[i], cp[i], cf[i])}, reference {(c[0], c[1], c[2], c[3], ref.col_food[i])}')
    for i, u in enumerate(ref.units[:nu_game]):
        g = (ux[i], uy[i], mp[i], bd[i])
        r = (u[0], u[1], ref.moves[i], ref.board[i])
        if g != r:
            bad.append(f'unit {i} ({sav.UNIT_TYPES[u[2]]}): game (x, y, moves, aboard) {g}, reference {r}')
    moved = sum(1 for i, u in enumerate(ref.units) if (u[0], u[1]) != tuple(ref.units[i][:2]))
    print(f'{len(keys)} keys; reference ends on turn {ref.turn} with unit {ref.sel} selected')
    if bad:
        print(f'{len(bad)} differences:')
        for b in bad[:12]:
            print('  ' + b)
        return 1
    print(f'game state matches the reference: turn, selection, all {nu} units and all {nc} colonies')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:] or DEFAULT_KEYS))
