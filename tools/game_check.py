#!/usr/bin/env python3
"""Play a scripted key sequence on the Python reference (tools/game_ref.py) and on the real game in JNext (headless), then compare the game state: the turn, the
selected unit, every unit's position, movement points and boarding, and every byte of every colony's record.  The emulator's memory is read from a .jns snapshot (a zip holding the machine's 2 MB RAM):
the program's variables are in $8000-$BFFF, which is bank 2 = physical RAM at $8000, and the dump's RAM starts at 0x40000 (so address $A518 is at 0x4A518).  Addresses come from the linker map.
    JNEXT=/Applications/jnext.app/Contents/MacOS/jnext python3 tools/game_check.py [keys...]      (space, enter, letters; key:n repeats a key n times;
    or the word economy: a game of settling, farming, felling and building played by economy_session; or europe: voyages with goods and people by europe_session; or pioneers: clearing, plowing and roads by pioneers_session; or powers: a war with the other powers; or disk: saving and loading, on a copy of the SD card, under NextZXOS; or natives: visits to villages by natives_session)"""
import atexit, functools, os, re, shutil, struct, subprocess, sys, tempfile, threading, zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import sav, game_ref, economy, europe, congress
from disk import SLOTS

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'assets/common'
PROGRAM = ROOT / 'build/zxn/colonisation.nex'
MAP = ROOT / 'build/zxn/colonisation.map'
JNEXT = os.environ.get('JNEXT', '/Applications/jnext.app/Contents/MacOS/jnext')
SAVE = ROOT / 'poc/amiga/Colonization/Exe/Colony04.sav'

DEFAULT_KEYS = ['space', 'a', 'a', 'a', 'a', 'a', 't', 'space', 'w', 'w', 'd', 'd', 't', 'space', 'x', 'z', 'c', 'space', 'e', 'e', 'e', 't',
                'space', 'a', 'a', 'z', 'z', 'z', 't', 'space', 'q', 'q', 'a', 'a', 'a', 'a']
RAM_BASE = 0x40000             # where the Next's RAM starts in the snapshot's ram.bin
GAP = 110                      # frames between key presses: the end of a turn takes 40 to 60, late in a game up to 100 with what is told, and a key pressed meanwhile is lost


def symbols():
    out = {}
    for line in MAP.read_text().splitlines():
        m = re.match(r'(_\w+)\s*= \$([0-9A-Fa-f]+)', line)
        if m:
            out[m.group(1)] = int(m.group(2), 16)
    return out


def nex():
    with one_at_a_time: return made()               # (mouse_check.py has threads)


one_at_a_time = threading.Lock()


@functools.cache
def made():
    """the program with the moves not shown, no prices and no hints (src/game.h: options 48), as a key pressed while a unit slides is lost, and one that is pressed while something is told only answers that: what the sessions play; `moves` has the moves shown"""
    b, at = bytearray(PROGRAM.read_bytes()), symbols()['_options']
    assert b[:4] == b'Next' and 0x8000 <= at < 0xC000
    at += 512 + 16384 - 0x8000                          # (bank 5 is first, then bank 2)
    assert b[at] == 7, 'options are not where they were thought to be'
    b[at] = 48 | (7 if sys.argv[1:] == ['moves'] else 0)
    f = Path(tempfile.gettempdir()) / f'colonisation_still_{os.getpid()}.nex'
    f.write_bytes(b)
    atexit.register(f.unlink)
    return f


def make_card(tmp):
    """a copy of the emulator's SD card (JNEXT_SD, or the newest in ~/.jnext/sdcard) that starts the game when NextZXOS has booted.  Only so do the game's file calls reach NextZXOS: for a program
    given to --load the emulator answers them itself, and cannot rename a file"""
    images = [Path(os.environ['JNEXT_SD'])] if 'JNEXT_SD' in os.environ else sorted((Path.home() / '.jnext/sdcard').glob('*.img'), key=lambda f: f.stat().st_mtime)
    assert images, 'no SD card image: set JNEXT_SD'
    card = os.path.join(tmp, 'card.img')
    if subprocess.run(['cp', '-c', str(images[-1]), card], stderr=subprocess.DEVNULL).returncode:       # (-c: no room taken on a Mac's disk)
        shutil.copyfile(images[-1], card)
    line = b'.nexload /colony.nex\r'
    line = struct.pack('>H', 10) + struct.pack('<H', len(line)) + line
    head = bytearray(b'PLUS3DOS\x1a\x01\0' + struct.pack('<IBHHH', 128 + len(line), 0, len(line), 10, len(line))).ljust(128, b'\0')
    head[127] = sum(head) & 255
    bas = os.path.join(tmp, 'autoexec.bas')
    Path(bas).write_bytes(head + line)
    for f, to in ((nex(), '/colony.nex'), (bas, '/nextzxos/autoexec.bas')):
        subprocess.run([JNEXT, '--sdcard', card, '--sdcard-file-add', str(f), '--sdcard-file-dest', to, '--sdcard-file-force'], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return card


def at_title(keys): return [dict(w='UP', x='DOWN', b='ENTER', enter='caps+1').get(k, k) for k in keys]


def run_emulator(keys, tmp, card=None, new=False):
    """the machine's memory after the keys (the Next's own, or None for a wait: game_ref.py's keyboard()), which begin at the title if `new` and else in the settled America; with a card, the game is started from it by NextZXOS"""
    snap = os.path.join(tmp, 'state.jns')
    start = 1000 if card else 100
    if not new: keys = at_title(TITLE) + keys
    last = start + GAP * len(keys) + PAUSE * keys.count('pause')
    cmd = [JNEXT, '--headless', *(('--sdcard', card) if card else ('--load', str(nex()))), '--delayed-snapshot', snap, '--delayed-snapshot-frames', str(last + 40),
           '--delayed-automatic-exit-frames', str(last + 60)]
    for i, k in enumerate(keys):
        if k in ('pause', None): continue
        cmd += ['--delayed-keypress-frames', str(start + GAP * i + PAUSE * keys[:i].count('pause')), k.upper() if k in ('space', 'enter') else k]
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    with zipfile.ZipFile(snap) as z:
        return z.read('mem/ram.bin'), z.read('mem/bank5-vram.bin')


TITLE = ['x', 'x', 'x', 'b']                    # "An America already settled": what the other sessions play
NEW = ['b', 'x', 'b', 'x', 'b', 'b', 'b']         # a new game: a Governor, the French, and the two pages about them
CUSTOM = ['x', 'x', 'b', 'x', 'b', 'w', 'b', 'w', 'b', 'x', 'b', 'w', 'b', 'x', 'x', 'b', 'b', 'b', 'pause']          # a large, cool, wet archipelago: an Explorer, the Spanish
PAUSE = 700                     # frames for 'pause': a new world takes a while to make


def new_game():
    d, info = sav.load(SAVE)
    _, ls = sav.layers(d, info)
    read = lambda name: (DATA / name).read_bytes()
    land = economy.Land(ls[0], bytearray(read('resource_map.bin')), bytearray(read('road.bin')), read('ocean.bin'), bytearray(read('plow.bin')))
    page = read('regions.bin')
    land.cleared, land.bought = page[4176:4176 + 2088], page[4176 + 2088:]
    start = europe.start_state(d, info)
    start['natives']['region'] = page[:4176]
    g = game_ref.Game(read('scenario.bin'), ls[0], ls[1], read('colonies.bin'), land,
                         start, read('seen.bin'), [c['name'] for c in sav.colonies(d, info['colonies'])])
    g.boxed = True
    return g


def answered(keys):
    """the keys, with an answer put in wherever the game asks something"""
    g, out = new_game(), []
    for k in keys:
        g.key(k)
        out.append(k)
        while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
            g.key('b')
            out.append('b')
    return out


def moves_session():
    """the moves are shown: steps of the player's own and some turns, with time for them"""
    return [k for key in answered(DEFAULT_KEYS + ['t'] * 6) for k in ([key, 'pause'] if key == 't' else [key])]


def economy_session(turns=70, colonies=3):
    """The keys of a game that uses the economy: every soldier and pioneer in a colony settles there, then in the first few colonies with two people one fells trees and
    one farms, and later the lumberjack turns carpenter, until something is built.  Played on the reference to know which keys to press."""
    g, keys = new_game(), []

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)
            if g.asked:                                 # the King's tax: pay
                g.key('enter')
                keys.append('enter')
            while g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:                           # a founding father, or an emigrant: the first on the list
                g.key('b')
                keys.append('b')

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


def buy_session():
    """The keys of a game in which gold finishes a building: the King's gift, then a town whose one colonist fells trees and turns carpenter until the gold is enough for the rest"""
    g, keys = new_game(), []
    for k in king_session():
        g.key(k)
        keys.append(k)
        if g.gold >= 250 and g.open is None and not g.in_europe and not g.in_congress and not g.busy(): break
    name = {v: n for n, v in game_ref.KEY_DIR.items()}

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)
            assert len(keys) < 600 and g.turn < 300, 'the session is stuck'
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
                g.key('b')
                keys.append('b')

    def visit(k):
        if g.sel != 255: press('enter')
        while g.cur != g.cols[k][:2]:
            press(name[game_ref.mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.cols[k], g.cur)))])
        press('enter')

    def best(k):
        c = g.colony(k)
        return max((c.field_yield(d, economy.LUMBERJACK, c.spec(0)), d) for d in range(8) if c.r[economy.R_FIELD + d] in (economy.NOBODY, 0) and g.free(k)(d))

    town = max((k for k, c in enumerate(g.cols) if c[2] == game_ref.PLAYER), key=lambda k: best(k)[0])
    visit(town)
    d = best(town)[1]
    for _ in range(9):
        if g.colony(town).job(0) != economy.LUMBERJACK: press(name[d])
    press('enter', *['t'] * 8)
    visit(town)
    for _ in range(20):
        if g.colony(town).job(0) != economy.CARPENTER: press('t')
    while g.buy_cost() > g.gold:
        press('enter', 't')
        visit(town)
    had, cost = g.gold, g.buy_cost()
    item = g.recs[town][economy.R_ITEM]
    press('$')
    assert g.gold == had - cost, 'nothing was bought'
    press('enter', 't', 't')
    print(f'  bought item {item} in town {town} for {cost} of {had} gold, turn {g.turn}; the town has it: {g.colony(town).has(item)}')
    return keys


