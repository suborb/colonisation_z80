#!/usr/bin/env python3
"""The music.  Every tune's stream is what was arranged; the Amiga's moods and events choose what they should (src/music.c, built for this machine); in the emulator the player (target/zxn/player.asm) has got
to one and the same frame with all three voices, also after the game has read files from the card.
    python3 tools/music_check.py [--no-emulator]"""
import ctypes, re, sys, tempfile
from concurrent.futures import ProcessPoolExecutor
import game_check, music, play_check

DATA = play_check.DATA


def stream(n):
    """decode(encode()) is the arrangement, wherever a voice sounds"""
    frames, voices = music.arrange(n), None
    data = music.encode(frames)
    voices = music.decode(data)
    for c in range(3):
        assert len(voices[c]) == len(frames), f'Col{n}: voice {c} is {len(voices[c])} frames of {len(frames)}'
        for t, ((p, v, on, grit), (volume, period, noise)) in enumerate(zip(frames, voices[c])):
            assert volume == v[c] and (not volume or (period == (p[c] or period) and noise == (grit if on == c else 0))), f'Col{n}, frame {t}, voice {c}'
    assert len(data) <= music.BUFFER
    return voices


def table(name): return [int(x) for x in re.search(rf'{name}\[\] = {{ (.*?) }}', (DATA / 'music.h').read_text())[1].split(',')]


class Player:
    """music.c with the platform's tune_on under this program's control"""
    def __init__(self, lib):
        self.c = ctypes.CDLL(lib)
        self.where = {p << 13 | a: n for n, (p, a) in enumerate(zip(table('tune_page'), table('tune_at')))}
        self.val('music_on').value = 3
        self.val('title').value = 0
        self.c.start_game(); self.c.natives_start()

    def val(self, name, kind=ctypes.c_uint8): return kind.in_dll(self.c, name)

    def frame(self, face=255, cut=255): self.c.music_frame(face, cut)

    def last(self): return music.TUNES[self.where[(ctypes.c_int * 64).in_dll(self.c, 'tunes')[self.val('ntunes', ctypes.c_int).value - 1 & 63]]]

    def ends(self):
        """what comes when this one has ended (or None in ten seconds)"""
        self.val('tune_on').value = 0
        n = self.val('ntunes', ctypes.c_int).value
        for _ in range(500):
            self.frame()
            if self.val('ntunes', ctypes.c_int).value != n: return self.last()

    def tells(self, id):
        self.val('told_id').value = id
        self.frame()
        return self.val('tune_on').value


def choices(lib):
    p = Player(lib)
    names = re.search(r'enum \{ (T_\w+(?:, T_\w+)*)', (DATA / 'texts.h').read_text())[1].split(', ')
    T = {k[2:]: n for n, k in enumerate(names)}
    moods = {1: {6, 13, 10, 4}, 2: {22, 3, 25, 19, 24}, 3: {7, 20, 23}, 4: {26, 11, 16, 21}}
    peace, war = {6, 13, 10, 4, 22, 3, 25, 19, 24}, {7, 20, 23, 14, 26, 11, 16, 21, 5}
    p.frame()
    heard, was = [], None
    for _ in range(400):
        t = p.ends()
        assert t != was, f'Col{t} twice'
        heard.append(t); was = t
    assert set(heard) <= peace | war and peace <= set(heard), sorted(set(heard))
    assert .03 < sum(t in war for t in heard) / len(heard) < .25, 'marches in peace'
    def moody(what, act):
        for _ in range(12):
            act()
            assert p.val('tune_on').value != 1 or p.last() in what | ({4} if what == moods[2] else set()), (sorted(what), p.last())         # (Bonny Morn is lively enough to stay)
            if p.val('tune_on').value != 1: t = p.ends(); assert t in what, (sorted(what), t)
    for text, m in dict(HAVETREATY=4, PROVOKE=4, EUROPEWIN=4, LOOT2=2, SHIPSUNK=1, DECLARE=3, SUCCESSION=3).items(): moody(moods[m], lambda: p.tells(T[text]))
    for text, t in dict(LOSTCITY1=4, LOSTCITY2=24, LOSTCITY4=5, BURIAL3=22, SCREWED=8, RAIDWREAK=8, KINGFRIGATE=24).items(): moody({t}, lambda: p.tells(T[text]))
    for face, t in ((0, 17), (1, 17), (2, 12), (3, 12), (4, 5), (15, 5)): moody({t}, lambda: p.frame(face=face))
    for cut, t in ((2, 5), (3, 12), (4, 17), (5, 24)): moody({t}, lambda: p.frame(cut=cut))
    p.ends()
    assert p.tells(T['KINGWAR']) == 1 and p.ends() in moods[2], 'the tax only bends the next choice'
    p.val('music_on').value = 1
    p.ends()
    assert p.tells(T['RAIDWREAK']) == 1, 'event music is off'
    p.val('music_on').value = 2                     # events only: one tune for each, then silence
    assert p.ends() is None
    assert p.tells(T['LOSTCITY2']) == 1 and p.last() == 24 and p.ends() is None         # (nothing has to fade first)
    p.tells(T['DECLARE'])
    assert p.val('tune_on').value == 1 and p.last() in moods[3] and p.ends() is None
    p.val('music_on').value = 0
    assert p.tells(T['LOSTCITY2']) == 0 and p.ends() is None
    for line in range(2, 2 + len(music.NAMES)):     # Pick Music works all the same
        p.c.music_pick(line); p.frame()
        assert p.last() == music.TUNES[line - 2] and p.ends() is None
    p.c.music_pick(0); p.c.music_pick(1)
    assert p.val('music_on').value == 3 and p.ends()
    p.val('cause').value = 1                        # at war for independence
    heard = [p.ends() for _ in range(300)]
    assert .6 < sum(t in {7, 20, 23, 14} for t in heard) / 300 < .95, 'independence tunes in the war'
    return len(heard)


