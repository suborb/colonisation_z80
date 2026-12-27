#!/usr/bin/env python3
"""Play a scripted key sequence on the Python reference (tools/game_ref.py) and on the real game in JNext (headless), then compare the game state: the turn, the
selected unit, every unit's position, movement points and boarding, and every byte of every colony's record.  The emulator's memory is read from a .jns snapshot (a zip holding the machine's 2 MB RAM):
the program's variables are in $8000-$BFFF, which is bank 2 = physical RAM at $8000, and the dump's RAM starts at 0x40000 (so address $A518 is at 0x4A518).  Addresses come from the linker map.
    JNEXT=/Applications/jnext.app/Contents/MacOS/jnext python3 tools/game_check.py [keys...]      (space, enter, letters; key:n repeats a key n times;
    or the word economy: a game of settling, farming, felling and building played by economy_session)"""
import os, re, subprocess, sys, tempfile, zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import sav, game_ref, economy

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
        cmd += ['--delayed-keypress-frames', str(100 + GAP * i), k.upper() if k in ('space', 'enter') else k]
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    with zipfile.ZipFile(snap) as z:
        return z.read('mem/ram.bin'), z.read('mem/bank5-vram.bin')


def new_game():
    d, info = sav.load(SAVE)
    _, ls = sav.layers(d, info)
    read = lambda name: (DATA / name).read_bytes()
    return game_ref.Game(read('scenario.bin'), ls[0], ls[1], read('colonies.bin'), economy.Land(ls[0], read('resource_map.bin'), read('road.bin'), read('ocean.bin')))


def economy_session(turns=70, colonies=3):
    """The keys of a game that uses the economy: every soldier and pioneer in a colony settles there, then in the first few colonies with two people one fells trees and
    one farms, and later the lumberjack turns carpenter, until something is built.  Played on the reference to know which keys to press."""
    g, keys = new_game(), []

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)

    def visit(k):                                       # the cursor to colony k, and in
        if g.sel != 255:
            press('enter')
        while g.cur != g.cols[k][:2]:
            dx, dy = (((a > b) - (a < b)) for a, b in zip(g.cols[k], g.cur))
            press({v: n for n, v in game_ref.KEY_DIR.items()}[game_ref.mv.DIRS.index((dx, dy))])
        press('enter')

    def field(job):                                     # the selected colonist to the free square that is best for the job
        c, free = g.colony(g.open), g.free(g.open)
        n, d = max((c.field_yield(d, job, c.spec(g.csel)), d) for d in range(8) if c.r[economy.R_FIELD + d] in (economy.NOBODY, g.csel) and free(d))
        for _ in range(9):
            if c.r[economy.R_FIELD + d] == g.csel and c.job(g.csel) == job:
                return
            press({v: k for k, v in game_ref.KEY_DIR.items()}[d])

    press('space')
    for _ in range(20):
        if g.sel == 255 or g.units[g.sel][3] != game_ref.PLAYER:
            break
        press('b' if g.can_join(g.sel) is not None else 'space')
    chosen = [k for k, c in enumerate(g.cols) if c[2] == game_ref.PLAYER and c[3] >= 2][:colonies]
    for k in chosen:
        visit(k)
        field(economy.LUMBERJACK)
        press('space')
        field(economy.FARMER)
        press('enter')
    press(*['t'] * 10)
    for k in chosen:
        visit(k)
        press('space') if g.csel else None
        while g.colony(k).job(0) != economy.CARPENTER:
            press('t')
        press('enter')
    press(*['t'] * (turns - 10))
    return keys


def main(keys):
    ref, log = new_game(), []
    for k in keys:
        before = ref.turn
        ref.key(k)
        if ref.turn != before:
            log += [(before, *e) for e in ref.events]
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
    for i, c in enumerate(ref.cols[:nc]):
        if (cxs[i], cys[i], cn[i], cp[i]) != tuple(c):
            bad.append(f'colony {i}: game (x, y, nation, pop) {(cxs[i], cys[i], cn[i], cp[i])}, reference {tuple(c)}')
    page = int(re.search(r'REC_PAGE (\d+)', (DATA / 'econ.h').read_text()).group(1))          # the colonies' records, in their own 8 KB page
    recs = sna[RAM_BASE + page * 8192: RAM_BASE + (page + 1) * 8192]
    for i, r in enumerate(ref.recs):
        g = recs[i * economy.SIZE:(i + 1) * economy.SIZE]
        if g != bytes(r):
            bad.append(f'colony {i} record: (byte, game, reference) {[(k, g[k], r[k]) for k in range(economy.SIZE) if g[k] != r[k]]}')
    if mem(sym['_ev_count'])[0] != len(getattr(ref, 'events', [])):
        bad.append(f"events: game {mem(sym['_ev_count'])[0]}, reference {ref.events}")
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
    print(f'game state matches the reference: turn, selection, all {nu} units and all {nc} colonies, every byte of their records')
    mine = [k for k, c in enumerate(ref.cols) if c[2] == game_ref.PLAYER]
    print(f'  (England: {len(mine)} colonies, population {sum(ref.cols[k][3] for k in mine)}; in the whole game: {[(t, k, *e) for t, k, *e in log][:12]}{' ...' if len(log) > 12 else ''})')
    return 0


if __name__ == '__main__':
    keys = [k for a in sys.argv[1:] for k in [a.split(':')[0]] * int(a.split(':')[1] if ':' in a else 1)]
    sys.exit(main(economy_session() if keys == ['economy'] else keys or DEFAULT_KEYS))
