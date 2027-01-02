#!/usr/bin/env python3
"""Compare src/economy.c with the reference tools/economy.py: compiles the C for this computer, gives both the same random colonies (on the real map, with random buildings,
people, goods) and the same orders and turns, and compares every byte of the colonies' records, the events and the units made.  Usage: economy_check.py [colonies] [seed]"""
import ctypes, random, re, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import economy as ec, rivals

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'assets/common'
HARNESS = r'''
#include <string.h>
#define __smallc
#define const          /* the map is filled in from Python */
#include "economy.c"
#include "liberty.c"
uint8_t terrain_map[4176], resource_map[2088], road_bits[522], plow_bits[522], ocean_bits[522];
uint8_t bit(const uint8_t *map, uint16_t at) { return (map[at >> 3] >> (at & 7)) & 1; }
uint8_t nu, nc, nv, cx[MAXC], cy[MAXC], cnation[MAXC], cpop[MAXC], wx[MAXV], wy[MAXV], ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU], uflag[MAXU], uspec[MAXU];
uint16_t turn; uint8_t setup[SETUP] = { CONQUISTADOR }; uint8_t power_of(uint8_t n) { return n; }
int16_t crosses, liberty; uint16_t freedom = 30000; uint8_t rebels, tax, next_father = 255, joined;
uint32_t fathers, soldsum;
uint8_t has_father(uint8_t f) { return fathers >> f & 1; }
void earn(uint8_t g, uint16_t n) { soldsum = soldsum * 31 + g * 1000 + n; }
uint8_t page[8192], made[64], nmade, room;
uint16_t rng;
void seed(uint16_t s) { rng = s; }
uint8_t rnd(void) { rng ^= rng << 7; rng ^= rng >> 9; rng ^= rng << 8; return rng >> 8; }
void plat_peek(uint8_t p, uint16_t off, uint8_t *dest, uint16_t len) { memcpy(dest, page + off, len); }
void plat_poke(uint8_t p, uint16_t off, const uint8_t *src, uint16_t len) { memcpy(page + off, src, len); }
uint8_t colony_at(uint8_t x, uint8_t y) { for (int i = 0; i < nc; i++) if (cx[i] == x && cy[i] == y) return i; return 255; }
uint8_t coastal(uint8_t x, uint8_t y) { for (int d = 0; d < 8; d++) { int at = (y + diry[d]) * MAP_W + x + dirx[d]; if (ocean_bits[at >> 3] >> (at & 7) & 1) return 1; } return 0; }
uint8_t holder(uint8_t x, uint8_t y, uint8_t nation) { return 0; }
uint8_t enough_wagons(void) { return 0; }
uint8_t new_unit(uint8_t t, uint8_t x, uint8_t y, uint8_t spec) { if (!room) return 0; room--; made[nmade++] = t; return 1; }
uint8_t claimed(uint8_t x, uint8_t y) { return 0; } uint8_t object(uint8_t kind, uint8_t x, uint8_t y, uint8_t d) { return 0; }
uint8_t open_col = 255, csel, outsider = 255, price[16]; void pay_in(uint8_t n, uint16_t m) { }
uint8_t embattled(uint8_t n) { return 0; } void arm(void) { } uint8_t free_slot(void) { return nu; }
uint16_t warehouse_now(void) { return warehouse(); } uint8_t full_told, heard[64][3], nheard; uint16_t full_goods; void tell_later(uint8_t kind, uint8_t k, uint8_t arg, uint8_t much) { if (kind == EV_FULL) { full_told++; full_goods |= 1 << arg; } if (kind > EV_FULL && nheard < 64) { heard[nheard][0] = kind; heard[nheard][1] = arg; heard[nheard++][2] = much; } }
void turn_of_town(void) { one_turn(); save_colony(); }
void plan_town(void) { plan(); save_colony(); }
'''


KIND = {int(v): k for k, v in re.findall(r'^#define EV_(\w+) (2\d\d)', (ROOT / 'src/game.h').read_text(), re.M)}


class Rng:
    def __init__(self, s): self.x = s
    def __call__(self):
        x = self.x
        x ^= x << 7 & 0xFFFF; x ^= x >> 9; x ^= x << 8 & 0xFFFF
        self.x = x
        return x >> 8


def build(tmp):
    src, lib = Path(tmp) / 'harness.c', Path(tmp) / 'economy.so'
    src.write_text(HARNESS)
    subprocess.run(['cc', '-shared', '-fPIC', '-O1', '-Wall', '-Wno-unknown-pragmas', '-Wno-unused-function', '-D__banked=', f'-I{ROOT}/src', f'-I{DATA}', '-o', str(lib), str(src)], check=True)
    return ctypes.CDLL(str(lib))


