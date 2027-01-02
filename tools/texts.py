#!/usr/bin/env python3
"""The Amiga game's own texts for the Next's screens: which of GameENG.txt's we show, and where ours have to differ.  make(out) writes texts.bin (three pages of 8 KB, each a table
of offsets, the pairs of letters, then its texts) and texts.h (their names), for tell() and tell_line() in src/game.c.
In a text a byte below 9 stands for something the screen fills in: 1 to 4 told_s[0] to [3] (%STRING0 ...), 5 to 8 told_n[0] to [3] (%NUMBER0 ...); a tab begins each answer.  A byte from 128 on, or
from 10 to 31, is a pair of others, which may be pairs again (those that save most); 31 and two more bytes are a
few that are elsewhere in the bank.  So the texts take half the room."""
import collections, re, sys
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / 'poc/amiga/Colonization/Exe/GameENG.txt'
PAGES = SRC.with_name('GameSmallENG.txt')                         # (what is told of each nation when a game starts)
BANK = 14                                                       # and half of 15, on the Next
KING = [('%STRING0 %STRING1.  ', 'Your Excellency.  ')]         # (no player's name yet)
DEFEAT = [('%STRING4', 'defeat')]
TEXTS = {                                                       # name: what is said differently, and why
    'KINGWIFE': KING, 'KINGWAR': KING, 'KINGNAVACT': KING, 'KINGSTAMPACT': KING, 'KINGFRIGATE': KING, 'KINGTAX': [], 'KINGNEWWAR': KING,
    'SUCCESSION': [], 'OTHERMIGHT': [], 'OTHERLESS': [],
    'OTHERGRANTED': [('%STRING2 elected first President of the new republic.  %STRING3', 'The new republic')],      # (no names for the other powers' leaders)
    'PROVOKE': [], 'TRIBUTE': [], 'PIRACY': [], 'SIEGES': [], 'HEATHEN': [], 'APOSTATES': [], 'WANTSTUFF': [], 'GIVECASH': [],
    'MERCENARIES': [('(%STRING1)', '(%NUMBER1 units)')],
    'SCOUTCOLONY': [], 'LOSTOURSCOUTS': [('Excellency!', 'Excellency!  Their horses have been taken to the colony stables.')], 'OLDPEACEMANLY': [], 'MAYBEWITHDRAW': [], 'SMITEINDIANS': [], 'SMITEEUROPE': [],
    'OLDPEACEMEEK': [('wise leader %STRING2 %STRING3', 'wise leader')],
    'WITHDRAW': [], 'NOTWITHDRAW': [], 'NOTHINGWITHDRAW': [], 'THREATS': [], 'GIFTS': [], 'ALREADYSMITE': [], 'NOCONTACT': [], 'UNFORTUNATE': [], 'MERCENARY': [], 'RID': [],
    'VILLAGEHAPPY': [], 'VILLAGEMEDIUM': [], 'VILLAGEBAD': [], 'VILLAGEWAR': [], 'INDIANPEACE': [], 'INDIANWELCOME': [], 'INDIANSHUN': [], 'INDIANCOME': [], 'TRADEWHICH': [], 'PICKACARGO': [], 'BUYWHICH': [], 'TRADE0': [], 'TRADE1': [], 'BUY0': [], 'BUY1': [],
    'DONTKNOWSHIPS': [('We must', '"We must')], 'MADATSHIPS': [], 'MADATWAGONS': [], 'BADCARGO': [], 'BADHAGGLE0': [], 'BADHAGGLE1': [], 'BADHAGGLE2': [], 'DEFICIT': [], 'BRING': [], 'NOTENOUGH': [],
    'LEARNMAD': [('leave_._._._your', 'leave... your')], 'LEARNCRIMINAL': [], 'TEACHCONVERT': [], 'LEARNMASTER': [], 'LEARNALREADY': [], 'LEARNSLOW': [], 'LEARNDONE': [],
    'CHIEFHOWDY': [('known for our {%STRING0{.', 'that could teach one of you to be a {%STRING0{.'), ('or {%STRING3{.', 'or {%STRING3{."')],     # (our trades have no plural)
    'CHIEFBORED': [], 'CHIEFKILL': [], 'CHIEFGUIDES': [], 'CHIEFAREA': [], 'CHIEFGIFT': [],
    **{f'MISSION{n}': [('%STRING0 %STRING1 mission founded in %STRING2, %NUMBER0.  ', '%STRING0 mission founded.  The ')] for n in range(4)},
    'EXTORTSTUFF': [], 'EXTORTPOOR': [], 'EXTORTLAUGH': [], 'EXTORTNO': [('indeed, %STRING0 %STRING1.', 'indeed.')],
    'INDIANWAGONS': [], 'INDIANCITY': [('The {%STRING0{ settlers', '"The {%STRING0{ settlers')], 'INDIANBEGFOOD': [], 'INDIANCOMMENT': [], 'INDIANWAR': [], 'INDIANWARPATH': [], 'INDIANWARPATH2': [],
    'INDIANWARFARE': [], 'INDIANBURNCOLONY2': [], 'RAIDWREAK': [], 'HERESY0': [], 'HERESY1': [],
    'INDIANLAND': [], 'INDIANFOREST': [('errrrrrrrrrrr!', 'errrrrrrrrr!')],      # (it must fit beside the widest chief)
    'INDIANROAD': [],
    **{f'LOSTCITY{n}': [] for n in range(1, 10)}, 'SCREWED': [], 'BURIAL1': [], 'BURIAL2': [], 'BURIAL3': [],
    'WHACKINDIANS': [], 'HAVETREATY': [], 'EUROPEWIN': DEFEAT, 'EUROPELOSE': DEFEAT, 'INDIANLOSE': DEFEAT, 'INDIANWIN0': [], 'EVASIVE': [], 'SHIPSUNK': [], 'SHIPDAMAGE': [], 'DEMOTE': [],
    'ARTILLERY': [], 'ARTILLERY2': [], 'COLONISTCAPTURE': [], 'WAGONCAPTURE': [], 'LOOTCAPTURE': [], 'LOOT': [], 'LOOT2': [], 'CAPTURED3': [], 'VETERAN': [], 'CONTINENTAL': [], 'VALOR': [],
    'INDIANSLAVES': [], 'LOOTCASH': [], 'KINGGALLEON2': KING, 'KINGGALLEON3': KING, 'CASHTREASURE': [],
    'TRADEWITH': [], 'TRADEMERCANTILISM': [('please."', 'please."  (Jan de Witt would change that.)')], 'TRADENOCARGO': [], 'TRADENOWANT': [], 'TRADEATWAR': [],
    'CARGOLOAD': [], 'CARGOUNLOAD': [], 'OVERBOARD': [], 'TRADENONE2': [], 'SUREDISBAND': [], 'DISBANDSHIP': [],
    'LOSTCITY0': [], 'RECRUITCHOOSE': [('%COUNTRY', '%STRING1')],
    'SAILHOME': [], 'EUROPENOTLEAVE': [], 'HOWMUCH1': [('Amount:', ''), ('How much', 'How %STRING3')], 'HOWMUCH2': [('Amount:', ''), ('How much', 'How %STRING3')], 'HOWMUCH4': [('Amount:', ''), ('How much', 'How %STRING3')], 'HOWMUCH5': [('Amount:', ''), ('How much', 'How %STRING3')], 'LANDFALL': [], 'LANDFALL2': [], 'PRICEUP': [], 'PRICEDOWN': [], 'TUTORIAL1': [], 'TUTORIAL2': [], 'TUTORIAL3': [], 'INDIANSCONVERT': [], 'TIMECHANGE': [('^^Colonization Help: Time Scale ^ ', '')],
    'SOONRETIRING0': [('%STRING0 %STRING1 plans', 'You plan'), ('that he would postpone his', 'that you would postpone your')], 'SOONRETIRING1': [('General %STRING1', 'General')],
    'RETIRING': [('%STRING0 %STRING1 steps', 'You step'), ('%STRING2', '%STRING0')], 'RETIRING2': [('accepts surrender from %STRING0 %STRING1, who retires to country', 'accepts your surrender, and you retire to a country'), ('%STRING2', '%STRING0')],
    'LOSENOCOLONIES': [('%STRING0 %STRING1.  Our efforts', 'Viceroy, our efforts')], 'DEADCONVERTS': [],
    'LANDHO': [], 'COLONY': [], 'RENAMECOLONY': [], 'DECLARE': [], 'WINNING': [('General %STRING0 accepts', 'Your Excellency accepts'), ('of %STRING1.', 'of the colonies.'), ('proclaims %STRING0 the', 'proclaims you the')],
    'LOSING1': [("King's Forces control all ports in %STRING0!", 'The war is lost!'), ('%STRING1, stripped of titles, escapes to {exile{ in %STRING2', 'You are stripped of titles, and escape to {exile{')],
    # what src/tales.c tells, in the order of its kinds; then the rest
    'WELLSEASONED': [], 'USEDUPTOOLS': [], 'REFIT': [], 'EXTINCT': [], 'KINGVICTORY': [('%STRING0 %STRING1.  To', 'To')], 'REBELUP': [], 'REBELDOWN': [], 'LOOTFOREIGN': [], 'CARGOCAPTURE': [], 'INDIANGIVEFOOD': [], 'INDIANGIVESTUFF': [], 'NOMOREWAGONS': [], 'KINGBUY': [], 'INDIANSURPRISE': [],
    'INVASION': [('%STRING0', '%STRING1')], 'TORYUPRISING': [('%STRING0', '%STRING1')], 'INTERVENE': [], 'SNEAK': [], 'CONSIDER': [], 'INTERVENTION': [('%STRING4 navy', 'Their navy')], 'INDIANGRUDGE': [], 'WARN1': [], 'WARN2': [], 'WARN3': [], 'INDEPENDENCE': [('General %STRING0 calls', 'Your Excellency calls')], 'SEACOLONY': [], 'TOONEAR': [], 'TOOMOUNTAIN': [],
    'TOOARCTIC': 'Colonies cannot be built in the {arctic}, Your Excellency.', 'NOPORT': [], 'TUTNOSPACES': [], 'TUTNOLUMBER': [],
    'REBELUP50': [], 'GRUDGEWAGONS': [], 'KILLWAGONS': [('Excellency! Our', 'Excellency!  Our')],
    'AMBUSHHINT': [], 'HOWTOWIN': [], 'SEIZURESEA': [], 'SEIZURELAND': [], 'NOWARSDURINGREV': [], 'NOCOLONIESEITHER': [], 'NOMAYORSDURINGREV': [], 'TOOMANYUNITS': [],         # (and INDEPENDENCE: src/tales.c TALE_WAR)
    # the hints for beginners, 4 to 19 in this order (src/tutor.c).  A text of our own where our screens are not the Amiga's: its words as far as they are true here
    'TUTORIAL4': 'On the {Colony Screen}, you can decide what the colonists in this colony should be doing.  One is producing {%STRING0}.  He could produce {%STRING1} instead.  '
        'To change his job, click on him twice, or drag him to another square or building.  '
        'To take him out, drag him to the right of the line below the buildings.',
    'TUTORIAL5': [('are {%STRING1{ ready', 'is a new {%STRING1{ ready'), ('they will gladly set sail with us and become useful members', 'he will gladly set sail with us and become a useful member')],
    'TUTORIAL6': [('If we move a ship into %STRING1, we', 'If we move a ship there, we')],
    'TUTORIAL7': [('We do this by clicking on the blue \'Hammer\' button at the lower right of the screen.  This shows us what we are currently building, and allows us to change it if we want.',
        'Click on {Build{ at the top of the screen.')],
    'TUTORIAL8': [], 'TUTORIAL9': [], 'TUTORIAL10': [], 'TUTORIAL11': [],
    'TUTORIAL12': [('The blue boxes across the bottom of the screen list', 'The row across the bottom of the screen lists'), (' (the small boxes underneath the ship\'s picture)', ''),
        ('you can send it to Europe by pressing \'{G{\'', 'you can send it to Europe with \'{R{\'')],
    'TUTORIAL13': [], 'TUTORIAL14': [], 'TUTORIAL15': [('from the "fence" to', 'from the right of the line below the buildings to')],
    'TUTORIAL16': [('Food is represented by the "corn" icon; if you are not growing enough food each turn to feed all of your colonists, some of the corn in the colonist window will be covered with red "X"\'es.',
        'At the left you see how much is grown and eaten, and if we are \'Hungry\'.')],
    'TUTORIAL17': 'The European Status Screen shows your home port in %STRING0, %STRING1.  New immigrants line up on the docks to await transport to the New World.  '
        'Get more with {Recruit} or {Train}.  '
        'Drag cargo from a ship to the warehouse to sell it, and back to buy.  The first price there is {bidding}, which we get; the second, in red, {asking}.  '
        'To send a ship back to the New World, press \'{S}\'.',
    'TUTORIAL18': 'Cargo is normally purchased in units of 100.  Since {%STRING0} costs {%NUMBER0$} per unit, we cannot afford 100 units.  To move less, '
        'hold {SHIFT} while you drag the cargo.',
    'TUTORIAL19': [],
    **{f'NATION{n}{p}': [] for n in range(4) for p in 'AB'},
    # our own, for the War and the Congress screens (src/revolution.c): a part a line
    'OURWAR': 'The King\'s army: %NUMBER0 units here, %NUMBER1 still to come, and %NUMBER2 men-o-war.\n\n'
        'He gives up with no town, under %NUMBER3 units here and under 4 to send.\n'
        'We lose if he takes all our ports, or nine tenths of our people, or if the war goes on until 1850.\n'
        'No ship sails to Europe.  Custom houses sell to smugglers.\n'
        '%STRING0 may join us, for more liberty bells: %NUMBER0 of %NUMBER1.\n'
        '%STRING0 is on our side: %NUMBER0 more ships to come.\n'
        'Rebel Sentiment: %NUMBER0%%   Tory Sentiment: %NUMBER1%%\n'
        'Independence requires %NUMBER0%% Rebel Sentiment and a port.\n'
        '(Ships and people at sea or in Europe will be lost.)\n'
        'Press Enter for your score\nThe War of Independence\n'
        'King\'s army: %NUMBER0 regulars, %NUMBER1 cavalry, %NUMBER2 guns, %NUMBER3 ships\n'
        # (and for src/merchant.c, src/envoy.c and src/visit.c, where there is no room)
        '"We will give you %NUMBER2 gold in exchange for your %NUMBER1 %STRING1.  Is this satisfactory?"\n'
        '"We will give you %NUMBER0 %STRING0 in exchange for your %NUMBER1 %STRING1.  Is this satisfactory?"\n'
        '(Jan de Witt would tell more.)\n'
        'Whom shall they attack?\n'
        'Which tribe shall they attack?\n'
        '"No natives live near us."\n'
        ': waits, for this ship is full\n'
        ': will board the next ship to leave\n'
        'They thank you for the trade.\n'
        '(You have brought %NUMBER3 tons.)\n'
        # (and for src/slots.c: what is said in a town's header, and on the page of the saved games)
        'Abandon this colony and all of our hard work?  Once more: yes\n'
        'This colonist forgets the trade?  Once more: yes\n'
        'The last colonist cannot leave while a ship is in port\n'
        'With a stockade three colonists must stay in the town\n'
        'Under siege: only soldiers and dragoons may leave\n'
        'The game is saved.\nThe card cannot be written.\nNothing is saved there.\nThat saved game is damaged.\nThe card failed: start again.  (Error %NUMBER0)',
    # the headings of the foreign affairs report, src/envoy.c
    'OURPOWERS': 'Foreign Affairs\n\nstrangers\npeace\nwar\nTowns\nPeople\nAverage\nMilitary\nNaval\nMerchant\nRebels\nTories\nA native tribe\nNever mind.\n'
        # (and for src/port.c and src/colony.c)
        ': stays.  Click: more\n: boards the next ship.  Click: more\nPress Enter for:\n: bring muskets, horses or tools\n'
        # (and for src/tribes.c, src/slots.c, src/fame.c, src/score.c, src/tax.c, src/notice.c and src/world.c)
        '%STRING0 braves go on the warpath against the %STRING1!\nWhat shall your missionary do?\nSpies report: soldiers of %STRING0 burn one of the %STRING1 villages.\n'
        'S:save  B:score  G:powers  Esc:back\n'
        'What is your name, Your Excellency?\nType a name, then press Enter\nCOLONIZATION HALL OF FAME\nNobody has won fame in the New World yet.\n'
        'In memory of your deeds, the citizens give your name to %STRING0:\nPress Enter for the hall of fame\n'
        'If you hold it, up to 100 tons go into the sea at %STRING0, the tax stays as it was, and Europe trades no more %STRING1 until the boycott is lifted.\n'
        'inefficient government, -1 production\nall are rebels, +2 production\nefficient government again\nfood stores are depleted!\nThe King\'s tax is now\nSave and load\nWord from the %STRING0\n(They want %NUMBER1 gold.)\nIncite Indians',
}


