"""The Amiga's tunes arranged for one AY-3-8912 (three square waves and a noise): four voices of sampled instruments become three channels, a frame (1/50 second) at a time.
  python3 tools/music.py [tune...] [--wav DIR]    prints sizes; with --wav also writes each tune as the Amiga plays it (NAME_amiga.wav) and as the AY will (NAME_ay.wav)
What each sample is (a pitch, a drum, a chord) and how loud it is as it goes on is measured from the sample itself.  The drums share one channel and use the noise; of the voices left the
loudest go on, with the highest (the tune) and the lowest (the bass) favoured, and a chord is played as a fast arpeggio, a note a frame."""
import math, struct, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path
import portraits
from modules import CLOCK, Module, signed

HERE = Path(__file__).resolve().parent.parent
AY_CLOCK = 1773400                                  # the Next's; a tone is this / 16 / its period
# Col%d.mod: the @PICKMUSIC, @PICKINDEPENDENCE, @PICKMILITARY and @PICKINDIAN names, and the pieces that events play
TUNES = [6, 13, 10, 22, 3, 25, 19, 24, 4, 20, 23, 14, 26, 11, 16, 21, 8, 5, 12, 7, 17, 30, 32]
DRUMS = {5: {2}, 7: {1, 2, 5}, 8: {2}, 11: {1, 2, 5}, 12: {2, 3}, 14: {1, 2}, 16: {2, 3}, 20: {2, 3}, 21: {1, 2, 5}, 23: {1, 2, 5}, 26: {1, 2, 5}}     # samples only ever played at one or two pitches
CHORDS = {(3, 2): (44.9, 49.9, 53.8, 56.9), (3, 3): (44.9, 48.9, 51.9, 56.9), (4, 1): (52.9, 56.9, 64.9, 68.8, 73.7), (4, 2): (59.8, 63.8, 66.8, 71.8)}      # recorded chords: what they are made of (their spectra), played at C-2


