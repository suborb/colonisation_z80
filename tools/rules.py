#!/usr/bin/env python3
"""Extract the game's rule tables from the Amiga game's text files into build/rules.json.

Sources (poc/amiga/Colonization/Exe): NamesENG.txt has the numeric tables, PediaENG.txt the prose that explains them, GameENG.txt the event texts.
Each @SECTION of NamesENG.txt is a list of comma-separated rows; this keeps every row as written (ints where numeric) and gives the columns whose
meaning has been established a name (COLUMNS below, each with how it was established).  Unnamed columns stay as `col<n>` until they are.
Usage: rules.py [OUTFILE]    (default build/rules.json)"""
import json, re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / 'poc/amiga/Colonization/Exe/NamesENG.txt'

# column names by section: name -> list, None = unknown.  Evidence in the comments.
COLUMNS = {
    # @UNIT: name, picture, moves, attack, defence, cargo holds, ?, ?, ?, ?, ?, flag bits.  Ships match the PC game exactly: caravel cargo 2, merchantman 4,
    # galleon 6, frigate 4, man-o-war 6; privateer cargo 2; man-o-war attack and defence 24, frigate 16.
    'UNIT': ['name', 'picture', 'moves', 'attack', 'defence', 'cargo', None, None, None, None, None, 'flags'],
    # @BUILDING: name, hammers, tools, ?, colonists needed, ?  (the first two and the colonist count agree with the PC game: stockade 64 hammers and
    # 3 colonists, fortress 8; the user's 1998 sketch poc/colonization_data.asm lists the same columns as lumber, tools, ?, residents, ?)
    # last column = gold upkeep per turn (KNOWN: game message UPKEEP, values 0/5/10/15/20)
    'BUILDING': ['name', 'hammers', 'tools', None, 'colonists', 'upkeep'],
    # @CARGO: name then 9 numbers.  KNOWN by comparison with the saves' Europe markets: the 4th is the maximum price, the 8th the initial market balance, the 9th a flag
    # (1 colonial export goods, 2 silver).  The others (base prices? volume steps?) are not established.
    'CARGO': ['name', None, None, None, 'max_price', None, None, None, 'initial_balance', 'export_flag'],
    # @JOB: job name, the expert's name, ?, the specialist's price in Europe (-1 = not for sale); @CLASS: class name, price
    'JOB': ['name', 'expert', None, 'price'],
    'CLASS': ['name', 'price'],
    'TRIBES': ['plural', 'name', 'trade good', 'level', None],
}


def parse_value(s):
    s = s.strip()
    if re.fullmatch(r'[01]{8}', s):                  # a row of flag bits: keep the leading zeros
        return s
    return int(s) if re.fullmatch(r'-?\d+', s) else s


def parse(path=SRC):
    sections, cur = {}, None
    for line in path.read_text(encoding='latin1').splitlines():
        line = line.split(';')[0].rstrip()
        if line.startswith('@'):
            cur = line[1:].strip()
            sections[cur] = []
        elif cur and line.strip():
            sections[cur].append([parse_value(v) for v in line.split(',')])
    return sections


def named(sections):
    out = {}
    for sec, rows in sections.items():
        cols = COLUMNS.get(sec)
        out[sec] = []
        for row in rows:
            if cols:
                out[sec].append({(cols[i] if i < len(cols) and cols[i] else f'col{i}'): v for i, v in enumerate(row)})
            else:
                out[sec].append(row)
    return out


if __name__ == '__main__':
    dst = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'build/rules.json'
    dst.parent.mkdir(parents=True, exist_ok=True)
    data = named(parse())
    dst.write_text(json.dumps(data, indent=1))
    print(f'{len(data)} sections written to {dst}: ' + ', '.join(f'{k} {len(v)}' for k, v in data.items() if len(v) > 4))
