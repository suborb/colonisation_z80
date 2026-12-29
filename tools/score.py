#!/usr/bin/env python3
"""The Colonization score, at the end of the game or whenever the player asks.  The reference for src/score.c (tools/play_check.py, tools/game_check.py).  Tags as in tools/economy.py, and
  * MANUAL (the game's manual of 1994, "Scoring"): 1 for a petty criminal or indentured servant, 2 for a free colonist, 4 for a skilled one; 5 for each founding father; 1 for every 1000 gold; 1 for each point of rebel
    sentiment; less the difficulty level + 1 for each native village destroyed; 1 for each liberty bell after another power has joined the war; and for independence won, twice all that, or half as much again if another power was free before, or a quarter if two were.
  * PORT, where the manual gives no figures: a convert counts 1; colonists outside the towns count as those in them; the score is never below 0; nothing for how early independence was declared.  The rating is the score
    times the difficulty level + 1, by 12, in per cent, and names one more of the game's list of honours (TABLE: @SCORE) for every 5 per cent."""
import re
from pathlib import Path
import economy as ec, europe, revolution

ENG = Path(__file__).resolve().parent.parent / 'poc/amiga/Colonization/Exe'
PEOPLE = (0, 1, 2, 3, 4, 5, revolution.CONT_CAVALRY, revolution.CONT_ARMY)      # unit types that are a colonist
RATE_BY, HONOUR = 12, 5


def worth(spec): return 1 if spec in (ec.SERVANT, ec.CRIMINAL, ec.CONVERT) else 2 if spec in (ec.NO_SPECIALTY, 19) else 4


def honours(leader='Raleigh'):
    """(what, its name) from the least to the greatest; the name has the leader's surname in it"""
    text = (ENG / 'GameENG.txt').read_text('latin1').replace('\r', '')
    out = []
    for line in text.split('\n@SCORE\n')[1].split('\n\n')[0].split('\n'):
        what, name = re.match(r'(.*?),\s+(.*)', line).groups()
        out.append((what, name.replace('%STRING0', leader).strip()))
    return out


def lands():
    """what the four nations call the new land (@COLONYNAME), unless the player does"""
    return re.search(r'^@COLONYNAME\n((?:.+\n){4})', (ENG / 'NamesENG.txt').read_text('latin1').replace('\r', ''), re.M)[1].strip().splitlines()


def leaders():
    """the four nations' (@LEADERNAME), who are called so unless the player says otherwise"""
    block = re.search(r'^@LEADERNAME\n((?:[^,\n]+,.*\n){4})', (ENG / 'NamesENG.txt').read_text('latin1').replace('\r', ''), re.M)[1]
    return [line.split(',')[0].strip() for line in block.splitlines()]


class Score:
    def score_start(self):
        self.burned = 0                                 # the villages the player has destroyed
        self.scoring = 0                                # the score is on the screen; when the war is over, how it ended comes first

    def score(self):
        """(citizens, Congress, gold, rebels, villages, bells, total, rating)"""
        people = 0
        for k, c in enumerate(self.cols):
            if c[2] == 0: people += sum(worth(self.recs[k][ec.R_FOLK + 1 + 2 * i]) for i in range(self.recs[k][ec.R_POP]))
        people += sum(worth(self.spec[i]) for i, u in enumerate(self.units) if u[3] == 0 and u[2] in PEOPLE)
        congress, gold = 5 * bin(self.fathers).count('1'), min(self.gold // 1000, 9999)
        lost = self.burned * (self.hard + 1)
        bells = self.liberty if self.rebellion and self.next_father != revolution.HELP else 0
        n = max(0, people + congress + gold + self.rebels + bells - lost)
        if self.rebellion == revolution.WON: n += [n, n >> 1, n >> 2, 0][bin(self.crown[0]).count('1')]
        n = min(n, 9999)
        return people, congress, gold, self.rebels, lost, bells, n, n * (self.hard + 1) // RATE_BY

    def honour(self): return min(len(honours()) - 1, self.score()[-1] // HONOUR)