def natives_session():
    """The keys of a game of visits: pioneers learn from the villages near them (and the tribes are met), a town turns out goods for the ship, and it trades with a village on the coast"""
    import natives
    g, keys = new_game(), []
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)
            assert len(keys) < 600 and g.turn < 190, 'the session is stuck: ' + ' '.join(keys[-20:])
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
                g.key('b')
                keys.append('b')

    def path(start, goal, ship):
        seen, todo = {start: None}, [start]
        for at in todo:
            if goal(*at):
                while seen[at] and seen[at][0] != start:
                    at = seen[at][0]
                return seen[at][1] if seen[at] else None
            for d, (dx, dy) in enumerate(mv.DIRS):
                to = at[0] + dx, at[1] + dy
                if to not in seen and 1 <= to[0] <= 56 and 1 <= to[1] <= 70 and not g.blocked_for(0, *to) and (g.world.can_enter(13, *to) if ship else not g.land.is_water(*to)):
                    seen[to] = at, d
                    todo.append(to)

    def sail(goal):
        for _ in range(500):
            x, y = g.units[ship][:2]
            if goal(x, y):
                return
            if not g.moves[ship]:
                press('t')
                if g.units[ship][3] != 0: raise LookupError
                continue
            while g.sel != ship:
                press('space')
            press(name[path((x, y), goal, True)])

    def beside(n):
        v = g.village[n]
        return lambda a, b: max(abs(a - v['x']), abs(b - v['y'])) == 1

    def enter(i, n):
        """unit i into village n, which it is beside"""
        while not g.moves[i]:
            press('t')
            if g.units[i][3] != 0: raise LookupError
        while g.sel != i:
            press('space')
        press(name[mv.DIRS.index((g.village[n]['x'] - g.units[i][0], g.village[n]['y'] - g.units[i][1]))])
    ship, pioneer, near = 0, 1, 46                      # a pioneer steps from the Caravel into the Tupi village at 47,40
    sail(beside(near))
    enter(pioneer, near)
    shown = len(keys)
    press('x', 'w', 'b')                                # (down, up, and yes)
    while g.visit:
        press('b')
    def crop(k):                                        # the best square for tobacco or cotton: (tons, direction, job)
        return max((g.colony(k).field_yield(d, job, 28), d, job) for d in range(8) for job in (2, 3) if g.free(k)(d))
    towns = [k for k, c in enumerate(g.cols) if c[2] == 0 and g.land.coastal(*c[:2])]
    port = min(towns, key=lambda k: (-crop(k)[0], natives.dist(g.cols[k][0] - 47, g.cols[k][1] - 40)))
    sail(lambda x, y: [x, y] == g.cols[port][:2])
    press('enter')
    while g.cur != g.cols[port][:2]:
        press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.cols[port], g.cur)))])
    c = g.colony(port)                                  # the town grows it, for 30 turns
    press('enter')
    n, d, job = crop(port)
    while (c.job(0), c.r[economy.R_FIELD + d]) != (job, 0):
        press(name[d])
    press('enter')
    for _ in range(30):
        press('t')
    press('enter')
    while g.cur != g.cols[port][:2]:
        press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.cols[port], g.cur)))])
    press('enter')
    while g.good != job:
        press('g')
    press('l', 'enter')
    tribe = g.village[near]['tribe']
    tried = 0
    for n in [n for n, v in enumerate(g.village) if v['tribe'] == tribe and any(g.land.bit(g.land.ocean, v['x'] + dx, v['y'] + dy) for dx, dy in mv.DIRS)]:
        if not g.ships_holds_of(ship):
            break
        try:
            sail(beside(n))
            enter(ship, n)
        except LookupError:                             # (a rival's warship has sunk her)
            break
        tried += 1
        while g.visit:
            press(*(('x', 'b') if g.visit == natives.SELL and not g.nat['round'] else ('b',)))      # ask for more once
    print(f'  the pioneer learned trade {g.spec[pioneer]}, tribes met: {sum(t["met"] for t in g.tribe)}, '
          f'villages the ship went to: {tried}, sold there: {[v["sold"] for v in g.village if v["sold"] != 255]}, gold {g.gold}')
    return keys


def switch_off(g):
    """the reference after a power cut: a new game, with what is on the card"""
    new = new_game()
    new.slots = g.slots
    new.title = 1
    return new


def disk_session():
    """The keys of a game that is saved, played on, saved over that and in the fourth slot; then the machine is switched off ('off'), and the first is loaded, played on, and changed for the other and back"""
    g, keys = new_game(), []

    def press(*ks):
        nonlocal g
        for k in ks:
            keys.append(k)
            if k == 't': keys.append('pause')           # (in this session the turns are saved as well)
            if k == 'pause': continue
            if k == 'off':
                g = switch_off(g)
                continue
            g.key(k)
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
                g.key('b')
                keys.append('b')
    save, load = (lambda n: ('l', 's', *['x'] * n, 'b', 'b')), (lambda n: ('l', 's', *['x'] * (SLOTS + n), 'b', 'pause'))         # (the seas are worked out again)
    press('space', 'a', 'a', *['t'] * 6, *save(1), *['t'] * 6, *save(1), *['t'] * 8, *save(4), 't', 'off')
    press('x', 'x', 'x', 'x', 'b', 'x', 'b', 'pause', 't', 't', *load(4), 't', *load(1), 't', 't', 't')
    print(f'  loaded turn {g.slots[0][0]}, played to {g.turn}; the slots hold turns {[s and s[0] for s in g.slots]}')
    return keys


def powers_session(turns=60):
    """The keys of a game where the player refuses the other powers peace and gold, but once, and waits for their soldiers"""
    g, keys, brought = new_game(), [], []

    def press(k):
        g.key(k)
        keys.append(k)
    while g.turn < turns:
        press('t')
        brought += [e[1] for e in g.events]
        n = 0
        while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
            if g.talk and g.turn > 6 and g.talk != 3 and not g.reply:
                press('x')
            press('b')
    print(f'  what turns brought: { {k: brought.count(k) for k in sorted(set(brought))} }, pacts {g.pact}, towns {[sum(c[2] == n for c in g.cols) for n in range(4)]}')
    return keys


def leave_session():
    """The keys that send units and goods away: a ship back from Europe throws cargo overboard, a pioneer builds a road and a soldier tears it up; two are disbanded, and a ship at sea that carries somebody may not be"""
    import orders as od
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    g, keys = new_game(), []
    did = dict.fromkeys(('refused', 'aboard', 'pillaged', 'ashore'), 0)

    def press(*ks):
        for k in ks:
            assert len(keys) < 900, 'the session is stuck: ' + ' '.join(keys[-20:])
            g.key(k)
            keys.append(k)

    def settle():
        while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit: press('enter' if g.asked else 'b')

    def select(i):
        for _ in range(3):
            for _ in range(60):
                settle()
                if g.sel == i: return True
                if g.sel == 255: break
                press('space')
            press('t')
        return False

    def choose(what):
        press('o')
        press(*['x'] * g.menu['list'].index(what), 'b')

    assert select(0)
    d = next(d for d in range(8) if g.land.bit(g.land.ocean, g.units[0][0] + mv.DIRS[d][0], g.units[0][1] + mv.DIRS[d][1]))
    press(name[d])
    choose(od.DO_DISBAND)                               # she carries two
    did['refused'] = g.menu['list'] == [od.NONE]
    press('b')
    man = next(i for i, u in enumerate(g.units) if u[3] == 0 and u[2] == 2 and g.town_at(*u[:2]) is not None)
    soldier = next(i for i, u in enumerate(g.units) if u[3] == 0 and u[2] == 1 and u[:2] == g.units[man][:2])
    x, y = g.units[man][:2]
    for d in range(8):                                  # a road outside the town
        if select(man) and not g.land.is_water(x + mv.DIRS[d][0], y + mv.DIRS[d][1]): press(name[d])
        settle()
        if g.units[man][:2] != [x, y]: break
    assert select(man)
    press('b')
    for _ in range(12):
        settle()
        if g.land.bit(g.land.road, *g.units[man][:2]): break
        press('t')
    assert select(soldier)
    press(name[d])
    assert select(soldier)
    did['pillaged'] = g.can_pillage(soldier)
    choose(od.DO_PILLAGE)
    for i, answer in ((soldier, ('b',)), (soldier, ('w', 'b')), (man, ('x', 'b'))):         # no; yes; yes
        assert select(i)
        choose(od.DO_DISBAND)
        press(*answer)
        did['ashore'] += g.units[i][3] == 7
    aboard = next((i for i, b in enumerate(g.board) if b == 1), None)
    for _ in range(12):                                 # nobody aboard is asked for orders at sea: west, to the land
        if aboard is None or not g.at_sea(aboard): break
        if select(0): press(next((k for k in 'aqzwx' if g.land.bit(g.land.ocean, g.units[0][0] + mv.DIRS[game_ref.KEY_DIR[k]][0], g.units[0][1] + mv.DIRS[game_ref.KEY_DIR[k]][1])), 'space'))
    if aboard is not None and select(aboard):
        choose(od.DO_DISBAND)
        press('x', 'b')
        did['aboard'] = g.units[aboard][3] == 7
    print(f'  sent away: {did}')
    assert all(did.values()), 'too little was sent away'
    return keys


def last_session():
    """The keys that send the ship to London by G, abandon two towns, one of them the last colonist's after a change of mind, and play on for long enough that mines, wagons and the rivals' pioneers have had their turns"""
    import orders as od
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    g, keys = new_game(), []

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)

    while g.sel != 0: press('space')
    press('g', *['w', 'w'], 'b')                        # (London stands last but one)
    assert g.order[0] == od.GO_EUROPE or g.units[0][0] > 57, 'she did not sail'
    if g.sel != 255: press('enter')
    for n, k in enumerate(k for k, c in enumerate(g.cols) if c[2] == 0 and c[3] == 1 and not g.recs[k][0] & 1):
        if n == 2: break
        while g.cur != g.cols[k][:2]: press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.cols[k], g.cur)))])
        press('enter', *(['o', 'space'] if n else []), 'o', 'o')
        assert g.cols[k][2] == 7 and g.open is None, 'the town is still there'
        if g.sel != 255: press('enter')
    happened = []
    while g.turn < 70:
        press('t')
        happened += [e[1] for e in g.events]
        while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit: press('b')
    print(f'  the last ones: towns {[sum(c[2] == n for c in g.cols) for n in range(4)]}, gone {sum(c[2] == 7 for c in g.cols)}; {({k: happened.count(k) for k in sorted(set(happened))})}; roads {sum(map(int.bit_count, g.land.road))}, plowed {sum(map(int.bit_count, g.land.plow))}')
    return keys


