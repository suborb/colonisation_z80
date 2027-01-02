#!/usr/bin/env python3
"""Draws the screens that speak in the Amiga game's words (the King, the other powers, their mayors, the villages) in every state, on the host, and checks that the text ends above the answers and
the hint, with nothing off the screen.  usage: text_check.py [-v]  (-v prints them all)"""
import itertools, ctypes, re, sys, tempfile
from pathlib import Path
import play_check, texts

ROOT = Path(__file__).resolve().parent.parent
u8, u16 = ctypes.c_uint8, ctypes.c_uint16


def enum(f, first):
    """the names of the enum that begins with `first`, numbered"""
    s = re.sub(r'/\*.*?\*/', '', (ROOT / f).read_text(), flags=re.S)
    out, n = {}, 0
    for w in re.search(r'enum\s*(?:\w+\s*)?\{\s*(' + first + r'\b[^}]*)\}', s)[1].split(','):
        name, _, v = (x.strip() for x in w.partition('='))
        if v: n = sum(out[t.strip()] if t.strip() in out else int(t) for t in v.split('+'))
        out[name] = n
        n += 1
    return out


SITES = {'SEA': 'at sea', 'NEAR': 'too near', 'MOUNTAIN': 'mountains', 'ARCTIC': 'arctic', 'NO_PORT': 'access to the ocean', 'NO_SPACES': 'productive', 'NO_WOOD': 'forested'}


def check_sites(c, draw, cu, val, put):
    """what is said before a town is founded, on every square of the map, with one town in it: the first unit is a pioneer"""
    seen = {}
    land, prime = (ctypes.c_uint8 * 4176).in_dll(c, 'terrain_map'), (ctypes.c_uint8 * 2088).in_dll(c, 'resource_map')
    level, cu('setup')[0] = cu('setup')[0], 0
    water = lambda v: bool(c.is_water_sq(v))
    places = {(cu('cx')[k], cu('cy')[k]) for k in range(val('nc').value)}
    val('options').value = 0
    for y in range(2, 68):
        for x in range(2, 56):
            cu('ux')[0], cu('uy')[0] = x, y
            c.hint_forget(); ok = c.good_site(0); got = None
            if not ok:
                c.tale_due(); put(hint=8); draw(f'site {x} {y}', c.draw_hint, 24); shown = ' '.join(bytes(small_now(c)).decode('latin1').replace('\0', ' ').split())
                got = next(k for k, w in SITES.items() if w in shown); put(hint=0)
            around = [(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)]
            v = land[y * 58 + x]
            if (x, y) in places: want = None
            elif water(v): want = 'SEA'
            elif places & set(around): want = 'NEAR'
            elif v >> 5 == 5: want = 'MOUNTAIN'
            elif v & 31 == 24: want = 'ARCTIC'
            elif not c.coastal(x, y): want = 'NO_PORT'
            else:
                sq = [(land[b * 58 + a], prime[(b * 58 + a) >> 1] >> 4 * (b * 58 + a & 1) & 15) for a, b in around]
                spaces = sum(not water(t) and (t & 32 or t & 31 not in (1, 24)) and 1 or 0 for t, _ in sq) + sum(p not in (0, 14) for _, p in sq)
                wood = any(not water(t) and not t & 32 and 8 <= t & 31 < 24 for t, _ in sq)
                want = 'NO_SPACES' if spaces < 4 else None if wood else 'NO_WOOD'
            assert got == want, (x, y, got, want)
            seen[want] = seen.get(want, 0) + 1
            if want in ('NO_PORT', 'NO_SPACES', 'NO_WOOD') and seen[want] < 4:
                put(hint=8); assert c.hint_does(4, 255) == 1; draw(f'{want} {x} {y}', c.draw_hint, 24)
                does = c.hint_does(13, 255); assert does == 5 or c.tale_due(), does
                c.hint_forget(); assert not c.good_site(0) and c.tale_due(); assert c.hint_does(13, 255) == 2 and not c.tale_due()      # (the first line: no)
                val('options').value = 32; assert c.good_site(0); val('options').value = 0
    cu('setup')[0] = level; print(f'places for a town: {seen}'); c.hint_forget(); put(hint=0); assert len(seen) >= 7, seen


