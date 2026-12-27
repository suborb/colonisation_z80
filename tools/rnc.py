#!/usr/bin/env python3
"""Rob Northen Compression (method 1, Huffman+LZ) decoder."""
import struct, sys
from pathlib import Path


def crc16(data):
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


class Bits:
    def __init__(self, buf, pos):
        self.b, self.p = buf, pos
        self.buf = 0
        self.cnt = 0
        self.refill()

    def refill(self):
        w = self.b[self.p] | (self.b[self.p + 1] << 8) if self.p + 1 < len(self.b) else \
            (self.b[self.p] if self.p < len(self.b) else 0)
        self.p += 2
        self.buf |= w << self.cnt
        self.cnt += 16

    def bit(self):
        if self.cnt == 0:
            self.refill()
        v = self.buf & 1
        self.buf >>= 1
        self.cnt -= 1
        return v

    def bits(self, n):
        v = 0
        for i in range(n):
            v |= self.bit() << i
        return v


def read_table(br):
    n = br.bits(5)
    lens = [br.bits(4) for _ in range(n)]
    syms, code = [], 0
    for length in range(1, 17):
        for i, l in enumerate(lens):
            if l == length:
                syms.append((length, code, i))
                code += 1
        code <<= 1
    return {(l, c): s for l, c, s in syms}


def huff(br, tab):
    code = 0
    for length in range(1, 17):
        code = (code << 1) | br.bit()
        if (length, code) in tab:
            return tab[(length, code)]
    raise ValueError('bad huffman code')


def value(br, tab):
    v = huff(br, tab)
    if v >= 2:
        n = v - 1
        v = br.bits(n) | (1 << n)
    return v


def unpack(data):
    if data[:3] != b'RNC' or data[3] != 1:
        raise ValueError('not RNC1')
    usize, psize, ucrc, pcrc = struct.unpack('>IIHH', data[4:16])
    out = bytearray()
    br = Bits(data, 18)
    br.bits(2)
    while len(out) < usize:
        raw, dist, ln = read_table(br), read_table(br), read_table(br)
        subs = br.bits(16)
        while True:
            for _ in range(value(br, raw)):
                if br.cnt == 16 and False:
                    pass
                out.append(data[br.p]); br.p += 1
            subs -= 1
            if subs <= 0:
                break
            d = value(br, dist) + 1
            n = value(br, ln) + 2
            for _ in range(n):
                out.append(out[-d])
    if crc16(out) != ucrc:
        raise ValueError(f'CRC mismatch {crc16(out):04x} != {ucrc:04x}')
    return bytes(out)


if __name__ == '__main__':
    for f in sys.argv[1:]:
        try:
            print(f, len(unpack(Path(f).read_bytes())), 'ok')
        except Exception as e:
            print(f, 'FAILED', repr(e))