def emulated(tunes, saved):
    """the player's channels are at one and the same frame of a tune: at the title, or (from a card, by way of NextZXOS) long after the saved games have been looked at"""
    at = {k: v & 0x3FFF for k, v in ((m[1], int(m[2], 16)) for m in re.finditer(r'^(channels|tune)\s+= \$([0-9A-F]+) ; addr, local, , player_asm', game_check.MAP.read_text(), re.M))}
    with tempfile.TemporaryDirectory(prefix='colon_music_') as tmp:
        card = game_check.make_card(tmp) if saved else None
        ram, _ = game_check.run_emulator(['sym+g', 'enter', 'pause'] if saved else ['pause'], tmp, card, new=not saved)
    bank = ram[0x40000 + 0x4000:][:0x4000]                      # (the machine's 256 KB of ROM and the like come first)
    n = next((n for n in tunes if bank[at['tune']:].startswith(music.encode(music.arrange(n)))), None)
    assert n and (saved or n == 3), f'the tune in memory is {n}'
    data, state, frames = music.encode(music.arrange(n)), bank[at['channels']:], []
    for c, i in enumerate((4, data[0] | data[1] << 8, data[2] | data[3] << 8)):
        wait, lo, hi, volume, noise, plo, phi = state[7 * c:7 * c + 7]
        goal, t = (lo | hi << 8) - 0xC000 - at['tune'], 0
        while i < goal:                             # how many frames that is
            b = data[i]
            t += b - 0x7F if b & 0x80 else 1
            i += 1 if b & 0x80 else 1 + (b >> 5 & 1) + 2 * (b >> 4 & 1)
        frames.append(t - wait)
        assert i == goal and tunes[n][c][t - wait - 1] == (volume, plo | phi << 8, noise), f'voice {c} at frame {t - wait}'
    assert len(set(frames)) == 1 and frames[0] > 500, f'Col{n}: the voices are at frames {frames}'
    return n, frames[0]


def main():
    with ProcessPoolExecutor(4) as x, tempfile.TemporaryDirectory(prefix='colon_music_') as tmp:
        host = x.submit(choices, str(play_check.build(tmp)))
        tunes = dict(zip(music.TUNES, x.map(stream, music.TUNES)))
        print(f'{len(tunes)} tunes, {sum(len(v[0]) for v in tunes.values()) // 3000} minutes: the streams are what was arranged')
        host.result()
        print('the moods and the events choose the right tunes')
        if '--no-emulator' not in sys.argv:
            for n, t in x.map(emulated, [tunes] * 2, (False, True)): print(f'in the emulator the player is at frame {t} of Col{n}, with all three voices')


if __name__ == '__main__': main()