def check_hints(c, draw, cu, val, put):
    """the news of the turn, with everything that can happen in it, the prices, and the two hints"""
    ours = [k for k in range(val('nc').value) if cu('cnation')[k] == 0]
    head = (ROOT / 'src/game.h').read_text()
    kinds = {m[1]: int(m[2]) for m in re.finditer(r'^#define (EV_\w+) (\d+)', head, re.M)}
    old, val('options').value = val('options').value, 0
    for much in (0, 255):
        c.hint_forget(); val('turn').value += 1
        for g in range(16): c.tell_later(kinds['EV_FULL'], ours[g % len(ours)], g, much)
        assert c.news_due() == 4; put(hint=4); draw(f'news full {much}', c.draw_hint, 24)
    # each kind that has an option is told, unless it is off; no more of them than leave room for other news
    option = [('EV_TAUGHT',), ('EV_LOW_FOOD',), ('EV_OUT_OF',), ('EV_TOOLS',), ('EV_INEFFICIENT', 'EV_EFFICIENT'), ('EV_CARGO',), ('EV_SONS_UP', 'EV_SONS_DOWN'), ('EV_MAJORITY', 'EV_ALL_REBELS', 'EV_NOT_ALL', 'EV_NO_MAJORITY')]
    for bit, names in [*enumerate(option), (None, ('EV_NO_FOOD',))]:
        for n in names:
            for off in (0, 255 if bit is None else 1 << bit, 255 if bit is None else 255 ^ 1 << bit):
                c.hint_forget(); val('turn').value += 1; put(town_off=off)
                for k in ours[:3]: c.tell_later(kinds[n], k, {'EV_OUT_OF': 1 + k % 6, 'EV_CARGO': 13, 'EV_TOOLS': 5}.get(n, 9), 255)
                assert bool(c.news_due()) == (bit is None or not off >> bit & 1), (n, off)
                if c.news_due(): put(hint=4); draw(f'news {n} {off}', c.draw_hint, 24)
    put(town_off=0); c.hint_forget(); val('turn').value += 1
    for n in range(20): c.tell_later(kinds['EV_SONS_UP'], ours[0], 100, 0)
    c.tell_later(kinds['EV_BUILT'], ours[1], 1, 0); assert c.news_due() == 4; put(hint=4)
    draw('news of 13', c.draw_hint, 24); assert sum('%' in l for l in bytes(small_now(c)).decode('latin1').split('\0')) <= 12
    c.hint_forget(); val('turn').value += 1
    for n, k in {'EV_PORT': 255, 'EV_EMIGRANT': 255, 'EV_BUILT': ours[0], 'EV_COLONIST': ours[0], 'EV_STARVED': ours[0]}.items():
        if n in kinds: c.tell_later(kinds[n], k, 1, 0)
    assert c.news_due() == 4, kinds
    put(hint=4); draw('news of all sorts', c.draw_hint, 24)
    for n in (1, 2, 3): c.tell_later(kinds['EV_FAITH'], 255, n, 0); assert c.news_due() == 5; put(hint=5); draw(f'the calendar {n}', c.draw_hint, 24); c.hint_does(13, 255)
    c.tell_later(kinds['EV_CONVERT'], ours[2], 3, 0); c.tell_later(kinds['EV_FAITH'], 255, 0, 0)
    for what in ('come', 'gone'): assert c.news_due() == 5; put(hint=5); draw(f'converts {what}', c.draw_hint, 24); assert c.hint_does(13, 255) == 2
    put(hint=4)
    # down once and Enter: to the place on the first line; the others stay
    abroad = sum(k in kinds for k in ('EV_PORT', 'EV_EMIGRANT'))
    assert abroad == 2 and c.hint_does(4, 255) == 1 and c.hint_does(13, 255) == 4 and c.news_due() == 4      # (Europe: with the ship, the emigrant is seen too)
    c.tell_later(kinds['EV_BUILT'], ours[1], 1, 0)
    assert c.hint_does(4, 255) == 1 and c.hint_does(13, 255) == 3 and val('spot').value == ours[0] and c.news_due() == 4                # (all that was of that town)
    assert c.hint_does(13, 255) == 2 and not c.news_due()                                              # (Continue turn.)
    for n in range(30):                                                # (waiting for tools: told once while it lasts, and again when it was over for a while)
        val('turn').value += 1
        if n < 12 or n > 25: c.tell_later(kinds['EV_TOOLS'], ours[0], 5, 0)
        assert bool(c.news_due()) == (n in (0, 26)), n
        while c.news_due(): c.hint_does(4, 255); put(hint=4); c.hint_does(4, 255); c.hint_does(13, 255)
    c.hint_forget(); put(hint=0); prices = cu('price')[:16]
    if c.hint_due(): c.hint_due()
    for g in range(16): cu('price')[g] = max(1, prices[g] + (1 if g & 1 else -1))
    val('options').value = 16; assert not c.hint_due(), 'told though the reports are off'
    val('options').value = 0; cu('price')[:16] = [p + 1 for p in cu('price')[:16]]
    put(turn=val('turn').value + 1); assert c.hint_due() == 1
    put(hint=1); draw('prices', c.draw_hint, 24)
    cu('price')[:16] = prices
    put(hint=2); draw('hint land', c.draw_hint, 24)
    # what has a box of its own: one after another, not when the reports are off
    tales = re.search(r'enum \{ (TALE_SEASONED.*?)\};', re.sub(r'/\*.*?\*/', '', head, flags=re.S), re.S)[1].replace(',', ' ').split()
    wanted = {'SEASONED': 'Seasoned', 'FOOD': 'share our bounty', 'GIFT': 'pleased to see', 'WAGONS': 'not allowed', 'ARMY': 'military spending', 'SNEAK': 'treacherous', 'CONSIDER': 'intervention', 'JOINS': 'War of', 'LANDS': 'Intervention Force', 'INVASION': 'Expeditionary Force lands near ', 'UPRISING': 'Parliament arms Tory Militia', 'PORTS': 'commerce will be choked', 'TOWNS': 'remaining colonies', 'PEOPLE': 'ever controls 90%', 'GRUDGE': 'War Council', 'SURPRISE': 'surprise raid', 'NO_TOOLS': 'reverted', 'REFIT': 'repairs in', 'EXTINCT': 'wiped out', 'KING': 'LOWER', 'REBELS': 'rising', 'TORIES': 'once again', 'FLEET': 'booty', 'CARGO': 'captured by', **SITES}
    for kind, name in enumerate(tales):
        if name in ('TALE_WAR', 'TALE_CONSIDER'): continue
        for arg, town in ((13, 255), (18, ours[0]), (60, ours[0])) if name in ('TALE_REFIT', 'TALE_REBELS', 'TALE_TORIES') else ((85, 255), (2, 255)) if name in ('TALE_PORTS', 'TALE_TOWNS', 'TALE_PEOPLE') else ((6, 255), (8, 255), (11, 255), (18, 255)) if name == 'TALE_ARMY' else ((21, 1), (240, 2), (40, 3)) if name == 'TALE_FLEET' else ((100, 0x4D), (20, 0x37)) if name == 'TALE_CARGO' else ((1, 255), (2, 255), (3, ours[0])) if name in ('TALE_SNEAK', 'TALE_CONSIDER') else ((1, ours[0]), (2, ours[0]), (3, ours[0]), (3, 255)) if name == 'TALE_JOINS' else ((1, ours[0]), (3, ours[0])) if name == 'TALE_LANDS' else ((3, ours[0]), (7, ours[0])):
            if name == 'TALE_REFIT' and arg > 18: continue
            c.hint_forget(); val('options').value = 16; c.tell_tale(kind, arg, town); assert bool(c.tale_due()) == (kind >= tales.index('TALE_INVASION')); c.hint_forget()
            val('options').value = 0; c.tell_tale(kind, arg, town); assert c.hint_due() == 8
            put(hint=8); draw(f'{name} {arg}', c.draw_hint, 24)
            shown = ' '.join(l.decode('latin1').replace('\0', ' ') for l in [bytes(small_now(c))]); assert wanted[name[5:]] in ' '.join(shown.split()), (name, shown)
            assert c.hint_does(13, 255) == 2 and not c.tale_due()
            put(hint=0)
    war, words = tales.index('TALE_WAR'), ('calls for volunteers', 'ambush bonus', 'recapture all of our colonies', 'Caravel captured at sea', 'Soldiers captured by the Royal Army', 'cannot be attacked during', 'cannot be founded during', 'cannot meet with mayors', 'maximum number of units')
    for arg, what in enumerate(words):
        c.hint_forget(); c.tell_tale(war, min(arg, 3) if arg < 5 else arg, 13 if arg == 3 else 1 if arg == 4 else 255); assert c.hint_due() == 8
        put(hint=8); draw(f'war {arg}', c.draw_hint, 24)
        shown = ' '.join(bytes(small_now(c)).decode('latin1').replace('\0', ' ').split()); assert what in shown, (arg, shown)
        c.hint_does(13, 255); assert bool(c.tale_due()) == (not arg); put(hint=0)
    c.hint_forget(); c.tell_tale(tales.index('TALE_CONSIDER'), 1, 255); assert c.tale_due() == 2; put(hint=8)       # (the war has begun, and how to fight it; who may help)
    c.hint_does(13, 255); assert c.tale_due() == 2; c.hint_does(13, 255); assert c.tale_due() == 1; c.hint_forget(); put(hint=0)
    for lost in (0, 1): draw(f'wagon {lost}', lambda: c.wagon_words(lost, 3), 24)
    # every ten per cent of rebels
    c.hint_forget(); put(rebels=8); c.tale_due(); told = []
    for n in (9, 12, 19, 20, 26, 25, 17, 15, 9, 52):
        put(rebels=n); c.tidings()
        told.append(c.tale_due())
        if told[-1]: put(hint=8); c.hint_does(13, 255); put(hint=0)
    assert told == [0, 1, 0, 1, 0, 0, 0, 1, 0, 1], told
    c.hint_forget()
    ctypes.c_uint16.in_dll(c, 'tutored').value = 65535
    # a pioneer before the first town, wherever he may stand: told at once where it is good, and only once in a game
    towns, was, units = cu('cnation')[:], val('sel').value, [cu(a)[:] for a in ('ux', 'uy', 'utype', 'uboard', 'unation', 'umoves')]
    for k in ours: cu('cnation')[k] = 1
    good = 0
    for y in range(2, 68):
        for x in range(2, 56):
            for a, v in (('ux', x), ('uy', y), ('utype', 2), ('uboard', 0), ('unation', 0), ('umoves', 3)): cu(a)[0] = v
            put(sel=0); val('options').value = 16; c.hint_forget()
            due = c.hint_due()
            assert (due == 3) == bool(c.can_found(0) and c.good_place(x, y)), (x, y, due)
            if due:
                good += 1; assert not c.hint_due()
                if good < 9: put(hint=3); draw(f'hint place {x} {y}', c.draw_hint, 24)
            val('options').value = 16 | 32; c.hint_forget(); assert not c.hint_due()
    assert 8 < good < 400, f'{good} good places'
    check_sites(c, draw, cu, val, put)
    cu('cnation')[:] = towns; put(sel=was)
    for a, v in zip(('ux', 'uy', 'utype', 'uboard', 'unation', 'umoves'), units): cu(a)[:] = v
    put(hint=0); val('options').value = old


