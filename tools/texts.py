#!/usr/bin/env python3
"""The Amiga game's own texts for the Next's screens: which of GameENG.txt's we show, and where ours have to differ.  make(out) writes texts.bin (a bank of data: a table of
offsets, 128 pairs of letters, then the texts) and texts.h (their names), for tell() and tell_line() in src/game.c.
In a text a byte below 9 stands for something the screen fills in: 1 to 4 told_s[0] to [3] (%STRING0 ...), 5 to 8 told_n[0] to [3] (%NUMBER0 ...); a tab begins each answer.  A byte from 128 on is
two letters (the pairs that save most: the texts are a quarter shorter)."""
import collections, re, sys
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / 'poc/amiga/Colonization/Exe/GameENG.txt'
PAGES = SRC.with_name('GameSmallENG.txt')                         # (what is told of each nation when a game starts)
BANK = 42
KING = [('%STRING0 %STRING1.  ', 'Your Excellency.  ')]         # (no player's name yet)
DEFEAT = [('%STRING4', 'defeat')]
TEXTS = {                                                       # name: what is said differently, and why
    'KINGWIFE': KING, 'KINGWAR': KING, 'KINGNAVACT': KING, 'KINGSTAMPACT': KING, 'KINGFRIGATE': KING, 'KINGMERCY': KING, 'KINGNEWWAR': KING,
    'SUCCESSION': [], 'OTHERMIGHT': [], 'OTHERLESS': [],
    'OTHERGRANTED': [('%STRING2 elected first President of the new republic.  %STRING3', 'The new republic')],      # (no names for the other powers' leaders)
    'PROVOKE': [], 'TRIBUTE': [], 'PIRACY': [], 'SIEGES': [], 'HEATHEN': [], 'APOSTATES': [], 'WANTSTUFF': [], 'GIVECASH': [],
    'MERCENARIES': [('(%STRING1)', '(%NUMBER1 units: veterans, dragoons and a gun)')],
    'SCOUTCOLONY': [], 'LOSTOURSCOUTS': [], 'OLDPEACEMANLY': [], 'MAYBEWITHDRAW': [], 'SMITEINDIANS': [], 'SMITEEUROPE': [],
    'OLDPEACEMEEK': [('wise leader %STRING2 %STRING3', 'wise leader')],
    'WITHDRAW': [], 'NOTWITHDRAW': [], 'NOTHINGWITHDRAW': [], 'THREATS': [], 'GIFTS': [], 'ALREADYSMITE': [], 'NOCONTACT': [], 'UNFORTUNATE': [], 'MERCENARY': [], 'RID': [],
    'VILLAGEHAPPY': [], 'VILLAGEMEDIUM': [], 'VILLAGEBAD': [], 'VILLAGEWAR': [], 'INDIANPEACE': [], 'TRADEWHICH': [], 'BUYWHICH': [], 'TRADE0': [], 'TRADE1': [], 'BUY0': [], 'BUY1': [],
    'DONTKNOWSHIPS': [('We must', '"We must')], 'MADATSHIPS': [], 'MADATWAGONS': [], 'BADCARGO': [], 'BADHAGGLE0': [], 'BADHAGGLE1': [], 'BADHAGGLE2': [], 'DEFICIT': [], 'BRING': [], 'NOTENOUGH': [],
    'LEARNMAD': [('leave_._._._your', 'leave... your')], 'LEARNCRIMINAL': [], 'TEACHCONVERT': [], 'LEARNMASTER': [], 'LEARNALREADY': [], 'LEARNSLOW': [], 'LEARNDONE': [],
    'CHIEFHOWDY': [('known for our {%STRING0{.', 'that could teach one of you to be a {%STRING0{.'), ('or {%STRING3{.', 'or {%STRING3{."')],     # (our trades have no plural)
    'CHIEFBORED': [], 'CHIEFKILL': [], 'CHIEFGUIDES': [], 'CHIEFAREA': [], 'CHIEFGIFT': [],
    **{f'MISSION{n}': [('%STRING0 %STRING1 mission founded in %STRING2, %NUMBER0.  ', '%STRING0 mission founded.  The ')] for n in range(4)},
    'EXTORTSTUFF': [], 'EXTORTPOOR': [], 'EXTORTLAUGH': [], 'EXTORTNO': [('indeed, %STRING0 %STRING1.', 'indeed.')],
    'INDIANCITY': [('The {%STRING0{ settlers', '"The {%STRING0{ settlers')], 'INDIANGOLD': [], 'INDIANBEGFOOD': [], 'INDIANCOMMENT': [], 'INDIANWAR': [], 'INDIANWARPATH': [], 'INDIANWARPATH2': [],
    'INDIANWARFARE': [], 'INDIANBURNCOLONY2': [], 'RAIDWREAK': [], 'HERESY0': [], 'HERESY1': [],
    'INDIANLAND': [], 'INDIANFOREST': [('errrrrrrrrrrr!', 'errrrrrrrrr!')],      # (it must fit beside the widest chief)
    'INDIANROAD': [],
    **{f'LOSTCITY{n}': [] for n in range(1, 10)}, 'SCREWED': [], 'BURIAL1': [], 'BURIAL2': [], 'BURIAL3': [],
    'WHACKINDIANS': [], 'HAVETREATY': [], 'EUROPEWIN': DEFEAT, 'EUROPELOSE': DEFEAT, 'INDIANLOSE': DEFEAT, 'INDIANWIN0': [], 'EVASIVE': [], 'SHIPSUNK': [], 'SHIPDAMAGE': [], 'DEMOTE': [],
    'ARTILLERY': [], 'ARTILLERY2': [], 'COLONISTCAPTURE': [], 'WAGONCAPTURE': [], 'LOOTCAPTURE': [], 'LOOT': [], 'LOOT2': [], 'CAPTURED3': [], 'VETERAN': [], 'CONTINENTAL': [], 'VALOR': [],
    'INDIANSLAVES': [], 'LOOTCASH': [],
    'TRADEWITH': [], 'TRADEMERCANTILISM': [], 'TRADENOCARGO': [], 'TRADENOWANT': [], 'TRADEATWAR': [],
    'CARGOLOAD': [], 'CARGOUNLOAD': [], 'OVERBOARD': [], 'SUREDISBAND': [], 'DISBANDSHIP': [],
    'LOSTCITY0': [], 'RECRUITCHOOSE': [('%COUNTRY', '%STRING1')],
    'SAILHOME': [], 'EUROPENOTLEAVE': [], 'HOWMUCH1': [('Amount:', ''), ('How much', 'How %STRING3')], 'HOWMUCH2': [('Amount:', ''), ('How much', 'How %STRING3')], 'HOWMUCH4': [('Amount:', ''), ('How much', 'How %STRING3')], 'HOWMUCH5': [('Amount:', ''), ('How much', 'How %STRING3')], 'LANDFALL': [], 'LANDFALL2': [], 'PRICEUP': [], 'PRICEDOWN': [], 'TUTORIAL1': [], 'TUTORIAL2': [], 'TUTORIAL3': [], 'INDIANSCONVERT': [], 'TIMECHANGE': [('^^Colonization Help: Time Scale ^ ', '')],
    'SOONRETIRING0': [('%STRING0 %STRING1 plans', 'You plan'), ('that he would postpone his', 'that you would postpone your')], 'SOONRETIRING1': [('General %STRING1', 'General')],
    'RETIRING': [('%STRING0 %STRING1 steps', 'You step'), ('%STRING2', '%STRING0')], 'RETIRING2': [('accepts surrender from %STRING0 %STRING1, who retires to country', 'accepts your surrender, and you retire to a country'), ('%STRING2', '%STRING0')],
    'LOSENOCOLONIES': [('%STRING0 %STRING1.  Our efforts', 'Viceroy, our efforts')], 'DEADCONVERTS': [],
    'LANDHO': [], 'COLONY': [], 'RENAMECOLONY': [], 'DECLARE': [], 'WINNING': [('General %STRING0 accepts', 'Your Excellency accepts'), ('of %STRING1.', 'of the colonies.'), ('proclaims %STRING0 the', 'proclaims you the')],
    'LOSING1': [("King's Forces control all ports in %STRING0!", 'The war is lost!'), ('%STRING1, stripped of titles, escapes to {exile{ in %STRING2', 'You are stripped of titles, and escape to {exile{')],
    **{f'NATION{n}{p}': [] for n in range(4) for p in 'AB'},
}