def cargo_session():
    """The keys of a voyage to Europe until the ship is chosen with goods aboard, which she throws overboard"""
    import orders as od
    g, keys = new_game(), []
    trip = iter(europe_session(2))
    while not (g.sel == 0 and not g.busy() and g.units[0][0] < 58 and any(h[0] == 0 for h in g.holds)):
        keys.append(next(trip))
        g.key(keys[-1])
    had = [h[:] for h in g.holds]
    for k in ['o'] + ['x'] * 20:
        if g.orders and g.menu['list'][g.menu['pick']] == od.DO_DUMP: break
        g.key(k)
        keys.append(k)
    for k in 'bbt':
        g.key(k)
        keys.append(k)
    print(f'  overboard: {had}, then {g.holds}')
    assert len(g.holds) < len(had)
    return keys


def king_session(turns=270):
    """The keys of a quiet game, long enough for one of the King's wars, and the news of who may soon be free and who is"""
    g, keys, seen, tribes = new_game(), [], [], 0
    while g.turn < turns and not {11, 14, 16} <= {s[1] for s in seen}:
        k = 'enter' if g.asked else 'b' if g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit else 't'
        if g.plea == 14:                                # (a tribe's welcome: the fifth is refused)
            if tribes == 4 and not g.wish['pick']: k = 'x'
            else: tribes += 1
        if g.talk > 10: seen.append((g.turn, g.talk, g.them))
        g.key(k)
        keys.append(k)
    print(f'  the King and the powers: {seen}; crown {g.crown}, towns {[sum(c[2] == n for c in g.cols) for n in range(4)]}')
    assert {11, 14, 16} <= {s[1] for s in seen}, 'the King has done too little'
    return keys


def war_session(turns=45, most=420):
    """The keys of a war: one soldier takes up other gear in his town and one digs in, the rest go for the nearest village, brave or foreign town they can walk to; then the braves come"""
    import combat, natives
    g, keys = new_game(), []
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    came = []

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
                g.key('b')
                keys.append('b')
        if g.fight == combat.RESULT:
            came.append(tuple(g.bat[n] for n in ('end', 'fate', 'town', 'extra')))
            press('b')

    def way(i):
        """the first step to the nearest fight"""
        seen, todo = {tuple(g.units[i][:2]): None}, [tuple(g.units[i][:2])]
        for at in todo:
            for d, (dx, dy) in enumerate(mv.DIRS):
                to = at[0] + dx, at[1] + dy
                if to in seen or not (1 <= to[0] <= 56 and 1 <= to[1] <= 70) or g.land.is_water(*to):
                    continue
                seen[to] = d if seen[at] is None else seen[at]
                if g.blocked_for(0, *to):
                    return seen[to]
                todo.append(to)
    asked = []
    home = next(i for i, u in enumerate(g.units) if u[2] == 1 and u[3] == 0 and any(c[:2] == u[:2] and c[2] == 0 for c in g.cols))
    raids = []
    dug = False
    while g.turn < turns and len(keys) < most:
        for i in [i for i, u in enumerate(g.units) if u[3] == 0 and u[2] in (1, 4) and not g.board[i] and not g.flag[i] & combat.FORT]:
            for _ in range(4):
                if not g.moves[i] or g.units[i][3] != 0 or g.units[i][2] not in (1, 4) or way(i) is None or len(keys) >= most:
                    break
                for _ in range(40):
                    if g.sel != i:
                        press('space')
                if i == home and not dug:
                    press('g', 'g', 'u')                # (hands in his muskets, and takes up what there is; then he digs in)
                    dug = True
                    break
                at = g.units[i][:2]
                press(name[way(i)])
                if g.fight and g.bat['n'] == 3 and natives.TRIBUTE_PAID not in asked and len(asked) < 12:      # (until somebody pays)
                    press('w', 'b')                     # demands tribute
                    asked.append(g.nat['said'])
                    press('b')
                elif g.fight:
                    press('x', 'b')
                elif g.units[i][:2] == at:
                    break                               # (somebody in the way)
        press('t')
        raids += [e[1] for e in g.events]
    print(f'  fights (end, fate, town, extra): {came}; tribute: {asked}; what turns brought: {sorted(set(raids))}')
    return keys


def peaceful(g):
    """they ask us to fight a power or a tribe: say no first"""
    return g.talk in (6, 7) and not g.reply and not (g.plea or g.visit or g.fight)


def pioneers_session(most=330, minuit=True):
    """The keys of a pioneer's life: the Caravel lands him in a port, and he clears, plows and builds roads on the squares round it until his tools are gone; then the town farms the best of them"""
    import pioneers
    g, keys, done = new_game(), [], []
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    ship, man = 0, 1
    port = min((k for k, c in enumerate(g.cols) if c[2] == 0 and g.land.coastal(*c[:2])), key=lambda k: max(abs(g.cols[k][0] - g.units[ship][0]), abs(g.cols[k][1] - g.units[ship][1])))
    town = tuple(g.cols[port][:2])

    def press(*ks):
        for k in ks:
            assert len(keys) < 600, 'the session is stuck: ' + ' '.join(keys[-20:])
            g.worked, was = [], g.turn
            g.key(k)
            keys.append(k)
            done.extend(e[2] for e in g.worked)
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
                if not minuit and g.choosing & 1 and not g.asked and g.cand[g.pick] == 2:
                    g.key('x')
                    keys.append('x')
                if g.claim:                             # the natives' land: pay for it if we can, else take it
                    while g.claim_say == 0:
                        g.key('x')
                        keys.append('x')
                if not g.asked and not g.choosing and peaceful(g):
                    g.key('x')
                    keys.append('x')
                g.key('b')
                keys.append('b')

    def step(start, goal, ok):                          # the first step of the way there, or None
        seen, todo = {start: None}, [start]
        for at in todo:
            if at == goal:
                while seen[at] and seen[at][0] != start:
                    at = seen[at][0]
                return seen[at] and seen[at][1]
            for d, (dx, dy) in enumerate(mv.DIRS):
                to = at[0] + dx, at[1] + dy
                if to not in seen and 1 <= to[0] <= 56 and 1 <= to[1] <= 70 and ok(*to) and not g.blocked_for(0, *to):
                    seen[to] = at, d
                    todo.append(to)

    def choose(i):
        while not g.moves[i]:
            press('t')
            if g.units[i][3] != 0: raise LookupError                 # (he has been killed)
        while g.sel != i:
            press('space')

    def go(i, goal, ok):
        waits = 0
        while tuple(g.units[i][:2]) != goal:
            choose(i)
            d = step(tuple(g.units[i][:2]), goal, ok)
            waits += d is None
            if waits > 8: raise TimeoutError            # (a soldier has dug in there)
            press('t' if d is None else name[d])        # (somebody is in the way: wait)
    land = lambda x, y: not g.land.is_water(x, y)
    go(ship, town, lambda x, y: g.world.can_enter(13, x, y))
    row = lambda x, y: economy.terrain_row(g.land.at(x, y))
    round_it = [(town[0] + dx, town[1] + dy) for dx, dy in mv.DIRS if land(town[0] + dx, town[1] + dy) and not g.blocked_for(0, town[0] + dx, town[1] + dy)]
    round_it.sort(key=lambda s: not 8 <= row(*s) < 16)  # (forest first: it is cleared, then plowed)
    if not minuit:                                      # the natives' land first, once we have met them
        while not any(g.claimed(*s) for s in round_it) and g.turn < 40:
            press('t')
        round_it.sort(key=lambda s: g.claimed(*s) is None)
    given_up, todo = set(), [(s, k) for s in round_it for k in ('ggb' if 8 <= row(*s) < 16 else 'gb')]
    for s, k in todo:
        if s in given_up: continue
        if g.units[man][2] != pioneers.PIONEER or len(keys) > most or s not in [q for q in round_it if q not in given_up][:2]:
            break
        try:
            go(man, s, land)
            choose(man)
        except LookupError: break
        except TimeoutError:
            given_up.add(s)
            continue
        press(k)
        while g.flag[man]:
            press('t')
    if g.sel != 255:
        press('enter')
    while g.cur != list(town):
        press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(town, g.cur)))])
    press('enter')                                      # the town's first colonist farms what is plowed
    d = max(range(8), key=lambda d: (g.colony(port).field_yield(d, 0, 28) if g.free(port)(d) else -1))
    press(name[d], 'enter', 't', 't')
    print(f'  jobs finished (0 cleared, 1 plowed, 2 road): {done}; the pioneer is now type {g.units[man][2]}, {pioneers.JOB_TOOLS * (g.work[man] >> 4)} tools used')
    return keys


