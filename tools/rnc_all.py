#!/usr/bin/env python3
"""Unpack every RNC-packed file in a folder: rnc_all.py SRCDIR DSTDIR"""
import sys
from pathlib import Path
import rnc

src, dst = Path(sys.argv[1]), Path(sys.argv[2])
dst.mkdir(parents=True, exist_ok=True)
n = 0
for f in sorted(src.iterdir()):
    if f.is_file():
        d = f.read_bytes()
        if d[:3] == b'RNC':
            (dst / f.name).write_bytes(rnc.unpack(d))
            n += 1
print(n, 'files unpacked')