class Voice:
    """a sample, measured: `pitch` when played at C-2 as a MIDI note, and its loudness at every GRAIN bytes"""
    GRAIN, WINDOW = 64, 384

    def __init__(self, sample):
        data, self.loop, self.again, self.volume, _ = sample
        self.size, w = len(data), [signed(b) for b in data]
        total = [0]
        for x in w:
            total.append(total[-1] + x * x)
        def loud(a):
            lo, hi = max(0, a - self.GRAIN), min(self.size, max(0, a - self.GRAIN) + self.WINDOW)
            return math.sqrt((total[hi] - total[lo]) / max(1, hi - lo))
        self.loud = [loud(a) for a in range(0, self.size, self.GRAIN)] or [0]
        self.pitch = self.measure(w)

    @staticmethod
    def measure(w):
        a = min(len(w) // 4, 1500)
        n = min(1024, (len(w) - a) // 2)
        if n < 32:
            return 60
        seg = w[a:a + 2 * n]
        mean = sum(seg) / len(seg)
        seg = [x - mean for x in seg]
        e, r = sum(x * x for x in seg[:n]) or 1, []
        for lag in range(1, n):
            s = seg[lag:lag + n]
            r.append(sum(map(lambda p, q: p * q, seg, s)) / math.sqrt(e * (sum(q * q for q in s) or 1)))
        i = next((k for k, x in enumerate(r) if x <= 0), 0)
        k = next(k for k in range(max(i, 1), len(r) - 1) if r[k] >= .9 * max(r[i:]) and r[k - 1] <= r[k] >= r[k + 1])       # the first strong peak: one cycle
        y0, y1, y2 = r[k - 1:k + 2]
        lag = k + 1 + ((y0 - y2) / (2 * (y0 - 2 * y1 + y2)) if y0 - 2 * y1 + y2 else 0)
        return 69 + 12 * math.log2(CLOCK / 428 / lag / 440)

    def level(self, at):
        if at >= self.size:
            if not self.again:
                return 0
            at = self.loop + (at - self.loop) % self.again
        return self.loud[min(int(at) // self.GRAIN, len(self.loud) - 1)]


@lru_cache(None)
def module(n):
    m = Module(HERE / f'build/unpacked/Col{n}.mod')
    return m, m.play(), [None] + [Voice(s) if s[0] else None for s in m.samples[1:]]


def arrange(n):
    """the tune as frames of (periods of A, B, C; volumes; the channel with the noise or -1; the noise's period)"""
    m, frames, voices = module(n)
    drums, seen = DRUMS.get(n, ()), []
    for f in frames:                                # loudness and pitch of each voice in each frame
        row = []
        for v in f:
            if not v or not voices[v[0]] or not v[1]:
                row.append(None)
                continue
            s, period, volume, at = v
            row.append((s, voices[s].pitch + 12 * math.log2(428 / period), volume * voices[s].level(at) / 64, at))
        seen.append(row)
    top = sorted(x[2] for row in seen for x in row if x and x[2] and x[0] not in drums)
    top = top[len(top) * 95 // 100] if top else 1
    beat = max((x[2] for row in seen for x in row if x and x[0] in drums), default=1)
    def step(loud, ref, most):
        return most + 2 * math.log2(loud / ref) if loud > 0 else 0         # (an AY volume step is about 3 dB: half the power)
    out, holds, last = [], [None] * 3, [0.0] * 5
    for t, row in enumerate(seen):
        want = {}                                   # voice (4: the drums): (score, volume, pitch, sample)
        for k, x in enumerate(row):
            if not x:
                continue
            s, pitch, loud, at = x
            if s in drums:
                v = step(loud, beat, 13)
                if v >= 1 and (4 not in want or v > want[4][1]):
                    want[4] = v + 3, v, pitch, s, at
            else:
                v = min(15, step(loud, top, 14))
                if v >= 1:
                    want[k] = v, v, pitch, s, at
        tones = [k for k in want if k != 4]
        if len(want) > 3:
            high, low = max(tones, key=lambda k: want[k][2]), min(tones, key=lambda k: want[k][2])
            score = {k: want[k][0] + (4 if k == high else 0) + (2 if k == low else 0) + (2 if k in holds else 0) for k in want}
            for k in sorted(want, key=score.get)[:len(want) - 3]:
                del want[k]
        holds = [k if k in want else None for k in holds]
        for k in sorted(want):
            if k not in holds:
                holds[(1 if k == 4 and holds[1] is None else holds.index(None))] = k
        periods, volumes, noise, grit = [None] * 3, [0] * 3, -1, 0
        for c, k in enumerate(holds):
            if k is None:
                continue
            _, v, pitch, s, at = want[k]
            v = last[k] if abs(v - last[k]) < .75 and round(last[k]) else v        # a level that only wavers stays
            last[k] = v
            if (n, s) in CHORDS:
                notes = CHORDS[n, s]
                pitch += notes[t % len(notes)] - voices[s].pitch
            if k == 4:
                noise, grit = c, 14 if voices[s].size > 5000 else 7               # the long sample is the deep drum, the short one the high
                pitch = 45 if grit == 14 else 57
            volumes[c] = max(1, min(15, round(v)))
            hz = 440 * 2 ** ((pitch - 69) / 12)
            periods[c] = max(1, min(4095, round(AY_CLOCK / 16 / hz)))
        out.append((tuple(periods), tuple(volumes), noise, grit))
    while out and not any(out[-1][1]):
        out.pop()
    return out


def encode(frames):
    """three streams one after the other, for A, B and C, with the offsets of B and C (from the start) before them.  A byte below $80: a frame with the volume in bits 0-3; bit 5: then comes the
    noise's period, 0: no noise on this channel; bit 4: then the tone's period, low byte first.  $80 + n: n + 1 frames as they are.  $FF: the end"""
    streams = []
    for c in range(3):
        out, volume, period, noise, still = bytearray(), 0, 0, 0, 0
        def rest(k):
            while k:
                out.append(0x7F + min(k, 64))
                k -= min(k, 64)
        for p, v, on, grit in frames:
            hiss, tone = (noise, period) if not v[c] else (grit if on == c else 0, p[c] or period)          # (what a silent channel would play waits)
            if (v[c], tone, hiss) == (volume, period, noise):
                still += 1
                continue
            rest(still)
            still = 0
            out.append(v[c] | (tone != period) << 4 | (hiss != noise) << 5)
            if hiss != noise:
                out.append(hiss)
            if tone != period:
                out += struct.pack('<H', tone)
            volume, period, noise = v[c], tone, hiss
        rest(still)
        streams.append(bytes(out) + b'\xFF')
    return struct.pack('<HH', 4 + len(streams[0]), 4 + len(streams[0]) + len(streams[1])) + b''.join(streams)


def decode(data):
    """back into frames, as target/zxn/player.asm does"""
    out = []
    for at in (4, *struct.unpack('<HH', data[:4])):
        rows, volume, period, noise = [], 0, 0, 0
        while data[at] != 0xFF:
            b = data[at]
            at += 1
            if b & 0x80:
                rows += [(volume, period, noise)] * (b - 0x7F)
                continue
            volume = b & 15
            if b & 32:
                noise = data[at]
                at += 1
            if b & 16:
                period = data[at] | data[at + 1] << 8
                at += 2
            rows.append((volume, period, noise))
        out.append(rows)
    return out


# the menu's words for the first of TUNES (the Amiga's "Nightingale" is left out: it plays Smoky Tune's file)
NAMES = ('Smoky Tune', 'Cornwall', 'Shady Grove', "Fiddler's Dance", 'Jine the Cavalry', 'Joe Clark', 'Little Fiddle', 'Hornpipe', 'Bonny Morn', 'York Fusiliers', 'Road to Boston',
         'Independence Way', 'The Reveille', 'Successful Campaign', "Morelli's Lesson", 'To Arms', 'Indian Victory', 'Natives', 'Tenochtitlan')
# the background music (TABLE: hunk 65 +0 and +$AE, by way of the files in hunk 9 +$18A): 26 pieces, some more than once
PIECES = [6, 6, 13, 10, 6, 6, 4, 22, 3, 25, 19, 24, 7, 7, 20, 20, 23, 14, 26, 11, 16, 21, 5, 8, 12, 17]
BANKS, BUFFER = (3, 4), 15000                   # where the packed tunes are; how long one may be (the rest of bank 1 is the player's: target/zxn/player.asm)


def pack(data, n):
    with tempfile.TemporaryDirectory() as tmp:
        f = Path(tmp) / str(n)
        f.write_bytes(data)
        subprocess.run([portraits.zx0(), '-f', str(f), f'{f}.zx0'], check=True, capture_output=True)
        return Path(f'{f}.zx0').read_bytes()


def one(n):
    data = encode(arrange(n))
    assert len(data) <= BUFFER, f'Col{n} is {len(data)} bytes'
    return data, pack(data, n)


def make(out):
    """music_N.bin, music.inc and music.h (tune_page, tune_at, piece): the tunes, packed, for mkdata.py"""
    with ProcessPoolExecutor(6) as pool:
        packed = [p for _, p in pool.map(one, TUNES)]
    banks, where = [bytearray() for _ in BANKS], [None] * len(TUNES)
    for i in sorted(range(len(TUNES)), key=lambda i: -len(packed[i])):
        b = next((b for b in range(len(BANKS)) if len(banks[b]) + len(packed[i]) <= 16384), None)
        assert b is not None, 'the tunes do not fit in their banks'
        where[i] = 2 * BANKS[b] + (len(banks[b]) >> 13), len(banks[b]) & 8191
        banks[b] += packed[i]
    inc = '; made by tools/music.py\n'
    for n, b in zip(BANKS, banks):
        (out / f'music_{n}.bin').write_bytes(b)
        inc += f'        SECTION BANK_{n}\n        BINARY "build/zxn/data/music_{n}.bin"\n\n'
    (out / 'music.inc').write_text(inc)
    row = lambda x: ', '.join(map(str, x))
    names = {'SMOKY': 6, 'FIDDLERS': 22, 'JINE': 3, 'HORNPIPE': 24, 'BONNY': 4, 'VICTORY': 8, 'NATIVES': 5, 'TENOCHTITLAN': 12, 'INCAS': 17, 'SPANISH': 32, 'DUTCH': 30}
    (out / 'music.h').write_text('/* made by tools/music.py */\n' + ''.join(f'#define TUNE_{k} {TUNES.index(v)}\n' for k, v in names.items()) +
        f'static const uint8_t tune_page[] = {{ {row(w[0] for w in where)} }};\nstatic const uint16_t tune_at[] = {{ {row(w[1] for w in where)} }};\n'
        f'static const uint8_t piece[] = {{ {row(TUNES.index(p) for p in PIECES)} }};\n')
    (out / 'tune_names.h').write_text(f'/* made by tools/music.py */\n#define NAMED_TUNES {len(NAMES)}\nstatic const char *const tune_name[] = {{ ' + ', '.join(f'"{x}"' for x in NAMES) + ' };\n')
    return [len(b) for b in banks]


# ---- to listen: neither is what the game uses

RATE = 22050
def write(file, sound):
    peak = max(1e-9, max(map(abs, sound)))
    data = struct.pack(f'<{len(sound)}h', *(int(x * 30000 / peak) for x in sound))
    Path(file).write_bytes(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, RATE, RATE * 2, 2, 16) + b'data' + struct.pack('<I', len(data)) + data)


def amiga(n):
    m, frames, _ = module(n)
    sound = []
    for f in frames:
        mix = [0.0] * (RATE // 50)
        for v in f:
            if not v or not v[1]:
                continue
            data, loop, again = m.samples[v[0]][:3]
            step, at = CLOCK / v[1] / RATE, v[3]
            for i in range(len(mix)):
                k = int(at)
                if k >= len(data):
                    if not again:
                        break
                    k = loop + (k - loop) % again
                mix[i] += signed(data[k]) * v[2]
                at += step
        sound += mix
    return sound


def ay(frames):
    level = [0] + [2 ** ((v - 15) / 2) for v in range(1, 16)]
    sound, phase, dice, hiss, tick = [], [0.0] * 3, 1, 1, 0.0
    for p, v, c, g in frames:
        for _ in range(RATE // 50):
            tick += AY_CLOCK / 16 / max(1, g) / RATE
            while tick >= 1:
                tick -= 1
                dice = dice >> 1 ^ (0x12000 if dice & 1 else 0)
                hiss = dice & 1
            x = 0
            for i in range(3):
                if v[i]:
                    phase[i] = (phase[i] + AY_CLOCK / 16 / (p[i] or 1) / RATE) % 1
                    x += level[v[i]] * (1 if phase[i] < .5 and (i != c or hiss) else -1) * .5
            sound.append(x)
    return sound


if __name__ == '__main__':
    args = sys.argv[1:]
    to = Path(args.pop(args.index('--wav') + 1)) if '--wav' in args else None
    total = [0, 0]
    for n in [int(a) for a in args if a.isdigit()] or TUNES:
        frames = arrange(n)
        data = encode(frames)
        small = pack(data, n)
        total = [total[0] + len(data), total[1] + len(small)]
        print(f'Col{n}: {len(frames) / 50:.1f} s, {len(data)} bytes, {len(small)} packed')
        if to:
            write(to / f'Col{n}_amiga.wav', amiga(n))
            write(to / f'Col{n}_ay.wav', ay(frames))
    print('all:', *total)
