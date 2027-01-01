"""How a game starts: the title menu, the difficulty, the player's nation, and America in 1492.  The reference for src/start.c (tools/play_check.py, tools/game_check.py).
  * TABLE (LabelsENG @DIFFICULTY; NamesENG @COUNTRY, @HOMEPORT): five levels, four nations.  `hard` is 0-4; every rule that asks for the difficulty takes it from there.
  * TABLE (GameSmallENG @NATION0B ... @NATION3B): the English need 2/3 of the crosses; the French alarm the natives at half the rate; the Spanish attack villages with 50% more; for the Dutch prices
    "do not collapse as quickly" and "recover more quickly".  MANUAL: the Dutch start with a merchantman.  PORT: how much for the Dutch: sales and purchases move a price half as far, and what makes
    prices rise by themselves counts double.
  * The player is always power 0 in the state, and the nation he has chosen changes places with England: power_of().  So the other three are the other three, with their names, colours and advantages.
  * A new game: MANUAL: a ship with a soldier and a pioneer.  AMIGA (hunk 52 +$1BB0): the ship starts at the west side of the sea lane in one of four rows, a fifth of the map apart, drawn by lot: in America any of them, in a new world one of the middle two.
    AMIGA (hunk 54 +$2DB0): the French pioneer is a hardy one; the Spanish soldiers are veterans, and so are anybody's at the two easiest levels.  PORT: 1000 gold for a Discoverer, 300 for an
    Explorer, none for the rest; the King's army grows with the difficulty (the save's, at Conquistador, is the middle one).  The natives of America are where the saved game has them (a new world's: tools/newland.py), in peace, and nobody
    has met anybody.  The other powers have no town: each one's first ship costs nothing (tools/voyages.py).
  * PORT: a town is called the next name on its founder's list that no town has had, or "New colony n".  The names are those of the Amiga saves; the lists and their order are ours."""
import economy, europe, movement as mv, newland, revolution

LEVELS = ['Discoverer', 'Explorer', 'Conquistador', 'Governor', 'Viceroy']
ENGLAND, FRANCE, SPAIN, NETHERLANDS = range(4)
PORTS = ['London', 'La Rochelle', 'Seville', 'Amsterdam']
GOLD = [1000, 300, 0, 0, 0]
ROWS = 14                               # the ship starts in this row, or twice, three or four times as far down
HARDY, VETERAN, EASY = 20, 21, 2
CARAVEL, MERCHANTMAN, SOLDIER, PIONEER = 13, 14, 1, 2
MENU, LEVEL, NATION, QUESTION = 1, 2, 3, 4            # self.title: the screens; QUESTION to QUESTION + 3 those about a new world (tools/newland.py)
STORY = 8                               # and two pages about the nation: its history, and what it is good at
AMERICA, NEW_WORLD, CUSTOM, SETTLED, LOAD = range(5)    # the menu
HALL = 5                                                 # the hall of fame
LINES = {MENU: 6, LEVEL: 5, NATION: 4, **{QUESTION + i: 3 for i in range(4)}}
NO_NAME = 255
TOWNS = [['Jamestown', 'Plymouth', 'Roanoke', 'Boston', 'Charleston', 'Providence', 'Georgetown', 'Halifax', 'Bridgetown', 'New Haven', 'Hartford', 'Baltimore', 'New York', 'Albany', 'Nassau', 'St. Johns', 'Penobscot', 'Barbados', 'Belize City', 'New Jersey'],
         ['Quebec', 'Montreal', 'Port Royal', 'Louisbourg', 'New Orleans', 'Fort Detroit', 'St. Louis', 'Guadeloupe', 'Martinique', 'Cayenne', 'Fort-de-France', 'Port-au-Prince', 'Trois Rivieres', 'Fort Caroline', 'Fort Frontenac'],
         ['Isabella', 'Santo Domingo', 'Havana', 'Veracruz', 'San Juan', 'Santiago de Cuba', 'Caracas', 'Lima', 'Acapulco', 'Port of Spain', 'Santiago', 'Buenos Aires', 'Panama', 'Potosi', 'El Paso', 'San Francisco', 'Los Angeles', 'San Salvador', 'Trinidad'],
         ['New Amsterdam', 'Fort Orange', 'Fort Nassau', 'New Holland', 'Vlissingen', 'Paramaribo', 'Curacao', 'Recife', 'Bahia']]


