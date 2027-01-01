#!/usr/bin/env python3
"""Standing orders: go to, sentry and trade routes.  The reference for src/orders.c (tools/play_check.py, tools/game_check.py).
  * MANUAL, TABLE (@ORDERS, @TRADE, @UNITOPTIONS): a unit can be told to go to a town, to a place, or a ship to Europe; a unit on sentry is passed over, boards the ships that leave its town, and wakes when somebody else's
    unit comes next to it; ships and wagons can follow a trade route of up to four stops, by land or by sea (Europe among them), with up to six goods to unload and six to load at each.  SAVE: twelve routes.
  * PORT: 'o' on the map opens the orders of the chosen unit, or the routes when none is chosen.  They are carried out when given and as each turn begins.  The way is the one with the fewest squares, those with a road
    first among equals, round the towns, villages and units of others; ships do not call at ports on their way.  When somebody is in the way the unit waits; when there is no way it asks for orders.
    A stop loads 100 tons of each good on its list in turn until the holds are full; in Europe it buys as long as there is gold.  A stop that is lost to somebody is passed over; with fewer than two the route ends.
    Nothing says what pillage does but its name.  PORT: whoever can attack, ashore and outside a town, destroys the plowed field on his square, or else the road, and that ends his turn; not beside a town of a power we have
    peace with.  TABLE (@OVERBOARD): a ship throws a hold's cargo away.  MANUAL, TABLE (@SUREDISBAND, @DISBANDSHIP): a unit is disbanded for good, after a question; not a ship at sea that carries units.  PORT: the
    cargo is lost, and the King does not mourn his frigate (tools/king.py).
    Sentries stay so aboard, and wake in the next port, or when their ship is sent against the shore.  A route has a number, not a name.
"""
import combat, europe, economy as ec, movement as mv, powers

SENTRY, ROUTED = 16, 32                         # self.flag
MENU, TOWNS, ROUTES, FIRST, EDIT, DEST, CARGO, DUMP, SURE = range(1, 10)                    # self.orders: the screens
DO_TOWN, DO_PLACE, DO_EUROPE, DO_SENTRY, DO_ROUTE, DO_EDIT, DO_FOUND, DO_PILLAGE, DO_DUMP, DO_DISBAND = range(10)
PIONEER = 2
NONE, NEW, EUROPE = 255, 100, 100
GO, GO_EUROPE, ON_ROUTE = 0, 1, 16              # self.order
LAND, SEA = 1, 2
NROUTES, STOPS, MOST = 12, 4, 6
UNKNOWN, BLOCKED, HARBOUR, FAR = 255, 254, 253, 252
STEP = [dy * mv.W + dx for dx, dy in mv.DIRS]
SIZE = mv.W * mv.H
LANE = 254                                      # flood(): the nearest square of the sea lane