def europe_session(voyages=3, minuit=True, wanted=None, idle=0):
    """The keys of a trading game: the Caravel lands its people, two towns grow what sells, and the ship carries it to Europe and brings back tools and people"""
    g, keys = new_game(), []
    mv = game_ref.mv
    name = {v: n for n, v in game_ref.KEY_DIR.items()}

    def press(*ks):
        for k in ks:
            assert len(keys) < 3000, 'the session is stuck: ' + ' '.join(keys[-20:])
            g.key(k)
            keys.append(k)
            if g.asked:                                 # the King's tax: throw a party
                g.key('b')
                keys.append('b')
            while g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
                while wanted in g.cand and g.choosing & 1 and not g.talk and g.cand[g.pick] != wanted:
                    g.key('x')
                    keys.append('x')
                if not minuit and g.choosing & 1 and g.cand[g.pick] == 2:
                    g.key('x')
                    keys.append('x')
                if g.claim and g.gold >= g.claim_price:         # the natives' land: bought when there is the money, else left
                    g.key('x')
                    keys.append('x')
                if not minuit and not (g.choosing or g.talk or g.claim or g.rumor or g.sailing) and g.plea in (5, 6) and not g.wish['pick']:
                    g.key('x')                          # (tribes.GOODS and BEG: who is refused comes back to fight, and the town would be lost)
                    keys.append('x')
                g.key('b')
                keys.append('b')

    def visit(k):
        if g.sel != 255:
            press('enter')
        while g.cur != g.cols[k][:2]:
            press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.cols[k], g.cur)))])
        press('enter')

    def path(start, goal):                              # over the ocean, round whatever is in the way now
        seen, todo = {start: None}, [start]
        for at in todo:
            if goal(*at):
                while seen[at] and seen[at][0] != start:
                    at = seen[at][0]
                return seen[at][1] if seen[at] else None
            for d, (dx, dy) in enumerate(mv.DIRS):
                to = at[0] + dx, at[1] + dy
                if to not in seen and g.world.can_enter(13, *to) and not g.blocked_for(0, *to):
                    seen[to] = at, d
                    todo.append(to)
        raise SystemExit('no way for the ship')

    def sail(ship, goal):
        for _ in range(400):
            if goal(*g.units[ship][:2]):
                return
            if not g.moves[ship]:
                press('t')
                continue
            while g.sel != ship:
                press('space')
            press(name[path(tuple(g.units[ship][:2]), goal)])

    def wait(done):
        while not done():
            press('t')
    ship = 0
    press(*['t'] * idle)
    port = min((k for k, c in enumerate(g.cols) if c[2] == 0 and g.land.coastal(*c[:2])), key=lambda k: max(abs(g.cols[k][0] - 56), abs(g.cols[k][1] - 42)))
    in_port = lambda x, y: [x, y] == g.cols[port][:2]
    lane = lambda x, y: g.terrain[y * 58 + x] & 31 == 26
    sail(ship, in_port)
    for i in range(len(g.units)):                       # everybody in the town settles there
        if g.can_join(i) == port:
            for _ in range(200):
                if g.sel == i:
                    press('b')
                    break
                press('space')
    for v in range(voyages):
        visit(port)
        while g.colony(port).stock(economy.TOOLS) and v:    # (what it brought last time stays; nothing more to do)
            break
        c, free = g.colony(port), g.free(port)
        best = max((c.field_yield(d, j, c.spec(i)) * g.bid(j), i, d, j) for i in range(1, c.pop()) for j in (1, 2, 3, 4) for d in range(8)
                   if not g.boycott >> j & 1 and c.r[economy.R_FIELD + d] in (economy.NOBODY, i) and free(d))
        while g.csel != best[1]:
            press('space')
        for _ in range(9):
            if c.r[economy.R_FIELD + best[2]] == g.csel and c.job(g.csel) == best[3]:
                break
            press(name[best[2]])
        press('enter')
        press(*['t'] * 14)
        visit(port)
        while g.good != best[3]:
            press('g')
        press('l', 'g', 'l', 'enter')
        sail(ship, lane)
        while g.sel != ship:
            press('space') if g.moves[ship] else press('t')
        press('b')
        wait(lambda: g.units[ship][0] == europe.IN_PORT)
        press('s', 'u', 'u', 'b', *['g'] * ((14 - g.good) % 16), 'l', 't', 'enter')
        wait(lambda: g.units[ship][0] < 240)
        sail(ship, in_port)
        visit(port)
        press('u', 'enter')
        for i in range(len(g.units)):
            if g.can_join(i) == port and g.moves[i]:
                while g.sel != i:
                    press('space')
                press('b')
    return keys


def cities_session(most=14, turns=45):
    """The keys of a search for lost cities: everybody who can walk goes to the nearest one"""
    import cities, collections
    g, keys, found = new_game(), [], []
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}

    def press(k):
        g.key(k)
        keys.append(k)
        while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit:
            if g.rumor: found.append(g.rumor)
            k = 'x' if g.rumor == cities.MOUNDS and not g.found_there['pick'] and found.count(cities.MOUNDS) % 3 == 0 or g.choosing == 2 and g.fountain % 2 and not g.pick else 'b'
            g.key(k)
            keys.append(k)

    def way(i):
        start = tuple(g.units[i][:2])
        first, todo = {start: None}, [start]
        for at in todo:
            if at != start and g.land.resource(*at) == cities.CITY: return first[at]
            for d, (dx, dy) in enumerate(mv.DIRS):
                to = at[0] + dx, at[1] + dy
                if to not in first and 1 <= to[0] <= 56 and 1 <= to[1] <= 70 and not g.land.is_water(*to) and not g.blocked_for(0, *to):
                    first[to] = d if first[at] is None else first[at]
                    todo.append(to)
    press('t')
    while len(found) < most and g.turn < turns and len(keys) < 700:
        d = None
        if g.sel != 255 and g.units[g.sel][2] in (0, 1, 2, 3, 4, 5, 11, 12) and g.units[g.sel][0] < 240 and not g.board[g.sel]:
            d = way(g.sel)
        if d is not None:
            press(name[d])
        elif g.sel != 255 and any(m and g.units[i][3] == 0 and i > g.sel and not g.flag[i] & 1 for i, m in enumerate(g.moves)):
            press('space')
        else:
            press('t')
    print(f'  lost cities: {dict(collections.Counter(found))}, gold {g.gold}, turn {g.turn}, {sum(g.land.resource(x, y) == cities.CITY for y in range(72) for x in range(58))} left')
    return keys


def revolution_session(most=640):
    """The keys of a War of Independence: everybody settles and speaks for liberty, the soldiers stay; independence is declared as soon as it can be, and then they fight whoever lands"""
    g, keys, news = new_game(), [], []
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.visit or g.fight == 2:
                k = 'enter' if g.asked else 'b'
                g.key(k)
                keys.append(k)
            while g.boxes and not g.busy():
                g.key('enter')
                keys.append('enter')
    press('space')
    for _ in range(20):
        if g.sel == 255: break
        press('b' if g.can_join(g.sel) is not None and g.units[g.sel][2] in (0, 2, 5) else 'u' if g.units[g.sel][2] in (1, 4) else 'space')
    for k in [k for k, c in enumerate(g.cols) if c[2] == 0]:
        if g.sel != 255: press('enter')
        while g.cur != g.cols[k][:2]:
            press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.cols[k], g.cur)))])
        press('enter')
        for _ in range(g.colony(k).pop()):
            for _ in range(20):
                if g.colony(k).job(g.csel) == economy.STATESMAN: break
                press('t')
            press('space')
        press('enter')
    while not g.ready() and g.turn < 90: press('t')
    print(f'  {g.rebels}% rebels on turn {g.turn}, ports {len(g.ports())}')
    press('l', 't', 'x', 'b')
    while g.rebellion == 1 and len(keys) < most:
        for i in [i for i, u in enumerate(g.units) if u[3] == 0 and g.moves[i] >= 3]:
            for d in range(8):
                if g.rebellion == 1 and g.units[i][3] == 0 and g.can_attack(i, d) and any(w[3] == 5 and (w[0], w[1]) == (g.units[i][0] + mv.DIRS[d][0], g.units[i][1] + mv.DIRS[d][1]) for w in g.units):
                    if g.flag[i] & 1:                   # (wake him: the cursor there, then U)
                        if g.sel != 255: press('enter')
                        while g.cur != g.units[i][:2]:
                            press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.units[i], g.cur)))])
                        press('u')
                    for _ in range(12):
                        if g.sel != i: press('space')
                    if g.sel == i: press(name[d], 'x', 'b')
                    break
        press('t')
        news += [e[1] for e in g.events if e[1] in ('invasion', 'taken', 'beaten', 'lost')]
    if g.rebellion > 1: press('b')                      # (the score)
    print(f'  what the war brought: { {k: news.count(k) for k in sorted(set(news))} }; war {g.rebellion} on turn {g.turn}, score {g.score()}, still to come {g.force}, the King has {sum(c[2] == 5 for c in g.cols)} towns, we {sum(c[2] == 0 for c in g.cols)}; {len(keys)} keys')
    return keys


def merchants_session():
    """The keys of a trading game where Jan de Witt joins the Congress if he is to be had, and the ship then takes goods to a town of another power"""
    import merchants
    keys = europe_session(3, wanted=merchants.DE_WITT)
    g, seen = new_game(), []
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    for k in keys:
        g.key(k)

    def press(*ks):
        for k in ks:
            assert len(keys) < 900, 'the session is stuck: ' + ' '.join(keys[-20:])
            g.key(k)
            keys.append(k)
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight:
                k = 'x' if g.choosing & 1 and not g.asked and not g.talk and merchants.DE_WITT in g.cand and g.cand[g.pick] != merchants.DE_WITT else 'b'
                g.key(k)
                keys.append(k)

    def way(ship, ends):
        """the first step to one of the squares `ends`, round whatever is in the way (the last may be a town)"""
        start = tuple(g.units[ship][:2])
        first, todo = {start: None}, [start]
        for at in todo:
            for d, (dx, dy) in enumerate(mv.DIRS):
                to = at[0] + dx, at[1] + dy
                if to in ends: return d if first[at] is None else first[at]
                if to not in first and g.world.can_enter(13, *to) and not g.blocked_for(0, *to):
                    first[to] = d if first[at] is None else first[at]
                    todo.append(to)

    def step(ship, ends):
        d = way(ship, ends) if g.moves[ship] else None
        if d is None:
            press('t')
            return
        while g.sel != ship:
            press('space')
        press(name[d])
    ship = 0
    towns = lambda n: {tuple(c[:2]) for c in g.cols if (c[2] == 0) == (n == 0) and c[2] < 4 and g.land.coastal(*c[:2])}

    def trade(answers):
        """into the nearest foreign town, and through its screens"""
        while not g.barter:
            step(ship, towns(1))
        for a in answers:
            if g.barter == merchants.DEAL:
                for _ in range(3):
                    if g.deal['pick'] != a: press('x')
            seen.append((g.barter, g.deal['pick'], g.deal['cash'], g.deal['swap_tons']))
            press('b')
        while g.barter:
            while g.barter == merchants.WARES and g.deal['pick'] < len(g.wares()): press('x')
            press('b')
    trade(())                                           # with nothing, or without de Witt
    seen.append(g.barter)
    while not g.has_father(merchants.DE_WITT) and g.turn < 190:
        press('t')
    for answer in (merchants.SWAP, merchants.CASH, merchants.REFUSE):
        while not tuple(g.units[ship][:2]) in towns(0):
            step(ship, towns(0))
        k = g.town_at(*g.units[ship][:2])
        if g.sel != 255: press('enter')
        while g.cur != list(g.cols[k][:2]):
            press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.cols[k], g.cur)))])
        press('enter')
        t = g.colony(k)
        best = max(range(16), key=t.stock)
        while g.good != best:
            press('g')
        press('l', 'enter')
        trade((0, answer))
    print(f'  the traders saw (screen, choice, gold, tons of goods): {seen}, turn {g.turn}')
    return keys


