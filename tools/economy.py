#!/usr/bin/env python3
"""Colony economy: the rules, as a Python reference to be ported to C.  Data from build/rules.json (tools/rules.py); every rule is tagged
KNOWN (from the game's tables or Pedia text, or verified against the saves) or ASSUMED (the PC game's rules as remembered, to be corrected).

Scope so far: field jobs (jobs 0-8), food, growth.  Processing jobs and buildings are not here yet (the building bytes of a colony are not decoded)."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RULES = json.loads((ROOT / 'build/rules.json').read_text())

PROD = ['food', 'sugar', 'tobacco', 'cotton', 'furs', 'lumber', 'ore', 'silver', 'fish']      # the last 9 numbers of a terrain row (KNOWN: NamesENG.txt)
# field job -> the production column it uses.  KNOWN: Pedia JOB0-8; a fisherman's fish goes to the food store (ASSUMED, as in the PC game)
JOB_COLUMN = {0: 'food', 1: 'sugar', 2: 'tobacco', 3: 'cotton', 4: 'furs', 5: 'lumber', 6: 'ore', 7: 'silver', 8: 'fish'}
JOB_GOOD = {0: 'food', 1: 'sugar', 2: 'tobacco', 3: 'cotton', 4: 'furs', 5: 'lumber', 6: 'ore', 7: 'silver', 8: 'food'}

FOOD_PER_COLONIST = 2          # KNOWN: Pedia CARGO0
EXPERT_FARMER_BONUS = 2        # KNOWN: Pedia JOB0 "grow 2 more food in a square"
EXPERT_MULTIPLIER = 2          # KNOWN: Pedia JOB1-8 "twice as productive"
STORAGE = 100                  # KNOWN: Pedia BUILDING15 (200 with a warehouse, +100 with an expansion)
GROWTH_FOOD = 200              # ASSUMED (PC game): a colonist is born when the food store reaches this; the Amiga text only says "Population increase ... New colonist now available"
GROWTH_COST = 200              # ASSUMED
MAX_COLONISTS = 32             # KNOWN: Debug.txt

_ROWS = {}
for name, rows in (('UNFORESTED', RULES['UNFORESTED']), ('FORESTED', RULES['FORESTED']), ('OTHER', RULES['OTHER'])):
    for r in rows:
        _ROWS[(name, r[0])] = dict(zip(PROD, r[5:14]))
BASE = ['Tundra', 'Desert', 'Plains', 'Prairie', 'Grassland', 'Savannah', 'Marsh', 'Swamp']
FOREST = ['Boreal', 'Scrub', 'Mixed', 'Broadleaf', 'Conifer', 'Tropical', 'Wetland', 'Rain']


def terrain_production(v):
    """production table row (dict by PROD) of the terrain byte v of a map square.  KNOWN: the tables.  Hills and mountains replace the base terrain's
    row with their own (ASSUMED: as in the PC game)."""
    k, feat = v & 31, v >> 5
    if k in (25, 26):
        return _ROWS[('OTHER', 'Ocean' if k == 25 else 'Sea Lane')]
    if k == 24:
        return _ROWS[('OTHER', 'Arctic')]
    if feat == 5:
        return _ROWS[('OTHER', 'Mountains')]
    if feat in (1, 3):
        return _ROWS[('OTHER', 'Hills')]
    return _ROWS[('FORESTED', FOREST[k & 7])] if k & 8 else _ROWS[('UNFORESTED', BASE[k & 7])]


def prime_bonus(job, resource):
    """extra output of a worker on a square with a prime resource.  ASSUMED 0 until known (the NamesENG @RESOURCE numbers are not understood)."""
    return 0


def field_output(v, job, expert, resource=0):
    """(good, amount) produced in one turn by one colonist doing field job `job` (0-8) on a square with terrain byte v.
    Plowing, roads and rivers are not modelled yet (ASSUMED 0)."""
    base = terrain_production(v)[JOB_COLUMN[job]] + prime_bonus(job, resource)
    if expert:
        base = base + EXPERT_FARMER_BONUS if job == 0 else base * EXPERT_MULTIPLIER
    return JOB_GOOD[job], base


def is_expert(occupation, specialty):
    """KNOWN (verified on the saves: 62% of farmers, 71% of fishermen ... have specialty == occupation): a specialty value is a job index, and a colonist
    working at the job of his specialty is an expert."""
    return occupation == specialty and occupation <= 17


def food_balance(colony, terrain, w=58):
    """(food produced by field workers, eaten) for a colony dict from tools/sav.py colony()"""
    made = 0
    for slot, sq in enumerate(colony['worked_squares']):
        if sq is None:
            continue
        x, y, worker = sq
        job = colony['occupations'][worker]
        if job > 8:
            continue
        good, amount = field_output(terrain[y * w + x], job, is_expert(job, colony['specialties'][worker]))
        if good == 'food':
            made += amount
    return made, FOOD_PER_COLONIST * colony['population']


if __name__ == '__main__':
    import glob, sys
    sys.path.insert(0, str(ROOT / 'tools'))
    import sav
    seen, rows = set(), []
    for f in sorted(glob.glob(str(ROOT / 'poc/amiga/Colonization/Exe/Colony*.sav'))) + sorted(glob.glob(str(ROOT / 'poc/amiga/Colonization/Exe/backup/*.sav'))):
        d, info = sav.load(f)
        _, ls = sav.layers(d, info)
        for i in range(info['colonies']):
            c = sav.colony(d, i)
            key = (c['name'], c['x'], c['y'], tuple(c['occupations']), tuple(c['worked']))
            if key in seen:
                continue
            seen.add(key)
            made, eaten = food_balance(c, ls[0])
            rows.append((made - eaten, c['population'], c['name'], f.split('/')[-1]))
    ok = sum(1 for r in rows if r[0] >= 0)
    print(f'{len(rows)} distinct colonies: {ok} feed themselves ({100 * ok // len(rows)}%), {len(rows) - ok} run a food deficit')
    by_pop = {}
    for bal, pop, *_ in rows:
        by_pop.setdefault(min(pop, 12) // 4, []).append(bal >= 0)
    for g, v in sorted(by_pop.items()):
        print(f'  population {g * 4}-{g * 4 + 3}{"+" if g == 3 else ""}: {sum(v)}/{len(v)} feed themselves')
