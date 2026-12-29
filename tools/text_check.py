#!/usr/bin/env python3
"""Draws the screens that speak in the Amiga game's words (the King, the other powers, their mayors, the villages) in every state, on the host, and checks that the text ends above the answers and
the hint, with nothing off the screen.  usage: text_check.py [-v]  (-v prints them all)"""
import ctypes, re, sys, tempfile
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


def main(show):
    with tempfile.TemporaryDirectory() as tmp:
        c = play_check.Both(play_check.build(Path(tmp)), 1).c
        val = lambda n, t=u8: t.in_dll(c, n)
        def put(**k):
            for n, v in k.items():
                val(n, {'t_gold': u16, 'e_sum': u16, 'n_price': ctypes.c_int16, 'n_limit': ctypes.c_int16, 'gold': ctypes.c_uint32, 'turn': u16}.get(n, u8)).value = v
        bad, count = [], 0
        small, big = (ctypes.c_char * (24 * 65)).in_dll(c, 'small'), (ctypes.c_char * (24 * 33)).in_dll(c, 'screen')
        def draw(name, f, answers, hint=23):
            nonlocal count
            count += 1
            ctypes.memset(small, 0, 24 * 65); ctypes.memset(big, 0, 24 * 33)
            val('off_screen', ctypes.c_int).value = val('faces', ctypes.c_int).value = 0
            val('para_width').value = 62
            f()
            rows = [bytes(small)[65 * r:65 * r + 64].replace(b'\0', b' ').decode('latin1').rstrip() for r in range(24)]
            large = [bytes(big)[33 * r:33 * r + 32].replace(b'\0', b' ').decode('latin1').rstrip() for r in range(24)]
            faces = [tuple(f) for f in ((ctypes.c_int * 4) * 32).in_dll(c, 'face')][:val('faces', ctypes.c_int).value]
            if any(l.strip() for l in large): bad.append(f'{name}: wide letters')
            if (not faces) != bool(re.match(r'tax|talk (NEW_WAR|NAVY|MERCY|GRANTED)|village says (0|11)$|trade 5|congress many|score|europe', name)): bad.append(f'{name}: {len(faces)} pieces of portrait')
            for x0, y0, x1, y1 in faces:
                for r in range(y0 // 8, (y1 + 7) // 8):
                    if rows[r][x0 // 4:].strip() or large[r][x0 // 8:].strip(): bad.append(f'{name}: row {r} runs into the portrait')
            if show: print(f'--- {name}\n' + '\n'.join(f'{r:2} {large[r] or rows[r]}' for r in range(24) if large[r] or rows[r]))
            if answers < 24 and (rows[answers - 1] and not (name.startswith('village says') and answers == 20 and not rows[19]) or not rows[answers].strip() and (name.startswith('village') or re.match(r'plea (MISSIONS|WHOM_TO|FOR_GOLD|WANT_G|BEG)', name)) or not rows[3] or val('off_screen', ctypes.c_int).value or any('  ' in l.strip() and not re.search(r'[.!?":]  |  [(]|^\(', l.strip()) for l in rows[3:22])): bad.append(f'{name}, tribe {val("n_tribe").value} feel {val("n_feel").value}')             # (24: a table)
            if val('off_screen', ctypes.c_int).value: bad.append(f'{name}: off the screen')
            bad.extend(f'{name}: row {r} begins with a space' for r in range(3, answers if answers < 24 else 0) if rows[r][1:2] == ' ')
            for r in range(24):
                if rows[r] and large[r]: bad.append(f'{name}: two texts on row {r}')
        ship = next(i for i, u in enumerate((u8 * 160).in_dll(c, 'utype')) if 13 <= u <= 18)
        man = next(i for i, u in enumerate((u8 * 160).in_dll(c, 'utype')) if u < 6)
        them = next(k for k in range(val('nc').value) if 0 < (u8 * 64).in_dll(c, 'cnation')[k] < 4)
        put(gold=54321, tax=62, rebels=0)
        for rebels, turn in ((0, 36), (0, 72), (0, 54), (60, 54)):
            put(rebels=rebels, turn=turn, tax_rise=8, party_good=13, party_col=0)
            draw(f'tax, turn {turn}, rebels {rebels}', c.draw_tax, 13)
        talks = {m[1]: int(m[2]) for m in re.finditer(r'^#define ([A-Z_]+) (\d+)\b', (ROOT / 'src/game.h').read_text().split('talk: the screens')[0].rsplit('\n', 1)[1] + (ROOT / 'src/game.h').read_text().split('talk: the screens')[1].split('extern')[0], re.M)}
        more = {k: v for k, v in re.findall(r'^#define (NEW_WAR|NAVY|MERCY|CEDED|GRANTED|MIGHT|LESS) (\d+)', (ROOT / 'src/game.h').read_text(), re.M)} or enum('src/game.h', 'NEW_WAR')
        talks = {'OFFER': 1, **talks, **{k: int(v) for k, v in more.items()}}
        assert {'OFFER', 'MERCS', 'NEW_WAR', 'LESS'} <= set(talks), talks
        for name, n in talks.items():
            for firm in (0, 1):
                put(talk=n, t_them=3, t_say=firm, t_gold=1250, t_third=1, t_town=250, t_good=13 if n == 8 else 250, t_firm=firm, t_village=0)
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
        pleas, says = enum('src/tribes.h', 'MISSIONS'), enum('src/tribes.c', 'NOT_LISTEN')
        for tribe in range(8):
            (u8 * 200).in_dll(c, 'wtribe')[0] = tribe
            for angry in (0, 60):
                (ctypes.c_int16 * 8).in_dll(c, 't_anger')[tribe] = angry
                put(n_tribe=tribe, p_village=0)
                for name, n in pleas.items():
                    if name in ('ASKS', 'BEGS'): continue
                    for say in says.values() if name == 'ANSWER' else (0, 1) if name == 'HERESY' else (0, 1, 2, 3, 4) if name == 'SPIES' else (0,):
                        put(plea=n, p_say=say); draw(f'plea {name} {say}', c.draw_plea, {'MISSIONS': 16, 'WHOM_TO': 14}.get(name, 18))
        put(plea=0, f_unit=man, f_x=20, f_y=20, f_pick=1, f_att=12, f_def=8, f_lines=3, f_now=0)
        val('f_att', ctypes.c_int16).value, val('f_def', ctypes.c_int16).value = 12, 8
        cu = lambda n: (u8 * 160).in_dll(c, n)
        ends, fates, towns = enum('src/combat.h', 'LOST'), enum('src/combat.h', 'GONE'), enum('src/combat.h', 'NO_TOWN')
        NAVAL, LAND = (17, 18), (4, 11)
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
        put(f_end=ends['CASHED'], f_who=60); val('f_sum', u16).value = 10000; draw('fight: treasure home', c.draw_fight, 22)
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
        for w in (2, 3): cu('cause')[0] = w; draw(f'end {w}', c.draw_end, 22); draw(f'score {w}', c.draw_score, 24)
        cu('cause')[0] = 0; draw('score 0', c.draw_score, 24)
        for good in (0, 13):
            for entry in (0, 8, 20): put(cur_good=good, entry=entry, cur_ship=ship); val('boycott', u16).value = 1 << 13; draw(f'europe {good} {entry}', c.draw_europe, 24)
        if bad: print('FAILED:', bad)
        else: print(f'{count} screens: every text ends above its answers')
        return bool(bad)


if __name__ == '__main__':
    sys.exit(main('-v' in sys.argv))