def land_session():
    """The keys of quarrels over the natives' land: a trading game without Peter Minuit, for the gold; then a field that is left, paid for and taken (a pioneer's quarrels: pioneers_session without Minuit)"""
    keys = europe_session(4, minuit=False, idle=1)               # (so that there is the gold to pay for one field)
    g, said = new_game(), []
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    for k in keys:
        g.key(k)

    def press(*ks):
        for k in ks:
            assert len(keys) < 700, 'the session is stuck: ' + ' '.join(keys[-20:])
            g.key(k)
            keys.append(k)
            while g.asked or g.choosing or g.talk:
                k = 'x' if g.choosing & 1 and g.cand[g.pick] == 2 and not g.asked and not g.talk else 'b'
                g.key(k)
                keys.append(k)

    def answer(say):
        if not g.claim: return
        while g.claim_say != say:
            press('x')
            if say == 1 and g.gold < g.claim_price: say = 2
        said.append((g.claim, say, g.claim_price))
        press('b')
    if g.in_europe or g.open is not None:
        press('enter')
    fields = lambda k: sorted((d for d, (dx, dy) in enumerate(mv.DIRS) if g.claimed(g.cols[k][0] + dx, g.cols[k][1] + dy) and g.recs[k][economy.R_FIELD + d] == economy.NOBODY and g.free(k)(d)),
                              key=lambda d: g.land_price(g.cols[k][0] + mv.DIRS[d][0], g.cols[k][1] + mv.DIRS[d][1], *g.claimed(g.cols[k][0] + mv.DIRS[d][0], g.cols[k][1] + mv.DIRS[d][1])))
    towns = [k for k, c in enumerate(g.cols) if c[2] == 0]
    price = lambda k: min(g.land_price(x, y, *g.claimed(x, y)) for x, y in ((g.cols[k][0] + mv.DIRS[d][0], g.cols[k][1] + mv.DIRS[d][1]) for d in fields(k)))
    for k in sorted((k for k in towns if fields(k)), key=lambda k: (price(k), -len(fields(k))))[:2]:
        if g.sel != 255:
            press('enter')
        while g.cur != list(g.cols[k][:2]):
            press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(g.cols[k], g.cur)))])
        press('enter')
        for say in (0, 1, 2):
            if fields(k):
                press(name[fields(k)[0]])
                answer(say)
        press('enter')

    press('t')
    print(f'  what they objected to (1 field, 2 forest, 3 road), the answer (0 leave, 1 pay, 2 take) and the price: {said}; land sold {g.sold_land}, gold {g.gold}')
    return keys


def school_session(most=170):
    """The keys of a game with a school: the soldiers of three towns settle in one, where they farm, fell, build and trap; whoever becomes a trapper by that teaches the others when the schoolhouse stands.
    Then one forgets his trade, one leaves the town, and the teacher goes back to work"""
    g, keys = new_game(), []
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    ec, news = economy, []

    def press(*ks):
        for k in ks:
            was = g.turn
            g.key(k)
            keys.append(k)
            assert len(keys) < 700, 'the session is stuck: ' + ' '.join(keys[-20:])
            if g.turn != was: news.extend((g.turn, e[1], e[2]) for e in g.events if e[1] in ('taught', 'no pupil', 'built'))
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit:
                gives = not g.choosing and not (g.talk or g.claim or g.rumor or g.sailing) and g.plea in (5, 6) and not g.wish['pick']       # (tribes.GOODS and BEG: who is refused comes back to fight)
                k = 'enter' if g.asked else 'x' if gives or not g.choosing and peaceful(g) else 'b'
                g.key(k)
                keys.append(k)

    town = 12
    home = g.cols[town][:2]
    c = g.colony(town)

    def visit():
        if g.sel != 255: press('enter')
        while g.cur != home:
            dx, dy = ((a > b) - (a < b) for a, b in zip(home, g.cur))
            press(name[mv.DIRS.index((dx, dy))])
        press('enter')

    def choose(i):
        while g.csel != i: press('space')

    def field(i, job):
        choose(i)
        free = g.free(town)
        n, d = max((c.field_yield(d, job, c.spec(i)), d) for d in range(8) if c.r[ec.R_FIELD + d] in (ec.NOBODY, i) and free(d) and not (c.claimed(d) and c.r[ec.R_FIELD + d] != i))
        for _ in range(10):
            if c.r[ec.R_FIELD + d] == i and c.job(i) == job: return
            press(name[d])

    def indoors(i, job):
        choose(i)
        for _ in range(12):
            if c.job(i) == job: return
            press('t')

    for at in (12, 13, 14):
        i = next(i for i, u in enumerate(g.units) if u[2] == 1 and u[3] == 0 and u[:2] == g.cols[at][:2])
        for _ in range(40):
            if g.units[i][3] != 0: break
            for _ in range(40):
                if g.sel == i or not g.moves[i]: break
                press('space')
            if not g.moves[i]:
                press('t')
                continue
            if g.units[i][:2] == home:
                press('b')
                visit()
                for j in range(c.pop()): field(j, ec.FARMER)            # (or they starve)
                press('enter')
                break
            x, y = g.units[i][:2]
            seen, todo = {(x, y): None}, [(x, y)]       # the way there over land
            for a in todo:
                for d, (dx, dy) in enumerate(mv.DIRS):
                    to = a[0] + dx, a[1] + dy
                    if to not in seen and not g.land.is_water(*to) and not g.blocked_for(0, *to) and 1 <= to[0] <= 56 and 1 <= to[1] <= 70:
                        seen[to] = d if seen[a] is None else seen[a]
                        todo.append(to)
            press(name[seen[tuple(home)]])
    visit()
    field(3, ec.FURS)
    field(1, ec.LUMBERJACK)
    press('enter', *['t'] * 14)
    visit()
    indoors(1, ec.CARPENTER)
    for _ in range(60):
        if c.r[ec.R_ITEM] == ec.SCHOOL: break
        press('b')
    press('enter')
    lessons = 0
    while g.turn < most and (lessons < 2 or not any(c.spec(i) == ec.FURS and c.job(i) != ec.TEACHER for i in range(c.pop()))):
        press('t')
        expert = next((i for i in range(c.pop()) if c.spec(i) == ec.FURS), None)
        if c.has(ec.SCHOOL) and expert is not None and c.count(ec.TEACHER) == 0:
            visit()
            indoors(expert, ec.TEACHER)
            press('enter')
        if c.stock(ec.LUMBER) < 6 and not c.has(ec.SCHOOL) and c.job(1) == ec.CARPENTER or c.stock(ec.LUMBER) > 60 and c.job(1) == ec.LUMBERJACK:
            visit()
            indoors(1, ec.CARPENTER) if c.job(1) == ec.LUMBERJACK else field(1, ec.LUMBERJACK)
            press('enter')
        if c.has(ec.SCHOOL): lessons = sum(e[1] == 'taught' for e in news if e[0] > next(e[0] for e in news if e[1] == 'built'))
    visit()
    pupil = next(i for i in range(c.pop()) if c.spec(i) == ec.FURS and c.job(i) != ec.TEACHER)
    choose(pupil)
    press('p', 'p')
    forgot = c.spec(pupil)
    press('o')
    left = c.pop()
    indoors(next(i for i in range(c.pop()) if c.job(i) == ec.TEACHER), ec.DISTILLER)
    press('enter', 't')
    print(f'  the school: {news}; he forgot his trade: {forgot == ec.NO_SPECIALTY}; left in the town: {left}; {[(c.job(i), c.spec(i)) for i in range(c.pop())]}, turn {g.turn}')
    return keys


def missions_session():
    """The keys of a game with missionaries: the soldiers of three towns settle in one and build a church; one after another leaves the town as a missionary, for the nearest villages, to found a mission, to
    ask for a war, or to denounce the mission of another power.  Meanwhile the natives ask for things: they get them every other time.  How many turns it waits first is tried here"""
    import tribes
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    ec, town = economy, 12

    def play(wait, before=0):
        g, keys, said, given = new_game(), [], [], [0]
        c, home = g.colony(town), g.cols[town][:2]

        def press(*ks, settle=True):
            for k in ks:
                g.key(k)
                keys.append(k)
                assert len(keys) < 1200, 'the session is stuck: ' + ' '.join(keys[-20:])
                while settle and (g.asked or g.choosing or g.talk or g.claim or g.rumor or g.fight or g.visit or g.plea):
                    if g.plea and not g.asked and not g.choosing:
                        said.append((g.turn, g.plea) + ((g.wish['say'],) if g.plea in (tribes.SAID, tribes.HERESY, tribes.SPIES) else ()))
                        given[0] ^= 1
                        if g.plea in (tribes.GOODS, tribes.BEG) and given[0]:
                            g.key('x')
                            keys.append('x')
                    k = 'enter' if g.asked else 'b'
                    g.key(k)
                    keys.append(k)

        def visit():
            while g.sel != 255: press('enter')
            while g.cur != home: press(name[mv.DIRS.index(tuple((a > b) - (a < b) for a, b in zip(home, g.cur)))])
            press('enter')

        def set_to(i, job):
            while g.csel != i: press('space')
            for _ in range(12):
                if c.job(i) == job: return
                if job in (ec.FARMER, ec.LUMBERJACK):
                    free = g.free(town)
                    n, d = max((c.field_yield(d, job, c.spec(i)), d) for d in range(8) if c.r[ec.R_FIELD + d] in (ec.NOBODY, i) and free(d) and not (c.claimed(d) and c.r[ec.R_FIELD + d] != i))
                    press(name[d])
                else: press('t')

        def walk(i, there):
            """True when he stands where there() says"""
            for _ in range(60):
                if g.units[i][3] != 0: return False
                x, y = g.units[i][:2]
                if there(x, y): return True
                seen, todo, way = {(x, y): None}, [(x, y)], None
                for a in todo:
                    if there(*a):
                        way = seen[a]
                        break
                    for d, (dx, dy) in enumerate(mv.DIRS):
                        to = a[0] + dx, a[1] + dy
                        if to not in seen and not g.land.is_water(*to) and not g.blocked_for(0, *to) and 1 <= to[0] <= 56 and 1 <= to[1] <= 70:
                            seen[to] = d if seen[a] is None else seen[a]
                            todo.append(to)
                if way is None: return False
                for _ in range(40):
                    if g.sel == i or not g.moves[i]: break
                    press('space')
                press(name[way] if g.moves[i] and g.sel == i else 't')
            return False

        press(*['t'] * before)
        for at in (12, 13, 14, 15, 11):
            i = next((i for i, u in enumerate(g.units) if u[2] == 1 and u[3] == 0 and u[:2] == g.cols[at][:2]), None)
            if i is None or not walk(i, lambda x, y: [x, y] == home): continue
            for _ in range(40):
                if g.sel == i: break
                press('space' if g.moves[i] else 't')
            press('b')
            visit()
            for j in range(c.pop()): set_to(j, ec.FARMER)
            press('enter')
        if c.pop() < 5: return
        visit()
        set_to(1, ec.LUMBERJACK)
        set_to(2, ec.CARPENTER)
        for _ in range(60):
            if c.r[ec.R_ITEM] == ec.CHURCH: break
            press('b')
        press('enter')
        for _ in range(90):
            if c.has(ec.CHURCH) or g.cols[town][2] != 0: break
            press('t')
        if not c.has(ec.CHURCH) or g.cols[town][2] != 0: return
        press(*['t'] * wait)
        for call, line in enumerate((0, 1, 0, 0)):        # found, incite, denounce twice
            if g.cols[town][2] != 0 or c.pop() < 2: break
            visit()
            while g.csel != c.pop() - 1: press('space')
            press('o', 'enter')
            i = next((i for i in range(len(g.units) - 1, -1, -1) if g.units[i][:4] == [*home, 0, 0]), None)
            if i is None: return
            if not g.moves[i]: press('t')
            for _ in range(60):
                if g.sel == i: break
                press('space')
            for _ in range(6):
                if g.units[i][2] == 3: break
                press('g')
            if g.units[i][2] != 3: return
            foreign = [v for v in g.village if v['mission'] & 15 in (1, 2, 3)]
            goals = sorted((v for v in (foreign if call > 1 else g.village) if v['x'] != 255 and (call or v['mission'] == 255)), key=lambda v: max(abs(v['x'] - home[0]), abs(v['y'] - home[1])))
            for v in goals[:4]:
                if g.units[i][3] != 0: break
                if not walk(i, lambda x, y: max(abs(x - v['x']), abs(y - v['y'])) == 1): continue
                if not g.moves[i]: press('t')
                if g.units[i][3] != 0 or not g.moves[i]: break
                for _ in range(60):
                    if g.sel == i: break
                    press('space')
                press(name[mv.DIRS.index((v['x'] - g.units[i][0], v['y'] - g.units[i][1]))], settle=False)
                if g.plea != tribes.MISSIONS: break
                said.append((g.turn, 'at', v['mission']))
                press(*['x'] * line, 'b', settle=False)
                for foe in range(3):
                    if g.plea != tribes.WHOM: break
                    press(*['x'] * foe, 'b', settle=False)
                    if g.plea == tribes.SAID and foe < 2:
                        said.append((g.turn, g.plea, g.wish['say']))
                        break
                while g.plea or g.visit:
                    said.append((g.turn, g.plea, g.wish['say'] if g.plea == tribes.SAID else ''))
                    press('b', settle=False)
                break
        press(*['t'] * 6)
        return keys, said, g

    best = None
    for before, wait in ((b, w) for b in range(8) for w in range(0, 60, 6)):
        if best and not wait: break
        got = play(wait, before)
        if got and (best is None or len({x[1:] for x in got[1]}) > len({x[1:] for x in best[1]})): best = got
    keys, said, g = best
    print(f'  the natives and missionaries: {said}; missions {[v["mission"] for v in g.village if v["mission"] != 255]}, at war {g.foe}, turn {g.turn}')
    return keys