def read():
    """name: its text, as the file has it"""
    parts = lambda f: {k: t for k, t in reversed(re.findall(r'^@([A-Z0-9]+)[ \t]*\n((?:(?!^@[A-Z]).*\n?)*)', f.read_text('latin1'), re.M))}
    return parts(SRC) | {k: re.sub(r'^\^\^.*\n', '', t, flags=re.M).replace('\n__', '\n') for k, t in parts(PAGES).items() if k.startswith('NATION')}         # (without the heading)


def pack(texts):
    """the 128 pairs, and the texts with them"""
    pairs = []
    while len(pairs) < 128:
        n = collections.Counter()
        for t in texts:
            i = 0
            while i < len(t) - 1:                                                       # (three of a kind are one pair)
                if 32 <= t[i] < 128 and (0 < t[i + 1] < 9 or 32 <= t[i + 1] < 128):       # (the second may be one that the screen fills in)
                    n[t[i:i + 2]] += 1
                    i += t[i] == t[i + 1]
                i += 1
        best = min(n, key=lambda p: (-n[p], p))
        texts = [t.replace(best, bytes([128 + len(pairs)])) for t in texts]
        pairs.append(best)
    return b''.join(pairs), texts


def encode(text, differ):
    text = re.sub(r'^@.*\n', '', text, flags=re.M).strip('\n').replace('}', '{')              # (a { before and after what stands out)
    body, _, answers = text.partition('\n\n')
    body = re.sub(r'\s*\n\s*', lambda m: '  ' if body[m.start() - 1] in '.!?' else ' ', body)
    for a, b in differ:
        assert a in body + answers, (a, body)
        body, answers = body.replace(a, b), answers.replace(a, b)
    s = '\t'.join([body] + [l.strip() for l in answers.split('\n') if l.strip()])
    s = re.sub(r'%(STRING|NUMBER)(\d)(\$?)', lambda m: chr(1 + int(m[2]) + 4 * (m[1] == 'NUMBER')) + ' gold' * bool(m[3]), s).replace('%%', '%')
    assert all(c == '\t' or 0 < ord(c) < 9 or 32 <= ord(c) < 127 for c in s) and not re.search(r'%[A-Z]|_', s), s
    return s.encode() + b'\0'


def make(out):
    all_texts = read()
    texts = [encode(all_texts[k], d) for k, d in TEXTS.items()]
    pairs, texts = pack(texts)
    data, at = pairs + b''.join(texts), 2 * len(texts) + 256
    table = b''
    for t in texts:
        table += at.to_bytes(2, 'little')
        at += len(t)
    assert at <= 16384 and len(texts) < 256, at
    (Path(out) / 'texts_0.bin').write_bytes((table + data).ljust(16384, b'\0'))
    (Path(out) / 'texts.bin').write_bytes((table + data).ljust(24576, b'\0'))          # (for the checkers)
    (Path(out) / 'texts.h').write_text(f'/* made by tools/mkdata.py from tools/texts.py: the Amiga game\'s texts, in bank {BANK} */\n#define TEXT_PAGE {2 * BANK}\nenum {{ '
                                       + ', '.join(f'T_{k}' for k in TEXTS) + ', TEXTS_END };\n#define PAIRS_AT (2 * TEXTS_END)\n')
    return at


if __name__ == '__main__':
    for k, d in TEXTS.items(): print(k, encode(read()[k], d))