ALL = texts.read()


def check_tutor(c, draw, cu, val, put):
    """the Amiga's hints 4 to 19: each is told, once, when it ought to be, and all of it is seen"""
    u16of = lambda n: ctypes.c_uint16.in_dll(c, n)
    turn, tutored = u16of('turn'), u16of('tutored')
    keep = {a: cu(a)[:] for a in ('ux', 'uy', 'utype', 'uboard', 'unation', 'umoves', 'uspec', 'cnation')}
    was, old, met = (val('sel').value, turn.value, val('nu').value, val('nhold').value), val('options').value, cu('t_met')[:8]
    words = {4: 'click on him twice', 5: 'on the docks', 6: 'pick up this cargo', 7: 'Stockade', 8: 'no specialty', 9: 'good place for a road', 10: 'good place to plow', 11: 'valuable units', 12: 'waiting for cargo', 13: 'Our pioneers have arrived',
             14: 'two uses', 15: 'make them citizens', 16: 'eats two units', 17: 'European Status Screen', 18: 'units of 100', 19: 'natives who'}
    def told(what):
        """it is on the screen, and is not told again"""
        n = val('tutor_says').value; put(hint=9); draw(f'hint {n} {what}', c.draw_hint, 24); put(hint=0)
        shown = ' '.join(bytes(small_now(c)).decode('latin1').replace('\0', ' ').split()); assert words[n] in shown, (n, shown)
        whole = texts.encode(ALL.get(f'TUTORIAL{n}', ''), texts.TEXTS[f'TUTORIAL{n}'])[:-1].decode().replace('{', '')
        whole = r'\s*'.join('.{0,30}?' if ord(x) < 9 else re.escape(x) for x in whole if x != ' ')
        assert re.search(whole, shown), (n, shown)                              # every word of it
        assert tutored.value >> (n - 4) & 1
        return n
    seen = {}
    val('options').value = 0; put(nhold=0)
    anger = (ctypes.c_int16 * 8).in_dll(c, 't_anger'); angry = anger[:]; anger[:] = [0] * 8
    land = [(v & 31, v >> 5 & 1, v >> 5 == 5, bool(c.is_water_sq(v))) for v in (ctypes.c_uint8 * 4176).in_dll(c, 'terrain_map')]
    bit = lambda n, x, y: (ctypes.c_uint8 * 522).in_dll(c, n)[(y * 58 + x) >> 3] >> ((y * 58 + x) & 7) & 1
    towns = {(cu('cx')[k], cu('cy')[k]): cu('cnation')[k] == 0 for k in range(val('nc').value)}
    def kind(x, y):
        v, hill, _, water = land[y * 58 + x]
        return 'water' if water else 'hills' if hill else 'forest' if 8 <= v < 24 else 'open' if 2 <= v <= 5 else 'other'
    around = lambda x, y: [(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1) if dx or dy]
    def pioneer(x, y, t, bits):
        near = [p for p in around(x, y) if p in towns]
        if (x, y) in towns or len(near) != 1 or not towns[near[0]]: return None if (x, y) in towns or len(near) != 1 or not towns[near[0]] else 0
        k = kind(x, y)
        if k in ('forest', 'hills') and not bit('road_bits', x, y) and not bits >> 5 & 1: return 9
        if bits >> 6 & 1 or bit('plow_bits', x, y): return None
        if k == 'open': return 10
        ring = [kind(*p) for p in around(*near[0])]
        return 10 if k == 'forest' and t > 16 and 2 <= land[y * 58 + x][0] & 7 <= 5 and 'open' not in ring and ring.count('forest') > 1 else None
    put(sel=0, nu=1)
    for i, v in (('uboard', 0), ('unation', 0), ('umoves', 3)): cu(i)[0] = v
    for y in range(2, 68):
        for x in range(2, 56):
            cu('ux')[0], cu('uy')[0] = x, y
            if sum(p in towns for p in around(x, y)) > 1: continue
            for t, u, who, bits in ((30, 2, 19, 0), (10, 2, 19, 0), (30, 2, 19, 1 << 5), (10, 1, 19, 0), (30, 1, 19, 0), (30, 0, 28, 1 << 4), (50, 0, 28, 0), (50, 0, 3, 0), (40, 0, 3, 0), (50, 0, 27, 0), (10, 14, 28, 0), (30, 14, 28, 0)):
                if u < 12 and kind(x, y) == 'water': continue
                turn.value, tutored.value, cu('utype')[0], cu('uspec')[0], cu('t_met')[3] = t, bits, u, who, 1
                mine = towns.get((x, y))
                want = (11 if t <= 20 else None) if u == 14 else (14 if t <= 20 else None) if u == 1 else pioneer(x, y, t, bits) if u == 2 else 15 if mine and t <= 40 and not bits >> 11 & 1 else 8 if who == 28 and not bits >> 4 & 1 else 19 if who == 27 else None
                if (x, y) in towns and not mine: continue
                got = val('tutor_says').value if c.tutor_map() else None
                assert got == want, (x, y, t, u, who, bits, got, want)
                if got:
                    seen[got] = seen.get(got, 0) + 1
                    if seen[got] < 4: told(f'{x} {y}')
                    assert not c.tutor_map() or val('tutor_says').value != got
    anger[3], tutored.value = 50, 0; cu('uspec')[0], cu('utype')[0], turn.value = 28, 0, 50; assert not c.tutor_map()       # (at war)
    anger[3] = 0
    # nobody has met the natives; somebody is aboard; before the first town
    tutored.value = 0; turn.value = 50; cu('t_met')[:8] = [0] * 8; cu('utype')[0], cu('uspec')[0] = 0, 28
    x, y = next((x, y) for y in range(30, 60) for x in range(20, 50) if kind(x, y) == 'open' and (x, y) not in towns); cu('ux')[0], cu('uy')[0] = x, y
    assert not c.tutor_map()
    turn.value = 5; cu('utype')[0] = 2; cu('cnation')[:] = [1] * len(cu('cnation')); assert c.tutor_map() and told('first') == 13; cu('cnation')[:] = keep['cnation']; seen[13] = 1
    cu('utype')[0], cu('utype')[1], cu('uboard')[1], cu('unation')[1] = 14, 0, 1, 0; put(nu=2); assert not c.tutor_map(); put(nu=1); assert c.tutor_map()
    # what the turn brought: an emigrant, a cargo in a port
    ports = [k for k in range(val('nc').value) if cu('cnation')[k] == 0 and c.coastal(cu('cx')[k], cu('cy')[k])]
    for kind_, k, arg in ((8, 255, 7), (8, 255, 28), (212, ports[0], 9)):
        tutored.value = 0; c.hint_forget(); assert not c.tutor_news(); c.tutor_note(kind_, k, arg); assert c.tutor_news(); n = told(arg); seen[n] = seen.get(n, 0) + 1
        c.tutor_note(kind_, k, arg); assert not c.tutor_news()
    val('options').value = 32; tutored.value = 0; c.tutor_note(8, 255, 7); assert not c.tutor_news() and not c.tutor_here(1) and not c.tutor_here(0); val('options').value = 0
    # in Europe, and in the towns: one at a time
    put(cut_short=0); assert c.tutor_here(1) == 9 and told('Europe') == 17 and not c.tutor_here(1); put(cut_short=14); assert c.tutor_here(1) == 9 and told('Europe') == 18 and not c.tutor_here(1); seen[17] = seen[18] = 1
    for k in ports:
        for ship in (0, 1):
            put(open_col=k); c.load_colony(k); c.colony_facts(0); tutored.value = 0; got = []
            cu('ux')[0], cu('uy')[0], cu('utype')[0] = cu('cx')[k], cu('cy')[k], 14 if ship else 12
            for _ in range(9):
                val('tutor_town').value = 255                                     # (as if it were opened again)
                if (h := c.tutor_here(0)): assert h == 9; got.append(told(k)); seen[got[-1]] = 1; assert not c.tutor_here(0)
            rec = (ctypes.c_uint8 * 200).in_dll(c, 'rec')
            assert (12 in got) == bool(ship) and (7 in got) == (cu('cpop')[k] >= 3 and not c.has_building(0)) and (16 in got) == ((ctypes.c_int16 * 19).in_dll(c, 'cs_net')[0] < 0) and len(got) == len(set(got)), (k, ship, got)
    # hungry, and big
    net = (ctypes.c_int16 * 19).in_dll(c, 'cs_net'); net[0] = -2; tutored.value = 1; val('tutor_town').value = 255; assert c.tutor_here(0) == 9 and told('hungry') == 16; seen[16] = 1
    print(f'hints: {dict(sorted(seen.items()))}'); assert set(seen) | {7} == set(range(4, 20)), sorted(seen)
    val('tutor_says').value = 7; tutored.value = 65535; told('drawn')
    for a, v in keep.items(): cu(a)[:] = v
    anger[:] = angry
    cu('t_met')[:8] = met
    put(open_col=255, hint=0, cut_short=0); val('sel').value, turn.value, val('nu').value, val('nhold').value = was
    val('options').value = old; tutored.value = 65535; c.hint_forget()


