#!/usr/bin/env python3
"""The sound effects.  Which is played for what (src/music.c, built for this machine); and in the emulator what the DAC was given is, byte by byte, what tools/sounds.py unpacks, at the right pace, for every
sound: also when one takes the place of another, and when NextZXOS reads them from the SD card; when the loader has kept no file open the game goes on.
    python3 tools/sound_check.py [--no-emulator]"""
import ctypes, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import game_check as gc, play_check, sounds

DATA = play_check.DATA
NAMES = list(sounds.NAMES.values())


def defines(*files):
    return {m[1]: int(m[2], 0) for f in files for m in re.finditer(r'^#define (\w+) (\d+|0x[0-9A-Fa-f]+)\b', (gc.ROOT / f).read_text(), re.M)}


def choices(lib):
    c, D = ctypes.CDLL(lib), defines('src/game.h', 'src/combat.h')
    ids = re.search(r'enum \{ (T_\w+(?:, T_\w+)*)', (DATA / 'texts.h').read_text())[1].split(', ')
    val = lambda n: ctypes.c_uint8.in_dll(c, n)
    val('title').value = 0
    c.start_game(); c.natives_start()
    done = ctypes.c_int.in_dll(c, 'nsounds')

    def hear(**now):
        """what is played in the next three seconds"""
        for _ in range(200): c.music_frame(255, 255)
        n = done.value
        for k, v in now.items(): val(k).value = v
        for _ in range(150): c.music_frame(255, 255)
        for k in now:
            if k in ('fight', 'news'): val(k).value = 0
        return [NAMES[i] for i in (ctypes.c_uint8 * 64).in_dll(c, 'sounds')[n:done.value]] if done.value < 64 else [NAMES[(ctypes.c_uint8 * 64).in_dll(c, 'sounds')[i & 63]] for i in range(n, done.value)]

    town = val('cx').value, val('cy').value
    village = val('wx').value, val('wy').value
    LOST, WON, EVADED, CASHED = range(4)
    GONE, CAPTURED, DEMOTED, DAMAGED = range(4)
    NO_TOWN, SMALLER, BURNT, TAKEN = range(4)

    def fight(kind, who, end, fate=GONE, town=NO_TOWN, at=(0, 0)): return hear(fight=2, f_kind=kind, f_who=who, f_end=end, f_fate=fate, f_town=town, f_x=at[0], f_y=at[1])
    cases = [
        (fight(1, 19, WON), ['MUSKETS', 'MUSKETS']), (fight(4, 19, LOST), ['CAVALRY']), (fight(11, 1, WON), ['CANNON', 'CANNON_HIT']), (fight(1, 11, LOST), ['CANNON']),
        (fight(1, 1, WON, at=town), ['MUSKETS', 'STORMED']), (fight(5, 19, WON, at=village), ['CAVALRY', 'STORMED']), (fight(1, D['VILLAGERS'], WON, town=SMALLER, at=village), ['MUSKETS', 'VILLAGE_HIT']),
        (fight(4, D['VILLAGERS'], WON, town=BURNT, at=village), ['CAVALRY', 'VILLAGE_GONE']), (fight(1, D['TOWNSMEN'], WON, town=TAKEN, at=town), ['MUSKETS', 'TOWN_TAKEN']),
        (fight(17, 13, WON, DAMAGED), ['CANNON', 'SHIP_HIT']), (fight(17, 13, WON), ['CANNON', 'SHIP_SUNK']), (fight(16, 17, LOST, DAMAGED), ['CANNON', 'SHIP_HIT']), (fight(16, 17, EVADED), ['CANNON']),
        (fight(10, 40, CASHED), [])]
    news = lambda kind, arg=0, col=0: hear(news=1, ev_kind=D[kind], ev_arg=arg, ev_col=col)
    cases += [
        (news('EV_BUILT', 3), ['HAMMERS']), (news('EV_PARTY'), ['TEA_PARTY']), (news('EV_STOLEN'), ['RAID_STORES']), (news('EV_LOOTED'), ['RAID_GOLD']), (news('EV_BURNT'), ['FIRE']),
        (news('EV_BEATEN', 255), ['RAID_FAILED']), (news('EV_BEATEN', 1), ['MUSKETS']), (news('EV_BEATEN', 11), ['CANNON']), (news('EV_KILLED'), ['MUSKETS', 'VILLAGE_GONE']),
        (news('EV_DESTROYED'), ['MUSKETS', 'FIRE']), (news('EV_TAKEN'), ['MUSKETS', 'TOWN_TAKEN']), (news('EV_LOST', 4, 255), ['MUSKETS']), (news('EV_LOST', 14, 255), ['CANNON', 'SHIP_SUNK']),
        (news('EV_SHIP_HIT', 13, 0), ['TOWN_TAKEN', 'SHIP_SUNK']), (news('EV_SHIP_HIT', 13, 255), ['CANNON', 'SHIP_HIT']), (news('EV_SHIP_HIT', 255, 0), ['CANNON', 'SHIP_SUNK']),
        (news('EV_FORT', 0), ['CANNON']), (news('EV_FORT', 1), ['CANNON', 'SHIP_HIT']), (news('EV_FORT', 2), ['CANNON', 'SHIP_SUNK']), (news('EV_TAX', 5), []),
        (hear(told_id=ids.index('T_CHIEFKILL')), ['SCOUT_KILLED']), (hear(told_id=ids.index('T_HERESY1')), ['FIRE']), (hear(told_id=ids.index('T_WINNING')), ['VICTORY']), (hear(told_id=ids.index('T_CHIEFGIFT')), []),
        (hear(noise=NAMES.index('WAGON')), ['WAGON'])]
    c.music_pick(2)
    cases += [(hear(noise=0), []), (fight(1, 19, WON), [])]
    c.music_pick(2)
    cases += [(hear(noise=0), ['MUSKETS'])]
    for n, (got, want) in enumerate(cases): assert got == want, f'case {n}: {got}, not {want}'
    # and what the game's own functions ask for: a soldier digs in, a colonist takes up horses, a wagon train comes into a town, a town is founded
    arr = lambda n: (ctypes.c_uint8 * 256).in_dll(c, n)
    i = val('nu').value
    k = next(k for k in range(val('nc').value) if arr('cnation')[k] == 0)
    x, y = arr('cx')[k], arr('cy')[k]
    val('nu').value += 1

    def unit(t, x, y):
        for n, v in (('ux', x), ('uy', y), ('utype', t), ('uspec', 28), ('unation', 0), ('umoves', 9), ('uboard', 0), ('uflag', 0), ('uwork', 0)): arr(n)[i] = v
        val('noise').value = 255
        val('sel').value = i
    asked = lambda: NAMES[val('noise').value] if val('noise').value != 255 else None
    unit(1, x, y); c.dig_in(); assert asked() == 'DIG_IN'
    c.load_colony(k); ctypes.c_uint8.in_dll(c, 'open_col').value = k
    c.add_stock(8, 100); c.save_colony()
    unit(0, x, y); assert c.take_gear(i, 8) and arr('utype')[i] == 5 and asked() == 'HORSES', asked()
    val('noise').value = 255; c.hand_back(i); assert asked() is None
    dirs = [(ctypes.c_int8 * 8).in_dll(c, n)[:] for n in ('DX', 'DY')]
    came = False
    for d in range(8):
        unit(12, x - dirs[0][d], y - dirs[1][d])
        if c.try_move(i, d) and (arr('ux')[i], arr('uy')[i]) == (x, y): came = asked() == 'WAGON'; break
    assert came
    unit(0, x, y); c.found_colony(i); assert asked() == 'HAMMERS'
    print(f'{len(cases)} things that happen have the sounds they should; and so have digging in, taking up horses, a wagon train that arrives and a new town')


