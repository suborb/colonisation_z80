"""The Amiga's sound effects, 64.8 to 93.8: raw samples of 8 bits, which its player, Snd.bin, plays at one period (428: 8287 a second) and one volume.  They are too many for the memory of a Next with
1 MB (585 KB), so they are at the end of the game's own file, after all that is loaded, packed to half a byte a sample, and target/zxn/sounds.asm reads the one that is wanted into the one bank that is free.  What does not fit there
is played with fewer samples a second.
Packed: each half byte (the high one first) is a sign (8) and a size (0 to 7) that is looked up in the row of the present step (sizes()); it is added to the last value, from 128 on, within a byte, and the
same place of another table says which row is the next.  Usage: sounds.py [directory for .wav files]: all of them unpacked again, and how much was lost; sounds.py attach (the Makefile): the finished .nex gets them"""
import math, re, struct, sys, wave
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RATE, CLOCK = 3546895 / 428, 875000                             # the Amiga's; the Next's DMA waits a number of these between two bytes
ROOM = 15280                                                    # bytes in the bank (SND_ROOM in sounds.asm)
STATES, FIRST, LAST, MOVE = 32, .5, 20, (-1, -1, -1, -1, 2, 3, 5, 7)
# what each is for (the Amiga program's calls of its hunk 66): src/sound.c says when they are played
NAMES = {64: 'MUSKETS', 66: 'CANNON', 67: 'CANNON_HIT', 72: 'VILLAGE_HIT', 73: 'STORMED', 74: 'VILLAGE_GONE', 75: 'TOWN_TAKEN', 76: 'CAVALRY', 77: 'SHIP_SUNK', 78: 'RAID_GOLD', 79: 'RAID_STORES', 82: 'WAGON',
         83: 'FIRE', 84: 'HAMMERS', 85: 'SCOUT_KILLED', 86: 'TEA_PARTY', 87: 'SHIP_HIT', 88: 'DIG_IN', 91: 'RAID_FAILED', 92: 'HORSES', 93: 'VICTORY'}
# 68 and 69 (somebody enters the place that was taken) are left out: the Amiga cuts the sound of its fall short with them


def tables():
    steps = [FIRST * (LAST / FIRST) ** (s / (STATES - 1)) for s in range(STATES)]
    size = [min(255, round((c + .5) * k)) for k in steps for c in range(8)]
    after = [8 * max(0, min(STATES - 1, s + MOVE[c])) for s in range(STATES) for c in range(8)]
    return size, after


def load(n):
    d = struct.unpack(f'{(ROOT / f"build/unpacked/{n}.8").stat().st_size}b', (ROOT / f'build/unpacked/{n}.8').read_bytes())
    end = max(i for i, v in enumerate(d) if abs(v) > 2) + 1       # (the silence at the end is not needed)
    return d[:end]


def slower(d, ratio):
    """fewer samples: each the mean of what it stands for"""
    out, total = [], [0]
    for v in d: total.append(total[-1] + v)
    def upto(x):
        i = min(int(x), len(d) - 1)
        return total[i] + (x - i) * d[i]
    for k in range(int(len(d) / ratio)): out.append((upto((k + 1) * ratio) - upto(k * ratio)) / ratio)
    return out


def pack(n):
    size, after = tables()
    d = load(n)
    wait = max(round(CLOCK / RATE), math.ceil(CLOCK / RATE * len(d) / (2 * ROOM - 4)))
    d = [128 + v for v in slower(d, wait / (CLOCK / RATE))]
    codes, now, row = [], 128, 0
    for v in d:
        up = v >= now
        want = abs(v - now)
        best = min(range(8), key=lambda c: abs(size[row + c] - want))
        now = min(255, now + size[row + best]) if up else max(0, now - size[row + best])
        codes.append(best + (0 if up else 8))
        row = after[row + best]
    codes += [0] * (len(codes) & 1)
    return n, wait, bytes(a << 4 | b for a, b in zip(codes[::2], codes[1::2])), d


def unpack(b):
    size, after = tables()
    out, now, row = [], 128, 0
    for v in b:
        for c in (v >> 4, v & 15):
            now = max(0, now - size[row + (c & 7)]) if c & 8 else min(255, now + size[row + c])
            row = after[row + (c & 7)]
            out.append(now)
    return out


