#!/usr/bin/env python3
"""Read PediaENG.txt (the Amiga game's Colonizopedia) as entries: pedia.entries()['BUILDING1'] -> (title, text).  `rules(text)` keeps the sentences that
state something checkable (numbers, percentages, population, bonuses).
make() is for mkdata.py: the texts in pieces of at most PIECE bytes, packed with zx0 and put where the texts, the portraits and the tunes leave room (the rest at the beginning of code bank H), and
pedia_tab.h with what src/pedia.c and src/reports.c know of them: the lists in the order of the alphabet, and the figures, worked out by the rules (economy.py)."""
import json, re, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / 'poc/amiga/Colonization/Exe/PediaENG.txt'
KEY = re.compile(r'\d|%|population|double|triple|half|twice|bonus|expert|master|per turn|each|only|cannot|may not|must|require|need|increase|decrease|bell|cross|hammer|tool|capacity|maximum|minimum', re.I)


def entries():
    out, cur, body = {}, None, []
    for line in SRC.read_text(encoding='latin1').splitlines():
        m = re.match(r'@([A-Z]+\d+)\s*$', line)
        if m:
            if cur: out[cur] = body
            cur, body = m.group(1), []
        elif line.startswith('@;') or line.startswith('@width') or (line.startswith('@') and not line.startswith('@@')):
            continue
        elif cur:
            body.append(line)
    if cur: out[cur] = body
    res = {}
    for k, b in out.items():
        text = ' '.join(l.strip() for l in b if l.strip() != '^').replace('{', '').replace('}', '').replace('%%', '%')
        t = re.match(r'\^?\s*(.*?)\s{0,2}(?=[A-Z][a-z])', text)
        res[k] = text
    return res


def rules(text):
    sent = re.split(r'(?<=[.!?])\s+', text)
    return [s for s in sent if KEY.search(s)]


ROOT = Path(__file__).resolve().parent.parent
RULES = json.loads((ROOT / 'build/rules.json').read_text())
PIECE = 4096
SPARE = ('music_4.bin', 8, 16384), ('texts_1.bin', 86, 8192), ('portraits_43.bin', 87, 8192), ('art_3.bin', 58, 16384)       # what is not full: the file, its first page, its size
OWN_BANK = 36                                                       # code bank H has room
CATEGORIES = ('CARGO', 'UNIT', 'TERRAIN', 'JOB', 'BUILDING', 'FATHER', 'TOPIC')
# The twelve miscellaneous topics have names in the Amiga's files and no texts: these are our own, from docs/RULES.md
TOPICS = {
    'Disband': 'A unit you no longer want can be sent away with {Shift D}, or from the Orders menu. It is gone for good, with whatever it carries. A ship at sea with people aboard cannot be disbanded.',
    'Fortify': 'A unit told to fortify {(F)} digs in: {its strength in defence grows by half of what it is in the open,} unless high walls protect it already. It is passed over until you activate it {(A)}. Guns in the open are weak until they are dug in.',
    'Plowing': 'Pioneers {(P)} first clear a forest, which sends lumber to a town of yours nearby, and then plow the open land. {A plowed field gives 1 ton more of food, sugar, tobacco or cotton,} and 2 to a master planter. Each job takes 20 tools and some turns; hardy pioneers need half the time.',
    'Roads': 'Pioneers {(R)} build a road for 20 tools. {A step along a road costs a third of a move,} and the square gives 1 ton more of furs, ore or silver, or 2 of lumber. Every town counts as a road.',
    'Sentry': 'A unit on sentry {(S)} is passed over. In a town {it boards any ship of yours that leaves} while there is room, and sleeps until the next port. It wakes when somebody else\'s unit comes next to it.',
    'Trade Route': 'A ship or a wagon train can go round by itself: {up to four stops,} by sea to your ports and Europe or by land, with up to six goods to unload and six to load at each. The Trade menu makes and changes the routes; {T} sets a ship or a wagon train to one.',
    'Veteran Units': 'Veteran soldiers and dragoons are {half as strong again} as others. Soldiers without a trade may be promoted when they win a fight, with George Washington in the Congress every time. Veterans can also be trained in Europe, or taught in a college.',
    'Prices': 'Europe pays a little less for a good than it asks. {What you sell lowers its price in time, and what you buy raises it.} Rum, cigars, cloth and coats share one market: while one of them is sold, the others may rise.',
    'Taxes': 'The King takes {his tax from every sale in Europe,} and raises it now and then. You may refuse and throw a cargo into the sea: the tax stays as it was and the town rings its bells, but {Europe no longer trades that good} until you pay the back taxes.',
    'Liberty Bells': 'Statesmen in the town hall ring liberty bells, more with a printing press or a newspaper. {They bring Founding Fathers into the Continental Congress, and make rebels of the people of the town.} Towns with many rebels work better, and only when half of all your people are rebels can you declare independence.',
    'Crosses': 'Preachers in churches and cathedrals make crosses, and there are always a few. {When there are enough, somebody in Europe decides to emigrate} and waits for you on the docks, for nothing. Each time more are needed; people left waiting on the docks keep others away.',
    'Hammers': 'Carpenters make {hammers out of lumber.} Whatever a town builds costs hammers, and larger things tools as well. What is still missing can be bought with gold.',
}
PRIMES = {1: 'Fishery', 2: 'Oasis', 3: 'Wheat', 4: 'Prime Cotton', 5: 'Prime Tobacco', 6: 'Prime Sugar', 7: 'Minerals', 8: 'Beaver', 9: 'Prime Timber', 10: 'Silver Deposit', 11: 'Ore Deposit', 13: 'Game'}