def read():
    """name: its text, as the file has it"""
    parts = lambda f: {k: t for k, t in reversed(re.findall(r'^@([A-Z0-9]+)[ \t]*\n((?:(?!^@[A-Z]).*\n?)*)', f.read_text('latin1'), re.M))}
    return parts(SRC) | {k: re.sub(r'^\^\^.*\n', '', t, flags=re.M).replace('\n__', '\n') for k, t in parts(PAGES).items() if k.startswith('NATION')}         # (without the heading)


CODES = [*range(128, 256), *range(10, 31)]
AGAIN = 31                                                      # and two bytes, the low one first: 4 to 7 bytes that are elsewhere in the bank: how many less 4 in the high two bits, where in the others


def pack(texts):
    """the pairs, in the order of CODES, and the texts with them; a pair may be of pairs.  And how many bytes wait at most while one is taken apart"""
    pairs, need = [], {}
    for code in CODES:
        n = collections.Counter()
        for t in texts: n.update(p for p in zip(t, t[1:]) if p[0] and p[1] and 9 not in p)
        likely = [bytes(p) for p, _ in n.most_common(8)]                    # (counted again without those that overlap: three of a kind are one pair)
        best = max(likely, key=lambda p: (sum(t.count(p) for t in texts), p))
        texts = [t.replace(best, bytes([code])) for t in texts]
        pairs.append(best)
        need[code] = max(need.get(best[0], 1) + 1, need.get(best[1], 1))
    return b''.join(pairs), texts, max(need.values())