def start_session(first=NEW):
    """The keys of a game from the title on: a new game as the French.  The random numbers depend on how long the title was up, so the machine is asked first.  The ship sails west, the soldier and the
    pioneer land and found a town each, somebody works, the ship goes home; and the other powers arrive"""
    g, keys, name = fresh_game(first), [], {v: n for n, v in game_ref.KEY_DIR.items()}

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)

    def settle():
        while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit:
            if not g.asked and not g.choosing and peaceful(g): press('x')
            press('enter' if g.asked else 'b')

    for k in first:
        if k != 'pause': g.key(k)
        keys.append(k)
    ship = next(i for i, u in enumerate(g.units) if u[3] == 0 and u[2] in game_ref.mv.SHIPS)
    crew = [i for i, b in enumerate(g.board) if b == ship + 1]
    start = tuple(g.units[ship][:2])
    for _ in range(80):
        settle()
        if sum(c[2] == 0 for c in g.cols) == 2: break
        if g.sel == 255: press('t'); continue
        i = g.sel
        u = g.units[i]
        if i == ship:
            if not any(g.board[j] == ship + 1 for j in crew):
                press('space')
                if g.sel == ship: press('t')
                continue
            ways = ['a', 'q', 'z', 'w', 'x']
            to = next((k for k in ways if g.world.can_enter(u[2], u[0] + game_ref.mv.DIRS[game_ref.KEY_DIR[k]][0], u[1] + game_ref.mv.DIRS[game_ref.KEY_DIR[k]][1])), 'space')
            shore = any(not g.land.is_water(u[0] + dx, u[1] + dy) for dx, dy in game_ref.mv.DIRS)
            press('space' if shore else to)
            if shore and g.sel == ship: press('t')
        elif g.can_found(i) and not any(max(abs(c[0] - u[0]), abs(c[1] - u[1])) < 2 for c in g.cols):
            press(*(('o', 'b') if u[2] == 2 else ('b',)))
        else:
            ashore = [k for k, d in game_ref.KEY_DIR.items() if (at := (u[0] + game_ref.mv.DIRS[d][0], u[1] + game_ref.mv.DIRS[d][1])) and not g.land.is_water(*at) and not g.blocked_for(0, *at) and g.village_beside(i, d) is None
                      and not any((c[0], c[1]) == at for c in g.cols)]
            press(ashore[len(g.cols) % len(ashore)] if ashore and g.moves[i] else 'space' if g.moves[ship] else 't')
            if g.sel == i and not g.moves[i]: press('space')
    for _ in range(22):
        settle()
        press('t')
    settle()
    keys.insert(0, 'new')
    print(f'  waited {g.waited} frames; the ship from {start} to {tuple(g.units[ship][:2])}; turn {g.turn}; towns {g.cols}, names {g.town_name}')
    return keys


def frames_at_title(sna, bank5):
    at = symbols()['_waited']
    return int.from_bytes(bank5[at - 0x4000:][:2] if at < 0x8000 else sna[RAM_BASE + at:][:2], 'little')


def fresh_game(first=None):
    """at the title, with the random numbers the machine will have once NEW has been pressed"""
    with tempfile.TemporaryDirectory(prefix='colon_start_') as tmp:
        sna, bank5 = run_emulator(at_title(first or NEW), tmp, None, True)
    g = new_game()
    g.waited = frames_at_title(sna, bank5)
    g.title, g.rng = 1, g.rng ^ g.waited or 1
    return g


def orders_session():
    """The keys of a game with standing orders: soldiers go to a town and to a place, one is on sentry and sails, the ship follows a trade route of two ports and Europe, and sails to Europe by itself"""
    import orders as od
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}
    g, keys, did = new_game(), [], []

    def press(*ks):
        for k in ks:
            g.key(k)
            keys.append(k)

    def settle():
        while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit:
            if not g.asked and not g.choosing and peaceful(g): press('x')
            press('enter' if g.asked else 'b')

    def turns(n):
        for _ in range(n):
            press('t')
            settle()

    def select(i):
        for _ in range(80):
            if g.sel == i: return True
            press('space')
        return False

    def pick(*what):
        for w in what:
            press(*['x'] * (((w if g.orders in (od.EDIT, od.CARGO) else g.menu['list'].index(w)) - g.menu['pick']) % g.lines()), 'b')

    ship = 0
    ports = [k for k, c in enumerate(g.cols) if c[2] == 0 and g.land.coastal(*c[:2])]
    g.flood(*g.units[ship][:2], True, None)
    near = sorted(ports, key=lambda k: g.dist[g.cols[k][1] * mv.W + g.cols[k][0]])[:2]
    press('enter', 'o')                                 # the route: two ports and Europe
    pick(od.NEW, 1, near[0], 4, near[1], 7, od.EUROPE)
    for stop, out, load in ((0, (14, 15), (2, 4)), (1, (), (3, 4, 12)), (2, (2, 3, 4, 12), (14, 15))):
        for side, goods in enumerate((out, load)):
            if goods: pick(2 + 3 * stop + side, *goods, 16)
    press('enter', 'enter')
    if not select(ship): press('t'); settle(); select(ship)
    press('o')
    pick(od.DO_ROUTE, 0, 0)
    settle()
    soldiers = [i for i, u in enumerate(g.units) if u[3] == 0 and u[2] == 1 and not g.board[i]]
    for n, i in enumerate(soldiers[:6]):
        if not select(i): continue
        press('o')
        if n % 3 == 2: pick(od.DO_SENTRY)
        elif n % 3 == 0:
            pick(od.DO_TOWN)
            if len(g.menu['list']) > 1: pick(g.menu['list'][-2])
            else: pick(od.NONE)
        else:
            pick(od.DO_PLACE)
            press('d', 'x', 'd', 'b')
        did.append((n, tuple(g.units[i][:2]), g.flag[i]))
        settle()
    for _ in range(30):
        turns(1)
        did.append((g.turn, tuple(g.units[ship][:2]), g.order[ship], len(g.holds)))
    print(f'  the orders: {did}')
    return keys


def demands_session():
    """The keys of a game in which the other powers come with their demands and offers (tools/powers.py); from turn 60 on a soldier stands beside one of their towns.  The answers are chance: the best of some games"""
    import random, combat, powers
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}

    def play(seed):
        r, g, keys, said = random.Random(seed), new_game(), [], []

        def press(k):
            g.key(k)
            keys.append(k)

        def settle():
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.fight or g.visit or g.plea:
                if g.talk and not g.asked and not g.choosing:
                    no = g.talk != powers.DECLARED and r.random() < .25
                    said.append((g.talk, 'no' if no else 'yes'))
                    if no: press('x')
                press('enter' if g.asked else 'b')

        def step(i, there):
            """the first step of the way there; None when there is none"""
            here = tuple(g.units[i][:2])
            seen, todo = {here: 8}, [here]
            for a in todo:
                if there(*a): return seen[a]
                for d, (dx, dy) in enumerate(mv.DIRS):
                    to = a[0] + dx, a[1] + dy
                    if to not in seen and 1 <= to[0] <= 56 and 1 <= to[1] <= 70 and not g.land.is_water(*to) and not g.blocked_for(0, *to):
                        seen[to] = d if a == here else seen[a]
                        todo.append(to)

        while len(keys) < 380 and g.turn < 170 and not g.rebellion:
            might = [sum(combat.ATT[u[2]] for u in g.units if u[3] == n and u[2] < 13 and combat.ATT[u[2]] > 1) for n in range(4)]
            by_them = lambda x, y: g.town_at(x, y) is None and any(0 < c[2] < 4 and might[c[2]] > might[0] and max(abs(c[0] - x), abs(c[1] - y)) == 1 for c in g.cols)
            i = next((i for i, u in enumerate(g.units) if u[3] == 0 and u[2] == 1 and u[0] < 58 and not g.board[i] and step(i, by_them) is not None), None)
            if g.turn > 40 and i is not None and not any(t == powers.SIEGE for t, _ in said):
                for _ in range(20):
                    if g.sel == i or g.sel == 255 or not g.moves[i]: break
                    press('space')
                    settle()
                if g.sel == i and g.moves[i]:
                    d = step(i, by_them)
                    if d is not None and d < 8:
                        press(name[d])
                        settle()
            press('t')
            settle()
        return len({t for t, _ in said}) + 2 * any(x == (powers.SIEGE, 'yes') for x in said), -len(keys), keys, said

    n, _, keys, said = max(play(seed) for seed in range(16))
    print(f'  what the powers came with: {said}; {len(keys)} keys')
    return keys