def sections():
    s = SRC.read_text(encoding='latin1').replace('\r', '')
    return {k: t for k, t in re.findall(r'^@([A-Z]+\d+)[ \t]*\n((?:(?!^@[A-Z;]).*\n?)*)', s, re.M)}


def encode(text):
    """without the title line; a line for each paragraph; { and } go round what is to stand out"""
    text = re.sub(r'^@.*\n', '', text, flags=re.M).replace('%%', '%').strip('\n ')
    text = re.sub(r'^\^\{.*?\}[ \t]*\n', '', text)
    return '\n'.join(p for p in (re.sub(r'\s+', ' ', p).strip() for p in re.split(r'\n\^[ \t]*\n?|\n\n', text)) if p)


def lists():
    """[(category, [(name, number, key of the text)]) ...], by name"""
    ground = [r[0] for r in RULES['UNFORESTED']] + [r[0] + ' Forest' for r in RULES['FORESTED']] + [r[0] for r in RULES['OTHER']]
    out = [[(c['name'], n) for n, c in enumerate(RULES['CARGO'])][:16], [(u['name'], n) for n, u in enumerate(RULES['UNIT'])],
           [(name, n) for n, name in enumerate(ground)], [('Free Colonist' if n == 19 else j['name'], n) for n, j in enumerate(RULES['JOB']) if n not in (18, 23)],
           [(b['name'], n) for n, b in enumerate(RULES['BUILDING']) if n not in (10, 11, 30, 31)], [(f[0], n) for n, f in enumerate(RULES['FATHERS'])], [(t, n) for n, t in enumerate(TOPICS)]]
    return [[(name, n, f'{c}{n + 8 if c == "TERRAIN" and n > 15 else n}') for name, n in sorted(l)] for c, l in zip(CATEGORIES, out)]


