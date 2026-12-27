#!/usr/bin/env python3
"""Check tools/movement.py against the saves: (a) the squares a unit can reach equal the game's own saved region numbers; (b) every unit in every save stands where
the rules allow it.  Exit status 1 if anything fails."""
import glob, sys, collections
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import sav, movement as mv

ROOT = Path(__file__).resolve().parent.parent
saves = sorted(glob.glob(str(ROOT / 'poc/amiga/Colonization/Exe/Colony*.sav'))) + sorted(glob.glob(str(ROOT / 'poc/amiga/Colonization/Exe/backup/*.sav')))
fails = 0
seen = set()
for f in saves:
    d, info = sav.load(f)
    _, ls = sav.layers(d, info)
    t, vis = ls[0], ls[2]
    cols = sav.colonies(d, info['colonies'])
    w = mv.World(t, ls[1], cols)
    name = f.split('/')[-1] if 'backup' not in f else 'backup/' + f.split('/')[-1]
    # (a) reachability == saved regions (visible squares only; the 0xF overflow region is skipped), once per distinct map
    if bytes(t) not in seen:
        seen.add(bytes(t))
        regions = collections.defaultdict(set)
        for y in range(1, 71):
            for x in range(1, 57):
                r = vis[y * 58 + x] & 15
                if r != 15:
                    regions[((t[y * 58 + x] & 31) in (25, 26), r)].add((x, y))
        bad = 0
        for (water, r), members in regions.items():
            start = next(iter(members))
            inside = lambda p: 1 <= p[0] <= 56 and 1 <= p[1] <= 70
            if water and start in w.ocean:
                # ships reach the whole ocean region; the extra squares they reach are coastal colonies (land squares they may enter as harbours)
                reach = {p for p in mv.reachable_steps(w, 13, start) if inside(p) and mv.is_water(w.terrain(*p))}
                ok = reach == members
            elif water:
                # an inland lake: plain water connectivity gives the region, and ships may not enter it
                ok = {p for p in w._flood([start], lambda x, y: mv.is_water(w.terrain(x, y))) if inside(p)} == members and not (members & w.ocean)
            else:
                ok = {p for p in mv.reachable_steps(w, 0, start) if inside(p)} == members
            bad += not ok
        print(f'{name}: {len(regions)} saved regions, {bad} where the movement rules reach a different set of squares')
        fails += bad
    # (b) units stand where the rules allow
    units = sav.units(d, info)
    ship_squares = {(u['x'], u['y']) for u in units if u['on_map'] and u['type'] in mv.SHIPS}
    viol = []
    for i, u in enumerate(units):
        if not u['on_map']:
            continue
        x, y = u['x'], u['y']
        if u['type'] in mv.SHIPS:
            ok = w.can_enter(u['type'], x, y)
        elif u['type'] >= 19:                                 # natives
            ok = not mv.is_water(w.terrain(x, y))
        else:
            ok = not mv.is_water(w.terrain(x, y)) or (x, y) in ship_squares        # a land unit on water must be aboard a ship
        if not ok:
            viol.append((i, sav.UNIT_TYPES[u['type']], x, y))
    if viol:
        print(f'  {name}: {len(viol)} units where the rules do not allow them: {viol[:4]}')
    fails += len(viol)
print('FAIL' if fails else 'all movement checks pass', fails)
sys.exit(1 if fails else 0)