def small_now(c): return (ctypes.c_char * (24 * 65)).in_dll(c, 'small')


def check_battles(c, draw, cu, val, put):
    """what is told of attacks on the player: by whom, on whom, how it ended, with the longest table there is"""
    e = {}
    for first in ('LOST', 'GONE', 'NO_TOWN'): e |= enum('src/combat.h', first)
    kinds = {m[1]: int(m[2]) for m in re.finditer(r'^#define (EV_\w+) (\d+)', (ROOT / 'src/game.h').read_text(), re.M)}
    ours = next(k for k in range(val('nc').value) if cu('cnation')[k] == 0); x, y = cu('cx')[ours], cu('cy')[ours]
    old, val('options').value = val('options').value, 0
    was = [cu(a)[159] for a in ('utype', 'unation', 'uspec')]
    def one(name, foe, theirs, mine, end, fate, now, town=0, extra=0, arg=0, gold=0, at=(x, y), facts=9):
        cu('utype')[159], cu('unation')[159], cu('uspec')[159] = theirs, 4 if foe >= 8 else foe, 0 if foe >= 8 else 28
        c.set_upon(159, mine, *at)
        put(f_foe=foe, f_town=town, f_extra=extra, f_breaks=arg, f_facts=facts); val('f_sum', u16).value = gold
        for i in range(facts): cu('f_fact')[i], cu('f_much')[i] = (i % 5) | (i & 1) << 7, 100
        val('f_att', u16).value = val('f_def', u16).value = 288
        cu('utype')[159] = now; c.fought(end, fate, 159)
        assert c.battle_due() == 1 and not c.battle_due(), name
        put(hint=7); draw(name, c.draw_hint, 24)
    for foe, theirs in ((1, 4), (3, 11), (5, 1), (8, 19), (11, 20), (15, 21)):
        for mine in (255, 0, 4, 11):
            for facts in (2, 9):
                n = f'battle {foe} {theirs} on {mine}, {facts} facts:'
                for fate in ('GONE', 'CAPTURED', 'DEMOTED'):
                    for at in ((x, y), (x + 3, y)): one(f'{n} lost, {fate}', foe, theirs, mine, e['LOST'], e[fate], 0, at=at, facts=facts); one(f'{n} won, {fate}', foe, theirs, mine, e['WON'], e[fate], 0, at=at, facts=facts)
                if foe < 8: one(f'{n} town taken', foe, theirs, mine, e['LOST'], 0, 0, e['TAKEN'], gold=60000, facts=facts)
                else:
                    one(f'{n} town burnt', foe, theirs, mine, e['LOST'], 0, 0, e['BURNT'], facts=facts)
                    for job in range(29): one(f'{n} killed {job}', foe, theirs, mine, e['LOST'], 0, 0, e['SMALLER'], arg=job, facts=facts)
                    for what, args in (('EV_STOLEN', range(16)), ('EV_BURNT', range(42)), ('EV_SHIP_HIT', range(13, 19)), ('EV_LOOTED', (0,))):
                        for a in args: one(f'{n} {what} {a}', foe, theirs, mine, e['WON'], 0, 0, extra=kinds[what], arg=a, gold=60000, facts=facts)
    for theirs in range(13, 19):
        for mine in range(13, 19):
            for end, fate in (('EVADED', 'GONE'), ('LOST', 'GONE'), ('LOST', 'DAMAGED'), ('WON', 'DAMAGED')): one(f'battle at sea {theirs} {mine} {end} {fate}', 2, theirs, mine, e[end], e[fate], theirs, at=(x + 2, y))
    for a, v in zip(('utype', 'unation', 'uspec'), was): cu(a)[159] = v
    put(hint=0, f_facts=0); c.hint_forget(); val('options').value = old


