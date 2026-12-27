#!/usr/bin/env python3
"""Check the economy against the Amiga game itself: Colony04.sav and Colony09.sav are the same game at turn 0 and turn 1, so a turn of tools/economy.py on the first must give
the second.  Only colonies whose orders (jobs, squares, what is built) are the same in both can be compared: the player or the computer may have changed the others."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import economy as ec, sav

ROOT = Path(__file__).resolve().parent.parent
EXE = ROOT / 'poc/amiga/Colonization/Exe'
DATA = ROOT / 'build/zxn/data'


def main():
    a, ia = sav.load(EXE / 'Colony04.sav')
    b, ib = sav.load(EXE / 'Colony09.sav')
    turn = lambda d: d[0x1e] | d[0x1f] << 8
    assert (turn(a), turn(b)) == (0, 1) and ia == ib
    _, layers = sav.layers(a, ia)
    read = lambda n: (DATA / n).read_bytes()
    land = ec.Land(layers[0], read('resource_map.bin'), read('road.bin'), read('ocean.bin'))
    ok, bad, skipped, waiting = [], [], [], 0
    for i in range(ia['colonies']):
        o = sav.HDR_COLONY0 + i * sav.COLONY_SIZE
        ra, rb = a[o:o + sav.COLONY_SIZE], b[o:o + sav.COLONY_SIZE]
        name = f"{sav.NATIONS[ra[26]]} {ra[2:26].split(bytes(1))[0].decode('latin1')}"
        assert ra[:27] == rb[:27]
        mine, want = ec.record_from_save(ra), ec.record_from_save(rb)
        orders = lambda r: bytes(r[ec.R_FOLK:ec.R_STATUS] + r[ec.R_FIELD:ec.R_FIELD + 8] + r[ec.R_ITEM:ec.R_ITEM + 1])
        c = ec.Colony(land, ra[0], ra[1], mine, ra[26] == 0)
        same = orders(mine) == orders(want)
        if ra == rb:                                    # (France: its first turn had not come when the second game was saved)
            waiting += 1
            continue
        c.turn(lambda t: True, lambda: 0)
        if ra[26]:                                      # the computer's colonies get half the difficulty level in food (WINDOWS)
            ec.put16(mine, ec.R_GOODS, c.stock(0) + ec.DIFFICULTY // 2)
        diff = [(k, mine[k], want[k]) for k in range(ec.SIZE) if mine[k] != want[k]]
        (ok if not diff else bad if same else skipped).append((name, [(ec_name(k), m, w) for k, m, w in diff]))
    print(f'{len(ok)} colonies come out exactly as in the Amiga game, {len(bad)} do not, {len(skipped)} had their orders changed, {waiting} had not had their turn')
    for n, d in bad:
        print('  differs (ours, Amiga):', n, d)
    # Europe: England's prices, crosses and the world's sales (tools/europe.py)
    import europe, game_check
    g = game_check.new_game()
    o = sav.HDR_COLONY0 + ia['colonies'] * sav.COLONY_SIZE + ia['units'] * sav.UNIT_SIZE
    want = europe.read_power(b[o:o + 316])
    g.key('t')
    got = dict(price=g.price, drift=g.drift, crosses=g.crosses, need=g.need, tax=g.tax, gold=g.gold, recruit=g.recruit)
    wrong = [(k, v, want[k]) for k, v in got.items() if v != want[k]]
    base = [int.from_bytes(b[0x7a + 2 * i:0x7c + 2 * i], 'little', signed=True) for i in range(16)]
    if g.base != base:
        wrong.append(('base', g.base, base))
    print('  Europe: ' + (f'differs {wrong}' if wrong else 'the 16 prices, their drift, the sales, crosses, crosses needed, tax, gold and recruits are exactly the Amiga game\'s'))
    return bool(bad or wrong)


def ec_name(k):
    goods = ['food', 'sugar', 'tobacco', 'cotton', 'furs', 'lumber', 'ore', 'silver', 'horses', 'rum', 'cigars', 'cloth', 'coats', 'trade', 'tools', 'muskets']
    if ec.R_GOODS <= k < ec.R_FOLK: return goods[(k - ec.R_GOODS) // 2]
    return next((n for n in ('R_BELLS_CAP', 'R_FIELD', 'R_STATUS', 'R_POP', 'R_FOLK', 'R_BELLS', 'R_HAMMERS', 'R_WAREHOUSES', 'R_ITEM', 'R_BLD') if k >= getattr(ec, n)), k)


if __name__ == '__main__':
    sys.exit(main())