def names(scenario):
    """every town's name: the scenario's towns first, in their order"""
    return scenario + [n for l in TOWNS for n in l if n not in scenario]


class Start:
    def start_start(self, scenario_names):
        self.hard, self.realm = europe.DIFFICULTY, ENGLAND
        self.title, self.title_pick, self.asked_level = 0, 0, 0
        self.world_kind = None                          # America, or the four answers about a new world
        pool = names(scenario_names)
        self.name_list = [[pool.index(n) for n in l] for l in TOWNS]
        self.named = len(self.cols)                     # the towns the scenario started with
        self.town_name = list(range(self.named))

    def power_of(self, n):
        """which nation power n is, and which power nation n"""
        return self.realm if n == 0 else 0 if n == self.realm else n

    def name_town(self, k):
        n = self.cols[k][2]
        self.town_name.append(next((i for i in (self.name_list[self.power_of(n)] if n < 4 else []) if i not in self.town_name), NO_NAME))

    def title_key(self, k):
        if self.title >= STORY:                         # (title_pick is still the nation)
            if k == 'enter': self.title = NATION
            elif k == 'b':
                self.title += 1
                if self.title == STORY + 2: self.discover(self.asked_level, self.title_pick)
        elif k in ('w', 'x'):
            self.title_pick = (self.title_pick + (1 if k == 'x' else -1)) % LINES[self.title]
        elif k == 'enter':
            self.title, self.title_pick = MENU, 0
        elif k == 'b':
            at = self.title_pick
            if self.title >= QUESTION:
                self.world_kind[self.title - QUESTION] = at
                self.title, self.title_pick = (LEVEL, europe.DIFFICULTY) if self.title == QUESTION + 3 else (self.title + 1, 1)
            elif self.title == LEVEL:
                self.asked_level, self.title, self.title_pick = at, NATION, 0
            elif self.title == NATION:
                self.title = STORY
            elif at == CUSTOM:
                self.world_kind, self.title, self.title_pick = newland.NORMAL[:], QUESTION, 1
            elif at in (AMERICA, NEW_WORLD):
                self.world_kind, self.title, self.title_pick = newland.NORMAL[:] if at else None, LEVEL, europe.DIFFICULTY
            elif at == SETTLED:
                self.title = 0
            elif at == HALL: pass                       # (shown by src/fame.c)
            else:
                self.open_disk()
                self.disk_pick = 0

    def discover(self, hard, nation):
        self.hard, self.realm, self.title, self.named = hard, nation, 0, 0
        for i, u in enumerate(self.units):
            if u[3] != 4 or self.world_kind: self.remove_unit(i)
            if self.world_kind: u[2] = 0                # (no place is kept for the braves of the other world)
        self.cuts, self.names = 0, 1                    # (his own name)
        self.cols.clear(); self.recs.clear(); self.town_name.clear()
        self.world.colonies.clear()
        for bits in (self.land.road, self.land.plow, self.seen): bits[:] = bytes(len(bits))
        self.land.bought = bytes(len(self.land.bought))
        for i in range(len(self.world.m)): self.world.m[i] &= ~(8 | 0x40)
        if self.world_kind:
            self.make_world(self.world_kind)
            for n, v in enumerate(self.village): self.add_brave(n)
        self.gold = GOLD[hard]
        self.force = [15 + 8 * hard, 5 + 5 * hard, 2 + 6 * hard, 2 + 3 * hard]
        y = ROWS * (2 + (self.rnd() & 1) if self.world_kind else 1 + (self.rnd() & 3))
        x = mv.W - 2
        while self.land.t[y * mv.W + x - 1] & 31 == 26: x -= 1
        self.port = [x, y]
        ship = self.new_unit(MERCHANTMAN if nation == NETHERLANDS else CARAVEL, x, y)
        for kind, skill in (SOLDIER, VETERAN if nation == SPAIN or hard < EASY else 28), (PIONEER, HARDY if nation == FRANCE else 28): self.board[self.new_unit(kind, x, y, skill) - 1] = ship
        self.need = self.threshold(0, 3)
        self.recruit = [28] * 3
        for n in range(3): self.recruit[n] = self.fill_docks(False)
        self.sel = 255
        self.select_next()