def make(out):
    with ProcessPoolExecutor(6) as pool: packed = list(pool.map(pack, NAMES))
    size, after = tables()
    data, entries = b'', []
    for n, wait, b, _ in packed:
        assert len(b) <= ROOM, n
        entries.append(f'        defw    {len(data) & 0xFFFF}\n        defb    {len(data) >> 16}, {wait}\n        defw    {len(b)}                   ; {NAMES[n]}\n')
        data += b
    (out / 'colony.snd').write_bytes(data)
    rows = lambda t: ''.join('        defb    ' + ', '.join(map(str, t[i:i + 8])) + '\n' for i in range(0, 256, 8))
    (out / 'sounds.inc').write_text('; made by tools/sounds.py (at the start of its section)\nsnd_size:\n' + rows(size) + 'snd_after:\n' + rows(after))
    (out / 'sound_tab.inc').write_text('; made by tools/sounds.py: where each is in the file, its wait, its length\nsnd_tab:\n' + ''.join(entries))
    (out / 'sounds.h').write_text('/* made by tools/sounds.py */\n' + ''.join(f'#define SND_{w} {i}\n' for i, w in enumerate(NAMES.values())))
    return packed


def attach(zxn):
    """The .nex's header has a field for an address to which the loader writes the handle of the file, which it then leaves open; what follows the banks it does not load"""
    nex, sounds = bytearray((zxn / 'colonisation.nex').read_bytes()), (ROOT / 'assets/common/colony.snd').read_bytes()
    size = 512 + 16384 * nex[9]
    assert nex[:4] == b'Next' and len(nex) == size and nex[10] == 0 and nex[18 + 0], 'not the .nex that was expected'
    assert [n for n in (5, 2, 0, 1, 3, 4, *range(6, 112)) if nex[18 + n]] == [5, 2, 0, 1, 3, 4, 6, 12, 14, 15, 16, 17, 18, *range(20, 48)] and nex[14:16] == b'\0\x80', 'target/zxn/restart.asm reads other banks than these'
    at = int(re.search(r'^_nex_file\s+= \$(\w+)', (zxn / 'colonisation.map').read_text(), re.M)[1], 16)
    assert 0x8000 <= at < 0xC000                                # (bank 2, where it is loaded)
    base = nex.index(b'BASE', 512 + 2 * 16384, 512 + 3 * 16384)  # bank 0 is the third in the file, after 5 and 2
    nex[base:base + 4] = struct.pack('<I', size)
    nex[11] = 0                                                 # (the loader's border: black)
    nex[140:142] = struct.pack('<H', at)
    assert nex.count(b'TITL') == 1                              # (target/zxn/letters.asm)
    where = nex.index(b'TITL')
    nex[where:where + 4] = struct.pack('<I', size + len(sounds))
    pictures = (ROOT / 'assets/common/pictures.bin').read_bytes()
    assert len(pictures) == 12 * 8192                           # (plat_zxn.asm)
    cuts = (ROOT / 'assets/common/woodcuts.bin').read_bytes()
    (zxn / 'colonisation.nex').write_bytes(nex + sounds + pictures + cuts)
    print(f'{len(sounds)} bytes of sounds, {len(pictures)} of pictures and {len(cuts)} of woodcuts are at the end of the .nex, {size + len(sounds) + len(pictures) + len(cuts)} bytes in all')


if __name__ == '__main__' and sys.argv[1:] == ['attach']: attach(ROOT / 'build/zxn')
elif __name__ == '__main__':
    with ProcessPoolExecutor(6) as pool:
        for n, wait, b, d in pool.map(pack, NAMES):
            u = unpack(b)[:len(d)]
            power, lost = sum((v - 128) ** 2 for v in d), sum((v - w) ** 2 for v, w in zip(d, u))
            print(f'{n} {NAMES[n]:13} {len(b):6} bytes, {CLOCK / wait:5.0f} a second, {len(d) * wait / CLOCK:4.1f} s, {10 * math.log10(power / max(1, lost)):5.1f} dB')
            if len(sys.argv) > 1:
                with wave.open(f'{sys.argv[1]}/{n}.wav', 'wb') as w: w.setnchannels(1); w.setsampwidth(1); w.setframerate(round(CLOCK / wait)); w.writeframes(bytes(u))
