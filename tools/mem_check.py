#!/usr/bin/env python3
"""After linking: does everything still fit?  The linker does not notice when bank 5's data runs into the variables above it, or the code into the stack.
Reads build/zxn/colonisation.map; prints the room left and fails when there is none."""
import re, sys
from pathlib import Path
from sounds import ROOM as SND_ROOM

MAP = Path(__file__).resolve().parent.parent / 'build/zxn/colonisation.map'
STACK = 0xBFFF
STACK_ROOM = 1024               # what to keep for the stack (a guess, not a measurement)
s = {m[1]: int(m[2], 16) for m in re.finditer(r'^(__\w+)\s+= \$([0-9A-Fa-f]+)', MAP.read_text(), re.M)}
at = {m[1]: int(m[2], 16) for m in re.finditer(r'^(_\w+)\s+= \$([0-9A-Fa-f]+) ; addr, public, , \w+, BANK_5,', MAP.read_text(), re.M)}
bank5 = sorted((v & 0x3FFF, k) for k, v in at.items())
inside = [k for v, k in bank5 if 0x1B00 <= v < 0x1D00]
assert at['_terrain_map'] & 0x3FFF == 0 and at['_colony_names'] & 0x3FFF == 0x1D00 and not inside, f'data in the ROM\'s system variables, $5B00-$5CFF: {inside or "data.asm is not first in bank 5"}'
rows = [('code bank A (bank 25, $C000-$FFFF)', 16384 - s['__BANK_25_size']),
        ('code bank B (bank 24, the same addresses)', 16384 - s['__BANK_24_size']),
        ('code bank C (bank 23, the same addresses)', 16384 - s['__BANK_23_size']),
        ('code bank D (bank 31, the same addresses)', 16384 - s['__BANK_31_size']),
        ('code bank E (bank 33, the same addresses)', 16384 - s['__BANK_33_size']),
        ('code bank F (bank 34, the same addresses)', 16384 - s['__BANK_34_size']),
        ('code bank G (bank 35, the same addresses)', 16384 - s['__BANK_35_size']),
        ('code bank H (bank 36, the same addresses)', 16384 - s['__BANK_36_size']),
        ('code bank I (bank 37, the same addresses)', 16384 - s['__BANK_37_size']),
        ('code bank J (bank 38, the same addresses)', 16384 - s['__BANK_38_size']),
        ('code bank K (bank 39, the same addresses)', 16384 - s['__BANK_39_size']),
        ('code bank L (bank 40, the same addresses)', 16384 - s['__BANK_40_size']),
        ('code bank M (bank 41, the same addresses)', 16384 - s['__BANK_41_size']),
        ('code bank N (bank 6, the same addresses)', 16384 - s['__BANK_6_size']),
        ('code bank Q (bank 12, the same addresses)', 16384 - s['__BANK_12_size']),
        ('code bank R (bank 42, the same addresses)', 16384 - s['__BANK_42_size']),
        ('bank 32: the regions, the small letters, amount.c, drag.c and battle.c', 16384 - s['__BANK_32_size']),
        ('code bank P (bank 30), after the towns\' records', 16384 - s['__BANK_30_size']),
        ('the music player (bank 1), with a tune', 16384 - s['__BANK_1_size']),
        ('the player of the sounds (bank 0), with a sound', 16384 - SND_ROOM - s['__BANK_0_size']),
        ('bank 5 data, below the sounds\' ring', 0x3000 - s['__BANK_5_size']),                    # (sounds.asm; the variables are after it)
        ('variables, below $8000', 0x8000 - s['__BSS_END_tail']),
        (f'main code, below {STACK_ROOM} bytes of stack', STACK - STACK_ROOM - s['__DATA_END_tail'])]
for f in sorted((MAP.parent.parent.parent / 'src').glob('*.c')):          # z88dk puts a table declared inside a function between the function's name and its code when both go to a bank
    inside = re.findall(r'^[ \t]+static const [^;]*\{.*', f.read_text(), re.M)
    assert not inside, f'{f.name}: a constant table inside a function would be run as code: {inside[0].strip()}'
    arms = re.findall(r'\b(?:if|while) \([^;{\n?]*\?[^;{\n:]*(?:==|!=|<=|>=|(?<![<-])<(?!<)|(?<![>-])>(?!>))[^;{\n:]*:[^;{\n]*', f.read_text())        # one arm's answer ends up in the carry flag, the other's in HL
    assert not arms, f'{f.name}: sccz80 gets a condition wrong that is a ?: with comparisons in its arms: {arms[0]}'
named = '|'.join(re.findall(r'^#define (\w+) \w+\[\w+\]', (MAP.parent.parent.parent / 'src/game.h').read_text(), re.M))
for f in sorted((MAP.parent.parent.parent / 'src').glob('*.c')):          # docs/z88dk-bugs/array_condition.c
    plain = re.findall(rf'(?:\breturn|[(,:?]|(?<![=!<>])=) ?\*?(?:\w+\[[A-Z0-9_ +*]+\]|(?:{named})) \?.*', f.read_text())
    assert not plain, f'{f.name}: 80cc tests the address of an array\'s element, not the element, before a ?: write != 0: {plain[0]}'
sys.path.insert(0, str(Path(__file__).resolve().parent))
import texts
parts = texts.TEXTS['OURPOWERS'].split('\n\n', 1)
lines = [parts[0]] + parts[1].split('\n')
for f in sorted((MAP.parent.parent.parent / 'src').glob('*.c')):          # our_line() is in a bank: what told_s points to must not be in the caller's
    for n in map(int, re.findall(r'our_line\(\w+, (\d+)\)', f.read_text())):
        assert '%STRING' not in lines[n] or (f.name, n) == ('tax.c', 28), f'{f.name}: our_line() with a name in it, from another bank: {lines[n]}'      # (tax.c: those are on the stack and in the main memory)
for name, left in rows:
    print(f'  {left:6} bytes left: {name}' + ('  <-- DOES NOT FIT' if left < 0 else ''))
sys.exit(any(left < 0 for _, left in rows))
