"""The Amiga's tunes arranged for two AY-3-8912s (six square waves and two noises), a frame (1/50 second) at a time.
  python3 tools/music.py [tune...] [--wav DIR]    prints sizes; with --wav also writes each tune as the Amiga plays it (NAME_amiga.wav) and as the AYs will (NAME_ay.wav)
What each sample is (a pitch, a drum, a chord) and how loud it is as it goes on is measured from the sample itself.  Each of the four voices has a channel of its own, on the side where the
Amiga has it; the middle channels, one of each AY, have two more notes of a chord, or what is noise in a drum: its strike.  The rest of a drum is a low tone."""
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
CHORDS = {(3, 2): (44.9, 49.9, 53.8), (3, 3): (44.9, 48.9, 51.9), (4, 1): (52.9, 56.9, 73.7), (4, 2): (59.8, 63.8, 66.8)}      # recorded chords: what they are made of (their spectra, but for notes an octave apart), played at C-2
CHANNEL, MIDDLE = (0, 2, 5, 3), (1, 4)              # channels 0-2 are the first AY's A, B and C, 3-5 the second's: where the voices go (A is left, C right on the Next), and what is left
LOW, HIGH = 50, 600                                 # Hz: a drum's tone is between them, its noise above
STRIKE = 6                                          # softer noise than this is left out: what is left is the strike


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


