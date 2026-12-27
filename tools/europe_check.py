#!/usr/bin/env python3
"""Check tools/europe.py's KNOWN claims against every power block in the saves.  Exit status 1 on a failure."""
import glob, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import sav, europe as eu

ROOT = Path(__file__).resolve().parent.parent
fails, seen, blocks = 0, set(), []
for f in sorted(glob.glob(str(ROOT / 'poc/amiga/Colonization/Exe/Colony*.sav'))) + sorted(glob.glob(str(ROOT / 'poc/amiga/Colonization/Exe/backup/*.sav'))):
    d, info = sav.load(f)
    o = sav.HDR_COLONY0 + info['colonies'] * sav.COLONY_SIZE + info['units'] * sav.UNIT_SIZE
    for p in range(4):
        b = d[o + p * 316:o + (p + 1) * 316]
        if bytes(b) not in seen:
            seen.add(bytes(b))
            blocks.append((f.split('Exe/')[-1], sav.NATIONS[p], eu.read_power(b)))
print(len(blocks), 'distinct power blocks')

over = [(n, p, eu.GOODS[g], pw['price'][g], eu.MAX_PRICE[g]) for n, p, pw in blocks for g in range(16) if pw['price'][g] > eu.MAX_PRICE[g]]
print('prices above the table maximum n3:', len(over), over[:3])
fails += len(over)
hit = [g for g in range(16) if any(pw['price'][g] == eu.MAX_PRICE[g] for _, _, pw in blocks)]
print('goods whose price reaches the maximum somewhere:', [eu.GOODS[g] for g in hit])
start = [(n, pw) for n, p, pw in blocks if pw['gold'] == 0 and n.endswith(('Colony04.sav', 'Colony09.sav')) and all(pw['balance'][g] != 0 for g in (0, 1))]
for n, pw in start[:1]:
    same = [g for g in range(16) if pw['balance'][g] == eu.INITIAL_BALANCE[g]]
    print(f'{n}: balance equals the table n7 for {len(same)} of 16 goods (differs: {[eu.GOODS[g] for g in range(16) if g not in same]})')
    if len(same) < 12:
        fails += 1
golds = [pw['gold'] for _, p, pw in blocks if p == 'England' and pw['gold']]
print('England gold in the mid-game saves:', sorted(golds))
bad = [(n, p, pw['sons_of_liberty'], pw['tax']) for n, p, pw in blocks if pw['sons_of_liberty'] > 100 or pw['tax'] > 100]
print('sons-of-liberty or tax byte above 100 (they should not be, if they are those fields):', len(bad), bad[:3])
fails += len(bad)
print('FAIL' if fails else 'all europe checks pass', fails)
sys.exit(1 if fails else 0)