def yields():
    """for each kind of land, by the rules: [(job, a free colonist's yield, what plowing or a road, a minor and a major river add, an expert's yield, a free colonist's on the prime resource) ...], 99 where there is no such thing"""
    import economy as ec, terrain as te
    primes = te.RESOURCE_UNFORESTED + te.RESOURCE_FOREST + [0, te.RES_FISH, 0, te.RES_SILVER, te.RES_ORE]
    out = []
    for row in range(21):
        k = row if row < 16 else (24, 25, 26, 4 | 0xA0, 4 | 0x20)[row - 16]
        def make(job, spec=28, river=0, road=0, plow=0, prime=0):
            t = [25 if row in (17, 18) and i % 5 < 2 else 4 for i in range(25)]       # (a coast: 7 squares of water are the open sea)
            t[12] = k | river
            bits = lambda on: bytes([0, on << 4, 0, 0])
            res = bytearray(13); res[6] = prime
            rec = ec.new_record(False)
            rec[ec.R_POP], rec[0] = 1, rec[0] | 1 << ec.DOCKS
            rec[ec.R_FOLK:ec.R_FOLK + 2] = job, spec
            c = ec.Colony(ec.Land(t, res, bits(road), bytes(4), bits(plow), 5, 5), 1, 2, rec, human=False)
            return c.field_yield(2, job, spec)
        rows = []
        for job in range(9):
            free, expert, prime = make(job), make(job, job), make(job, prime=primes[row]) if primes[row] else 0
            work = make(job, plow=1) if job < 4 else make(job, road=1)
            if not (free or expert or prime or work): continue
            wet = row < 16 or row == 20
            rows.append((job, free, work - free if job != 8 else 99, make(job, river=0x40) - free if wet else 99, make(job, river=0xC0) - free if row < 16 else 99, expert, prime if primes[row] and prime != free else 99))
        out.append(rows)
    return out, primes