class Drum:
    """a drum's sample as it is played at `period`: at every STEP bytes the pitch (MIDI) and strength of its tone, and the strength and middle (Hz) of its noise"""
    STEP, WINDOW = 160, 512

    def __init__(self, data, period):
        rate, w = CLOCK / period, [signed(b) for b in data]
        n = self.WINDOW
        hann = [.5 - .5 * math.cos(2 * math.pi * i / n) for i in range(n)]
        def power(seg, hz):
            c, p, q = 2 * math.cos(2 * math.pi * hz / rate), 0.0, 0.0
            for x in seg: p, q = x + c * p - q, p
            return max(0.0, p * p + q * q - c * p * q)
        self.parts = []
        for a in range(0, len(w), self.STEP):
            seg = [x * h for x, h in zip(w[a:a + n] + [0] * n, hann)] if a else [x * h for x, h in zip(w[:n // 2] + [0] * n, hann[n // 2:])]         # (the strike itself is at the beginning)
            if a:
                part = w[a:a + n]
            else:
                part = w[:n // 2]
            loud = math.sqrt(sum(x * x for x in part) / max(1, len(part)))
            bins = [(k * rate / n, power(seg, k * rate / n)) for k in range(1, n // 2)]
            total = sum(e for _, e in bins) or 1
            high = [(f, e) for f, e in bins if f >= HIGH]
            fine = max((LOW * 2 ** (k / 24) for k in range(int(24 * math.log2(HIGH / LOW)))), key=lambda f: power(seg, f))
            hiss = sum(e for _, e in high)
            self.parts.append((69 + 12 * math.log2(fine / 440), loud * math.sqrt(1 - hiss / total), loud * math.sqrt(hiss / total), sum(f * e for f, e in high) / hiss if hiss else HIGH))

    def at(self, at):
        return self.parts[min(int(at) // self.STEP, len(self.parts) - 1)]


@lru_cache(None)
def drum(n, s, period): return Drum(module(n)[0].samples[s][0], period)


@lru_cache(None)
def module(n):
    m = Module(HERE / f'build/unpacked/Col{n}.mod')
    return m, m.play(), [None] + [Voice(s) if s[0] else None for s in m.samples[1:]]


def arrange(n):
    """the tune as frames of (periods of the six channels; volumes; the middle channels' noise, its period or 0)"""
    m, frames, voices = module(n)
    drums, seen, struck = DRUMS.get(n, ()), [], {}
    for f in frames:                                # loudness and pitch of each voice in each frame
        row = []
        for v in f:
            if not v or not voices[v[0]] or not v[1]:
                row.append(None)
                continue
            s, period, volume, at = v
            if s in drums:
                if at >= voices[s].size:
                    row.append(None)
                    continue
                pitch, tone, hiss, middle = drum(n, s, period).at(at)
                row.append((s, pitch, volume * tone / 64, volume * hiss / 64, middle))
            else:
                row.append((s, voices[s].pitch + 12 * math.log2(428 / period), volume * voices[s].level(at) / 64, 0, 0))
        seen.append(row)
    top = sorted(x[2] for row in seen for x in row if x and x[2] and x[0] not in drums)
    top = top[len(top) * 95 // 100] if top else 1
    beat = max((x[2] for row in seen for x in row if x and x[0] in drums), default=1)
    def step(loud, ref, most):
        return min(15, most + 2 * math.log2(loud / ref)) if loud > 0 else 0         # (an AY volume step is about 3 dB: half the power)
    out, last = [], [0.0] * 6
    for row in seen:
        want, strikes = {}, []                      # channel: (volume, pitch)
        for k, x in enumerate(row):
            if not x:
                continue
            s, pitch, loud, hiss, middle = x
            if s in drums:
                want[CHANNEL[k]] = step(loud, beat, 14), pitch
                strikes.append((step(hiss, beat, 14), middle))
            else:
                want[CHANNEL[k]] = step(loud, top, 14), pitch
        for k, x in enumerate(row):
            if x and (n, x[0]) in CHORDS:
                notes, v = CHORDS[n, x[0]], step(x[2], top, 14 - 2 * math.log2(3) / 2)
                up = x[1] - voices[x[0]].pitch
                want[CHANNEL[k]] = v, notes[0] + up
                for c, note in zip([c for c in MIDDLE if c not in want], notes[1:]):
                    want[c] = v, note + up
        noise = [0, 0]
        for c, (v, middle) in zip(sorted(range(2), key=lambda c: not last[MIDDLE[c]]), sorted(strikes, reverse=True)):       # (a noise goes on where it is)
            if v >= STRIKE and MIDDLE[c] not in want:
                want[MIDDLE[c]] = v, None
                noise[c] = max(1, min(31, round(AY_CLOCK / 16 / (4 * middle))))
        periods, volumes = [None] * 6, [0] * 6
        for c in range(6):
            v, pitch = want.get(c, (0, None))
            if v < 1:
                last[c] = 0.0
                continue
            v = last[c] if abs(v - last[c]) < .75 and round(last[c]) else v        # a level that only wavers stays
            last[c] = v
            volumes[c] = max(1, min(15, round(v)))
            periods[c] = max(1, min(4095, round(AY_CLOCK / 16 / (440 * 2 ** ((pitch - 69) / 12))))) if pitch else 0
        out.append((tuple(periods), tuple(volumes), tuple(noise)))
    while out and not any(out[-1][1]):
        out.pop()
    return out


def tokens(frames, c):
    """channel c's stream, a piece for each thing it says"""
    out, volume, period, noise, still = [], 0, 0, 0, 0
    def rest(k):
        while k:
            out.append(bytes([0x7F + min(k, 64)]))
            k -= min(k, 64)
    for p, v, grit in frames:
        hiss, tone = (noise, period) if not v[c] else (grit[MIDDLE.index(c)] if c in MIDDLE else 0, p[c])          # (what a silent channel would play waits)
        if (v[c], tone, hiss) == (volume, period, noise):
            still += 1
            continue
        rest(still)
        still = 0
        out.append(bytes([v[c] | (tone != period) << 4 | (hiss != noise) << 5]) + (bytes([hiss]) if hiss != noise else b'') + (struct.pack('<H', tone) if tone != period else b''))
        volume, period, noise = v[c], tone, hiss
    rest(still)
    return out + [b'\xFF']


HEAD, AGAIN = 10, 0x40


def encode(frames, worth=4):
    """six streams one after the other, one for each channel, with the offsets of all but the first (from the start) before them.  A byte below $40: a frame with the volume in bits 0-3; bit 5:
    then comes the noise's period, 0: no noise on this channel; bit 4: then the tone's period, low byte first, 0: no tone.  $80 + n: n + 1 frames as they are.  $FF: the end.
    $40, n, offset: n of these from there (none of them a $40), and then on; only for what is longer than `worth`"""
    out, starts, known, runs = bytearray(HEAD), [], {}, []                # known: three pieces -> where in runs; runs: (piece, its offset), None where a $40 breaks them
    for c in range(6):
        starts.append(len(out))
        line, i = tokens(frames, c), 0
        while i < len(line):
            best, at = 0, 0
            for k in known.get(tuple(line[i:i + 3]), ()):
                n = 0
                while n < 255 and i + n < len(line) - 1 and k + n < len(runs) and runs[k + n] and runs[k + n][0] == line[i + n]:
                    n += 1
                if n > best:
                    best, at = n, k
            if best and sum(map(len, line[i:i + best])) > worth:
                out += struct.pack('<BBH', AGAIN, best, runs[at][1])
                runs.append(None)
                i += best
                continue
            runs.append((line[i], len(out)))
            out += line[i]
            i += 1
            if len(runs) > 2 and all(runs[-3:]):
                known.setdefault(tuple(r[0] for r in runs[-3:]), []).append(len(runs) - 3)
        runs.append(None)
    out[:HEAD] = struct.pack('<5H', *starts[1:])
    return bytes(out)


def decode(data):
    """back into frames, as target/zxn/player.asm does"""
    out = []
    for at in (HEAD, *struct.unpack('<5H', data[:HEAD])):
        rows, volume, period, noise, left, back = [], 0, 0, 0, 0, 0
        while data[at] != 0xFF:
            b = data[at]
            if b == AGAIN:
                left, back = data[at + 1], at + 4
                at = data[at + 2] | data[at + 3] << 8
                continue
            at += 1
            if b & 0x80:
                rows += [(volume, period, noise)] * (b - 0x7F)
            else:
                volume = b & 15
                if b & 32:
                    noise = data[at]
                    at += 1
                if b & 16:
                    period = data[at] | data[at + 1] << 8
                    at += 2
                rows.append((volume, period, noise))
            if left:
                left -= 1
                if not left:
                    at = back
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
    """the stream that packs best of those that are short enough: zx0 finds what comes again by itself"""
    frames, best = arrange(n), None
    for worth in (1 << 20, 60, 20, 4):
        data = encode(frames, worth)
        if len(data) <= BUFFER:
            small = pack(data, n)
            if not best or len(small) < len(best[1]):
                best = data, small
    assert best, f'Col{n} is {len(data)} bytes'
    return best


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
    sound, phase, dice, hiss, tick = [], [0.0] * 6, [1, 77], [1, 1], [0.0, 0.0]
    for p, v, g in frames:
        for _ in range(RATE // 50):
            x = 0
            for i in range(2):
                if g[i]:
                    tick[i] += AY_CLOCK / 16 / g[i] / RATE
                    while tick[i] >= 1:
                        tick[i] -= 1
                        dice[i] = dice[i] >> 1 ^ (0x12000 if dice[i] & 1 else 0)
                    x += level[v[MIDDLE[i]]] * (dice[i] & 1 or -1) * .5
            for i in range(6):
                if v[i] and p[i]:
                    phase[i] = (phase[i] + AY_CLOCK / 16 / p[i] / RATE) % 1
                    x += level[v[i]] * (1 if phase[i] < .5 else -1) * .5
            sound.append(x)
    return sound


if __name__ == '__main__':
    args = sys.argv[1:]
    to = Path(args.pop(args.index('--wav') + 1)) if '--wav' in args else None
    total = [0, 0]
    for n in [int(a) for a in args if a.isdigit()] or TUNES:
        frames, (data, small) = arrange(n), one(n)
        total = [total[0] + len(data), total[1] + len(small)]
        print(f'Col{n}: {len(frames) / 50:.1f} s, {len(data)} bytes, {len(small)} packed')
        if to:
            write(to / f'Col{n}_amiga.wav', amiga(n))
            write(to / f'Col{n}_ay.wav', ay(frames))
    print('all:', *total)