def main(show):
    with tempfile.TemporaryDirectory() as tmp:
        c = play_check.Both(play_check.build(Path(tmp)), 1).c
        val = lambda n, t=None: (t or (u16 if n == 'turn' else u8)).in_dll(c, n)
        def put(**k):
            for n, v in k.items():
                val(n, {'t_gold': u16, 'e_sum': u16, 'n_price': ctypes.c_int16, 'n_limit': ctypes.c_int16, 'gold': ctypes.c_uint32, 'turn': u16}.get(n, u8)).value = v
        bad, count = [], 0
        small = (ctypes.c_char * (24 * 65)).in_dll(c, 'small')
        row_end, littles = (ctypes.c_int * 24).in_dll(c, 'end'), []         # (where each row of the Amiga's letters ends)
        heads = ''.join(p.read_text() for p in (ROOT / 'src').glob('*.h'))
        def name_of(k):
            line = ctypes.create_string_buffer(40); n = c.put_colony_name(line, 0, k) & 255
            return line.raw[:n]
        def draw(name, f, answers, hint=23):
            nonlocal count
            count += 1
            ctypes.memset(small, 0, 24 * 65)
            val('off_screen', ctypes.c_int).value = val('faces', ctypes.c_int).value = 0
            val('para_width').value = 62
            if not re.match('leaf|map|town|woodcut|europe|name|page|hall', name):      # as draw_map() does
                c.box_begin(); f()
                while c.box_again() & 255: f()
            ctypes.memset(row_end, 0, 96)
            f(); boxed = val('boxed').value; c.box_done()
            if boxed and val('box_rows').value > 22: bad.append(f'{name}: {val("box_rows").value} rows, too high for a box')
            if boxed: littles.extend([name] * val('small_letters').value)
            rows = [bytes(small)[65 * r:65 * r + 64].replace(b'\0', b' ').decode('latin1').rstrip() for r in range(24)]
            faces = [tuple(f) for f in ((ctypes.c_int * 4) * 32).in_dll(c, 'face')][:val('faces', ctypes.c_int).value]
            if (not faces) != bool(re.match(r'news|TALE_KING|wagon|prices|name|page|hall|tax|talk (NEW_WAR|NAVY|GRANTED)|village says (0|11)$|trade 5|congress many|score|town|disk|title|map|orders|no way|leaf (?!LEAF_RELIGION$|LEAF_PEDIA 5:)', name)): bad.append(f'{name}: {len(faces)} pieces of portrait')
            if name.startswith('europe'):               # (the harbour is its picture, and the only one; words over it are meant)
                if [f[1] for f in faces] != [104, 104] or rows[4].split() != ['Recruit', 'Purchase', 'Train'] or not rows[10].strip().startswith('Press Enter for: '): bad.append(f'{name}: {faces}, {rows[2:11]}')
                faces = []
            for x0, y0, x1, y1 in faces:
                for r in range(y0 // 8, (y1 + 7) // 8):
                    if (row_end[r] > x0 if row_end[r] else rows[r][x0 // 4:].strip()): bad.append(f'{name}: row {r} runs into the portrait')
            if show: print(f'--- {name}\n' + '\n'.join(f'{r:2} {rows[r]}' for r in range(24) if rows[r]))
            if val('off_screen', ctypes.c_int).value: bad.append(f'{name}: off the screen')
            if re.match('congress (none|few|many)', name) and not (rows[2].startswith(' Next Continental') and rows[3].endswith('per turn)') and ('% rebels' not in name or rows[4].endswith('%'))): bad.append(f'{name}: {rows[2:6]}')
            bad.extend(f'{name}: row {r} begins with a space' for r in range(3, answers if answers < 24 else 0) if not boxed and rows[r][1:2] == ' ')
        ship = next(i for i, u in enumerate((u8 * 200).in_dll(c, 'utype')) if 13 <= u <= 18)
        man = next(i for i, u in enumerate((u8 * 200).in_dll(c, 'utype')) if u < 6)
        them = next(k for k in range(val('nc').value) if 0 < (u8 * 64).in_dll(c, 'cnation')[k] < 4)
        put(gold=54321, tax=62, rebels=0)
        for rise, tax, crown in ((1, 62, 0xD1), (2, 62, 2), (4, 62, 0), (8, 62, 0), (10, 62, 0), (1, 75, 0)):
            put(tax_rise=rise, tax=tax, party_good=13, party_col=0); (u8 * 5).in_dll(c, 'crown')[2] = crown
            draw(f'tax, {rise} to {tax}', c.draw_tax, 13)
        talks = {m[1]: int(m[2]) for m in re.finditer(r'^#define ([A-Z_]+) (\d+)\b', (ROOT / 'src/game.h').read_text().split('talk: the screens')[0].rsplit('\n', 1)[1] + (ROOT / 'src/game.h').read_text().split('talk: the screens')[1].split('extern')[0], re.M)}
        more = {k: v for k, v in re.findall(r'^#define (NEW_WAR|NAVY|CEDED|GRANTED|MIGHT|LESS) (\d+)', (ROOT / 'src/game.h').read_text(), re.M)} or enum('src/game.h', 'NEW_WAR')
        talks = {'OFFER': 1, **talks, **{k: int(v) for k, v in more.items()}}
        assert {'OFFER', 'MERCS', 'NEW_WAR', 'LESS'} <= set(talks), talks
        for name, n in talks.items():
            for firm in (0, 1):
                put(talk=n, t_them=3, t_say=firm, t_gold=1250, t_third=1, t_town=0 if n == 8 else 250, t_good=13 if n == 8 else 250, t_firm=firm, t_village=0)
                draw(f'talk {name} {firm}', c.draw_talk, 12)
        env = enum('src/game.h', 'GATES') ; replies = enum('src/game.h', 'WITHDRAWN')
        put(e_town=them, e_sum=20000, talk=0, e_n=8)
        (u8 * 8).in_dll(c, 'e_list')[:] = range(8)
        for name, n in env.items():
            if name in ('REPORT', 'REPLY'): continue
            for foe in (3, 7):
                put(envoy=n, e_enemy=foe, e_pick=1)
                draw(f'envoy {name} {foe}', c.draw_envoy, 12)
        for name, n in replies.items():
            put(envoy=env['REPLY'], e_say=n, e_enemy=3)
            draw(f'mayor {name}', c.draw_envoy, 12)
        put(envoy=0)
        said = enum('src/visit.h', 'NOT_MET'); last = max(said.values()) + 1
        put(n_unit=man, n_mission=3, n_price=1234, n_limit=2345, n_good=13, n_tons=100, n_kind=3, n_pick=1)
        (u8 * 3).in_dll(c, 'n_offer')[:] = (13, 10, 15); (u8 * 3).in_dll(c, 'n_wants')[:] = (13, 14, 15)
        for tribe in range(8):
            put(n_tribe=tribe, n_mission=4)
            for feel in range(4):
                put(visit=1, n_feel=feel, n_arg=1, n_can=2, n_lines=3); draw(f'village greets {feel}', c.draw_village, 16)
                for v, name in ((4, 'buy which'), (3, 'sell'), (5, 'buy')):
                    for again in (0, 1):
                        n = 4 if v == 4 or v == 3 and not again else 3
                        put(visit=v, n_round=again, n_lines=n); draw(f'village {name} {again}', c.draw_village, 22 - 2 * n)
                for n in range(last): put(visit=6, n_said=n, n_arg=1, n_lines=1); draw(f'village says {n}', c.draw_village, 20)
        put(visit=0, p_who=3, p_foe=3, p_town=them, p_good=13, p_first=1, p_pick=1)
        val('p_sum', u16).value = 1250
        (u8 * 200).in_dll(c, 'v_mission')[0] = 3
        pleas, says = enum('src/tribes.h', 'MISSIONS'), enum('src/tribes.c', 'AT_IT')
        for tribe in range(8):
            (u8 * 200).in_dll(c, 'wtribe')[0] = tribe
            for angry in (0, 60):
                (ctypes.c_int16 * 8).in_dll(c, 't_anger')[tribe] = angry
                put(n_tribe=tribe, p_village=0)
                for name, n in pleas.items():
                    for say in says.values() if name == 'ANSWER' else (0, 1) if name == 'HERESY' else (0, 1, 2, 3, 4) if name == 'SPIES' else (0,):
                        put(plea=n, p_say=say); draw(f'plea {name} {say}', c.draw_plea, {'MISSIONS': 16, 'WHOM_TO': 14}.get(name, 18))
        put(plea=0, f_unit=man, f_x=20, f_y=20, f_pick=1, f_att=12, f_def=8, f_lines=3, f_now=0)
        val('f_att', ctypes.c_int16).value, val('f_def', ctypes.c_int16).value = 12, 8
        cu = lambda n: (u8 * 200).in_dll(c, n)
        ends, fates, towns = enum('src/combat.h', 'LOST'), enum('src/combat.h', 'GONE'), enum('src/combat.h', 'NO_TOWN')
        NAVAL, LAND = (17, 18), (4, 11)
        table = [(0, 50), (8, 100), (7, 50), (9, 50), (10 | 32, 4), (11 | 64, 33), (0 | 128, 50), (4 | 128, 200), (6 | 128, 50), (13 | 192, 75)]                    # (as long as the combat analysis can be)
        cu('f_fact')[:10], cu('f_much')[:10] = zip(*table); put(f_facts=10); cu('f_base')[:2] = 48, 48
        for sea in (0, 1):
            for foe in ([3, 5] if sea else [3, 5, 8 + 3, 8 + 6]):
                for kind, who in ((NAVAL[0], NAVAL[1]),) if sea else ((4, 1), (11, 11), (4, 10), (4, 0), (4, 12)) if foe < 8 else ((4, 19), (4, 254)):
                    put(f_foe=foe, f_kind=kind, f_who=who, f_sum=0)
                    for b in (0, 1) if foe < 5 else (0,): put(fight=1, f_breaks=b); draw(f'fight: attack? {foe} {who} {b}', c.draw_fight, 12)
                    put(fight=2, f_end=ends['EVADED']); draw(f'fight: evaded {foe} {who}', c.draw_fight, 22)
                    for end in ('LOST', 'WON'):
                        for fate, n in fates.items():
                            for spec, utyp, extra in ((21, kind, 0), (25, kind, 2), (28, kind, 2), (21, kind, 2), (21, 9, 2)):
                                if end == 'LOST' and extra: continue
                                old = cu('uspec')[man], cu('utype')[man]
                                cu('uspec')[man], cu('utype')[man] = spec, utyp
                                put(f_end=ends[end], f_fate=n, f_extra=extra, f_town=towns['BURNT' if who == 254 else 'NO_TOWN'])
                                if who == 254:
                                    put(f_extra=extra | 5); val('f_sum', u16).value = 210
                                draw(f'fight: {end} {fate} {foe} {who} {extra} {spec}', c.draw_fight, 22)
                                cu('uspec')[man], cu('utype')[man] = old
        put(f_foe=3, f_who=255, f_town=towns['TAKEN'], f_extra=2, f_end=1); val('f_sum', u16).value = 0; draw('fight: town taken', c.draw_fight, 22)
        for war, h, sums in ((0, 5, (0,)), (0, 6, (900, 30000)), (2, 6, (2400, 36000))):
            for pct, n, pick in itertools.product((50, 70, 90) if not war else (0,), sums, (0, 1)):
                cu('cause')[0] = war; put(fight=h, h_pct=pct, h_pick=pick); val('h_sum', u16).value = n; draw(f'treasure {war} {h} {pct} {n} {pick}', c.draw_treasure, 22)
        cu('cause')[0] = 0
        on = val('options').value                       # the options (src/menu.c): the sixth is the combat analysis, a bit of `rumours`, and the seventh the hints
        for line, before, after in ((5, (on, 0), (on, 128)), (6, (on, 0), (on ^ 32, 0)), (4, (on, 0), (on ^ 16, 0)), (0, (on, 0), (on ^ 1, 0))):
            put(menu_pick=line, options=before[0], rumours=before[1]); c.toggle_option()
            assert (val('options').value, val('rumours').value) == after, f'option {line}'
            c.toggle_option(); assert (val('options').value, val('rumours').value) == before, f'option {line}, back'
        for off in (0, 128):
            put(rumours=off, fight=1, f_foe=3, f_who=4, f_town=0, f_extra=0, f_breaks=0); draw(f'fight: analysis {off}', c.draw_fight, 12)
            shown = bytes(small_now(c)).decode('latin1')
            assert ('Strength' in shown) == (not off), 'the combat analysis'
        put(rumours=0)
        for n in (1, 3, 6):                             # which cargo of a beaten ship
            put(prizes=n, prize_pick=n // 2)
            for h in range(n): cu('prize_good')[h], cu('prize_tons')[h] = 9 + h, 100 - h
            draw(f'fight: {n} cargoes', c.draw_prize, 12)
        put(prizes=0)
        put(fight=0, r_unit=man, r_pick=0); val('r_sum', u16).value = 4000
        for n in range(1, 14):
            for tribe in (3, 255): put(rumor=n, r_tribe=tribe); draw(f'city {n} {tribe}', c.draw_rumor, 12)
        put(rumor=0, c_village=0, c_say=1)
        for tribe in range(8):
            cu('wtribe')[0] = tribe
            for angry in (0, 60):
                (ctypes.c_int16 * 8).in_dll(c, 't_anger')[tribe] = angry
                for kind in (1, 2, 3):
                    for price in (300, 60000):
                        put(claim=kind); val('c_price', u16).value = price; draw(f'claim {kind} {price}', c.draw_claim, 16)
        put(claim=0, m_unit=ship, m_town=them, m_good=13, m_tons=100, m_swap=10, m_pick=0, nhold=6)
        cu('hold_ship')[:6] = (ship,) * 6; cu('hold_good')[:6] = (13, 10, 13, 10, 13, 10); cu('hold_tons')[:6] = (100,) * 6
        for power in (1, 2, 3):
            cu('cnation')[them] = power
            for screen in range(1, 7):
                for swap, cash in ((100, 20000), (0, 20000), (100, 0)) if screen == 2 else ((100, 20000),):
                    put(barter=screen, m_swap_tons=swap); val('m_cash', u16).value = cash; draw(f'trade {screen} {swap} {cash}', c.draw_barter, 12 if screen == 2 else 8 if screen == 1 else 22)
        put(barter=0, choosing=0, envoy=env['REPORT'])
        for witt in (0, 16): cu('father_bits')[0] = witt; draw(f'report {witt}', c.draw_envoy, 24)
        put(envoy=0, choosing=1, ncand=5)
        for f in range(25):
            put(pick=f % 5); (u8 * 5).in_dll(c, 'cand')[:] = [f if i == f % 5 else (3, 22, 24, 5, 19)[i] for i in range(5)]; draw(f'congress choice {f}', c.draw_congress, 24)
        put(choosing=2)
        for f in (0, 1): put(fountain=f, pick=f); draw(f'emigrants {f}', c.draw_congress, 24)
        put(choosing=0, fountain=0)
        for bits, name in (((0, 0, 0, 0), 'none'), ((255, 0, 0, 0), 'few'), ((255, 255, 255, 1), 'many')):
            cu('father_bits')[:4] = bits
            for f in (24, 19): put(next_father=f); draw(f'congress {name} {f}', c.draw_congress, 24)
            for reb in (20, 80): put(rebels=reb); draw(f'congress {name} {f}, {reb}% rebels', lambda: (c.draw_congress(), c.draw_cause(), c.disk_hint()), 24)
        for f in (255, 25): put(next_father=f); draw(f'war {f}', lambda: (c.draw_war(), c.disk_hint()), 22)
        for w in (0, 1): put(w_pick=w); draw(f'declare {w}', c.draw_declare, 13)
        for w in (0, 1): put(sailing=1, l_pick=w); draw(f'sail {w}', c.draw_sail, 13)
        put(sailing=2); draw('no way home', c.draw_sail, 24)
        for s in (3, 4):
            for w in (0, 1): put(sailing=s, l_pick=w); draw(f'landfall {s} {w}', c.draw_sail, 13)
        put(sailing=0)
        check_hints(c, draw, cu, val, put)
        check_tutor(c, draw, cu, val, put)
        check_battles(c, draw, cu, val, put)
        for n in range(13): val('cuts_due', u16).value = 1 << n; draw(f'woodcut {n}', c.next_cut, 24)
        for bit in (1, 2, 4): put(naming=bit, name_col=0); draw(f'name {bit}', lambda: c.name_key(0), 24)
        for bit in (16, 64): put(naming=bit); draw(f'page {bit}', lambda: c.name_key(0), 24)
        for n in range(5): put(naming=32); draw(f'hall {n}', lambda: c.name_key(0), 24)
        put(naming=0)
        for w in (2, 3): cu('cause')[0] = w; put(won=w == 2); draw(f'end {w}', c.draw_end, 22); draw(f'score {w}', c.draw_score, 24)
        cu('cause')[0] = 0; draw('score 0', c.draw_score, 24)
        for on in (0, 1): cu('cause')[1] = on; put(turn=509 if on else 120); draw(f'end in peace {on}', c.draw_end, 22)
        cu('cause')[0] = 3; put(turn=609); draw('end of a long war', c.draw_end, 22); cu('cause')[0] = 0; cu('cause')[1] = 1; put(turn=1)
        for good in (0, 13):
            for entry in (0, 8, 20): put(cur_good=good, entry=entry, cur_ship=ship); val('boycott', u16).value = 1 << 13; draw(f'europe {good} {entry}', c.draw_europe, 24)
        was = [list(cu(a)[:]) for a in ('ux', 'uy', 'utype', 'uspec', 'uboard', 'uflag')]
        for kind in range(6):
            for who in range(28):
                for a, v in (('ux', 241), ('uy', 0), ('utype', kind), ('uspec', who), ('uboard', 0), ('uflag', who & 1)): cu(a)[man] = v
                put(outsider=man); draw(f'europe type {kind} of {who}', c.draw_europe, 24)
        for a, v in zip(('ux', 'uy', 'utype', 'uspec', 'uboard', 'uflag'), was): cu(a)[:] = v
        put(outsider=255)
        town = next(k for k in range(val('nc').value) if cu('cnation')[k] == 0)
        c.load_colony(town)
        kind, cu('utype')[ship] = cu('utype')[ship], 15            # (a galleon: his people are aboard)
        for there in (0, 1):                                    # (how much of it: loaded, unloaded)
            put(in_europe=there, open_col=town, cur_ship=ship, cur_good=13); val('boycott', u16).value = 0; put(nhold=0)
            c.stow(ship, 14, 80)
            if not there: c.add_stock(13, 50)
            for off in (0, 1):
                assert c.ask_amount(off, 255) & 255, f'nothing to {"un" * off}load'
                draw(f'name how much {there} {off}', lambda: c.amount_key(0), 24)
        put(in_europe=0, open_col=255, nhold=0); cu('utype')[ship] = kind; c.load_colony(town)
        rec = cu('rec'); R = {n: int(re.search(rf'#define {n} (\d+)', heads)[1]) for n in ('R_ITEM', 'R_HAMMERS')}
        def show_town(name, k=town):
            c.draw_colony(k); rows = [bytes(small)[65 * r:65 * r + 15] for r in range(24)]
            draw(f'town {name}', lambda: c.draw_colony(k), 24)
        for item in range(256):
            rec[R['R_ITEM']] = item
            if item < 48 or item == 255: put(cur_ship=ship); c.colony_facts(0); show_town(f'makes {item}')
        for man in range(rec[int(re.search(r'#define R_POP (\d+)', heads)[1])]):
            put(csel=man); c.colony_facts(man); show_town(f'man {man}')
        for sure in (1, 2): put(sure=sure); show_town(f'sure {sure}')
        put(sure=0)
        for why in (1, 2, 3): put(refused=why); show_town(f'refused {why}')
        c.load_colony(them); c.colony_facts(0); show_town('foreign', them)
        for t in (0, 1): put(title=t, disk=1); [draw(f'disk {t} {p}', c.draw_disk, 24) for p in (0, 1, 9) if not put(disk_pick=p)]
        for said in range(1, 6): put(disk=2, disk_said=said); draw(f'disk says {said}', c.draw_disk, 24)
        put(disk=0)
        for t in range(1, 10):
            for p in range(5 if t < 3 else 4 if t in (3, 8, 9) else 3): put(title=t, title_pick=p); draw(f'title {t} {p}', c.draw_title, 24)
        put(title=0, news=0); draw('map', lambda: (c.draw_status(), c.draw_where()), 24)
        longest = max((k for k in range(val('nc').value)), key=lambda k: len(name_of(k)))
        for kind in range(1, 38):
            for arg in (0, 1, 2, 11, 17) if kind not in (EV := {1: (0, 41, 43, 47), 3: (24, 27, 41), 19: (24, 27), 28: (0, 1, 2), 23: (0, 1, 2), 5: (0, 5, 28), 8: (0, 5, 28)}) else EV[kind]:
                if kind == 4 and arg > 15 or kind in (14, 17) and arg > 15 or kind >= 36 and arg in (0, 17): continue        # (no power is at war with itself)
                put(news=1, ev_kind=kind, ev_arg=arg, ev_col=longest, ev_count=12); draw(f'map event {kind} {arg}', c.draw_status, 24)
                if small.raw[65 * 23:].strip(b'\0 '): bad.append(f'map event {kind} {arg}: two lines')
        put(news=0)
        mine = [i for i in range(val('nu').value) if cu('unation')[i] == 0]
        for i in mine: put(sel=i); draw(f'map unit {cu("utype")[i]}', c.draw_where, 24)
        put(sel=255)
        book = (u8 * 452).in_dll(c, 'book')
        for r in range(12):
            book[200 + r] = r & 1
            for s in range(4): book[212 + 4 * r + s] = 0 if r > 9 and s > 1 else longest + 1 if s < 3 else 100
        for s in range(96): (u16 * 96).from_buffer(book, 260)[s] = 0xFFFF if s & 1 else 1 << s % 16
        names = ('MENU', 'TOWNS', 'ROUTES', 'FIRST', 'EDIT', 'DEST', 'CARGO', 'DUMP', 'SURE')
        for n, screen in enumerate(names, 1):
            lists = {'MENU': range(10), 'TOWNS': (100, 0, 1, longest, 255), 'ROUTES': (*range(12), 100, 255), 'FIRST': range(4), 'DEST': (100, 0, longest, 255), 'DUMP': (0, 1, 2, 255), 'SURE': (0, 255)}.get(screen, (0,))
            put(orders=n, sel=ship, o_n=len(lists), o_route=2, o_stop=0)
            for i, x in enumerate(lists): cu('o_list')[i] = x
            for pick in (0, len(lists) - 1):
                for what in (0, 1): put(o_pick=pick, o_what=what); draw(f'orders {screen} {pick} {what}', c.draw_orders, 24)
        put(o_n=1); cu('o_list')[0] = 255; draw('orders SURE at sea', c.draw_orders, 24)
        put(orders=3, o_n=2, o_pick=0, o_edit=0); cu('o_list')[0], cu('o_list')[1] = 100, 255; draw('orders ROUTES none yet', c.draw_orders, 24)
        put(orders=0)
        leaves = enum('src/game.h', 'LEAF_TERRAIN')
        text = lambda: bytes(small).replace(b'\0', b' ').decode('latin1')
        def look(name, what):                            # a report or a list, and all its pages and entries
            put(sel=255, title=0, open_col=255)
            draw(f'leaf {name}', lambda: c.open_leaf(what), 24)
            n = 0
            while val('leaf').value and n < 60:
                n += 1
                if c.leaf_chooses() & 255:
                    lines = val('list_n').value
                    for i in range(lines):
                        put(list_pick=i); draw(f'leaf {name}: {i}', lambda: c.leaf_key(13, 0), 24)
                        if not text()[0:40].strip(): bad.append(f'{name} {i}: nothing there')
                        c.leaf_key(27, 0)
                    c.leaf_key(27, 0)
                else: draw(f'leaf {name}, page {n}', lambda: c.leaf_key(2, 0), 24)
            if val('leaf').value: bad.append(f'{name} does not end')
        for name, n in leaves.items():
            if name in ('LEAF_TERRAIN', 'LEAF_PEDIA'): continue
            look(name, n)
        for n in range(7): look(f'LEAF_PEDIA {n}', leaves['LEAF_PEDIA'] + n)
        squares = (u8 * 4176).in_dll(c, 'terrain_map'); seen = (u8 * 522).in_dll(c, 'seen_bits')
        kinds = {}
        for at, v in enumerate(squares):
            if seen[at >> 3] >> (at & 7) & 1: kinds.setdefault(v, at)
        for v, at in kinds.items():
            put(sel=255, curx=at % 58, cury=at // 58); draw(f'leaf ground {v:#x}', lambda: c.open_leaf(leaves['LEAF_TERRAIN']), 24); c.leaf_key(27, 0)
        if bad: print('FAILED:', bad)
        else: print(f'{count} screens: every text fits, {len(littles)} of them in the small letters:', sorted({l.split()[0] + ' ' + l.split()[1] if ' ' in l else l for l in littles}))
        return bool(bad)


if __name__ == '__main__':
    sys.exit(main('-v' in sys.argv))