SYMS = {m[1]: int(m[2], 16) for m in re.finditer(r'^(_noise|_tune_on)\s+= \$([0-9A-Fa-f]+)', (gc.ROOT / 'build/zxn/colonisation.map').read_text(), re.M)}
CPU = 28e6


def play(tmp, name, plan, end, card=None, nex=None):
    """plan: (frame, sound) pairs.  What the DAC got from then on, as (time, value), and the last picture"""
    script, trace, shot = (f'{tmp}/{name}.{e}' for e in ('jds', 'csv', 'png'))
    Path(script).write_text(''.join(f'on frame {f} once do\nset mem[{SYMS["_noise"]:#x}] = {n}\nend\n' for f, n in plan))
    cmd = [gc.JNEXT, '--headless', '--speed', '1000', *(('--sdcard', card) if card else ('--load', str(nex or gc.nex()))), '--script', script, '--dac-trace', trace,
           '--delayed-screenshot', shot, '--delayed-screenshot-frames', str(end - 10), '--delayed-automatic-exit-frames', str(end)]
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
    rows = [l.split(',') for l in Path(trace).read_text().split()[1:]] if Path(trace).exists() else []
    return [(int(t), int(v)) for _, t, ch, v in rows if ch == '0']


def compare(name, got, n):
    """`got` begins with the one $80 that snd_start puts there.  Every byte, and the pace"""
    _, wait, packed, _ = sounds.pack(n)
    want = sounds.unpack(packed)
    values = [v for _, v in got[1:]]
    assert len(values) >= len(want), f'{name}: {len(values)} of {len(want)}'
    k = min(len(values), len(want))
    bad = next((i for i in range(k) if values[i] != want[i]), None)
    assert bad is None, f'{name}: sample {bad} is {values[bad]}, not {want[bad]}'
    assert set(values[len(want):]) <= {128}, f'{name}: something follows it'
    assert len(values) - len(want) < 800, f'{name}: it does not stop'
    pace = (got[k][0] - got[1][0]) / (k - 1) / CPU * sounds.CLOCK
    assert abs(pace / wait - 1) < .02, f'{name}: {pace:.1f} of the clock a sample, not {wait}'


