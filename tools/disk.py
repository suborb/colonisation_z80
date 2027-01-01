"""Saving and loading, for the reference: what the keys do (src/disk.c).  A saved game here is a copy of the whole state; that the C game's list of variables amounts to the same is what tools/play_check.py checks."""
import copy

SLOTS = 3
MENU, MESSAGE = 1, 2                                            # self.disk: the screens
SAVED, FAILED, NO_GAME, DAMAGED = 1, 2, 3, 4                    # self.disk_said
OWN = ('disk', 'disk_pick', 'disk_said', 'slots', 'card_full', 'events', 'auto', 'auto_seen')          # not part of a saved game


class Disk:
    def disk_start(self):
        self.disk = self.disk_pick = self.disk_said = 0
        self.slots = [None] * (SLOTS + 1)                             # (turn, state), the last one the autosave; a state of None: the file is damaged
        self.card_full = False
        self.auto_seen = 0                                      # (the turn on the page, when it was last opened)
        self.auto = False                                       # is the game saved at the start of each turn?  (Here only which turn it was)

    def open_disk(self):
        self.disk, self.disk_pick = MENU, 0
        self.auto_seen = self.slots[3][0] if self.slots[3] else 0

    def write(self, n): self.slots[n] = self.turn, copy.deepcopy({a: v for a, v in self.__dict__.items() if a not in OWN})

    def disk_key(self, k):
        if self.disk == MESSAGE:
            if k in ('b', 'enter'): self.disk = 0
        elif k in ('w', 'x'):
            while True:
                self.disk_pick = (self.disk_pick + (1 if k == 'x' else -1)) % (2 * SLOTS + 2)
                if not (self.title and 0 < self.disk_pick <= SLOTS): break                      # (at the title there is nothing to save)
        elif k in ('b', 'enter'):
            n = self.disk_pick - 1
            said = 0
            if 0 <= n < SLOTS:
                said = FAILED if self.card_full else SAVED
                if said == SAVED: self.write(n)
            elif n >= SLOTS:
                slot = self.slots[n - SLOTS]
                if slot is None: said = NO_GAME
                elif slot[1] is None: said = DAMAGED
                else: self.__dict__.update(copy.deepcopy(slot[1]))
            self.disk_said, self.disk = said, MESSAGE if said else 0