def sight_session(mayors=False):
    """The keys of a game that explores: its ship waits in Europe until a scout stands on the docks (chance: some games are tried here), and takes him along the coast, from village to village, till a chief tells of the lands around.
    How many turns it waits first is tried here, since what a chief says is chance.
    With `mayors` they go to the towns of the other powers instead, talk to a mayor about everything, look into the town and read the Foreign Affairs report"""
    import sight
    mv, name = game_ref.mv, {v: n for n, v in game_ref.KEY_DIR.items()}

    def docks(seed):
        """the ship goes to Europe at once; the answers to questions are chance"""
        import random
        r, g, keys = random.Random(seed), new_game(), []

        def press(k):
            g.key(k)
            keys.append(k)
        while g.sel != 0: press('space')
        press('b')
        while g.turn < 90 and g.units[0][3] == 0:
            press('t')
            while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea:
                if r.random() < .5: press('x')
                press('b')
            if g.units[0][0] == game_ref.europe.IN_PORT and any(u[2] == 5 and u[3] == 0 and u[0] == game_ref.europe.IN_PORT for u in g.units): return keys


    def play(wait, first):
        g, keys, told = new_game(), [], []
        see = g.see
        g.see = lambda x, y, r, what: (told.append((x, y)) if r == sight.TALES else None, see(x, y, r, what))[1]

        def press(*ks):
            for k in ks:
                g.key(k)
                keys.append(k)
                while g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight:
                    k = 'enter' if g.asked else ('b' if g.sail_pick else 'x') if g.sailing else 'x' if not g.choosing and peaceful(g) else 'b'          # (the ship stays in these waters)
                    g.key(k)
                    keys.append(k)

        def turn_until(done, most):
            for _ in range(most):
                if done(): return True
                press('t')
            return done()

        def select(i):
            for _ in range(80):
                if g.sel == i: return True
                press('space')
            return False

        press(*first)
        def sail(goal):
            for _ in range(60):
                here = tuple(g.units[ship][:2])
                if here[0] > 57: return                 # (sunk, or in Europe)
                if goal(*here): return True
                seen, todo, way = {here: None}, [here], None
                for a in todo:
                    if goal(*a):
                        way = seen[a]
                        break
                    for d, (dx, dy) in enumerate(mv.DIRS):
                        to = a[0] + dx, a[1] + dy
                        if to not in seen and 1 <= to[0] <= 56 and 1 <= to[1] <= 70 and g.world.can_enter(13, *to) and not g.blocked_for(0, *to):
                            seen[to] = d if seen[a] is None else seen[a]
                            todo.append(to)
                if way is None: return False
                if not g.moves[ship]: press('t')
                elif select(ship): press(name[way])
                else: return None
            return None

        ship, before = 0, sum(map(int.bit_count, g.seen))
        press(*['t'] * wait)
        scouts = lambda: [i for i, u in enumerate(g.units) if u[2] == 5 and u[3] == 0]
        if not turn_until(lambda: scouts() and g.units[ship][0] == game_ref.europe.IN_PORT, 90): return
        for _ in range(6):                              # (others may stand before him: they are put ashore in a town)
            press('s', 't', 'enter')
            if not turn_until(lambda: g.units[ship][0] < 58, 8): return
            scout = scouts()[0]
            if g.board[scout] == ship + 1: break
            if not sail(lambda x, y: any(c[2] == 0 and c[:2] == [x, y] for c in g.cols)): return
            if not sail(lambda x, y: (g.terrain[y * 58 + x] & 31) == 26) or not select(ship) or not g.can_sail(ship): return
            press('b')
            if not turn_until(lambda: g.units[ship][0] == game_ref.europe.IN_PORT, 8): return
        else: return
        def call_on(them):
            """a visit a turn: (line at the gates, line with the mayor); True when the town has been looked into"""
            said, looked = [], False
            for gates, line in ((0, 0), (0, 1), (0, 2), (0, 3), (0, 3), (1, 0), (1, 0), (1, 0)):
                if g.units[scout][3] != 0 or looked: break
                if not g.moves[scout]: press('t')
                if g.units[scout][3] != 0 or not select(scout): break
                press(them)
                if g.envoy != 1: break
                press(*['x'] * gates, 'b')
                if g.open is not None:
                    looked = True
                    press('enter')
                    break
                while g.talk: press('b')
                if g.envoy == 3: press(*['x'] * line, 'b')
                if g.envoy == 4 and 4 not in said: press('x', 'x')     # (a tribe, and the next time a power)
                while g.envoy:
                    said.append((g.envoy, g.env['say']) if g.envoy == 7 else g.envoy)
                    press('b')
            if looked and len(said) > 3:
                press('l', 'g')
                told.append(said)
                press('b')
            return looked

        towns = [dict(x=c[0], y=c[1]) for c in g.cols if 0 < c[2] < 4 and g.land.coastal(*c[:2])]
        for v in sorted(towns if mayors else g.village, key=lambda v: max(abs(v['x'] - g.units[ship][0]), abs(v['y'] - g.units[ship][1])))[:8]:
            goal = lambda x, y: max(abs(x - v['x']), abs(y - v['y'])) == 1
            if sail(goal) is None: return
            if not goal(*g.units[ship][:2]): continue
            if not g.moves[scout]: press('t')
            if not select(scout): return
            if g.board[scout] != ship + 1: return       # (he was put ashore, or lost)
            step = name[mv.DIRS.index((v['x'] - g.units[scout][0], v['y'] - g.units[scout][1]))]
            if mayors:
                if call_on(step) or g.units[scout][3] != 0: break
                continue
            press(step)
            if not g.visit: return
            press('b')
            while g.visit: press('b')
            if told or g.units[scout][3] != 0: break
        if told:
            press('t', 'enter', *['w'] * 3, *['a'] * 4)
            print(f'  {"the mayor and we" if mayors else "tales told at"} {told}, turn {g.turn}; {before} squares seen at first, {sum(map(int.bit_count, g.seen))} at the end; waited {wait} turns')
            return keys
    return next(k for first in filter(None, map(docks, range(40))) for k in (play(wait, first) for wait in range(3)) if k)