def random_record(rnd, coastal):
    r = ec.new_record(coastal)
    for f in ec.FAMILY:                                                 # any level of every family, more often low
        for b in f[:rnd.choice((0, 0, 1, 1, 2, 3))]:
            r[b >> 3] |= 1 << (b & 7)
    r[ec.R_WAREHOUSES] = sum(r[b >> 3] >> (b & 7) & 1 for b in (15, 16))
    r[ec.R_ITEM] = rnd.choice([255] + list(range(ec.NITEMS)))
    ec.put16(r, ec.R_HAMMERS, rnd.choice((0, 20, 60, 150, 400)))
    for g in range(16):
        ec.put16(r, ec.R_GOODS + 2 * g, rnd.choice((0, 0, 1, 3, 30, 99, 100, 190, 205, 310)))
    pop = r[ec.R_POP] = rnd.choice((1, 1, 2, 3, 5, 8, 12, 20, 32))
    squares = list(range(8))
    rnd.shuffle(squares)
    for i in range(pop):
        job = rnd.randrange(20) if not squares or rnd.random() < .5 else rnd.randrange(9)
        if job <= ec.FISHERMAN:
            if squares: r[ec.R_FIELD + squares.pop()] = i
            else: job = ec.IDLE
        r[ec.R_FOLK + 2 * i], r[ec.R_FOLK + 2 * i + 1] = job, job if rnd.random() < .3 else rnd.randrange(29)
    cap = rnd.choice((1, 200, 100 * pop + 100, 4000))
    ec.put16(r, ec.R_BELLS_CAP, cap)
    ec.put16(r, ec.R_BELLS, rnd.choice((0, cap // 3, cap // 2, cap * 96 // 100, cap)))
    ec.put16(r, ec.R_CUSTOM, rnd.randrange(65536))
    r[ec.R_STATUS] = rnd.choice((0, 0, 1, 3))
    r[ec.R_TEACH:ec.R_TEACH + 3] = bytes(rnd.choice((0, 0, 3, 5, 7)) for _ in range(3))
    if rnd.random() < .3:                                               # a town of teachers (perhaps too many, for a school that has burnt), pupils and planters
        r[1] = r[1] & 0x8F | rnd.choice((0, 1, 3, 7, 7)) << 4
        for i in range(pop):
            if i not in r[ec.R_FIELD:ec.R_FIELD + 8] and rnd.random() < .6:
                r[ec.R_FOLK + 2 * i], r[ec.R_FOLK + 2 * i + 1] = rnd.choice((ec.TEACHER, ec.TEACHER, ec.IDLE)), rnd.choice((rnd.randrange(25), rnd.randrange(25), 25, 26, 28))
            elif i in r[ec.R_FIELD:ec.R_FIELD + 8] and rnd.random() < .6:
                r[ec.R_FOLK + 2 * i], r[ec.R_FOLK + 2 * i + 1] = rnd.choice((1, 2, 3, 4)), rnd.choice((28, 19, 28, 25, 26))
    return r


def main(count, seed):
    rnd = random.Random(seed)
    read = lambda n: (DATA / n).read_bytes()
    terrain, resource, ocean = read('terrain.bin'), read('resource_map.bin'), read('ocean.bin')
    road = bytes(rnd.randrange(256) & rnd.randrange(256) for _ in range(522))       # (the save has no roads)
    plow = bytes(rnd.randrange(256) & rnd.randrange(256) for _ in range(522))
    resource = bytearray(resource)                      # (mines are used up; here are more of them)
    for q in range(2088):
        if rnd.random() < .5: resource[q] = resource[q] & 0xF0 | rnd.choice((7, 10, 11))
    land = ec.Land(terrain, resource, road, ocean, plow)
    spots = [(x, y) for y in range(2, 70) for x in range(2, 56) if not land.is_water(x, y)]
    with tempfile.TemporaryDirectory(prefix='colon_econ_') as tmp:
        c = build(tmp)
        arr = lambda name, n: (ctypes.c_uint8 * n).in_dll(c, name)
        val = lambda name: ctypes.c_uint8.in_dll(c, name)
        for name, data in (('terrain_map', terrain), ('resource_map', resource), ('road_bits', road), ('plow_bits', plow), ('ocean_bits', ocean)):
            arr(name, len(data))[:] = data
        cx, cy, cn, page, made = arr('cx', 64), arr('cy', 64), arr('cnation', 64), arr('page', 8192), arr('made', 64)
        c.colony_net.restype = ctypes.c_int16
        c.worker_yield.restype = c.sons.restype = ctypes.c_uint8
        steps, seen = 0, {}
        for n in range(count):
            x, y = rnd.choice(spots)
            human = rnd.random() < .7
            r = random_record(rnd, land.coastal(x, y))
            if not human and r[ec.R_ITEM] >= ec.UNIT_ITEM:
                r[ec.R_ITEM] = ec.NOTHING
            fathers, tax = rnd.randrange(1 << 25) if rnd.random() < .6 else 0, rnd.randrange(76)
            ctypes.c_uint32.in_dll(c, 'fathers').value, val('tax').value = fathers, tax
            col = ec.Colony(land, x, y, r, human, fathers, tax) if human else rivals.Town(land, x, y, r, False)
            col.hard = arr('setup', 2)[0] = rnd.randrange(5)
            cx[0], cy[0], cn[0] = x, y, 0 if human else 1
            val('nc').value, val('nv').value, val('nmade').value = 1, 0, 0
            page[0:128] = r
            abroad = [(rnd.randrange(8), rnd.randrange(8), rnd.randrange(1, 5)) for _ in range(rnd.choice((0, 0, 1, 2)))]         # units that may be experts: nation, type, trade
            val('nu').value = len(abroad)
            for q, (m_, t_, w_) in enumerate(abroad): arr('unation', 160)[q], arr('utype', 160)[q], arr('uspec', 160)[q] = m_, t_, w_
            col.expert = lambda job, col=col, abroad=abroad: any(col.spec(q) == job for q in range(col.pop())) or any(m_ < 4 and t_ <= 5 and w_ == job for m_, t_, w_ in abroad)
            s = rnd.randrange(1, 65536)
            c.seed(ctypes.c_uint16(s)); prng = Rng(s)
            units = []
            def make_unit(t):
                if val_room[0] == 0: return False
                val_room[0] -= 1; units.append(t); return True
            free = lambda d: 1 <= x + ec.DIRS[d][0] <= 56 and 1 <= y + ec.DIRS[d][1] <= 70
            for _ in range(8):
                val_room = [rnd.choice((0, 5, 5, 5))]
                val('room').value = val_room[0]
                op = rnd.choice(('turn', 'turn', 'turn', 'field', 'field', 'indoors', 'indoors', 'clear', 'leave', 'build', 'join')) if human else rnd.choice(('rival turn', 'rival turn', 'plan', 'field'))
                i, d = rnd.randrange(r[ec.R_POP]), rnd.randrange(8)
                before, ev = bytes(r), []
                c.load_colony(0)
                c.compute_colony(); col.compute()
                nets = [c.colony_net(g) for g in range(19)], [col.net(g) for g in range(19)]
                good = ctypes.c_uint8()
                work = [(c.worker_yield(j, ctypes.byref(good)), good.value) for j in range(r[ec.R_POP])], [col.worker_yield(j)[::-1] for j in range(r[ec.R_POP])]
                if op == 'plan':
                    c.plan_town(); col.plan(free)
                elif op == 'rival turn':
                    c.turn_of_town(); col.turn(lambda t: col.pop() < rivals.LIMIT and (col.join(ec.NO_SPECIALTY, free) or True), prng)
                elif op == 'turn':
                    
                    val('nheard').value = 0; val('ev_kind').value = val('ev_count').value = val('full_told').value = 0; ctypes.c_uint16.in_dll(c, 'full_goods').value = 0; cap0 = c.warehouse_now()
                    ctypes.c_int16.in_dll(c, 'crosses').value = ctypes.c_int16.in_dll(c, 'liberty').value = ctypes.c_uint32.in_dll(c, 'soldsum').value = 0
                    c.colony_turn(); sales = []; ev = col.turn(make_unit, prng, lambda g, n: sales.append((g, n)))
                    # the warehouse: told once, when a good that is made to be sold reaches what it holds
                    cap, had = c.warehouse_now(), lambda q, g: q[ec.R_GOODS + 2 * g] | q[ec.R_GOODS + 2 * g + 1] << 8
                    filled = {g for g in (1, 2, 3, 4, 7, 9, 10, 11, 12) if had(r, g) == cap and had(before, g) != cap0}
                    told = ctypes.c_uint16.in_dll(c, 'full_goods').value
                    if val('full_told').value != len(filled) or told != sum(1 << g for g in filled):
                        print(f'colony {n}: full of', filled, 'told', val('full_told').value, hex(told)); return 1
                    news = (ctypes.c_uint8 * 192).in_dll(c, 'heard'); news = [(KIND[news[3 * q]], news[3 * q + 1], news[3 * q + 2]) for q in range(val('nheard').value)]
                    if sorted(news) != sorted(col.told):
                        print(f'colony {n}: told', sorted(news), 'not', sorted(col.told)); return 1
                    for q in news: seen['told ' + q[0]] = seen.get('told ' + q[0], 0) + 1
                    if filled: seen['full'] = seen.get('full', 0) + 1
                    total = 0
                    for g_, n_ in sales: total = (total * 31 + g_ * 1000 + n_) & 0xFFFFFFFF; seen['custom'] = seen.get('custom', 0) + 1
                    if ctypes.c_uint32.in_dll(c, 'soldsum').value != total or ctypes.c_int16.in_dll(c, 'liberty').value != col.net(ec.BELLS):
                        print(f'colony {n}: the custom house or the bells differ', sales); return 1
                    if (ctypes.c_int16.in_dll(c, 'crosses').value, val('rebels').value) != (col.net(ec.CROSSES), col.sons()):
                        print(f'colony {n}: crosses or rebels differ'); return 1
                elif op == 'field': c.order_field(i, d, 0); c.save_colony(); col.order_field(i, d, free)
                elif op == 'indoors': c.order_indoors(i); c.save_colony(); col.order_indoors(i)
                elif op == 'clear': c.clear_trade(i); c.save_colony(); col.clear_trade(i)
                elif op == 'leave':
                    if col.pop() > 1: c.remove_colonist(i); c.save_colony(); col.remove(i)
                elif op == 'build': c.order_build(); c.save_colony(); col.order_build()
                elif r[ec.R_POP] < 32: t, who = rnd.randrange(6), rnd.randrange(29); c.join_colony(0, t, who); col.join(who, free, t)
                steps += 1
                for k, _ in ev or [(op, 0)]:
                    seen[k] = seen.get(k, 0) + 1
                same_ev = op != 'turn' or val('ev_count').value == len(ev)
                if bytes(arr('resource_map', 2088)) != bytes(resource): print('the mines differ'); return 1
                if bytes(page[0:128]) != bytes(r) or nets[0] != nets[1] or work[0] != work[1] or list(made[:val('nmade').value]) != units or not same_ev:
                    print(f'colony {n} at {x},{y} differs after {op} {i} {d}\n  before {before.hex()}\n  C      {bytes(page[0:128]).hex()}\n  Python {bytes(r).hex()}')
                    print('  bytes', [(k, page[k], r[k]) for k in range(128) if page[k] != r[k]], '\n  net   ', nets, '\n  yields', work, '\n  units ', list(made[:val('nmade').value]), units, 'events', val('ev_count').value, ev)
                    return 1
            # found a second colony beside this one, on a square it may be working; the page keeps the last one's record there, as rubbish
            d = rnd.randrange(8)
            at = [(x, y), (x + ec.DIRS[d][0], y + ec.DIRS[d][1])]
            if not (1 <= at[1][0] <= 56 and 1 <= at[1][1] <= 70) or land.is_water(*at[1]):
                continue
            two = [r, ec.new_record(land.coastal(*at[1]))]
            def free2(k):
                def ok(e):
                    sq = at[k][0] + ec.DIRS[e][0], at[k][1] + ec.DIRS[e][1]
                    o = 1 - k
                    return (1 <= sq[0] <= 56 and 1 <= sq[1] <= 70 and sq not in at
                            and not any(two[o][ec.R_FIELD + f] != 255 and (at[o][0] + ec.DIRS[f][0], at[o][1] + ec.DIRS[f][1]) == sq for f in range(8)))
                return ok
            if r[ec.R_FIELD + d] != 255:
                col.place(r[ec.R_FIELD + d], free2(0))
                seen['evicted'] = seen.get('evicted', 0) + 1
            who = rnd.randrange(29)
            ec.Colony(land, *at[1], two[1], True, fathers, tax).join(who, free2(1))
            cx[1], cy[1], cn[1], val('nc').value = *at[1], 0, 2
            c.new_colony(1, who)
            seen['founded'] = seen.get('founded', 0) + 1
            if bytes(page[0:256]) != bytes(two[0] + two[1]):
                print(f'colony {n} at {x},{y}: a colony founded in direction {d} differs in', [(k, page[k], (two[0] + two[1])[k]) for k in range(256) if page[k] != (two[0] + two[1])[k]])
                return 1
    print(f'{count} random colonies, {steps} steps: src/economy.c and tools/economy.py agree on every byte\n  ' + ', '.join(f'{k} {v}' for k, v in sorted(seen.items())))
    return 0


if __name__ == '__main__':
    sys.exit(main(int(sys.argv[1]) if len(sys.argv) > 1 else 10000, int(sys.argv[2]) if len(sys.argv) > 2 else 1))
