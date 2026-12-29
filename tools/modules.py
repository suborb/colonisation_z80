"""The Amiga's music: modules packed by The Player 4.1A (Col3.mod to Col32.mod, unpacked by rnc_all.py), read and played a frame at a time as its own player, Snd.bin, does.
A row is note * 2 + the sample's top bit, sample * 16 + effect, the effect's value, and how many empty rows follow (or, negative, how often the row comes again); $80 n offset
repeats n + 1 rows from elsewhere in the track data."""
import struct
from pathlib import Path

CLOCK = 3546895                 # a PAL Amiga's: a sample byte lasts period / CLOCK seconds
NONE = (0, 0, 0, 0)
BASE = (856, 856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453, 428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226, 214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113)
SINE = (0, 24, 49, 74, 97, 120, 141, 161, 180, 197, 212, 224, 235, 244, 250, 253, 255, 253, 250, 244, 235, 224, 212, 197, 180, 161, 141, 120, 97, 74, 49, 24)
word = lambda d, a: struct.unpack('>H', d[a:a + 2])[0]
long = lambda d, a: struct.unpack('>I', d[a:a + 4])[0]
signed = lambda b: b - 256 if b > 127 else b


class Module:
    def __init__(self, file):
        d = self.d = Path(file).read_bytes()
        assert d[:4] == b'P41A', file
        self.tracks, table, self.data = (long(d, a) + 4 for a in (8, 12, 16))
        self.samples = [None]                           # number: (bytes, where the loop starts, its length or 0, volume, finetune)
        for a in range(20, 20 + 16 * d[6], 16):
            start, size, loop, again = long(d, a), word(d, a + 4) * 2, long(d, a + 6), word(d, a + 10) * 2
            self.samples.append((d[self.data + start:self.data + start + size], loop - start, again if again > 2 else 0, word(d, a + 12), word(d, a + 14) // 74))
        self.order = [[self.track(word(d, table + 8 * i + 2 * c)) for c in range(4)] for i in range(d[5])]

    def track(self, offset):
        d, a, rows = self.d, self.tracks + offset, []

        def one(a):
            c1, c2, c3, c4 = d[a:a + 4]
            r = (c1 & 0x7E) >> 1, (c1 & 1) << 4 | c2 >> 4, c2 & 15, c3
            return [r] + ([NONE] * c4 if c4 < 128 else [r] * (256 - c4))
        while len(rows) < 64 and a < self.data and not any(r[2] == 13 for r in rows):       # (a pattern break ends the data too)
            if d[a] & 0x80:
                b = self.tracks + word(d, a + 2)
                for i in range(d[a + 1] + 1):
                    rows += one(b + 4 * i)
            else:
                rows += one(a)
            a += 4
        return (rows + [NONE] * 64)[:64]

    def play(self):
        """a list of frames (50 a second), each four voices: (sample, period, volume, bytes of the sample played), or None before the first note"""
        frames, voices, speed, place, row = [], [dict(s=0, note=0, period=0, vol=0, at=0.0, goal=0, glide=0, vib=0, phase=0, fine=0, on=False) for _ in range(4)], 6, 0, 0
        while place < len(self.order):
            line = [t[row] for t in self.order[place]]
            after, wait = None, 0
            for v, (note, s, fx, x) in zip(voices, line):
                if s:
                    v['s'], v['vol'], v['fine'] = s, self.samples[s][3], self.samples[s][4]
                if note and fx not in (3, 5) and not (fx == 14 and x >> 4 == 13):
                    self.strike(v, note)
                elif note and fx in (3, 5):
                    v['goal'] = self.period(note, v['fine'])
                if fx == 3 and x:
                    v['glide'] = x
                if fx == 4 and x:
                    v['vib'] = (x & 0xF0 or v['vib'] & 0xF0) | (x & 15 or v['vib'] & 15)
                if fx == 12:
                    v['vol'] = min(x, 64)
                if fx == 15:
                    if not x:
                        return frames
                    speed = x
                if fx == 11:
                    after = (x, 0) if x > place else (len(self.order), 0)       # back: the tune has come to its end
                if fx == 13:
                    after = place + 1, 0
                if fx == 14:
                    k, n = x >> 4, x & 15
                    if k == 1: v['period'] = max(113, v['period'] - n)
                    if k == 2: v['period'] = min(856, v['period'] + n)
                    if k == 10: v['vol'] = min(64, v['vol'] + n)
                    if k == 11: v['vol'] = max(0, v['vol'] - n)
                    if k == 14: wait = n
            for tick in range(speed * (wait + 1)):
                out = []
                for v, (note, s, fx, x) in zip(voices, line):
                    period = v['period']
                    if tick:
                        if fx == 1: v['period'] = max(113, period - x)
                        if fx == 2: v['period'] = min(856, period + x)
                        if fx in (3, 5) and v['goal']:
                            step = v['glide'] if v['goal'] > period else -v['glide']
                            v['period'] = v['goal'] if abs(v['goal'] - period) <= v['glide'] else period + step
                        if fx in (5, 6, 10): v['vol'] = min(64, max(0, v['vol'] - signed(x)))
                        if fx in (4, 6): v['phase'] = (v['phase'] + (v['vib'] >> 4)) & 63
                        if fx == 14:
                            if x >> 4 == 9 and x & 15 and tick % (x & 15) == 0: v['at'] = 0.0
                            if x >> 4 == 12 and tick == x & 15: v['vol'] = 0
                            if x >> 4 == 13 and tick == x & 15 and note: self.strike(v, note)
                    period = v['period']
                    if fx in (4, 6) and tick:
                        period += SINE[v['phase'] & 31] * (v['vib'] & 15) // 128 * (-1 if v['phase'] & 32 else 1)
                    if fx == 8 and x and tick % 3 and v['note']:
                        period = self.period(min(36, v['note'] + (x >> 4 if tick % 3 == 1 else x & 15)), v['fine'])
                    out.append((v['s'], period, v['vol'], v['at']) if v['on'] and v['s'] else None)
                    if v['on'] and period:
                        v['at'] += CLOCK / period / 50
                frames.append(out)
            place, row = after or ((place, row + 1) if row < 63 else (place + 1, 0))
        return frames

    @staticmethod
    def period(note, fine):
        return round(BASE[note] * 2 ** (-(fine - 16 if fine > 7 else fine) / 96))

    def strike(self, v, note):
        v.update(note=note, period=self.period(note, v['fine']), at=0.0, phase=0, goal=0, on=True)