def make(out):
    import economy as ec, europe, portraits
    texts, cats = {**sections(), **{f'TOPIC{n}': '@width=300\n^{X}\n' + t for n, t in enumerate(TOPICS.values())}}, lists()
    keys = [key for l in cats for _, _, key in l]
    pieces, at = [b''], {}
    for k in keys:
        t = encode(texts[k]).encode('latin1') + b'\0'
        if len(pieces[-1]) + len(t) > PIECE: pieces.append(b'')
        at[k] = len(pieces) - 1, len(pieces[-1])
        pieces[-1] += t
    assert len(pieces) <= 16
    with tempfile.TemporaryDirectory() as tmp:
        def pack(n):
            f = Path(tmp) / str(n)
            f.write_bytes(pieces[n])
            subprocess.run([portraits.zx0(), '-f', str(f), f'{f}.zx0'], check=True, capture_output=True)
            return Path(f'{f}.zx0').read_bytes()
        with ThreadPoolExecutor(6) as pool: packed = list(pool.map(pack, range(len(pieces))))
    holes, files = [], {}                               # [the file, the page, how much of it is used]
    for name, page, size in SPARE:
        d = files[name] = bytearray((out / name).read_bytes().ljust(size, b'\0'))
        for p in range(size // 8192):
            used = len(bytes(d[8192 * p:8192 * p + 8192]).rstrip(b'\0'))
            if used < 8192 - 64: holes.append([name, page + p, used + 16 if used else 0])       # (16: what is there may end in zeros)
    own, where = bytearray(), [None] * len(pieces)
    for n in sorted(range(len(pieces)), key=lambda n: -len(packed[n])):
        h = next((h for h in holes if h[2] + len(packed[n]) <= 8192), None)
        if h:
            first = next(p for f, p, _ in SPARE if f == h[0])
            o = 8192 * (h[1] - first) + h[2]
            files[h[0]][o:o + len(packed[n])] = packed[n]
            where[n] = h[1], h[2]
            h[2] += len(packed[n])
        else:
            where[n] = 2 * OWN_BANK, len(own)
            own += packed[n]
    assert len(own) <= 8192
    for name, d in files.items(): (out / name).write_bytes(d)
    (out / 'pedia_own.bin').write_bytes(own)
    (out / 'pedia.inc').write_text(f'; made by tools/pedia.py: this comes before the code in code bank H\n        SECTION BANK_{OWN_BANK}\n        BINARY "build/zxn/data/pedia_own.bin"\n')
    (out / 'pedia.bin').write_bytes(b''.join(bytes((w[0], w[1] & 255, w[1] >> 8)) + p.ljust(PIECE, b'\0') for w, p in zip(where, pieces)))      # (for the checkers)
    row, words = lambda v: ', '.join(map(str, v)), lambda v: ', '.join(f'"{w}"' for w in v)
    ground, primes = yields()
    start = [sum(map(len, ground[:n])) for n in range(22)]
    land = RULES['UNFORESTED'] + RULES['FORESTED'] + RULES['OTHER']
    first = [sum(map(len, cats[:n])) for n in range(8)]
    byte, word, string = 'static const uint8_t', 'static const uint16_t', 'static const char *const'
    needs = [ec.NEEDS_FATHER.get(b, 255) for b in range(42)]
    jobs = [next((j for j, first in ec.JOB_BUILDING.items() if first in next(f for f in ec.FAMILY if b in f)), 255) for b in range(42)]
    (out / 'pedia_tab.h').write_text('/* made by tools/pedia.py: do not edit */\n'
        f'{byte} piece_page[] = {{ {row(w[0] for w in where)} }};\n{word} piece_at[] = {{ {row(w[1] for w in where)} }};\n'
        f'{byte} list_first[8] = {{ {row(first)} }};             /* where each category begins in the next two */\n'
        f'{byte} list_id[] = {{ {row(n for l in cats for _, n, _ in l)} }};\n'
        f'{word} text_at[] = {{ {row(at[k][0] << 12 | at[k][1] for k in keys)} }};      /* piece << 12 | offset in it */\n'
        f'{string} topic_name[] = {{ {words(TOPICS)} }};\n'
        f'{string} expert_name[] = {{ {words(j["expert"] for j in RULES["JOB"])} }};\n'
        f'{string} who_name[] = {{ {words(f[0] for f in RULES["FATHERS"])} }};\n'
        f'{string} prime_name[] = {{ {words(PRIMES.get(n, "") for n in range(14))} }};\n'
        f'{byte} prime_of[21] = {{ {row(primes)} }};\n'
        f'{byte} land_cost[21] = {{ {row(r[1] for r in land)} }}, land_cover[21] = {{ {row(r[2] for r in land)} }};\n'
        '/* what grows: the job, a yield, what is added by plowing or a road, by a minor and a major river, an expert\'s yield, one on the prime resource */\n'
        f'{byte} grows_from[22] = {{ {row(start)} }};\n{byte} grows[][7] = {{\n' + ''.join(f'    {{ {row(r)} }},\n' for g in ground for r in g) + '};\n'
        f'{byte} u_moves[23] = {{ {row(u["moves"] for u in RULES["UNIT"])} }}, u_attack[23] = {{ {row(u["attack"] for u in RULES["UNIT"])} }}, u_defence[23] = {{ {row(u["defence"] for u in RULES["UNIT"])} }}, u_holds[23] = {{ {row(u["cargo"] for u in RULES["UNIT"])} }};\n'
        f'{word} b_hammers[42] = {{ {row(ec.item_cost(b)[0] for b in range(42))} }};\n{byte} b_tools[42] = {{ {row(ec.item_cost(b)[1] for b in range(42))} }}, b_people[42] = {{ {row(ec.MIN_POP[:42])} }}, b_before[42] = {{ {row(ec.PREV[:42])} }}, b_father[42] = {{ {row(needs)} }};\n'
        f'{byte} b_job[42] = {{ {row(jobs)} }};\n'
        f'{byte} school_of[29] = {{ {row(ec.TEACH_LEVEL)} }};\n')
    (out / 'reports_tab.h').write_text('/* made by tools/pedia.py: do not edit */\n'
        f'{string} level_name[] = {{ {words(l[0] for l in RULES["LEVELS"][:4])} }};\n{string} a_place[] = {{ {words(l[1] for l in RULES["LEVELS"][:4])} }};\n{string} places_name[] = {{ {words(l[2] for l in RULES["LEVELS"][:4])} }};\n'
        f'{byte} level_of[8] = {{ {row(t["level"] for t in RULES["TRIBES"][:8])} }};\n'
        f'{byte} ask_more[16] = {{ {row(europe.SPREAD)} }};\n')
    return len(own), [8192 - h[2] for h in holes]


if __name__ == '__main__':
    import sys
    e = entries()
    for k in sys.argv[1:]:
        for key in sorted(e, key=lambda s: (re.sub(r'\d', '', s), int(re.sub(r'\D', '', s) or 0))):
            if re.fullmatch(k + r'\d*', key):
                print(f'--- {key}: ' + ' '.join(rules(e[key])))
