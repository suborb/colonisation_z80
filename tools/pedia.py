#!/usr/bin/env python3
"""Read PediaENG.txt (the Amiga game's Colonizopedia) as entries: pedia.entries()['BUILDING1'] -> (title, text).  `rules(text)` keeps the sentences that
state something checkable (numbers, percentages, population, bonuses)."""
import re
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / 'poc/amiga/Colonization/Exe/PediaENG.txt'
KEY = re.compile(r'\d|%|population|double|triple|half|twice|bonus|expert|master|per turn|each|only|cannot|may not|must|require|need|increase|decrease|bell|cross|hammer|tool|capacity|maximum|minimum', re.I)


def entries():
    out, cur, body = {}, None, []
    for line in SRC.read_text(encoding='latin1').splitlines():
        m = re.match(r'@([A-Z]+\d+)\s*$', line)
        if m:
            if cur: out[cur] = body
            cur, body = m.group(1), []
        elif line.startswith('@;') or line.startswith('@width') or (line.startswith('@') and not line.startswith('@@')):
            continue
        elif cur:
            body.append(line)
    if cur: out[cur] = body
    res = {}
    for k, b in out.items():
        text = ' '.join(l.strip() for l in b if l.strip() != '^').replace('{', '').replace('}', '').replace('%%', '%')
        t = re.match(r'\^?\s*(.*?)\s{0,2}(?=[A-Z][a-z])', text)
        res[k] = text
    return res


def rules(text):
    sent = re.split(r'(?<=[.!?])\s+', text)
    return [s for s in sent if KEY.search(s)]


if __name__ == '__main__':
    import sys
    e = entries()
    for k in sys.argv[1:]:
        for key in sorted(e, key=lambda s: (re.sub(r'\d', '', s), int(re.sub(r'\D', '', s) or 0))):
            if re.fullmatch(k + r'\d*', key):
                print(f'--- {key}: ' + ' '.join(rules(e[key])))
