#!/usr/bin/env python3
"""Check what tools/europe.py takes from the saves (read_power, the CARGO columns) against every distinct power block in them.  Exit status 1 on a failure.
(The rules themselves: tools/save_pair_check.py against the Amiga game for one turn, tools/play_check.py the C against the Python.)"""
import glob, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import sav, europe as eu

EXE = Path(__file__).resolve().parent.parent / 'poc/amiga/Colonization/Exe'
seen, blocks, bad = set(), [], []
for f in sorted(glob.glob(str(EXE / 'Colony*.sav'))) + sorted(glob.glob(str(EXE / 'backup/*.sav'))):
    d, info = sav.load(f)
    o = sav.HDR_COLONY0 + info['colonies'] * sav.COLONY_SIZE + info['units'] * sav.UNIT_SIZE
    for p in range(4):
        b = bytes(d[o + p * 316:o + (p + 1) * 316])
        if b not in seen:
            seen.add(b)
            blocks.append((f'{Path(f).name} {sav.NATIONS[p]}', eu.read_power(b)))


def check(what, ok):
    wrong = [n for n, pw in blocks if not ok(pw)]
    print(f'{"ok  " if not wrong else "FAIL"} {what}' + (f': {len(wrong)} are not, {wrong[:4]}' if wrong else ''))
    bad.extend(wrong)


print(len(blocks), 'distinct power blocks; in all of them:')
check('every price is within its good\'s lowest and highest (CARGO)', lambda p: all(lo <= v <= hi for v, lo, hi in zip(p['price'], eu.PRICE_MIN, eu.PRICE_MAX)))
check('the tax is 0 to 75%', lambda p: p['tax'] <= 75)
check('Sons of Liberty is 0 to 100%', lambda p: p['sons_of_liberty'] <= 100)
check('the three waiting to emigrate are specialties the docks can offer', lambda p: all(r in (25, 26, 28) or r in {eu.REMAP.get(i, i) for i in range(25)} for r in p['recruit']))
check('crosses and crosses needed are 0 to 4000', lambda p: 0 <= p['crosses'] <= 4000 and 0 <= p['need'] <= 4000)
check('ships come back to a square of the map', lambda p: p['port'][0] < 58 and p['port'][1] < 72)
sys.exit(bool(bad))