class Orders:
    def orders_start(self):
        self.order = [0] * 160
        self.routes = [dict(kind=0, town=[0] * STOPS, out=[0] * STOPS, load=[0] * STOPS) for _ in range(NROUTES)]
        self.orders = 0
        self.aim = NONE
        self.at_order, self.end_order = NONE, 0
        self.menu = dict(pick=0, list=[], edit=0, route=0, stop=0, what=0)

    def busy(self):
        """is there a question or a screen?"""
        return bool(self.turn > self.last_turn or self.scoring or self.asked or self.choosing or self.declaring or self.sailing or self.plea or self.visit or self.fight or self.talk or self.envoy or self.claim or self.barter
                    or self.rumor or self.disk or self.in_congress or self.open is not None or self.in_europe or self.orders)

    # --- the way
    def flood(self, x, y, ship, goal):
        """how many squares from (x, y) to everywhere, or until the goal: (x, y), or LANE, the nearest square of the sea lane, which it returns"""
        self.dist = dist = [UNKNOWN] * SIZE
        for i in range(SIZE):
            if i % mv.W in (0, mv.W - 1) or i // mv.W in (0, mv.H - 1): dist[i] = BLOCKED
        for c in self.cols:
            if c[0] < mv.W and (c[2] != 0 or ship): dist[c[1] * mv.W + c[0]] = HARBOUR if c[2] == 0 and self.land.coastal(*c[:2]) else BLOCKED
        for v in self.vils:
            if v[0] < mv.W: dist[v[1] * mv.W + v[0]] = BLOCKED
        for u in self.units:
            if u[3] not in (0, 7) and u[0] < mv.W: dist[u[1] * mv.W + u[0]] = BLOCKED
        end = goal[1] * mv.W + goal[0] if isinstance(goal, tuple) else None
        if end is not None: dist[end] = HARBOUR
        start = y * mv.W + x
        dist[start] = 0
        todo = [start]
        for at in todo:
            if goal == LANE and self.land.t[at] & 31 == 26: return at % mv.W, at // mv.W
            if dist[at] >= FAR: continue
            for step in STEP:
                to = at + step
                if not 0 <= to < SIZE: continue
                if dist[to] == HARBOUR:
                    dist[to] = dist[at] + 1
                    if to == end: return goal
                elif dist[to] == UNKNOWN and (self.land.bit(self.land.ocean, to % mv.W, to // mv.W) if ship else not mv.is_water(self.land.t[to])):
                    dist[to] = dist[at] + 1
                    todo.append(to)
        return None

    def walk(self, i, x, y):
        """towards (x, y) as far as the moves go: True when it got there"""
        u = self.units[i]
        if tuple(u[:2]) == (x, y): return True
        if not self.moves[i]: return False
        ship = self.is_ship(i)
        self.flood(x, y, ship, tuple(u[:2]))
        while self.moves[i]:
            left = self.dist[u[1] * mv.W + u[0]]
            if left >= HARBOUR:
                self.flag[i] &= ~ROUTED
                return False
            for road in (True, False):
                d = next((d for d, (dx, dy) in enumerate(mv.DIRS) if 0 <= u[0] + dx < mv.W and 0 <= u[1] + dy < mv.H and self.dist[(u[1] + dy) * mv.W + u[0] + dx] == left - 1
                          and (not road or self.land.bit(self.land.road, u[0] + dx, u[1] + dy)) and self.try_move(i, d)), None)
                if d is not None: break
            else:
                if left == 1 and self.order[i] < ON_ROUTE: self.flag[i] &= ~ROUTED          # (the place itself is closed: near enough)
                return False
            self.look()
            if ship and self.fort_fire(i): return False
            if self.treasure_home(i): return False
            if not ship and self.explore(i): return False
            if tuple(u[:2]) == (x, y): return True
        return False

    # --- trade
    def is_stop(self, r, s):
        t = self.routes[r]['town'][s]
        if t == EUROPE: return not self.rebellion
        return t > 0 and self.cols[t - 1][2] == 0

    def next_stop(self, i):
        """False, and no more orders, when there is no other"""
        r, s = divmod(self.order[i] - ON_ROUTE, STOPS)
        for n in range(1, STOPS):
            if self.is_stop(r, (s + n) % STOPS):
                self.order[i] = ON_ROUTE + r * STOPS + (s + n) % STOPS
                return True
        self.flag[i] &= ~ROUTED
        return False

    def call_at(self, i, k, out, load):
        c = self.colony(k)
        while True:
            g, n = self.take_hold(i, ~out & 0xFFFF)
            if not n: break
            ec.put16(c.r, ec.R_GOODS + 2 * g, c.stock(g) + n)
        more = True
        while more:
            more = False
            for g in range(16):
                n = min(100, self.room(i, g), c.stock(g)) if load >> g & 1 else 0
                if n:
                    self.stow(i, g, n)
                    ec.put16(c.r, ec.R_GOODS + 2 * g, c.stock(g) - n)
                    more = True

    def port_call(self, i, out, load):
        while True:
            g, n = self.take_hold(i, (~out | self.boycott) & 0xFFFF)
            if not n: break
            self.earn(g, n)
            self.adjust_prices(g)
        more = True
        while more:
            more = False
            for g in range(16):
                if load >> g & 1 and not self.boycott >> g & 1:
                    was = self.gold
                    self.buy_goods(i, g)
                    more |= self.gold != was
        self.sail_to_america(i)

    def obey(self, i):
        u = self.units[i]
        if u[0] in (europe.TO_EUROPE, europe.TO_AMERICA) or self.board[i]: return
        for _ in range(2 * STOPS):
            o = self.order[i]
            if u[0] == europe.IN_PORT and o < ON_ROUTE:
                self.flag[i] &= ~ROUTED
                return
            if o == GO:
                if self.walk(i, *self.home[i]): self.flag[i] &= ~ROUTED
                return
            r, s = divmod(o - ON_ROUTE, STOPS) if o >= ON_ROUTE else (0, 0)
            route = self.routes[r]
            if o >= ON_ROUTE and not self.is_stop(r, s):
                if not self.next_stop(i): return
                continue
            if o == GO_EUROPE or route['town'][s] == EUROPE:
                if u[0] == europe.IN_PORT:
                    if self.next_stop(i): self.port_call(i, route['out'][s], route['load'][s])
                    return
                if self.rebellion:
                    self.flag[i] &= ~ROUTED
                    return
                if not self.can_sail(i):
                    if not self.moves[i]: return
                    lane = self.flood(u[0], u[1], True, LANE)
                    if lane is None: self.flag[i] &= ~ROUTED
                    if lane is None or not self.walk(i, *lane): return
                if o == GO_EUROPE: self.flag[i] &= ~ROUTED
                self.sail_to_europe(i)
                return
            if u[0] == europe.IN_PORT:                      # (its stop is on this side)
                self.sail_to_america(i)
                return
            k = route['town'][s] - 1
            if not self.walk(i, *self.cols[k][:2]): return
            if not self.next_stop(i): return
            self.call_at(i, k, route['out'][s], route['load'][s])

    def wake_sentries(self):
        woke = False
        for i, u in enumerate(self.units):
            if self.flag[i] & SENTRY and any(w[3] not in (0, 7) and abs(w[0] - u[0]) < 2 and abs(w[1] - u[1]) < 2 for w in self.units):
                self.flag[i] &= ~SENTRY
                woke = True
        return woke

    def carry_on(self):
        """after a key: whatever orders are still to be carried out, until there is a question"""
        if self.at_order == NONE or self.busy(): return
        did = self.end_order > 1 + self.at_order and self.at_order == 0 and self.wake_sentries()
        while self.at_order < self.end_order:
            i = self.at_order
            if i < len(self.units) and self.units[i][3] == 0 and self.flag[i] & ROUTED:
                did = True
                self.obey(i)
                if self.rumor or self.plea or self.fight:
                    if self.rumor or self.plea: self.sel = i
                    return
            self.at_order += 1
        self.at_order = NONE
        if did and (self.sel == NONE or not self.moves[self.sel] or self.flag[self.sel] & self.PASSED): self.select_next()

    def give(self, i, order):
        self.order[i] = order
        self.flag[i] |= ROUTED
        self.at_order, self.end_order = i, i + 1
        self.orders = 0

    # --- no more of it
    def can_pillage(self, i):
        x, y, kind, _ = self.units[i]
        if not combat.ATT[kind] or self.is_ship(i) or self.board[i] or not self.moves[i] or self.town_at(x, y) is not None: return False
        if any(0 < n < 4 and abs(a - x) < 2 and abs(b - y) < 2 and self.pact_with(n) == powers.PEACE for a, b, n, _ in self.cols): return False
        return bool(self.land.bit(self.land.plow, x, y) or self.land.bit(self.land.road, x, y))

    def pillage(self, i):
        x, y = self.units[i][:2]
        at = y * mv.W + x
        if self.land.bit(self.land.plow, x, y): self.land.plow[at >> 3] &= ~(1 << (at & 7))
        else:
            self.land.road[at >> 3] &= ~(1 << (at & 7))
            self.world.m[at] &= ~8
        self.moves[i] = 0

    def may_disband(self, i): return i + 1 not in self.board              # (in port everybody is ashore)

    def disband(self, i):
        self.holds = [h for h in self.holds if h[0] != i]
        if self.crown[3] == i + 1: self.crown[3] = 0
        self.remove_unit(i)

    # --- the screens
    def list_of(self, screen):
        m, i = self.menu, self.sel
        m['pick'] = 0
        self.orders = screen
        if screen == MENU:
            ship = self.is_ship(i)
            m['list'] = [DO_FOUND] * (self.units[i][2] == PIONEER and self.can_found(i)) + ([] if self.board[i] else [DO_TOWN, DO_PLACE] + [DO_EUROPE] * (ship and not self.rebellion)) + [DO_SENTRY] + [DO_ROUTE] * (ship or self.units[i][2] == europe.WAGON) + [DO_EDIT] \
                + [DO_PILLAGE] * self.can_pillage(i) + [DO_DUMP] * (ship and any(h[0] == i for h in self.holds)) + [DO_DISBAND, NONE]
        elif screen == DUMP: m['list'] = [n for n, h in enumerate(self.holds) if h[0] == i] + [NONE]
        elif screen == SURE:
            m['list'] = [0, NONE] if self.may_disband(i) else [NONE]
            m['pick'] = len(m['list']) - 1
        elif screen == TOWNS:
            u = self.units[i]
            self.flood(u[0], u[1], self.is_ship(i), None)
            m['list'] = [k for k, c in enumerate(self.cols) if c[2] == 0 and 0 < self.dist[c[1] * mv.W + c[0]] < HARBOUR] + [EUROPE] * (self.is_ship(i) and not self.rebellion) + [NONE]
        elif screen == ROUTES:
            kinds = (SEA, LAND) if m['edit'] else (self.route_kind(),)
            m['list'] = [r for r in range(NROUTES) if self.routes[r]['kind'] in kinds] + [NEW] * any(not r['kind'] for r in self.routes) + [NONE]
        elif screen == FIRST: m['list'] = [s for s in range(STOPS) if self.is_stop(m['route'], s)] + [NONE]
        elif screen == DEST:
            sea = self.routes[m['route']]['kind'] == SEA
            m['list'] = [k for k, c in enumerate(self.cols) if c[2] == 0 and (not sea or self.land.coastal(*c[:2]))] + [EUROPE] * (sea and not self.rebellion) + [NONE]

    def route_kind(self): return LAND if not self.menu['edit'] and not self.is_ship(self.sel) else SEA

    def lines(self): return {EDIT: 3 + 3 * STOPS, CARGO: 17}.get(self.orders, len(self.menu['list']))

    def open_orders(self):
        self.menu['edit'] = int(self.sel == NONE)
        self.list_of(ROUTES if self.sel == NONE else MENU)

    def orders_key(self, k):
        m = self.menu
        if k in ('w', 'x'):
            m['pick'] = (m['pick'] + (1 if k == 'x' else -1)) % self.lines()
        elif k == 'enter' or k == 'b' and self.orders not in (EDIT, CARGO) and m['list'][m['pick']] == NONE and self.orders != DEST: self.back()
        elif k == 'b': self.choose(m['pick'])
        if not self.orders and self.sel != NONE and (self.flag[self.sel] & self.PASSED or not self.moves[self.sel]): self.select_next()

    def back(self):
        m = self.menu
        if self.orders in (DEST, CARGO):
            m['pick'] = 1 + 3 * m['stop'] + (0 if self.orders == DEST else 1 + m['what'])
            self.orders = EDIT
        elif self.orders == EDIT: self.list_of(ROUTES)
        else: self.orders = 0

    def choose(self, pick):
        m, i, what = self.menu, self.sel, self.menu['list'][pick] if self.orders not in (EDIT, CARGO) else 0
        r = self.routes[m['route']]
        if self.orders == MENU:
            if what == DO_TOWN: self.list_of(TOWNS)
            elif what == DO_PLACE:
                self.aim, self.sel, self.orders = i, NONE, 0
                self.cur = self.units[i][:2]
            elif what == DO_FOUND:
                self.orders = 0
                self.found(i)
                self.select_next()
            elif what == DO_EUROPE: self.give(i, GO_EUROPE)
            elif what == DO_SENTRY:
                self.flag[i] |= SENTRY
                self.orders = 0
            elif what == DO_PILLAGE:
                self.pillage(i)
                self.orders = 0
            elif what == DO_DUMP: self.list_of(DUMP)
            elif what == DO_DISBAND: self.list_of(SURE)
            else:
                m['edit'] = int(what == DO_EDIT)
                self.list_of(ROUTES)
        elif self.orders == DUMP:
            del self.holds[what]
            self.list_of(DUMP)
            if m['list'] == [NONE]: self.orders = 0
        elif self.orders == SURE:
            self.disband(i)
            self.orders = 0
        elif self.orders == TOWNS and what == EUROPE: self.give(i, GO_EUROPE)
        elif self.orders == TOWNS:
            self.home[i] = tuple(self.cols[what][:2])
            self.give(i, GO)
        elif self.orders == ROUTES:
            if what == NEW:
                what = next(n for n, r in enumerate(self.routes) if not r['kind'])
                self.routes[what] = dict(kind=self.route_kind(), town=[0] * STOPS, out=[0] * STOPS, load=[0] * STOPS)
            m['route'] = what
            self.list_of(FIRST)
            if m['edit'] or len(m['list']) < 3: self.orders, m['pick'] = EDIT, 0            # (with fewer than two stops it is not finished)
        elif self.orders == FIRST: self.give(i, ON_ROUTE + m['route'] * STOPS + what)
        elif self.orders == EDIT:
            m['stop'], part = divmod(max(0, pick - 1), 3)
            if pick == 0: r.update(kind=SEA + LAND - r['kind'], town=[0] * STOPS, out=[0] * STOPS, load=[0] * STOPS)
            elif pick == 1 + 3 * STOPS:
                r['kind'] = 0
                for j, f in enumerate(self.flag):
                    if f & ROUTED and self.order[j] >= ON_ROUTE and (self.order[j] - ON_ROUTE) // STOPS == m['route']: self.flag[j] &= ~ROUTED
                self.list_of(ROUTES)
            elif pick == 2 + 3 * STOPS: self.list_of(ROUTES)
            elif part == 0: self.list_of(DEST)
            elif r['town'][m['stop']]: self.orders, m['pick'], m['what'] = CARGO, 0, part - 1
        elif self.orders == DEST:
            s = m['stop']
            r['town'][s] = 0 if what == NONE else EUROPE if what == EUROPE else what + 1
            if what == NONE: r['out'][s] = r['load'][s] = 0
            self.back()
        elif self.orders == CARGO:
            if pick == 16: return self.back()
            side = r[('out', 'load')[m['what']]]
            new = side[m['stop']] ^ 1 << pick
            if new.bit_count() <= MOST: side[m['stop']] = new

    def aim_key(self, k):
        """a place is being chosen with the cursor"""
        if k == 'b':
            self.home[self.aim] = tuple(self.cur)
            self.give(self.aim, GO)
            self.select_next()
        elif k == 'enter': self.sel = self.aim
        else: return
        self.aim = NONE