def compare_until(got, n):
    """how far it is sound n: where the $80 is that begins the next"""
    want = sounds.unpack(sounds.pack(n)[2])
    return next(i for i, (_, v) in enumerate(got[1:]) if v != want[i]) + 1


def split(got):
    """at the pauses"""
    parts = [[got[0]]]
    for a, b in zip(got, got[1:]):
        if b[0] - a[0] > CPU / 60 and len(parts[-1]) > 1: parts.append([])
        parts[-1].append(b)
    return parts


def emulator(tmp):
    ids, GAP = list(sounds.NAMES), 310
    groups = [list(range(len(ids)))[g::4] for g in range(4)]

    def group(g): return play(tmp, f'g{g}', [(700 + GAP * i, n) for i, n in enumerate(groups[g])], 700 + GAP * len(groups[g]) + 20)

    def empty():
        closed = bytearray(gc.nex().read_bytes())
        closed[140:142] = bytes(2)                                      # (0: the loader closes the file)
        (Path(tmp) / 'closed.nex').write_bytes(closed)
        return play(tmp, 'none', [(700, 3)], 900, nex=f'{tmp}/closed.nex')
    with ThreadPoolExecutor(4) as pool:
        for g, got in enumerate(pool.map(group, range(4))):
            parts = split(got)
            assert len(parts) == len(groups[g]), (g, [len(p) for p in parts])
            for n, part in zip(groups[g], parts): compare(NAMES[n], part, ids[n])
        print(f'{len(ids)} sounds: the DAC got every sample, at the right pace')
        card = gc.make_card(tmp)
        jobs = [pool.submit(play, tmp, 'cut', [(700, 7), (760, 1)], 960), pool.submit(empty), pool.submit(play, tmp, 'card', [(1500, 7), (1560, 1), (1700, 8)], 2000, card)]
        cut, none, carded = (j.result() for j in jobs)
    first = compare_until(cut, ids[7])
    assert 7000 < first < 9500, first                                   # (60 frames of it)
    compare('after it', cut[first:], ids[1])
    assert len(none) <= 2, len(none)
    parts = split(carded)
    print('  from the card:', [len(p) for p in parts], 'pause', [round((q[0][0] - p[-1][0]) / CPU * 1000) for p, q in zip(parts, parts[1:])], 'ms')
    compare('from the card', [(0, 128)] + parts[-1][parts[-1][0][1] == 128 and parts[-1][1][0] - parts[-1][0][0] > 1e5:], ids[8])
    print('one takes the place of another; there is silence without a handle; and NextZXOS reads them from the card')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        choices(str(play_check.build(tmp)))
        if '--no-emulator' not in sys.argv: emulator(tmp)