def share(texts, at):
    """the texts, from `at` in the bank on, with what an earlier one has already told by where that is"""
    out, own, ends = bytearray(at), bytearray(at), []                       # own: a byte that says itself what it is
    for t in texts:
        i = 0
        while i < len(t):
            n, where = 3, 0
            while n < 7 and i + n < len(t) and not {0, 9} & set(t[i:i + n + 1]):
                p = out.find(t[i:i + n + 1], at)
                while p >= 0 and not all(own[p:p + n + 1]): p = out.find(t[i:i + n + 1], p + 1)
                if p < 0: break
                n, where = n + 1, p
            if n > 3: out += bytes([AGAIN, where & 255, where >> 8 | n - 4 << 6]); own += bytes(3); i += n
            else: out.append(t[i]); own.append(1); i += 1
        ends.append(len(out))
    return bytes(out[at:]), [at] + ends[:-1], ends[-1]


def encode(text, differ):
    if isinstance(differ, str): text, differ = differ, []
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


AQ_PAGE = 108                                                   # (after the woodcuts: tools/aqplus.py)


def by_page(texts, pairs):
    """Three pages of 8 KB, as the Aquarius+ has only one in the memory at a time (it reads them from the card): each with the pairs, and with nothing that is in another.
    And the first text of the second and of the third"""
    out, first, splits = b'', 0, []
    head = 2 * len(texts) + len(pairs)
    while first < len(texts):
        few, many = first + 1, len(texts)
        while few < many:                                       # the most that fit
            n = (few + many + 1) // 2
            if share(texts[first:n], head)[2] <= 8192: few = n
            else: many = n - 1
        data, starts, _ = share(texts[first:few], head)
        starts = [0] * first + starts + [0] * (len(texts) - few)
        out += (b''.join(a.to_bytes(2, 'little') for a in starts) + pairs + data).ljust(8192, b'\0')
        first = few
        splits.append(first)
    assert len(out) == 3 * 8192, len(out)
    return out, splits