def main(keys):
    new = keys[:1] == ['new']
    ref, log = fresh_game(keys[1:keys.index('pause') + 1] if 'pause' in keys else None) if new else new_game(), []
    keys, commands = [], keys[new:]                     # (the keys that give the commands)
    for k in commands:
        before = ref.turn
        if k in ('pause', 'off'): keys.append(k)
        if k == 'pause': continue
        if k == 'off':
            ref = switch_off(ref)
            continue
        keys += ['ENTER'] * ref.cuts_shown()                 # (the woodcuts)
        if k == 'far':                                  # a look at the map from farther away, and under its forests: nothing changes
            if not ref.busy() and ref.aim == 255: keys += ['x', 'x', 'x', 'z', 'RIGHT', 'caps+1', 'h', 'caps+1']
            continue
        keys += ['b', 'ENTER'] if k == '$' else [ref.keyboard(k)]         # (Buy is a dialog)
        ref.key(k)
        if ref.turn != before:
            log += [(before, *e) for e in ref.events]
    sym = symbols()
    with tempfile.TemporaryDirectory(prefix='colon_game_') as tmp:
        card = make_card(tmp) if any(ref.slots) else None
        while 'off' in keys:
            run_emulator(keys[:keys.index('off')], tmp, card)
            keys, new = keys[keys.index('off') + 1:], True
        sna, bank5 = run_emulator(keys, tmp, card, new)
    assert not hasattr(ref, 'waited') or ref.waited == frames_at_title(sna, bank5), 'the title was up for another time than before'
    # $8000-$BFFF is bank 2 (in ram.bin at 0x40000 + address); $4000-$7FFF is bank 5, which the snapshot keeps in its own member: the variables are in bank 5
    def mem(addr, n=1):
        if addr >> 16 == 10:                    # (bank 5's data: page 10)
            return bank5[addr & 0x3FFF: (addr & 0x3FFF) + n]
        if addr > 0xFFFF:                       # in a code bank: the map gives its first 8 KB page and the address in $C000-$FFFF
            at = RAM_BASE + (addr >> 16) * 8192 + (addr & 0x3FFF)
            return sna[at: at + n]
        if 0x4000 <= addr < 0x8000:
            return bank5[addr - 0x4000: addr - 0x4000 + n]
        return sna[RAM_BASE + addr: RAM_BASE + addr + n]
    nu = mem(sym['_nu'])[0]
    assert nu > 0 and (new or mem(sym['_nc'])[0] >= 38), f'snapshot does not look like the game (nu = {nu}): wrong address mapping?'
    if nu != len(ref.units):
        print(f'number of units: game {nu}, reference {len(ref.units)}')
    got = dict(turn=int.from_bytes(mem(sym['_turn'], 2), 'little'), sel=mem(sym['_sel'])[0])
    bad = []
    if got['turn'] != ref.turn:
        bad.append(f"turn: game {got['turn']}, reference {ref.turn}")
    seen = int.from_bytes(mem(sym['_cuts_seen'], 2), 'little')
    if seen != ref.cuts: bad.append(f'woodcuts seen: game {seen:#x}, reference {ref.cuts:#x}')
    print(f'  (woodcuts seen: {ref.cuts:#x})')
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
    calls = mem(int(re.search(r'^calls\s*= \$([0-9A-F]+)', MAP.read_text(), re.M)[1], 16), 72)                       # banked_call's stack: three bytes a call, the last of them a page, so never 0 where one has been
    deep = max((i + 1 for i in range(24) if calls[3 * i + 2]), default=0)
    print(f'  __banked calls inside one another: {deep} at most, of 24')
    if not 0 < deep < 20:
        bad.append(f'__banked calls went {deep} deep: there is room for 24 (MOST_CALLS in plat_zxn.asm)')
    page = int(re.search(r'REC_PAGE (\d+)', (DATA / 'econ.h').read_text()).group(1))          # the colonies' records, in their own 8 KB page
    recs = sna[RAM_BASE + page * 8192: RAM_BASE + (page + 1) * 8192]
    for i, r in enumerate(ref.recs):
        g = recs[i * economy.SIZE:(i + 1) * economy.SIZE]
        if g != bytes(r):
            bad.append(f'colony {i} record: (byte, game, reference) {[(k, g[k], r[k]) for k in range(economy.SIZE) if g[k] != r[k]]}')
    num = lambda n, size, count=1: [int.from_bytes(mem(sym['_' + n] + size * i, size), 'little', signed=n in ('drift', 'sold', 'income', 'base', 'crosses', 'need', 'v_anger', 't_anger', 't_calm', 't_drift', 't_horses')) for i in range(count)]
    holds = list(zip(*(num('hold_' + n, 1, num('nhold', 1)[0]) for n in ('ship', 'good', 'tons'))))
    for what, g, r in [(n, num(n, size, 16), getattr(ref, n)) for n, size in (('price', 1), ('drift', 2), ('sold', 4), ('income', 4), ('base', 2))] + [('holds', holds, [tuple(h) for h in ref.holds])] + [
            (n, num(n, size), [getattr(ref, n)]) for n, size in (('gold', 4), ('liberty', 2), ('next_father', 1), ('choosing', 1), ('boycott', 2), ('crosses', 2), ('need', 2), ('tax', 1), ('rebels', 1), ('recruits', 1), ('artillery', 1))] + [
            ('recruit', num('recruit', 1, 3), ref.recruit), ('specialties', num('uspec', 1, min(nu, len(ref.units))), ref.spec[:nu])]:
        if g != r:
            bad.append(f'{what}: game {g}, reference {r}')
    for n in ('flags', 'size', 'mission', 'growth', 'refused', 'sold', 'bought', 'anger'):
        if num('v_' + n, 2 if n == 'anger' else 1, len(ref.village)) != [v[n] for v in ref.village]:
            bad.append(f"villages' {n}: game {num('v_' + n, 2 if n == 'anger' else 1, len(ref.village))}, reference {[v[n] for v in ref.village]}")
    tribes = [num('t_' + n, 2, 8) for n in ('anger', 'calm', 'horses')] + [[n & 1 for n in num('t_met', 1, 8)], num('t_drift', 2, 128)]
    if [n >> 1 for n in num('t_met', 1, 8)] != ref.sold_land: bad.append(f'land sold: {num("t_met", 1, 8)}, reference {ref.sold_land}')
    if tribes != [[t[n] for t in ref.tribe] for n in ('anger', 'calm', 'horses', 'met')] + [[d for t in ref.tribe for d in t['drift']]]:
        bad.append(f'tribes (anger, calm, horses, met, drift): game {tribes}, reference {ref.tribe}')
    for n, got, want in (('type', num('utype', 1, len(ref.units)), [u[2] for u in ref.units]), ('nation', num('unation', 1, len(ref.units)), [u[3] for u in ref.units]),
                         ('flags', num('uflag', 1, len(ref.units)), ref.flag), ('fight', num('fight', 1), [ref.fight]), ('pacts', num('pact', 1, 6), ref.pact), ('crown', num('crown', 1, 5), ref.crown), ('truces', num('pact_until', 2, 6), ref.until), ('talk', num('talk', 1), [ref.talk]), ('pilgrims', num('pilgrims', 2, 4)[1:], ref.pilgrims[1:]), ('purses', num('purse', 2, 4)[1:], ref.purse[1:]), ('jobs', num('uwork', 1, len(ref.units)), ref.work),
                         ('saved games', num('slot_turn', 2, SLOTS) if any(ref.slots) else [], [s[0] if s else 0 for s in ref.slots] if any(ref.slots) else []), ('terrain', list(mem(sym['_terrain_map'], 4176)), list(ref.land.t)), ('prime resources', list(mem(sym['_resource_map'], 2088)), list(ref.land.res)), ('regions', list(sna[RAM_BASE + 64 * 8192:][:4176]), list(ref.region)), ('under the forest', list(sna[RAM_BASE + 64 * 8192 + 4176:][:2088]), list(ref.land.cleared)),
                         ('open sea', list(mem(sym['_ocean_bits'], 522)), list(ref.land.ocean)), ('villages', list(zip(num('wx', 1, len(ref.vils)), num('wy', 1, len(ref.vils)), num('wpic', 1, len(ref.vils)), num('wflag', 1, len(ref.vils)))), [((255, 255) if ref.village[n]['x'] == 255 else tuple(v[:2])) + tuple(v[2:]) for n, v in enumerate(ref.vils)]), ('tribes', num('wtribe', 1, len(ref.vils)), [v['tribe'] for v in ref.village]),
                         ('roads', list(mem(sym['_road_bits'], 522)), list(ref.land.road)), ('plowed land', list(mem(sym['_plow_bits'], 522)), list(ref.land.plow)), ('seen squares', list(mem(sym['_seen_bits'], 522)), list(ref.seen)), ('muskets', num('t_muskets', 2, 8), [t['muskets'] for t in ref.tribe]),
                         ('herds', num('t_herds', 2, 8), [t['herds'] for t in ref.tribe])):
        if got != want:
            bad.append(f"units', tribes' or map's {n}: (which, game, reference) {[(i, a, b) for i, (a, b) in enumerate(zip(got, want)) if a != b][:8]}")
    book = num('book', 1, 452)
    given = [(i, book[i], x, y) for i, (f, x, y) in enumerate(zip(ref.flag, num('uhx', 1, len(ref.flag)), num('uhy', 1, len(ref.flag)))) if f & 32]
    if given != [(i, ref.order[i], *ref.home[i]) for i, f in enumerate(ref.flag) if f & 32]: bad.append(f'orders: game {given}, reference {[(i, ref.order[i], *ref.home[i]) for i, f in enumerate(ref.flag) if f & 32]}')
    for n, route in enumerate(ref.routes):
        got = book[200 + n], book[212 + 4 * n:216 + 4 * n], *([book[260 + 2 * k] + 256 * book[261 + 2 * k] for k in range(h + 4 * n, h + 4 * n + 4)] for h in (0, 48))
        if (route['kind'] or got[0]) and got != (route['kind'], route['town'], route['out'], route['load']): bad.append(f'route {n}: game {got}, reference {route}')
    if num('visit', 1)[0] != ref.visit:
        bad.append(f"visit: game {num('visit', 1)[0]}, reference {ref.visit}")
    if num('rumor', 1)[0] != ref.rumor:
        bad.append(f"lost city: game {num('rumor', 1)[0]}, reference {ref.rumor}")
    if num('plea', 1)[0] != ref.plea or num('tribe_foe', 1, 9) != ref.foe + [ref.mad]:
        bad.append(f"the natives ask: game {num('plea', 1)[0]} {num('tribe_foe', 1, 9)}, reference {ref.plea} {ref.foe} {ref.mad}")
    if num('envoy', 1)[0] != ref.envoy:
        bad.append(f"envoy: game {num('envoy', 1)[0]}, reference {ref.envoy}")
    if num('barter', 1)[0] != ref.barter:
        bad.append(f"foreign trade: game {num('barter', 1)[0]}, reference {ref.barter}")
    if num('aid', 1, 7) != [ref.ally, ref.hirer] + ref.aid + [ref.plots]: bad.append(f"the ally: game {num('aid', 1, 7)}, reference {[ref.ally, ref.hirer] + ref.aid + [ref.plots]}")
    if num('cause', 1, 7) != [ref.rebellion, ref.going, ref.levy] + ref.force or num('burned', 1) != [ref.burned] or num('scoring', 1) != [ref.scoring]:
        bad.append(f"war: game {num('cause', 1, 7)}, reference {[ref.rebellion, ref.going, ref.levy] + ref.force}")
    if num('father_bits', 4)[0] != ref.fathers:
        bad.append(f"fathers: game {num('father_bits', 4)[0]:#x}, reference {ref.fathers:#x}")
    asked = (num('tax_rise', 1)[0], num('party_good', 1)[0], num('party_col', 1)[0])
    if (asked if asked[0] else None) != ref.asked:
        bad.append(f'the King asks: game {asked}, reference {ref.asked}')
    if mem(sym['_ev_count'])[0] != len([e for e in getattr(ref, 'events', []) if e[1] not in ('invasion', 'tories', 'seized')]):        # (those are told in a box)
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
    print(f'game state matches the reference: turn, selection, all {nu} units and all {nc} colonies, every byte of their records, the market, the docks, the holds, the villages and the tribes')
    print(f'  (gold {ref.gold}, tax {ref.tax}%, boycott {ref.boycott:#x}, fathers {[congress.NAMES[f] for f in range(25) if ref.has_father(f)]}, sold {[n for n in ref.sold if n]} tons, holds {ref.holds}, hired {ref.recruits})')
    mine = [k for k, c in enumerate(ref.cols) if c[2] == game_ref.PLAYER]
    print(f'  (England: {len(mine)} colonies, population {sum(ref.cols[k][3] for k in mine)}; in the whole game: {[(t, k, *e) for t, k, *e in log][:12]}{' ...' if len(log) > 12 else ''})')
    return 0


if __name__ == '__main__':
    keys = [k for a in sys.argv[1:] for k in [a.split(':')[0]] * int(a.split(':')[1] if ':' in a else 1)]
    sys.exit(main(moves_session() if keys == ['moves'] else economy_session() if keys == ['economy'] else europe_session() if keys == ['europe'] else natives_session() if keys == ['natives'] else war_session() if keys == ['war'] else king_session() if keys == ['king'] else buy_session() if keys == ['buy'] else leave_session() if keys == ['leave'] else last_session() if keys == ['last'] else cargo_session() if keys == ['cargo'] else pioneers_session() if keys == ['pioneers'] else powers_session() if keys == ['powers'] else disk_session() if keys == ['disk'] else land_session() if keys == ['land'] else merchants_session() if keys == ['merchants'] else cities_session() if keys == ['cities'] else revolution_session() if keys == ['revolution'] else school_session() if keys == ['school'] else ['far'] + sight_session() + ['far'] if keys == ['sight'] else demands_session() if keys == ['demands'] else orders_session() if keys == ['orders'] else start_session() if keys == ['start'] else start_session(CUSTOM) if keys == ['world'] else missions_session() if keys == ['missions'] else sight_session(mayors=True) if keys == ['envoy'] else pioneers_session(minuit=False) if keys == ['trespass'] else keys or answered(DEFAULT_KEYS)))