def make(out):
    all_texts = read()
    texts = [encode(all_texts.get(k, ''), d) for k, d in TEXTS.items()]
    pairs, texts, deep = pack(texts)
    whole, splits = by_page(texts, pairs)
    assert len(texts) < 256, len(texts)
    (Path(out) / 'texts.bin').write_bytes(whole)
    (Path(out) / 'texts_0.bin').write_bytes(whole[:16384])                     # (the Next's banks)
    (Path(out) / 'texts_1.bin').write_bytes(whole[16384:])
    (Path(out) / 'texts.h').write_text(f'/* made by tools/mkdata.py from tools/texts.py: the Amiga game\'s texts, three pages of 8 KB */\n#ifdef AQPLUS\n#define TEXT_PAGE {AQ_PAGE}\n#else\n#define TEXT_PAGE {2 * BANK}\n#endif\n#define TEXT_SPLIT {splits[0]}\n#define TEXT_SPLIT2 {splits[1]}\nenum {{ '
                                       + ', '.join(f'T_{k}' for k in TEXTS) + ', TEXTS_END };\n#define PAIRS_AT (2 * TEXTS_END)\n#define PAIRS_DEEP ' + str(deep) + '\n')
    return whole


if __name__ == '__main__':
    for k, d in TEXTS.items(): print(k, encode(read()[k], d))
