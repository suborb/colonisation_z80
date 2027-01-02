#!/usr/bin/env python3
"""Play the whole C game (src/*.c, compiled for this computer without its pictures) and the Python reference (tools/game_ref.py) side by side: the same random keys, and the whole state
compared after every one.  Now and then both are given gold, goods, a new price or a ship moved to the sea lane, so that trade, voyages and the docks come up often.
It also checks that no code bank calls another.  What it cannot see: 16 bit overflows and the paging (tools/game_check.py plays on the emulated Next for that).
Usage: play_check.py [games] [keys] [first seed]"""
import copy, ctypes, random, re, subprocess, sys, tempfile
from collections import Counter
from copy import deepcopy
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from powers import pair
import congress, economy as ec, europe as eu, natives as na, combat as cb, revolution, score, game_check, game_ref, terrain

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'assets/common'
from disk import SLOTS
score_names = int(re.search(r'NAMES_AT (\d+)', (DATA / 'saves.h').read_text())[1])        # the player's own name, if he gave one
INPUT = dict(terrain_map='terrain.bin', resource_map='resource_map.bin', road_bits='road.bin', plow_bits='plow.bin', seen_bits='seen.bin', ocean_bits='ocean.bin', scenario='scenario.bin', colony_names='names.bin', regions='regions.bin', texts='texts.bin', pedia='pedia.bin')
STUBS = f'#define NO_PIECE {terrain.NPIECES}\n' + '''#define FLAG_COLOUR_0 32
#define LARGE_FLAG 0x80
#include <stdint.h>
#include <string.h>
#include "art_ids.h"
uint8_t page[8192]; int32_t income[16];
uint8_t tune_on; int tunes[64], ntunes; void plat_tune(uint8_t p, uint16_t off) { tunes[ntunes++ & 63] = p << 13 | off; tune_on = 1; } uint8_t sounds[64]; int nsounds; void plat_sound(uint8_t n) { sounds[nsounds++ & 63] = n; } void plat_init(void) {} void plat_frame(void) {} uint8_t the_key, mouse_x, mouse_y, mouse_b, bars; char bar[65]; uint8_t plat_key(void) { return the_key; } uint8_t the_arrows; uint8_t plat_arrows(void) { return the_arrows ? the_arrows : the_key && the_key < 5 ? 1 << (the_key - 1) : 0; } void plat_mouse(void) {} void plat_pointer_start(void) {} void plat_pointer(uint8_t x, uint8_t y, uint8_t s) {} extern int off_screen; int slides; void plat_slide_start(void) { slides++; } void plat_slide(uint8_t x, uint8_t y, uint8_t s) { extern uint8_t slide_pic, px, py; if (slide_pic != 255 ? y > 160 || x % 2 || y % 2 : s && (x != (px < 8 ? 0 : px - 8) || y != (uint8_t)(py - 24))) off_screen++; } void plat_bar(const char *t) { strncpy(bar, t, 64); bars++; } void plat_clear(uint8_t c) {}
uint8_t view_on; extern int off_screen; int square_log[64][2], nsquare; static void squared(int a, int b) { if (nsquare < 64) { square_log[nsquare][0] = a; square_log[nsquare++][1] = b; } } void plat_tile(uint8_t x, uint8_t y, uint8_t n) { view_on = 0; squared(0, n); } void plat_sprite(uint8_t x, uint8_t y, uint8_t n) { squared(1, n); } void plat_piece(uint8_t x, uint8_t y, uint8_t n) { if (n >= NO_PIECE) off_screen++; squared(2, n); } void plat_line(uint8_t a, uint8_t b, uint8_t c, uint8_t d) { if (a && c || a % 16 || c % 16 || b > 175 || d > 175) off_screen++; }
void plat_flag(uint8_t x, uint8_t y, uint8_t c) { if ((c & ~LARGE_FLAG) - FLAG_COLOUR_0 > 7u) off_screen++; } extern uint8_t quiet; extern const uint8_t art_tab[]; int drawn[4096][5], ndrawn;      /* what is drawn: a picture (0, x, y, its number), a frame (1, x, y, colour), a rectangle (2, x, y, colour, width) */
static void drew(int a, int b, int c, int d, int e) { if (!quiet) view_on = 0; if (!quiet && ndrawn < 4096) { int *p = drawn[ndrawn++]; p[0] = a; p[1] = b; p[2] = c; p[3] = d; p[4] = e; } }
void plat_cursor(uint8_t x, uint8_t y, uint8_t c) { drew(1, x, y, c, 0); } extern int off_screen; int faces, face[32][4]; void plat_grow(uint8_t x, uint8_t y) {} void plat_edge(uint8_t x, uint8_t y) {} void plat_shrink(uint8_t x, uint8_t y, uint8_t step) { if (x + 16 / step > 256 || y + 16 / step > 192) off_screen++; } extern uint8_t pedia[]; uint8_t scratch[4200]; void plat_unpack(uint8_t p, uint16_t off, uint8_t to) { for (int i = 0; i < 12; i++) if (pedia[4099 * i] == p && (pedia[4099 * i + 1] | pedia[4099 * i + 2] << 8) == off) { memcpy(scratch, pedia + 4099 * i + 3, 4096); return; } } int end[24]; extern char small[24][65]; static int aside, above; /* (above: the line in row 22 is being written; if it goes on in row 23 it is too long) */ void plat_blit(uint8_t x, uint8_t y, const uint8_t *d) { if (aside) return; if (y == 184) above = 0; if (!quiet && d[3] <= 32 && (d[4] == 24 || d[4] == 8 || d[4] == 1) && !(y & 7) && d[0] == (art_tab + 5 * ART_WOOD)[0]) for (int r = y / 8; r < (y + d[4] + 7) / 8 && r < 24; r++) { memset(small[r] + x / 4, 0, d[3] / 4); end[r] = 0; } if (d[0] == 95) { int *f = face[faces++ & 31]; f[0] = x; f[1] = y; f[2] = x + d[3]; f[3] = y + d[4]; if (f[2] > 256 || f[3] > 192) off_screen += !quiet; } else if (d[0] >= 40 && d[0] < 45) { if (x + d[3] > 256 || y + d[4] > 192 || d[1] || d[2] > 31 || d[3] != 16 || d[4] != 16) off_screen += !quiet; drew(3, x, y, (d[0] - 40) * 32 + d[2], 16); } else drew(0, x, y, (int)((d - art_tab) / 5), d[3]); }
 char small[24][65]; int off_screen;
/* a letter on the wood: small[] has the words as they are read (a gap of 12 pixels or more is as many columns), end[] where each row ends in pixels */
#include "letters.h"
extern uint8_t small_letters; extern int end[24]; int cell[24]; void plat_letter(uint8_t x, uint8_t r, uint8_t ch, uint8_t i) { if (quiet) return; view_on = 0; int w = letter_w[ch - 32 + 96 * (small_letters != 0)]; if (r > 23 || x + w > 256) { off_screen++; return; } if (!end[r]) cell[r] = x / 4; if (x != end[r]) cell[r] = x / 4 > cell[r] || x < end[r] ? x / 4 : cell[r]; if (cell[r] < 64) small[r][cell[r]++] = ch; end[r] = x + w; }
uint8_t plat_screen(uint8_t n) { return 0; } uint8_t mouse_out; uint8_t little_click(void) { return 0; } uint8_t mouse_below(uint8_t dy) { return dy; } void strip_off(void) {} void show_panel(void) {}
void plat_small(uint8_t c, uint8_t r, uint8_t ch, uint8_t i, uint8_t p) { if (quiet) return; view_on = 0; if (c > 63 || r > 23) off_screen++; else small[r][c] = ch; }
void plat_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c) { drew(2, x, y, c, w); if (!quiet) for (int r = (y + 7) / 8; r < (y + h) / 8 && r < 24; r++) if (end[r] = 0, 1) for (int q = (x + 3) / 4; q < (x + (w ? w : 256)) / 4 && q < 64; q++) small[r][q] = 0; }
uint8_t v_mark[64]; void plat_sign(uint8_t c, uint8_t r, uint8_t ch, uint8_t i) { if (quiet) return; view_on = 0; if (r == 22) above = 1; if (c > (r > 21 ? 55 : 63) || r > 23 || (r == 23 && above)) off_screen++; else if (r > 21) small[r][c] = ch; }          /* (the names on the map are not kept) */
uint8_t plat_find(const uint8_t *p, uint8_t v, uint8_t from, uint8_t n) { for (int i = from; i < n; i++) if (p[i] == v) return i; return 255; }
extern uint8_t regions[]; extern uint8_t texts[];
void plat_peek(uint8_t p, uint16_t off, uint8_t *dest, uint16_t len) { memcpy(dest, p == 95 ? scratch + off : p >= 28 && p < 31 ? texts + 8192 * (p - 28) + off : (p == 64 ? regions : page) + off, len); }
uint8_t file_error, files[9][40000], file_new[40000], card_full; int file_len[9], restarts; uint8_t shift_held; uint8_t plat_shift(void) { return shift_held; } void plat_aside(uint8_t on) { aside = on; } void plat_restart(void) { restarts++; } int file_at, file_slot, file_writes, new_len;
uint8_t plat_file_open(uint8_t s, uint8_t w) { file_slot = s; file_writes = w; file_at = 0; return w || file_len[s]; }
uint8_t plat_file_read(uint8_t *to, uint8_t n) { if (file_writes || file_at + n > file_len[file_slot]) return 0; memcpy(to, files[file_slot] + file_at, n); file_at += n; return 1; }
uint8_t plat_file_write(const uint8_t *p, uint8_t n) { if (card_full && file_at > 9000) return 0; memcpy(file_new + file_at, p, n); file_at += n; return 1; }
uint8_t plat_file_close(uint8_t keep) { if (file_writes && keep) { memcpy(files[file_slot], file_new, file_at); file_len[file_slot] = file_at; } return 1; }
void plat_poke(uint8_t p, uint16_t off, const uint8_t *src, uint16_t len) { memcpy((p == 95 ? scratch : p == 64 ? regions : page) + off, src, len); }
'''
KEYS = dict(n=0x300, w=1, e=2, d=4, c=8, x=16, z=32, a=64, q=128, space=0x100, t=0x200, b=0x400, enter=0x800, s=0x1000, g=0x2000, l=0x4000, u=0x8000)

BANK_NUMBER = dict(R=42, A=25, B=24, C=23, D=31, E=33, F=34, G=35, H=36, I=37, J=38, K=39, L=40, M=41, N=6, O=32, P=30, Q=12)
BANK = dict(refuse='Q', siege='R', block='R', might='R', galleon='R', aboard='R', levy='R', first='R', pipe='R', target='Q', tories='A', rise='I', shore='P', haven='K', seize='B', braves='P', demand='H', worth='R', rank='R', mark='G', heresy='K', fame='M', slots='Q', menu='I', wood='G', pedia='N', reports='N', economy='A', hands='L', portrait='L', woodcut='K', lane='C', port='H', dock='C', price='N', raid='M', liberty='M', notice='M', tales='Q', older='Q', stand='B', tutor='P', treasure='R', cargo='Q', anger='M', tax='M', music='M', newland='K', world='B', europe='B', congress='C', visit='H', view='C', where='P', answer='E', steps='L', round='D', natives='D', combat='E', pioneer='F', colony='F', powers='I', disk='F', voyages='G', merchant='G', cities='Q', revolution='G', score='M', battle='O', envoy='H', tribes='Q', orders='J', start='K', rally='A', army='H', king='I', warship='E', slide='P', signs='G', hints='J', amount='O', drag='O', picture='A', news='B', ui='L')         # the code bank each file is in


def news_lines(g): return [e for e in g.events if e[1] not in ('invasion', 'tories', 'seized')]          # (those two are told in a box)


def check_asm(syms):
    """a routine in assembler that is in a code bank can only be called by the C files of that bank"""
    home, calls, at = {}, {}, None
    for f in (ROOT / 'target/zxn').glob('*.asm'):
        section = ''
        for line in f.read_text().splitlines():
            if m := re.match(r'\s+SECTION\s+(\w+)', line): section = m[1]
            if m := re.match(r'(\w+):', line): at = m[1]; home[at] = section; calls[at] = set()
            if (m := re.search(r'\b(?:call|jp|jr)\s+(?:\w+,\s*)?(\w+)', line.split(';')[0])) and at: calls[at].add(m[1])
    for n in home:                                          # (one in the main code that calls such a routine is bound to the bank as well)
        if home[n] == 'code_user': home[n] = next((home[m] for m in calls[n] if home.get(m, '').startswith('BANK')), 'code_user')
    home = {n[1:]: b for n, b in home.items() if n[0] == '_'}
    assert home['plat_file_open'] == 'BANK_34' and home['plat_restart'] == 'BANK_40'
    banked = set(re.findall(r'(\w+)\([^()]*\) __banked;', (ROOT / 'src/plat.h').read_text()))
    for f, (_, wants) in syms.items():
        for n in {w.lstrip('_') for w in wants} & home.keys() - banked:
            m = re.match(r'BANK_(\d+)$', home[n])
            if m and int(m[1]) in BANK_NUMBER.values(): assert f in BANK and BANK_NUMBER[BANK[f]] == int(m[1]), f'{f}.c calls {n}, which is in {home[n]}'


def check_banks():
    """What the compiler does not say: a function that is called from outside its code bank must be __banked, in its prototype and where it is written, and be given no pointers but those we know of,
    as the caller's constants and variables are gone while it runs"""
    next_only = lambda s: re.sub(r'^#ifndef AQPLUS\n(.*?)^#endif\n', r'\1', re.sub(r'^#ifdef AQPLUS\n((?:(?!^#e).*\n)*)(?:#else\n((?:(?!^#e).*\n)*))?#endif\n', lambda m: m[2] or '', s, flags=re.M), flags=re.M | re.S)
    plain = lambda s: re.sub(r'/\*.*?\*/|"(?:\\.|[^"\\])*"', '', s, flags=re.S)
    parts, home, pointers = {}, {}, {}
    for f in (ROOT / 'src').glob('*.c'):
        s = plain(next_only(f.read_text()))
        main_part, _, rest = s.partition('#pragma codeseg ')
        parts[f.stem] = [('main', main_part), (rest.split('\n')[0], rest)]
        assert rest.split('\n')[0] in ('', *(f'BANK_{n}' for n in BANK_NUMBER.values())) and (not rest or BANK_NUMBER[BANK[f.stem]] == int(rest.split('\n')[0][5:])), f'{f.name}: which bank is it in?'
        for where, text in parts[f.stem]:
            for static, name, args, banked in re.findall(r'^(static )?(?:const )?\w+ \*?(\w+)\(([^;{}]*?)\)( __banked)?\s*\{', text, re.M):
                if not static: home[name], pointers[name] = (where, bool(banked)), '*' in args
    headers = ''.join(plain(next_only(f.read_text())) for f in (ROOT / 'src').glob('*.h')) + ''.join(t for p in parts.values() for _, t in p)
    protos = {n: b for n, b in re.findall(r'(?:^|; )(?:extern )?(?:const )?\w+ \*?(\w+)\([^{};=]*\)( __banked)?;', headers, re.M) if n in home}
    for f, two in parts.items():
        own = set(re.findall(r'^static (?:const )?\w+ \*?(\w+)\(', two[0][1] + two[1][1], re.M))
        for where, text in two:
            for name in set(re.findall(r'\b(\w+)\(', text)) & set(home) - own:
                there, banked = home[name]
                if there in ('main', where): continue
                assert banked and protos.get(name) == ' __banked', f'{f}.c (in {where}) calls {name}(), which is in {there} and not __banked'
                assert not pointers[name] or name in ('d_get', 'd_get16', 'd_put', 'd_put16', 'd_copy', 'j_copy', 'put_father'), f'{name}() is given a pointer by {f}.c, from another bank'
    assert sum(b for _, b in home.values()) > 100
    # plat_peek and plat_poke put their page at $C000-$DFFF, over the first half of the code bank: what they copy to or from must not be a bank's variable, wherever it happens to be now
    for f, two in parts.items():
        for text in (t for _, t in two if 'plat_p' in t):
            for body in re.findall(r'^\{\n.*?^\}', text, re.M | re.S):
                statics = {v for l in re.findall(r'^ +static \w+ ([^;]*);', body, re.M) for v in re.findall(r'(\w+)(?:\[[^]]*\])?(?: = [^,]*)?(?:,|$)', l)}
                used = set(re.findall(r'plat_p(?:eek|oke)\([^;]*, &?(\w+), [^,;]*\);', body)) & statics
                assert not used or '#pragma bssseg BANK' not in (ROOT / f'src/{f}.c').read_text(), f'{f}.c: {used} of a plat_peek or plat_poke is in a code bank'


def build(tmp):
    tmp = Path(tmp)
    arrays = ''.join(f'uint8_t {n}[{len((DATA / f).read_bytes()) if n != 'regions' else 8192}] = {{{",".join(map(str, (DATA / f).read_bytes()))}}};\n' for n, f in INPUT.items())
    (tmp / 'stubs.c').write_text(STUBS + arrays)
    objs, syms = [], {}
    for name, src in [('stubs', tmp / 'stubs.c')] + [(n, ROOT / f'src/{n}.c') for n in ('game', 'aboard', 'first', 'pipe', 'where', 'answer', 'steps', 'round', 'wood', 'menu', 'hands', 'portrait', 'woodcut', 'lane', 'treasure', 'cargo', 'braves', 'demand', 'worth', 'rank', 'mark', 'heresy', 'target', 'tories', 'rise', 'shore', 'seize', 'haven', 'port', 'dock', 'price', 'newland', 'economy', 'world', 'europe', 'congress', 'natives', 'visit', 'view', 'combat', 'raid', 'liberty', 'notice', 'tales', 'stand', 'tutor', 'anger', 'pioneer', 'colony', 'powers', 'disk', 'older', 'voyages', 'merchant', 'king', 'levy', 'tax', 'music', 'pedia', 'reports', 'cities', 'revolution', 'army', 'rally', 'warship', 'slide', 'signs', 'score', 'battle', 'envoy', 'tribes', 'orders', 'start', 'names', 'fame', 'amount', 'drag', 'slots', 'refuse', 'galleon', 'siege', 'block', 'might', 'hints', 'picture', 'news', 'ui')]:
        o = tmp / f'{name}.o'
        if name == 'natives':                               # (only its variables: its functions' names are too common)
            src = tmp / 'natives.c'
            src.write_text(re.sub(r'^static (u?int\d+_t [^();]*;)', r'\1', (ROOT / 'src/natives.c').read_text(), flags=re.M))
        # `static` is taken away so that the state can be read; __smallc is z88dk's
        flags = ['-Dstatic=', '-Dmain=game_main'] if name in ('game', 'menu', 'hands', 'europe', 'congress', 'voyages', 'view', 'pioneer') else []
        subprocess.run(['cc', '-c', '-fPIC', '-O1', '-w', '-D__smallc=', '-D__banked=', *flags, f'-I{ROOT}/src', f'-I{DATA}', '-o', str(o), str(src)], check=True)
        objs.append(str(o))
        nm = [l.split() for l in subprocess.run(['nm', str(o)], capture_output=True, text=True, check=True).stdout.splitlines()]
        syms[name] = {l[-1] for l in nm if l[-2] == 'T'}, {l[-1] for l in nm if l[-2] == 'U'}
    check_banks()
    check_asm(syms)
    for b in BANK:                                          # and a bank's own variables are only there while it is (natives.c's are fetched with d_get and the like)
        parts = (ROOT / f'src/{b}.c').read_text().split('#pragma bssseg BANK_', 1)
        own = {v for l in re.findall(r'^u?int\d+_t ([^()=]*);', parts[-1] if len(parts) > 1 else '', re.M) for v in re.findall(r'(\w+)(?:\[[^]]*\])*(?:,|$)', l)} if b != 'natives' else set()
        own -= {'book'}                                     # (disk.c copies it with its bank there)
        for a in syms:
            used = own & {n.lstrip('_') for n in syms[a][1]} if BANK.get(a) != BANK[b] else set()
            assert not used, f'{a}.c uses {used}, in the code bank of {b}.c'
    subprocess.run(['cc', '-shared', '-o', str(tmp / 'game.so'), *objs], check=True)
    return tmp / 'game.so'


def table_of(c):
    """what the lines of the combat analysis make of the two strengths they begin with, and the strengths"""
    u8, i16 = ctypes.c_uint8, ctypes.c_int16
    n = u8.in_dll(c, 'f_facts').value; what, much, base = ((u8 * k).in_dll(c, a)[:] for a, k in (('f_fact', 16), ('f_much', 16), ('f_base', 2)))
    s, land = list(base), 0
    names = 'VETERAN DRAKE CARGO TERRAIN COLONY VILLAGE FORTIFIED ATTACK AMBUSH SPAIN LEVEL FATIGUE UNARMED OPEN NATIVES LAST_HOPE REBELS TORIES'.split()
    for i in range(n):
        side, name, m = what[i] >> 7, names[what[i] & 31], much[i]
        less = bool(what[i] & 64)
        if name == 'LAST_HOPE' and less: s[side] = 0; continue            # (the only town he has: they cannot take it)
        assert less == (name in ('CARGO', 'FATIGUE', 'UNARMED', 'OPEN')) and bool(what[i] & 32) == (name in ('CARGO', 'LEVEL', 'LAST_HOPE')), name
        if name in ('TERRAIN', 'COLONY', 'VILLAGE'):               # (what he has dug counts with the land)
            both = m + (50 if i + 1 < n and names[what[i + 1] & 31] == 'FORTIFIED' else 0); s[side] = (100 + both) * s[side] // 100; land = 1
        elif name == 'FORTIFIED': s[side] = s[side] if land else 150 * s[side] // 100
        elif name == 'CARGO': s[side] -= m
        elif name in ('LEVEL', 'LAST_HOPE'): s[side] += m
        elif name == 'FATIGUE': s[side] = s[side] * {33: 2, 67: 1, 100: 0}[m] // 3
        elif name in ('UNARMED', 'OPEN'): s[side] = s[side] >> (1 if name == 'UNARMED' else 2)
        else: s[side] = (100 + m) * s[side] // 100
    return s, [i16.in_dll(c, 'f_att').value, i16.in_dll(c, 'f_def').value]


KING = 5
TOLD = Counter()
REPORT = [(a, 1) for a in 'f_unit f_x f_y f_who f_end f_fate f_town f_extra f_kind f_foe f_now f_breaks f_facts vx vy'.split()] + [(a, 2) for a in ('f_att', 'f_def', 'f_sum', 'f_base')] + [('f_fact', 16), ('f_much', 16)]


class Both:
    ended = follows = False

    def busy(self): return self.val('open_col').value != 255 or self.val('turn').value > self.g.last_turn or any(self.val(n).value for n in 'title scoring tax_rise choosing declaring sailing plea visit fight talk envoy claim barter rumor disk in_congress in_europe orders'.split())

    def __init__(self, lib, seed, fresh=False):
        self.c = c = ctypes.CDLL(str(lib))
        ctypes.c_uint8.in_dll(c, 'options').value = 0                   # (the states made up below are not looked at first, as drawing a move does; play() has them on)
        self.g = game_check.new_game()
        self.g.boxed = False
        self.rnd, self.seed = random.Random(seed), seed
        page = (DATA / 'colonies.bin').read_bytes()
        self.arr('page', 8192)[:len(page)] = page
        c.congress_start(); c.start_game(); c.natives_start()
        self.g.rng = self.rnd.randrange(1, 65536)
        self.val('rng', ctypes.c_uint16).value = self.g.rng
        self.g.turn = self.val('turn').value = self.rnd.choice((1, self.rnd.randint(1, 150), self.rnd.randint(150, 500)))
        g = self.g
        if fresh:                                       # a new game, by way of the title
            g.turn = self.val('turn').value = 1
            g.title = self.val('title').value = 1
            r = self.rnd
            for n in range(20):                         # (there may be roads and fields in what is there before)
                at = r.randrange(522)
                g.land.road[at] = self.arr('road_bits', 522)[at] = r.randrange(256)
                g.land.plow[at] = self.arr('plow_bits', 522)[at] = r.randrange(256)
            custom = ['x', 'x', 'b'] + [k for _ in range(4) for k in (r.choice((['b'], ['x', 'b'], ['w', 'b'])))]
            self.go(r.choice((['b'], ['x', 'x', 'x', 'x', 'x', 'b', 'x', 'b'], ['x', 'x', 'x', 'x', 'x', 'x', 'b'], ['b', 'b', 'enter', 'b'], ['x', 'b'], ['x', 'b'], ['w', 'w', 'w', 'w', 'b', 'x', 'b', 'enter', 'x', 'b'], custom, custom, custom, custom)) + [r.choice('wx')] * r.randrange(7) + ['b'] + [r.choice('wx')] * r.randrange(6) + r.choice((['b'], ['b', 'enter', 'x', 'b'], ['b', 'x', 'b', 'enter', 'b'])) + ['b', 'w', 'b'])
        else:                                           # (the scenario is a game of England's at Conquistador: here it may be anybody's)
            g.hard, g.realm = self.arr('setup', 66)[0], self.arr('setup', 66)[1] = self.rnd.randrange(5), self.rnd.randrange(4)
            c.name_nations()
        self.plan = []
        self.toward = None                              # the way to the village a unit has been put beside
        self.bound = None                               # the port a ship has been put beside

    def val(self, n, t=None): return (t or (ctypes.c_uint16 if n == 'turn' else ctypes.c_uint8)).in_dll(self.c, n)
    def arr(self, n, k, t=ctypes.c_uint8): return (t * k).in_dll(self.c, n)

    def key(self, k):
        self.g.key(k)
        self.c_key(k)
        assert bool(self.val('war_waits').value) == self.g.war_waits, 'only one of the two has declared war'
        if self.g.war_waits and not self.g.busy():      # (as src/ui.c does)
            self.g.war_waits, self.val('war_waits').value = False, 0
            self.key('t')

    def reports(self, lost, over):
        """attacks on the player are kept to be told (src/battle.c): a town he has lost is always among them, and their tables come to the strengths they give"""
        if not lost and not over or self.val('options').value & 16: return
        kept = [(a, (ctypes.c_uint8 * n).in_dll(self.c, a)) for a, n in REPORT]; was = [v[:] for _, v in kept]
        told = []
        while self.c.battle_due() & 255:
            got, want = table_of(self.c); end, town = self.val('f_end').value, self.val('f_town').value
            assert got == want, f'the table of a fight comes to {got}, not {want}'
            assert town != 3 or self.val('f_unit').value < 64
            told.append((town, self.val('f_unit').value)); TOLD[('lost', 'won', 'evaded')[end] + ('', ', one killed', ', burnt', ', taken')[town]] += 1
        assert len(told) <= 8 and all((3, n) in told for n in lost), f'towns {lost} were taken, and only {told} told'
        for (_, v), o in zip(kept, was): v[:] = o

    def c_key(self, k):
        if k == '$':
            if self.g.open is not None and not self.g.claim and self.g.cols[self.g.open][2] == 0 and self.g.turn <= self.g.last_turn: self.c.buy_item(1); self.val('sure').value = 0
        elif k in 'op': self.c.more_key(1 if k == 'p' else 2)
        else:
            if self.val('at_order').value != 255: self.ended = True
            turn, load = self.val('turn').value, self.val('disk').value          # (a game that is loaded has its own view)
            nation = (ctypes.c_uint8 * 64).in_dll(self.c, 'cnation'); before = nation[:self.val('nc').value]
            self.c.game_key(ctypes.c_uint16(KEYS[k]))
            due, read = self.val('cuts_due', ctypes.c_uint16), 0
            while self.c.sneak_due() & 255: self.val('hint').value = 8; self.c.hint_does(13, 255); self.val('hint').value = 0; read = 1          # (who has attacked or landed is read before any question)
            if read and not due.value: self.c.redraw()
            if was := due.value: due.value = 0; self.c.redraw(); due.value = was          # (as src/ui.c does when the woodcuts have been seen)
            self.reports([n for n in range(len(before)) if not before[n] and nation[n] in (1, 2, 3, KING)] if not load else [], self.val('turn').value != turn)
            if self.val('turn').value != turn: self.ended = not load
            if self.ended and self.val('at_order').value == 255 and not self.busy():       # whoever is to move next is in the view, though others have moved since
                self.ended, at = False, self.val('sel').value
                x, y = (self.val('curx').value, self.val('cury').value) if at == 255 else (self.arr('ux', 256)[at], self.arr('uy', 256)[at])
                if self.follows and x < 58: assert 0 <= x - self.val('vx').value < 16 and 0 <= y - self.val('vy').value < 11, f'unit {at} at {x},{y} is to move, and the view is at {self.val("vx").value},{self.val("vy").value}'

    def differs(self, where):
        for name, got, want in sorted(self.state(), key=lambda x: x[0] in ('seen squares', 'random')):
            if got != want:
                if isinstance(want, (list, bytes)) and len(want) == len(got) and len(want) > 4: got, want = zip(*(((i, x), (i, y)) for i, (x, y) in enumerate(zip(got, want)) if x != y))
                print(f'{where}: {name}: C {got}, reference {want}'[:700])
                return True

    def settle(self, seen):
        """the first turns of a new game, while the others arrive; then the player's own first towns: False when the two games differ"""
        g, r = self.g, self.rnd
        seen[f'new game: level {g.hard}'] += 1
        seen[f'new game: nation {g.realm}'] += 1
        seen['new game: world ' + ('America' if not g.world_kind else ''.join(map(str, g.world_kind)))] += 1
        if self.differs(f'game {self.seed}, new'): return False
        for _ in range(r.choice((0, 3, 20, 70))):
            for n in range(60):
                if not (g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit): break
                self.key('enter' if g.asked else r.choice('xbb'))
            self.key('t')
            if self.differs(f'game {self.seed}, the first turns, {g.turn}'): return False
        for n in range(60):
            if not (g.asked or g.choosing or g.talk or g.claim or g.rumor or g.sailing or g.plea or g.fight or g.visit): break
            self.key('enter' if g.asked else r.choice('xbb'))
        sites = [(x, y) for x in range(2, 56) for y in range(2, 70) if g.is_site(0, x, y)]
        for n in range(r.randint(4, 8)):
            i = g.new_unit(0, 1, 1)
            self.c.new_unit(0, 1, 1, 28)
            x, y = r.choice(sites)
            if not i or not g.is_site(0, x, y): continue
            g.units[i - 1][:2] = self.arr('ux', 160)[i - 1], self.arr('uy', 160)[i - 1] = [x, y]
            g.sel = self.val('sel').value = i - 1
            self.go(['b'])
        for i, u in enumerate(g.units):
            if u[:2] == [1, 1]: g.remove_unit(i); self.c.remove_unit(i)
        g.sel = self.val('sel').value = 255
        if self.differs(f'game {self.seed}, settled'): return False
        seen['towns of the others'] += sum(c[2] in (1, 2, 3) for c in g.cols)
        return True

    def gift(self):
        """change something in both"""
        g, r = self.g, self.rnd
        what = r.randrange(15)
        if what >= 11:
            if g.open is None and not g.in_europe and not g.in_congress:
                self.native_gift()
            return
        if what == 10 and g.open is None:               # every town full of rebels
            for k, c in enumerate(g.cols):
                if c[2] == 0:
                    g.recs[k][ec.R_BELLS:ec.R_BELLS + 2] = g.recs[k][ec.R_BELLS_CAP:ec.R_BELLS_CAP + 2]
                    self.arr('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])
            if r.random() < .5:
                g.liberty = self.val('liberty', ctypes.c_int16).value = g.freedom_level() - 1
            return
        if what == 8:                                   # nearly enough bells
            g.liberty = self.val('liberty', ctypes.c_int16).value = max(0, g.freedom_level() - r.randint(1, 60))
            return
        if what == 9 and g.open is None:                # a town with a custom house, or converts
            k = r.choice([k for k, c in enumerate(g.cols) if c[2] == 0])
            g.recs[k][2] |= 4
            g.recs[k][ec.R_FOLK + 1] = r.choice((27, 27, 4, 16, 17))
            self.arr('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])
            return
        if what == 7:                                   # some history of trade
            i = r.randrange(16)
            g.sold[i] = self.arr('sold', 16, ctypes.c_int32)[i] = r.randint(-3000, 9000)
            return
        if what == 0:
            g.gold = self.val('gold', ctypes.c_uint32).value = r.choice((0, 90, 700, 3000, 20000, 150000))
        elif what == 1:
            i = r.randrange(16)
            g.price[i] = r.randint(eu.PRICE_MIN[i], eu.PRICE_MAX[i])
            self.arr('price', 16)[i] = g.price[i]
        elif what == 2:
            g.tax = self.val('tax').value = r.randrange(76)
        elif what == 6:                                 # what the rest of the world has of a good
            i = r.choice((r.randrange(1, 13), 4))
            g.base[i] = self.arr('base', 16, ctypes.c_int16)[i] = r.choice((-3000, 40, 300, 800, 2500, 12000, 25000))
        elif what == 3 and g.open is None:
            k = r.choice([k for k, c in enumerate(g.cols) if c[2] == 0])
            at = ec.R_GOODS + 2 * r.randrange(16)
            ec.put16(g.recs[k], at, r.choice((30, 100, 199)))
            self.arr('page', 8192)[k * ec.SIZE + at:k * ec.SIZE + at + 2] = bytes(g.recs[k][at:at + 2])
        elif g.open is None and not g.in_europe:        # a ship of the player's to the sea lane, or beside one of his ports
            ships = [i for i, u in enumerate(g.units) if u[3] == 0 and u[2] in eu.SHIPS and u[0] < 240]
            if not ships:
                return
            i = r.choice(ships)
            if what == 4:
                at = [(x, y) for y in range(1, 71) for x in range(1, 57) if g.terrain[y * 58 + x] & 31 == 26 and not g.blocked_for(0, x, y)]
            else:
                port = {(c[0] + dx, c[1] + dy): c[:2] for c in g.cols if c[2] == 0 for dx, dy in game_ref.mv.DIRS
                        if g.land.bit(g.land.ocean, c[0] + dx, c[1] + dy) and not g.blocked_for(0, c[0] + dx, c[1] + dy)}
                at = list(port)
            if not at:
                return
            at = r.choice(at)
            for j, u in enumerate(g.units):
                if j == i or g.board[j] == i + 1:
                    u[:2] = at
                    self.arr('ux', 160)[j], self.arr('uy', 160)[j] = at
            g.sel = self.val('sel').value = i
            if what == 5:                               # (with points to sail in on)
                g.moves[i] = self.arr('umoves', 160)[i] = 6
                self.bound = tuple(port[at])

    def probe_anger(self):
        """who troubles each village, with towns of random sizes and soldiers moved close to some, also over water; then everything is put back"""
        g, r = self.g, self.rnd
        page, xy = self.arr('page', 8192), [self.arr(n, m) for n, m in (('cx', 64), ('cy', 64), ('ux', 160), ('uy', 160))]
        was = [c[:] for c in g.cols], [x[:] for x in g.recs], [u[:] for u in g.units], bytes(page), [list(a) for a in xy]

        def near():
            while True:
                v = r.choice([v for v in g.village if v['x'] != 255])
                x, y = v['x'] + r.randint(-5, 5), v['y'] + r.randint(-5, 5)
                if 1 <= x <= 56 and 1 <= y <= 70 and not any((w['x'], w['y']) == (x, y) for w in g.village) and not any(c[:2] == [x, y] for c in g.cols + g.units):
                    return x, y
        for k, c in enumerate(g.cols):
            if r.random() < .5 and c[2] != 7:
                c[:2] = xy[0][k], xy[1][k] = near()
            g.recs[k][ec.R_POP] = r.choice((1, 3, 6, 9, 20))
            page[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])
        for i, u in enumerate(g.units):
            if u[3] < 4 and u[2] in na.ATTACK and r.random() < .3:
                u[:2] = xy[2][i], xy[3][i] = near()
        self.c.colony_worths()
        got = []
        alive = [n for n, v in enumerate(g.village) if v['x'] != 255]
        for n in alive:
            by = self.c.anger_by(n) & 255
            self.c.mark_village(n, by)
            m = self.arr('v_mark', 64)[n]
            star, m = m >> 7, m & 127
            got.append((star, None if by == 255 else by, self.val('n_strength', ctypes.c_int16).value, m >> 3 & 7 if m & 64 else (m & 7, m & 8 != 0, m >> 4) if m else None))
        want = [(g.village[n]['flags'] >> 2 & 1, *g.anger_by(n), g.mark(n)) for n in alive]
        g.cols, g.recs, g.units = was[:3]
        page[:] = was[3]
        for a, b in zip(xy, was[4]):
            a[:] = b
        return got, want

    def native_gift(self):
        """a unit of the player's beside a village, a tribe's temper, or a mission"""
        g, r = self.g, self.rnd
        n = r.choice([n for n, v in enumerate(g.village) if v['x'] != 255])
        v, t = g.village[n], g.village[n]['tribe']
        if r.random() < .5:
            g.tribe[t]['anger'] = self.arr('t_anger', 8, ctypes.c_int16)[t] = r.choice((0, 10, 24, 30, 49, 55, 74, 80, 99))
            v['anger'] = self.arr('v_anger', 64, ctypes.c_int16)[n] = r.choice((0, 5, 40, 70, 130, 200))
        if r.random() < .2:
            v['mission'] = self.arr('v_mission', 64)[n] = r.choice((0, 16, 255, 1, 2, 3, 17, 18, 19))
        if r.random() < .3:
            v['flags'] |= r.choice((2, 8, 16))
            self.arr('v_flags', 64)[n] = v['flags']
        mine = [i for i, u in enumerate(g.units) if u[3] == 0 and u[0] < 240 and not g.board[i]]
        if not mine or r.random() < .1:
            return
        i, sea = r.choice(mine), r.random() < .35
        if g.units[i][2] in eu.SHIPS and any(b == i + 1 for b in g.board):
            return
        at = [(d, v['x'] - dx, v['y'] - dy) for d, (dx, dy) in enumerate(game_ref.mv.DIRS)]
        at = [(d, x, y) for d, x, y in at if 1 <= x <= 56 and 1 <= y <= 70 and not g.blocked_for(0, x, y) and (g.land.bit(g.land.ocean, x, y) if sea else not g.land.is_water(x, y))
              and not any(c[:2] == [x, y] for c in g.cols)]
        if not at:
            return
        d, x, y = r.choice(at)
        kind, who = (r.choice((13, 14)) if sea else r.choice((0, 0, 1, 2, 3, 5, 5, 12, 12, 12, 12, 11))), r.choice((28, 28, 28, 25, 26, 27, 22, 24, 4))
        g.units[i][:3], g.spec[i], g.moves[i], g.sel = [x, y, kind], who, 6, i
        g.flag[i] = g.work[i] = 0
        for name, value in (('ux', x), ('uy', y), ('utype', kind), ('uspec', who), ('umoves', 6), ('uflag', 0), ('uwork', 0)):
            self.arr(name, 160)[i] = value
        self.val('sel').value = i
        room = eu.HOLDS[kind]
        g.holds = [h for h in g.holds if h[0] != i]
        if sea:
            g.tribe[t]['met'] = r.choice((1, 1, 1, g.tribe[t]['met']))
            self.arr('t_met', 8)[t] = g.tribe[t]['met'] + 2 * g.sold_land[t]
        for _ in range(min(room, r.randrange(4))):
            if len(g.holds) < 60:
                g.holds.append([i, r.randrange(16), r.choice((100, 100, 50, 25, 7))])
        if r.random() < .25 and any(h[0] == i for h in g.holds):      # they have refused the first load before
            v['refused'] = self.arr('v_refused', 64)[n] = next(h[1] for h in g.holds if h[0] == i)
        self.val('nhold').value = len(g.holds)
        for k, h in enumerate(g.holds):
            for name, value in zip(('ship', 'good', 'tons'), h):
                self.arr('hold_' + name, 64)[k] = value
        self.toward = d

    def put_unit(self, i, x, y, kind, who, nation, moves, flag=0):
        g = self.g
        g.empty(i)
        for j in range(self.val('nu').value):           # (as empty() does)
            if self.arr('uboard', 160)[j] == i + 1:
                self.arr('ux', 160)[j] = self.arr('uy', 160)[j] = 255
                self.arr('unation', 160)[j], self.arr('uboard', 160)[j], self.arr('umoves', 160)[j], self.arr('uflag', 160)[j], self.arr('uwork', 160)[j] = 7, 0, 0, 0, 0
        g.units[i][:], g.spec[i], g.moves[i], g.board[i], g.flag[i], g.work[i] = [x, y, kind, nation], who, moves, 0, flag, 0
        for name, value in (('ux', x), ('uy', y), ('utype', kind), ('unation', nation), ('uspec', who), ('umoves', moves), ('uboard', 0), ('uflag', flag), ('uwork', 0)):
            self.arr(name, 160)[i] = value
        self.put_holds()

    def put_holds(self):
        self.val('nhold').value = len(self.g.holds)
        for k, h in enumerate(self.g.holds):
            for name, value in zip(('ship', 'good', 'tons'), h):
                self.arr('hold_' + name, 64)[k] = value

    def go(self, keys, only_c=False):
        for k in keys:
            if only_c: self.c_key(k)
            else: self.key(k)

    def disks(self, lib, seen):
        """at the map: save, or load, and then sometimes load the same game in a new copy of the program, which knows nothing but the file; or a full card, a damaged file.  Returns what it did"""
        g, r, s = self.g, self.rnd, self.rnd.choice((0, 0, 1, 2, 3, 7))
        f = s + (s > 2)                                 # (its file: colony4.sav is the hall of fame)
        what = r.choice(('save', 'save', 'load', 'new', 'new', 'full', 'damage', 'old'))
        keys = lambda n: ['l', 's'] + ['x'] * n + ['b']
        if what == 'full':
            g.card_full = True; self.val('card_full').value = 1
        if what in ('save', 'full', 'new'):
            self.go(keys(1 + s))
            g.card_full = False; self.val('card_full').value = 0
        elif what == 'load':
            self.go(keys(SLOTS + 1 + s))
        elif what == 'old' and g.slots[s] and g.slots[s][1]:         # a game of version 2, which has no war, or of version 1, which has no purses either
            files, lens = self.arr('files', 360000), self.arr('file_len', 9, ctypes.c_int)
            data = bytearray(files[f * 40000:f * 40000 + lens[f]])
            aged = g.slots[s][1].get('aged')            # (made old before: it is loaded as it is)
            assert aged or data[4] & 31 == 19, 'a new version of the saved games: this check has to know it'
            if g.slots[s][0] < 256 and not aged:
                old = r.choice((3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18)) if g.slots[s][1]['rebellion'] else r.choice(range(1, 19))         # (there was no war before version 3)
                data = data[:{1: -1100, 2: -1092, 3: -1085, 4: -1084, 5: -562, 6: -553, 7: -141, 8: -75, 9: -70, 10: -68, 11: -4, 12: 1068, 13: 1069, 14: 1070, 15: 1071, 16: 1073, 17: 1074, 18: 1085}[old] - 1086]          # (the last are the names, 48 + 64 * 16, the options, the turn's high byte, town_off, two bytes of the hints given and rumours)
                data[4], one, two = old, 0, 0
                for x in data:
                    one = one + x & 0xFFFF
                    two = two + one & 0xFFFF
                data += bytes((one & 255, one >> 8, two & 255, two >> 8))
                files[f * 40000:f * 40000 + len(data)], lens[f] = data, len(data)
                was = g.slots[s][1]
                was['aged'] = 1
                if old < 17: was['rumours'] = 0
                was.update(ally=1, hirer=1, aid=[1] * 4, plots=0)
                if old == 1: was['purse'] = [0] * 4; was['arms'] = 0
                if old < 4: was['burned'] = 0
                if old < 5: was['seen'] = bytearray([255] * 522)
                if old < 6: was.update(foe=[0] * 8, mad=0)
                n = was['named']
                if old < 8: was.update(hard=2, realm=0, town_name=list(range(n)) + [255] * (len(was['cols']) - n))
                was['crown'] = [was['crown'][0], 0, was['crown'][2], 0, 0] if old > 8 else [0] * 5              # (the other bytes mean something else since 19)
                if old < 10: was.update(cuts=int(re.search(r'SCENARIO_CUTS (\d+)', (DATA / 'saves.h').read_text())[1]), due=0)
                if old < 11: was['income'] = [0] * 16
                if old < 7: was.update(order=[0] * 160, routes=[dict(kind=0, town=[0] * 4, out=[0] * 4, load=[0] * 4) for _ in range(12)])
                if old < 3: was.update(rebellion=0, going=1, levy=0, force=list(revolution.FORCE0))
            self.go(keys(SLOTS + 1 + s))
        elif what == 'damage' and g.slots[s] and g.slots[s][1]:
            n = self.arr('file_len', 9, ctypes.c_int)[f]
            at = f * 40000 + r.randrange(8, n)
            self.arr('files', 360000)[at] ^= 1 << r.randrange(8)
            g.slots[s] = g.slots[s][0], None
            self.go(keys(SLOTS + 1 + s))
        seen['disk ' + what + f' {g.disk_said}'] += 1
        if what == 'new':
            for got in self.state():
                if got[1] != got[2]: return
            self.go('b')
            other = Path(str(lib) + f'.{seen["disk new 1"]}.so')
            other.write_bytes(Path(lib).read_bytes())
            files, lens = bytes(self.arr('files', 360000)), list(self.arr('file_len', 9, ctypes.c_int))
            self.c = c = ctypes.CDLL(str(other))
            self.ended = False
            page = (DATA / 'colonies.bin').read_bytes()
            self.arr('page', 8192)[:len(page)] = page
            c.congress_start(); c.start_game(); c.natives_start()
            self.arr('files', 360000)[:], self.arr('file_len', 9, ctypes.c_int)[:] = files, lens
            self.val('ev_count').value = len(news_lines(g))
            if r.random() < .5:                         # (by way of the title)
                self.val('title').value = 1
                self.go(r.choice((['x'] * 4, ['w'] * 2)) + ['b'] + (['x'] * (1 + s) if r.random() < .5 else ['w'] * (SLOTS - s)) + ['b'], True)
            else: self.go(keys(SLOTS + 1 + s), True)
            self.go(keys(SLOTS + 1 + s))                        # (and once more in both, so that both have been at the same screens)

    def school(self):
        """into a town with a school of some kind, and people with and without trades, some of them teaching or planting"""
        g, r = self.g, self.rnd
        k = r.choice([k for k, c in enumerate(g.cols) if c[2] == 0] or [None])
        if k is None: return
        rec, n = g.recs[k], r.choice((1, 2, 4, 4, 6, 10))
        rec[1] = rec[1] & 0x8F | r.choice((0, 1, 3, 3, 7, 7)) << 4
        rec[0] = rec[0] & 0xF8 | r.choice((0, 0, 1))
        rec[ec.R_FOLK:ec.R_FOLK + 64] = bytes(64)
        rec[ec.R_FIELD:ec.R_FIELD + 8] = bytes([255] * 8)
        rec[ec.R_POP] = n
        c = g.colony(k)
        for i in range(n):
            rec[ec.R_FOLK + 2 * i], rec[ec.R_FOLK + 2 * i + 1] = ec.IDLE, r.choice((28, 28, 25, 26, 27, 19, r.randrange(29), r.randrange(29))) if r.random() < .6 else r.randrange(25)
            if c.may_teach(i) and r.random() < .6: rec[ec.R_FOLK + 2 * i] = ec.TEACHER
            elif i < 8 and r.random() < .4 and g.free(k)(i): rec[ec.R_FOLK + 2 * i], rec[ec.R_FIELD + i] = r.randrange(1, 5), i
        rec[ec.R_TEACH:ec.R_TEACH + 3] = bytes(r.randrange(8) if i < c.count(ec.TEACHER) else 0 for i in range(3))
        ec.put16(rec, ec.R_GOODS, 100)
        g.cols[k][3] = self.arr('cpop', 64)[k] = n
        self.arr('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = rec
        if r.random() < .5:
            g.sel = self.val('sel').value = 255
            g.cur = list(g.cols[k][:2])
            self.val('curx').value, self.val('cury').value = g.cur
            self.plan = ['enter'] + ['space'] * r.randrange(n + 1) + [r.choice(('t', 'o', 'p'))] + r.choice((['p'], ['t'], []))
        else: self.plan = ['t', 't']

    def forts(self):
        """a fort or fortress, with guns or without, and a ship of an enemy that is about to pass it"""
        g, r = self.g, self.rnd
        k = r.choice([k for k, c in enumerate(g.cols) if c[2] < 4 and g.land.coastal(c[0], c[1])] or [None])
        if k is None: return
        c = g.cols[k]
        g.recs[k][0] = g.recs[k][0] & 0xF8 | r.choice((1, 3, 3, 7, 7))
        self.arr('page', 8192)[k * ec.SIZE] = g.recs[k][0]
        other = r.randrange(1, 4) if c[2] == 0 else 0
        if not g.rebellion:
            p = pair(c[2], other)
            g.pact[p] = self.arr('pact', 6)[p] = r.choice((0, 1, 2, 2, 2, 2))
        for _ in range(r.choice((0, 0, 1, 3))):
            i = g.slot()
            if i < min(150, len(g.units)): self.put_unit(i, c[0], c[1], 11, 28, c[2], 0, 1)
        if other:                                       # (theirs wanders past)
            i, n = g.slot(), 5 if g.rebellion else other
            at = [(c[0] + dx, c[1] + dy) for dx in range(-2, 3) for dy in range(-2, 3)]
            at = [(x, y) for x, y in at if 1 <= x <= 56 and 1 <= y <= 70 and g.land.bit(g.land.ocean, x, y) and not g.blocked_for(n, x, y)]
            if at and n != 5 and i < min(150, len(g.units)): self.put_unit(i, *r.choice(at), r.randrange(13, 19), 28, n, 6)
            return
        near = [(c[0] + dx, c[1] + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)]
        sea = lambda x, y: 1 <= x <= 56 and 1 <= y <= 70 and g.land.bit(g.land.ocean, x, y) and not g.blocked_for(0, x, y)
        at = [(d, x - dx, y - dy) for x, y in near if sea(x, y) for d, (dx, dy) in enumerate(game_ref.mv.DIRS) if sea(x - dx, y - dy)]
        i = g.slot()
        if at and i < min(150, len(g.units)):
            d, x, y = r.choice(at)
            self.put_unit(i, x, y, r.randrange(13, 19), 28, 0, r.choice((3, 6, 12)))
            g.sel = self.val('sel').value = i
            self.toward = d

    def small_row(self, n): return bytes(((ctypes.c_uint8 * 65) * 24).in_dll(self.c, 'small')[n])[:64].replace(b'\0', b' ').decode('latin1')

    def uprising(self):
        """the War of Independence: nearly there; or a battle of it, or near its end"""
        g, r, R = self.g, self.rnd, revolution
        cause = self.arr('cause', 7)
        if not g.rebellion:
            g.rebels = self.val('rebels').value = r.choice((49, 50, 50, 50, 63, 100))
            g.force = [r.choice((0, 1, 3, 9)) if r.random() < .3 else n for n in g.force]
            cause[3:] = g.force
            for i, u in enumerate(g.units):             # veterans, and people abroad
                if u[3] == 0 and u[2] in (0, 1, 4) and r.random() < .5:
                    u[2], g.spec[i] = r.choice((1, 4)), r.choice((21, 21, 28))
                    self.arr('utype', 160)[i], self.arr('uspec', 160)[i] = u[2], g.spec[i]
            self.plan = ['l', 't'] + (['x', 'b'] if r.random() < .8 else ['b'])
            return
        what = r.randrange(8)
        ports = g.ports()
        i = g.slot()
        if what == 0:                                   # nearly enough bells; or many since
            if g.next_father != R.HELP: g.liberty = self.val('liberty', ctypes.c_int16).value = r.choice((0, 700, 4000, 20000, 31995))
            else: g.liberty = self.val('liberty', ctypes.c_int16).value = max(0, g.freedom_level() - r.randint(1, 40))
        elif what == 1:                                 # what he has left
            g.force = [r.choice((0, 0, 1, 2, 6, 12)) for _ in range(4)]
            cause[3:] = g.force
        elif what == 2 and r.random() < .3 and any(u[3] == R.KING and u[2] != R.MAN_O_WAR for u in g.units):             # many of his men gone
            ashore = sum(u[3] == R.KING and u[2] != R.MAN_O_WAR for u in g.units)
            for j, u in enumerate(g.units):
                if u[3] == R.KING and r.random() < (ashore - 7) / ashore: self.put_unit(j, 255, 255, u[2], g.spec[j], 7, 0)
            g.force = [r.choice((0, 1, 2, 3)), r.choice((0, 5)), r.choice((0, 5)), r.choice((0, 2))]
            cause[3:] = g.force
            g.levy = cause[2] = r.choice((1, 2))
        elif what == 3 and ports and r.random() < .3:   # his towns; the balance of the people
            for k in r.sample(ports, r.randint(1, len(ports)) if r.random() < .3 else 1):
                g.cols[k][2] = self.arr('cnation', 64)[k] = R.KING
                for j, u in enumerate(g.units):
                    if u[3] == 0 and u[:2] == g.cols[k][:2]: self.put_unit(j, 255, 255, u[2], g.spec[j], 7, 0)
            if not any(c[2] == 0 for c in g.cols): g.cols[ports[0]][2] = self.arr('cnation', 64)[ports[0]] = 0
        elif what == 4 and r.random() < .1:
            g.turn = self.val('turn').value = r.choice((606, 607, 608))
        elif what == 7:                                 # one of our ships on the sea lane, or beside a man-o-war
            ships = [j for j, u in enumerate(g.units) if u[3] == 0 and g.is_ship(j) and u[0] < 240] or [i] * (i < min(150, len(g.units)))
            sea = [(x, y) for y in range(2, 70) for x in range(2, 56) if g.land.bit(g.land.ocean, x, y) and not g.blocked_for(0, x, y)]
            lane = [s for s in sea if g.terrain[s[1] * 58 + s[0]] & 31 == 26]
            if not ships: return
            j, (x, y) = r.choice(ships), r.choice(lane if r.random() < .3 else sea)
            self.put_unit(j, x, y, r.choice((16, 17, 18)), 28, 0, 6)
            g.sel = self.val('sel').value = j
            i, d = g.slot(), r.randrange(8)
            at = x + game_ref.mv.DIRS[d][0], y + game_ref.mv.DIRS[d][1]
            if i < min(150, len(g.units)) and at in sea and not g.blocked_for(R.KING, *at):
                self.put_unit(i, *at, R.MAN_O_WAR, 28, R.KING, 0)
                self.toward = d
        elif i < 150 and i < len(g.units):              # his men beside ours, on either's move
            mine = [c[:2] for c in g.cols if c[2] == 0] + [u[:2] for u in g.units if u[3] == 0 and u[0] < 240]
            at = r.choice(mine)
            near = [(d, at[0] + dx, at[1] + dy) for d, (dx, dy) in enumerate(game_ref.mv.DIRS)]
            near = [(d, x, y) for d, x, y in near if 1 <= x <= 56 and 1 <= y <= 70 and not g.blocked_for(R.KING, x, y)]
            if near:
                d, x, y = r.choice(near)
                sea = g.land.is_water(x, y)
                if sea and not g.land.bit(g.land.ocean, x, y): return
                self.put_unit(i, x, y, R.MAN_O_WAR if sea else r.choice((6, 6, 8, 11)), 28, R.KING, 3)
                j = next((j for j, u in enumerate(g.units) if u[3] == 0 and u[:2] == list(at) and not g.board[j]), None)
                if j is not None and r.random() < .6:
                    u = g.units[j]
                    if not g.is_ship(j): u[2], g.spec[j] = r.choice((1, 4, 7, 9, 9, 11)), r.choice((21, 28))
                    g.moves[j], g.sel = 6, j
                    self.arr('utype', 160)[j], self.arr('uspec', 160)[j], self.arr('umoves', 160)[j], self.val('sel').value = u[2], g.spec[j], 6, j
                    self.toward = d

    def rivalry(self):
        """peace, war or no treaty between the powers; and one of their soldiers beside an enemy"""
        g, r = self.g, self.rnd
        for p in range(6):
            if r.random() < .5:
                g.pact[p] = self.arr('pact', 6)[p] = r.choice((0, 1, 2, 2))
                g.until[p] = self.arr('pact_until', 6, ctypes.c_uint16)[p] = r.choice((0, 0, g.turn, g.turn + 9))
        if r.random() < .3:
            g.gold = self.val('gold', ctypes.c_uint32).value = r.choice((0, 200, 290, 310, 450, 800, 5000, 40000))
        if r.random() < .3:                             # what is in their purses
            for n in (1, 2, 3):
                g.purse[n] = self.arr('purse', 4, ctypes.c_uint16)[n] = r.choice((0, 199, 200, 250, 599, 600, 799, 800, 999, 1000, 5000, 59990, 60000))
        if r.random() < .1:
            g.fathers ^= 1 << 19
            self.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        if r.random() < .5:                             # a ship on an errand, somewhere at sea
            n = r.randrange(1, 4)
            i = g.slot()
            sea = [(x, y) for y in range(1, 71) for x in range(1, 57) if g.land.bit(g.land.ocean, x, y) and not g.blocked_for(n, x, y)]
            errand = r.choice((100, 101))
            for _ in range(40):
                goal = r.choice([c[:2] for c in g.cols if c[2] not in (n, 7)]) if errand == 101 else [r.randint(1, 56), r.randint(1, 70)]
                near = [s for s in sea if max(abs(s[0] - goal[0]), abs(s[1] - goal[1])) <= 9]
                if near and (errand == 101 or g.is_site(n, *goal)):
                    if i < len(g.units):
                        self.put_unit(i, *r.choice(near), r.choice((14, 15)), errand, n, 12)
                        g.home[i] = tuple(goal)
                        self.arr('uhx', 160)[i], self.arr('uhy', 160)[i] = goal
                        g.work[i] = self.arr('uwork', 160)[i] = r.choice((0, 0, 0, 28))
                    break
        n = r.randrange(1, 4)
        men = [i for i, u in enumerate(g.units) if u[3] == n and u[2] in (0, 1, 4, 11)]
        foes = [m for m in range(4) if g.at_war(n, m)]
        if not men or not foes:
            return
        m = r.choice(foes)
        at = [c[:2] for c in g.cols if c[2] == m] if r.random() < .7 else [u[:2] for u in g.units if u[3] == m and u[0] < 240 and u[2] < 13 and not g.land.is_water(u[0], u[1])]
        if not at:
            return
        a = r.choice(at)
        spots = [(a[0] + dx, a[1] + dy) for dx, dy in game_ref.mv.DIRS]
        spots = [(x, y) for x, y in spots if 1 <= x <= 56 and 1 <= y <= 70 and not g.land.is_water(x, y) and not g.blocked_for(n, x, y)]
        if not spots:
            return
        i = r.choice(men)
        self.put_unit(i, *r.choice(spots), r.choice((1, 1, 4, 11, 11, 0)), r.choice((28, 21, 25, 26, 24, 28)), n, 3, r.choice((0, 0, 2)))
        for j, u in enumerate(g.units):                 # and now and then nobody is left to defend the place
            if u[:2] == list(a) and u[3] == m and u[2] < 13 and r.random() < .6:
                self.put_unit(j, *a, r.choice((0, 0, 1, 11, 12)), r.choice((28, 21, 26)), m, 3, r.choice((0, 0, 1, 2)))

    def dig(self):
        """a pioneer with some of his tools gone, near a town or a village or anywhere, perhaps on land bought from the natives; and a lumber mill"""
        g, r = self.g, self.rnd
        near = r.choice([c[:2] for c in g.cols if c[2] == 0] + [[v['x'], v['y']] for v in g.village if v['x'] != 255])
        x, y = near[0] + r.randint(-4, 4), near[1] + r.randint(-4, 4)
        how = r.random()
        if how < .3:                                    # forest that hides a prime resource, or loses one
            hidden = lambda x, y: g.land.cleared[(y * 58 + x) >> 1] >> 4 * (x & 1) & 15         # (58 is even)
            x, y = r.choice([(x, y) for y in range(1, 71) for x in range(1, 57) if 8 <= ec.terrain_row(g.land.at(x, y)) < 16 and hidden(x, y) != g.land.resource(x, y)] or [(x, y)])
        elif how < .5:                                  # land across the water from the nearest village
            here = lambda x, y: g.region[y * 58 + x]
            x, y = r.choice([(x, y) for v in g.village if v['x'] != 255 for x in range(max(1, v['x'] - 3), min(57, v['x'] + 4)) for y in range(max(1, v['y'] - 3), min(71, v['y'] + 4))
                             if not g.land.is_water(x, y) and here(x, y) != here(v['x'], v['y'])] or [(x, y)])
        elif how < .65:                                 # in a town, to hand in what is left
            x, y = r.choice([c[:2] for c in g.cols if c[2] == 0])
        people = [i for i, u in enumerate(g.units) if u[3] == 0]
        if not people or not (1 <= x <= 56 and 1 <= y <= 70) or g.land.is_water(x, y) or g.blocked_for(0, x, y):
            return
        i = r.choice(people)
        self.put_unit(i, x, y, 2, r.choice((28, 28, 20, 20, 24)), 0, 3)
        g.work[i] = self.arr('uwork', 160)[i] = 16 * r.randrange(5)
        g.sel = self.val('sel').value = i
        if r.random() < .3:
            at = y * 58 + x
            g.land.bought = bytearray(g.land.bought)
            g.land.bought[at >> 3] |= 1 << (at & 7)
            self.arr('regions', 6786)[6264 + (at >> 3)] = g.land.bought[at >> 3]
        k = r.choice([k for k, c in enumerate(g.cols) if c[2] == 0])
        g.recs[k][4] |= 0x10 if r.random() < .5 else 0
        ec.put16(g.recs[k], ec.R_GOODS + 10, r.choice((0, 60, 190)))
        self.put_town(k)

    def plot(self):
        """into a town with natives' land beside it (or a pioneer on such land), with a tribe that knows us, some mood, some money and few or many people; the next key is likely to raise the matter"""
        g, r, i16 = self.g, self.rnd, ctypes.c_int16
        for t in range(8):
            if r.random() < .2 and not g.sold_land[t]:          # (one that does not know us says nothing)
                g.tribe[t]['met'] = self.arr('t_met', 8)[t] = 0
            else:
                g.tribe[t]['met'], g.tribe[t]['anger'] = 1, r.choice((0, 24, 25, 49, 50, 74, 75, 90))
                if r.random() < .1: g.sold_land[t] = r.choice((3, 40, 126, 127))
                self.arr('t_met', 8)[t], self.arr('t_anger', 8, i16)[t] = 1 + 2 * g.sold_land[t], g.tribe[t]['anger']
        g.gold = self.val('gold', ctypes.c_uint32).value = r.choice((0, 300, 1000, 5000, 150000))
        if r.random() < .3:
            spots = [(x, y) for x in range(1, 57) for y in range(1, 71) if g.whose_land(x, y) and not g.blocked_for(0, x, y) and g.town_at(x, y) is None]
            people = [i for i, u in enumerate(g.units) if u[3] == 0]
            if spots and people:
                i = r.choice(people)
                self.put_unit(i, *r.choice(spots), 2, r.choice((28, 20)), 0, 3)
                g.work[i] = self.arr('uwork', 160)[i] = 0
                g.sel = self.val('sel').value = i
                self.plan = [r.choice('bg')]
            return
        towns = [(k, d) for k, c in enumerate(g.cols) if c[2] == 0 for d, (dx, dy) in enumerate(game_ref.mv.DIRS) if g.whose_land(c[0] + dx, c[1] + dy) and g.recs[k][ec.R_FIELD + d] == ec.NOBODY]
        if towns:
            k, d = r.choice(towns)
            g.sel = self.val('sel').value = 255
            g.cur = list(g.cols[k][:2])
            self.val('curx').value, self.val('cury').value = g.cur
            name = {v: n for n, v in game_ref.KEY_DIR.items()}
            self.plan = ['enter'] + ['space'] * r.randrange(3) + [name[d]]

    def council(self):
        """a turn at whose end the missionaries of another power incite a tribe, often against the player"""
        g, r = self.g, self.rnd
        for n, v in enumerate(g.village):
            v['mission'] = self.arr('v_mission', 64)[n] = next((p for p in r.sample((1, 2, 3), 3) if v['x'] != 255 and g.town_near(p, n)), 255)
        for p in range(6): g.pact[p] = self.arr('pact', 6)[p] = 2 if p < 3 else 1
        for t in range(8):
            g.tribe[t]['met'] = 1
            self.arr('t_met', 8)[t] = 1 + 2 * g.sold_land[t]
        for _ in range(60):
            rng = r.randrange(1, 65536)
            h = game_ref.Game.__new__(game_ref.Game)
            h.__dict__.update({a: v if a in ('slots', 'land') else deepcopy(v) for a, v in g.__dict__.items() if a != 'land'}, land=deepcopy(g.land))
            h.rng = rng
            h.end_turn()
            if h.plea == 11 and h.wish['foe'] == 0:
                g.rng = self.val('rng', ctypes.c_uint16).value = rng
                self.plan = ['t']
                return

    def city(self):
        """a lost city, with somebody of the player's beside it: often a scout, now and then with de Soto in the Congress, or no room for new units but one or none"""
        g, r = self.g, self.rnd
        if r.random() < .2:
            g.fathers ^= 1 << 7
            self.arr('father_bits', 4)[0] ^= 1 << 7
        if r.random() < .03 and self.seed % 3 == 0:     # no room for more units
            while g.slot() < 160:
                n = g.new_unit(12, *r.choice([c[:2] for c in g.cols if c[2] == 0])) - 1
                self.val('nu').value = len(g.units)
                self.arr('uhx', 160)[n], self.arr('uhy', 160)[n] = g.home[n]
                self.put_unit(n, *g.units[n][:3], 28, 0, 0)
        near = r.choice([(c[0], c[1]) for c in g.cols if c[2] == 0] + [(v['x'], v['y']) for v in g.village if v['x'] != 255])
        free = lambda x, y: 1 <= x <= 56 and 1 <= y <= 70 and not g.land.is_water(x, y) and not g.blocked_for(0, x, y) and g.town_at(x, y) is None and g.village_at(x, y) is None
        sites = [(x, y) for x in range(near[0] - 12, near[0] + 13) for y in range(near[1] - 12, near[1] + 13) if free(x, y)]
        loaded = r.random() < .3
        if loaded or r.random() < .5:                   # at the limit of what is near a village, or beyond it
            apart = lambda s: min([max(abs(s[0] - v['x']), abs(s[1] - v['y'])) for v in g.village if v['x'] != 255] or [99])
            sites = [(x, y) for y in range(1, 71) for x in range(1, 57) if free(x, y) and apart((x, y)) in ((6, 7, 8) if loaded else (4, 5, 6, 7))] or sites
        mine = [i for i, u in enumerate(g.units) if u[3] == 0]
        if not sites or not mine: return
        x, y = r.choice(sites)
        spots = [(x + dx, y + dy, d) for d, (dx, dy) in enumerate(game_ref.mv.DIRS) if free(x + dx, y + dy)]
        if not spots: return
        at = y * 58 + x
        g.land.res[at >> 1] = self.arr('resource_map', 2088)[at >> 1] = g.land.res[at >> 1] & 0xF0 >> 4 * (at & 1) | 14 << 4 * (at & 1)
        sx, sy, d = r.choice(spots)
        i = r.choice(mine)
        self.put_unit(i, sx, sy, r.choice((0, 1, 2, 4, 5, 5, 5, 10, 12)), r.choice((22, 22, 28, 21)), 0, r.choice((1, 3, 12)))
        if loaded:                                      # loaded dice: the bad things, for ordinary people 30 to 52 of 100
            while True:
                g.rng = r.randrange(1, 65536)
                keep = g.rng
                lot = g.rnd() % 100
                g.rng = keep
                if 30 <= lot < 53: break
            self.val('rng', ctypes.c_uint16).value = g.rng
        g.sel = self.val('sel').value = i
        self.plan = [{v: n for n, v in game_ref.KEY_DIR.items()}[(d + 4) & 7]]

    def market(self):
        """a ship or wagon train of the player beside a foreign town, with a cargo or two; the town with some goods, its power with some gold, and de Witt more often than not"""
        g, r = self.g, self.rnd
        if r.random() < .7 and not g.fathers >> 4 & 1:
            g.fathers |= 1 << 4
            self.arr('father_bits', 4)[0] |= 1 << 4
        towns = [k for k, c in enumerate(g.cols) if 0 < c[2] < 4]
        if not towns: return
        k = r.choice(towns)
        x, y, n = g.cols[k][:3]
        if r.random() < .8: g.pact[n - 1] = self.arr('pact', 6)[n - 1] = 1
        g.purse[n] = self.arr('purse', 4, ctypes.c_uint16)[n] = r.choice((0, 40, 300, 2000, 60000))
        for good in range(16):
            if r.random() < .6: ec.put16(g.recs[k], ec.R_GOODS + 2 * good, r.choice((0, 19, 20, 29, 30, 31, 60, 100, 100, 180)))
        self.put_town(k)
        kind = r.choice((12, 13, 14, 15))
        spots = [(x + dx, y + dy, d) for d, (dx, dy) in enumerate(game_ref.mv.DIRS) if 1 <= x + dx <= 56 and 1 <= y + dy <= 70 and not g.blocked_for(0, x + dx, y + dy)
                 and (g.land.bit(g.land.ocean, x + dx, y + dy) if kind > 12 else not g.land.is_water(x + dx, y + dy))]
        mine = [i for i, u in enumerate(g.units) if u[3] == 0]
        if not spots or not mine: return
        sx, sy, d = r.choice(spots)
        i = r.choice(mine)
        self.put_unit(i, sx, sy, kind, 28, 0, 6)
        for _ in range(r.choice((0, 1, 1, 2, 2))):
            if len(g.holds) < 60: g.holds.append([i, r.randrange(16), r.choice((5, 50, 100, 100))])
        self.put_holds()
        g.sel = self.val('sel').value = i
        self.plan = [{v: n for n, v in game_ref.KEY_DIR.items()}[(d + 4) & 7]]

    def scouting(self):
        """a scout of the player beside a foreign town, the powers strong or weak, rich or poor, at peace or war, and some of their soldiers beside a town of his"""
        g, r = self.g, self.rnd
        towns = [k for k, c in enumerate(g.cols) if 0 < c[2] < 4]
        mine = [i for i, u in enumerate(g.units) if u[3] == 0]
        if not towns or not mine or g.rebellion: return
        k = r.choice(towns)
        x, y, n = g.cols[k][:3]
        spots = [(x + dx, y + dy, d) for d, (dx, dy) in enumerate(game_ref.mv.DIRS) if 1 <= x + dx <= 56 and 1 <= y + dy <= 70 and not g.blocked_for(0, x + dx, y + dy) and not g.land.is_water(x + dx, y + dy)]
        if not spots: return
        for p in range(6):
            g.pact[p] = self.arr('pact', 6)[p] = r.choice((0, 1, 1, 1, 2))
            g.until[p] = self.arr('pact_until', 6, ctypes.c_uint16)[p] = r.choice((0, g.turn, g.turn + 1, g.turn + 9))
        for m in range(1, 4): g.purse[m] = self.arr('purse', 4, ctypes.c_uint16)[m] = r.choice((0, 199, 200, 1000, 3999, 4000, 60000))
        g.gold = self.val('gold', ctypes.c_uint32).value = r.choice((0, 100, 750, 1000, 5000, 60000, 2000000))
        sx, sy, d = r.choice(spots)
        i = r.choice(mine)
        self.put_unit(i, sx, sy, 5, r.choice((22, 28)), 0, 12)
        strong = r.random()
        for j, u in enumerate(g.units):                 # soldiers become colonists, or colonists soldiers
            if j != i and u[3] < 4 and u[2] < 13 and u[2] != 10 and r.random() < .5:
                u[2] = self.arr('utype', 160)[j] = r.choice((1, 4, 11)) if r.random() < (strong if u[3] == 0 else 1 - strong) else 0
                if u[2] == 11 and self.g.board[j]: u[2] = self.arr('utype', 160)[j] = 1
                g.flag[j] = self.arr('uflag', 160)[j] = g.flag[j] & 1       # (and nobody is at work or damaged any more)
                g.work[j] = self.arr('uwork', 160)[j] = 0
        home = r.choice([c for c in g.cols if c[2] == 0])
        for _ in range(r.choice((0, 0, 1, 3))):
            theirs = [j for j, u in enumerate(g.units) if u[3] == n and u[2] < 13]
            ax, ay = home[0] + r.randrange(-2, 3), home[1] + r.randrange(-2, 3)
            if theirs and 1 <= ax <= 56 and 1 <= ay <= 70 and not g.land.is_water(ax, ay) and not g.blocked_for(n, ax, ay): self.put_unit(r.choice(theirs), ax, ay, r.choice((0, 1, 4, 11)), 28, n, 3)
        g.sel = self.val('sel').value = i
        line = r.choice((0, 0, 0, 0, 1, 1, 2, 3))
        self.plan = [{v: q for q, v in game_ref.KEY_DIR.items()}[(d + 4) & 7]] + ['x'] * line + ['b']

    def put_town(self, k):
        self.arr('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(self.g.recs[k])

    def war(self):
        """somebody to fight, for the player or for the braves"""
        g, r = self.g, self.rnd
        i16 = ctypes.c_int16
        if r.random() < .3:                             # fathers who matter in a fight
            g.fathers = r.choice((0, 1 << 10, 1 << 11, 1 << 12, 1 << 13, 1 << 23, 1 << 24, 1 << 16, sum(1 << f for f in (10, 11, 12, 13, 23))))
            self.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        for t in range(8):                              # tribes with a grudge, guns and horses
            if r.random() < .3:
                g.tribe[t].update(met=1, anger=r.choice((10, 60, 76, 90, 99)), muskets=r.choice((0, 0, 1, 5)), horses=r.choice((0, 0, 25, 60)), herds=r.choice((0, 0, 1, 7)))
                self.arr('t_met', 8)[t] = 1 + 2 * g.sold_land[t]
                for name in ('anger', 'muskets', 'horses', 'herds'):
                    self.arr('t_' + name, 8, i16)[t] = g.tribe[t][name]
        alive = [n for n, v in enumerate(g.village) if v['x'] != 255]
        for n in alive:
            if r.random() < .1:
                v = g.village[n]
                v.update(size=r.choice((1, 1, 2, 5)), mission=r.choice((255, 0, 16)), anger=r.choice((0, 100, 130, 300)))
                self.arr('v_size', 64)[n], self.arr('v_mission', 64)[n], self.arr('v_anger', 64, i16)[n] = v['size'], v['mission'], v['anger']
        mine = [k for k, c in enumerate(g.cols) if c[2] == 0]
        for k in mine:                                  # walls, docks and stores in the towns
            if r.random() < .4:
                rec = g.recs[k]
                rec[0] = r.choice((0, 0, 1, 3, 7)) | r.choice((0, 0, 8, 0x40, 0xc0))
                rec[1] = rec[1] & 0x7f | r.choice((0, 0x10, 0x80, 0x90))
                rec[2] = rec[2] & ~1 | (rec[1] >> 7 & r.randrange(2))
                rec[ec.R_WAREHOUSES] = (rec[1] >> 7) + (rec[2] & 1)
                rec[4] = rec[4] & ~0x60 | r.choice((0, 0x20, 0x60))
                for good in range(16):
                    ec.put16(rec, ec.R_GOODS + 2 * good, r.choice((0, 0, 9, 30, 50, 55, 100)))
                self.put_town(k)
        free = lambda x, y, sea, nation: 1 <= x <= 56 and 1 <= y <= 70 and g.land.is_water(x, y) == sea and not g.blocked_for(nation, x, y)
        beside = lambda x, y, sea, nation: [(x - a, y - b, d) for d, (a, b) in enumerate(game_ref.mv.DIRS) if free(x - a, y - b, sea, nation)]
        people = [i for i, u in enumerate(g.units) if u[3] == 0]
        if len(mine) > 1 and r.random() < .03:          # all but one of the towns are lost to the French
            for k in mine[1:]:
                g.cols[k][2] = self.arr('cnation', 64)[k] = 1
                for i, u in enumerate(g.units):         # with everybody in them
                    if u[:2] == g.cols[k][:2] and u[3] == 0:
                        u[3] = self.arr('unation', 160)[i] = 1
            g.sel = self.val('sel').value = 255
            people = [i for i, u in enumerate(g.units) if u[3] == 0]
            mine = mine[:1]
        if r.random() < .1:                             # a capital with one house left
            n = r.choice(alive)
            g.village[n]['size'] = self.arr('v_size', 64)[n] = 1
            g.village[n]['flags'] |= 4
            self.arr('v_flags', 64)[n] = g.village[n]['flags']
        what = r.choice((0, 1, 2, 3, 4, 4, 4, 5, 5, 6, 7, 8))
        if what < 5 and people:                         # a soldier, gun or warship beside somebody
            sea = what == 4
            if what == 0:
                at = [(g.village[n]['x'], g.village[n]['y']) for n in alive if g.village[n]['flags'] & 4 or r.random() < .5]
            elif what == 1:
                at = [c[:2] for c in g.cols if 0 < c[2] < 7]
            else:
                at = [u[:2] for u in g.units if u[3] not in (0, 7) and u[0] < 240 and g.land.is_water(u[0], u[1]) == sea and (u[2] in eu.SHIPS) == sea]
            r.shuffle(at)
            spot = next(((x, y, d) for a in at for x, y, d in beside(*a, sea, 0)), None)
            if spot is None:
                return
            i = r.choice(people)
            kind = r.choice((14, 16, 16, 17, 17, 18)) if sea else r.choice((1, 1, 4, 4, 5, 11, 11))
            self.put_unit(i, *spot[:2], kind, r.choice((28, 28, 25, 26, 21, 24, 4, 27)), 0, r.choice((3, 6, 12, 2, 1)), r.choice((0, 0, 2)))
            a, b = (spot[n] + game_ref.mv.DIRS[spot[2]][n] for n in (0, 1))
            foes = [j for j, u in enumerate(g.units) if u[:2] == [a, b] and u[3] not in (0, 4)]
            if foes and not sea and r.random() < .7:    # and the other of another kind; or their soldiers gone from a town
                j = r.choice(foes)
                self.put_unit(j, a, b, r.choice((0, 0, 1, 1, 4, 11, 12)), r.choice((28, 21, 25, 26, 24)), g.units[j][3], 3, r.choice((0, 1, 2)))
            if sea:
                for ship in [i] + foes:
                    for _ in range(r.randrange(3)):
                        if len(g.holds) < 60 and g.free_holds(ship):
                            g.holds.append([ship, r.randrange(16), r.choice((100, 50, 7))])
                self.put_holds()
            g.sel = self.val('sel').value = i
            self.toward = spot[2]
        elif what < 7:                                  # a brave of a tribe at war beside a town or one of the player's units, and perhaps who guards it
            at = [g.cols[k][:2] for k in mine] if what == 5 else [u[:2] for u in g.units if u[3] == 0 and u[0] < 58 and not g.land.is_water(u[0], u[1])]
            r.shuffle(at)
            spot = next(((x, y, d) for a in at for x, y, d in beside(*a, False, 4)), None)
            braves = [i for i, u in enumerate(g.units) if u[3] == 4]
            if spot is None or not braves:
                return
            i = r.choice(braves)
            self.put_unit(i, *spot[:2], r.choice((19, 19, 20, 21, 22)), g.spec[i], 4, 3)
            g.home[i] = spot[:2]
            self.arr('uhx', 160)[i], self.arr('uhy', 160)[i] = spot[:2]
            t = g.village[g.spec[i]]['tribe']
            g.tribe[t]['met'], g.tribe[t]['anger'] = 1, 95
            self.arr('t_met', 8)[t], self.arr('t_anger', 8, i16)[t] = 1 + 2 * g.sold_land[t], 95
            a, b = (spot[n] + game_ref.mv.DIRS[spot[2]][n] for n in (0, 1))
            if people and r.random() < .7:
                kind = r.choice((0, 1, 1, 4, 5, 11, 12, 13, 14, 17) if what == 5 else (0, 1, 4, 5, 11))
                self.put_unit(r.choice(people), a, b, kind, r.choice((28, 21, 24, 25)), 0, 3, r.choice((0, 1, 2, 3)) if kind < 13 else 0)
        elif people and mine:                           # treasure beside a port, or somebody in a town to be given gear
            c = g.cols[r.choice(mine)]
            i = r.choice(people)
            if what == 7:
                spot = next(iter(beside(*c[:2], False, 0)), None)
                if spot is None:
                    return
                self.put_unit(i, *spot[:2], 10, r.randint(2, 210), 0, 3)
                self.toward = spot[2]
            else:
                self.put_unit(i, *c[:2], r.randrange(6), 28, 0, 12)
            g.sel = self.val('sel').value = i

    def probe_party(self):
        """what the King's question offers, with random stocks, trade and boycotts and some towns moved inland; then everything is put back.  Play alone seldom gets there"""
        g, r = self.g, self.rnd
        page, cx, cy, sold = self.arr('page', 8192), self.arr('cx', 64), self.arr('cy', 64), self.arr('sold', 16, ctypes.c_int32)
        boycott = self.val('boycott', ctypes.c_uint16)
        party = [self.val(n) for n in ('party_good', 'party_col')]
        was = [c[:] for c in g.cols], [x[:] for x in g.recs], g.sold[:], g.boycott, bytes(page), [p.value for p in party]
        inland = next((x, y) for y in range(2, 70) for x in range(2, 56) if not g.land.is_water(x, y) and not g.land.coastal(x, y))
        goods = r.sample(range(16), r.randint(1, 8))
        for k, c in enumerate(g.cols):
            if c[2] == 0:
                if r.random() < .5:
                    c[:2] = cx[k], cy[k] = inland
                for n in goods:
                    ec.put16(g.recs[k], ec.R_GOODS + 2 * n, r.choice((0, 50, 100, 150)))
                page[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])
        g.sold = [r.randint(-3000, 3000) for _ in range(16)]
        sold[:] = g.sold
        g.boycott = boycott.value = r.randrange(65536) & r.randrange(65536)
        want, found = g.party(1), self.c.find_party() & 255
        got = (1, party[0].value, party[1].value) if found else None
        g.cols, g.recs, g.sold, g.boycott = was[:4]
        for k, c in enumerate(g.cols):
            cx[k], cy[k] = c[:2]
        page[:], sold[:], boycott.value = was[4], g.sold, g.boycott
        for p, v in zip(party, was[5]):
            p.value = v
        return got, want

    def state(self):
        g, n, k = self.g, len(self.g.units), len(self.g.cols)
        i16, i32 = ctypes.c_int16, ctypes.c_int32
        v = lambda name, t=None: self.val(name, t).value
        a = lambda name, m, t=ctypes.c_uint8: list(self.arr(name, m, t))
        u = lambda f: [x[f] for x in g.units]
        yield 'turn', v('turn'), g.turn
        yield 'units', v('nu'), n
        yield 'where the towns are', a('cx', k) + a('cy', k), [c[0] for c in g.cols] + [c[1] for c in g.cols]
        yield 'colonies', v('nc'), k
        yield 'villages', v('nv'), len(g.village)
        yield 'tribes', a('wtribe', len(g.village)), [x['tribe'] for x in g.village]
        land = bytes(self.arr('regions', 6786))
        yield 'regions', land[:4176], bytes(g.region)
        yield 'under the forest', land[4176:6264], bytes(g.land.cleared)
        yield 'open sea', bytes(self.arr('ocean_bits', 522)), bytes(g.land.ocean)
        yield 'selected', v('sel'), g.sel
        yield 'random', v('rng', ctypes.c_uint16), g.rng
        for name, f in (('ux', 0), ('uy', 1), ('utype', 2), ('unation', 3)):
            yield name, a(name, n), u(f)
        yield 'spec', a('uspec', n), g.spec
        yield 'moves', a('umoves', n), g.moves
        yield 'aboard', a('uboard', n), g.board
        yield 'colony pop', a('cpop', k), [c[3] for c in g.cols]
        yield 'records', bytes(self.arr('page', 8192)[:k * ec.SIZE]), b''.join(map(bytes, g.recs))
        yield 'open', v('open_col'), 255 if g.open is None else g.open
        yield 'sure', v('sure'), g.sure
        yield 'in Europe', v('in_europe'), int(g.in_europe)
        yield 'cursor', [v('curx'), v('cury')], g.cur
        if g.open is not None or g.in_europe:
            yield 'ship', v('cur_ship'), g.ship
        yield 'good, entry', (v('cur_good'), v('entry')), (g.good, g.entry)
        yield 'holds', list(zip(*(a(f'hold_{x}', v('nhold')) for x in ('ship', 'good', 'tons')))), [tuple(h) for h in g.holds]
        yield 'gold', v('gold', ctypes.c_uint32), g.gold
        yield 'price', a('price', 16), g.price
        yield 'drift', a('drift', 16, i16), g.drift
        yield 'sold', a('sold', 16, i32), g.sold
        yield 'income', a('income', 16, i32), g.income
        yield 'base', a('base', 16, i16), g.base
        yield 'crosses, need', (v('crosses', i16), v('need', i16)), (g.crosses, g.need)
        yield 'docks', a('recruit', 3) + [v('recruits'), v('artillery'), v('unrest')], g.recruit + [g.recruits, g.artillery, g.unrest]
        yield 'tax, rebels', (v('tax'), v('rebels')), (g.tax, g.rebels)
        yield 'boycott', v('boycott', ctypes.c_uint16), g.boycott
        yield 'the King asks', (v('tax_rise'), v('party_good'), v('party_col')) if v('tax_rise') else None, g.asked
        yield 'fathers', int.from_bytes(bytes(a('father_bits', 4)), 'little'), g.fathers
        yield 'bells, next, joined', (v('liberty', i16), v('next_father'), v('joined')), (g.liberty, g.next_father, g.joined)
        yield 'envoy', v('envoy'), g.envoy
        if g.envoy and g.envoy != 8:
            yield 'envoy: scout, town, line', (v('e_unit'), v('e_town'), v('e_pick')), (g.env['unit'], g.env['town'], g.env['pick'])
            if g.envoy == 7: yield 'envoy: reply', v('e_say'), g.env['say']
            if g.envoy in (5, 6): yield 'envoy: price', v('e_sum', ctypes.c_uint16), g.env['sum']
        if g.envoy == 8: yield 'report', [list(x) for x in zip(*[iter(a('e_table', 28, i16))] * 4)], [list(x) for x in zip(*g.report())]
        yield 'title', (v('title'), v('title') and v('title_pick')), (g.title, g.title and g.title_pick)
        yield 'level, nation, names', a('setup', 66)[:2 + len(g.cols)], [g.hard, g.realm] + g.town_name
        yield 'ship from Europe', (v('port_x'), v('port_y')), tuple(g.port)
        yield 'orders', (v('orders'), v('aim'), v('at_order')), (g.orders, g.aim, g.at_order)
        if g.orders:
            m = g.menu
            yield 'orders: line', (v('o_pick'), v('o_edit')), (m['pick'], m['edit'])
            if g.orders in (1, 2, 3, 4, 6, 8, 9): yield 'orders: list', a('o_list', 66)[:v('o_n')], m['list']
            if 3 < g.orders < 8: yield 'orders: route', v('o_route'), m['route']
            if 5 < g.orders < 8: yield 'orders: stop', v('o_stop'), m['stop']
            if g.orders == 7: yield 'orders: side', v('o_what'), m['what']
        book = a('book', 412)
        yield 'orders given', [x for x, f in zip(book, g.flag) if f & 32], [x for x, f in zip(g.order, g.flag) if f & 32]
        yield 'where to', [p for p, f in zip(zip(a('uhx', 160), a('uhy', 160)), g.flag) if f & 32], [tuple(h) for h, f in zip(g.home, g.flag) if f & 32]
        yield 'routes', (book[160:172], [t for n in range(12) if book[160 + n] for t in book[172 + 4 * n:176 + 4 * n]], [book[220 + 2 * k] + 256 * book[221 + 2 * k] for h in (0, 48) for n in range(12) if book[160 + n] for k in range(h + 4 * n, h + 4 * n + 4)]), (
            [r['kind'] for r in g.routes], [t for r in g.routes if r['kind'] for t in r['town']], [t for side in ('out', 'load') for r in g.routes if r['kind'] for t in r[side]])
        yield 'choosing', (v('choosing'), v('pick'), v('in_congress')), (g.choosing, g.pick, int(g.in_congress))
        if g.choosing & 1:
            yield 'candidates', a('cand', v('ncand')), g.cand
        for name in ('flags', 'size', 'mission', 'growth', 'refused', 'sold', 'bought', 'anger'):
            yield 'villages: ' + name, a('v_' + name, len(g.village), i16 if name == 'anger' else ctypes.c_uint8), [w[name] for w in g.village]
        for name in ('muskets', 'herds', 'horses', 'calm', 'anger'):
            yield 'tribes: ' + name, a('t_' + name, 8, i16), [t[name] for t in g.tribe]
        yield 'tribes: met, land sold', a('t_met', 8), [t['met'] + 2 * n for t, n in zip(g.tribe, g.sold_land)]
        yield 'tribes: drift', a('t_drift', 128, i16), [n for t in g.tribe for n in t['drift']]
        yield 'visit', v('visit'), g.visit
        w = g.wish
        yield 'plea', v('plea'), g.plea
        yield 'tribes: at war with', a('tribe_foe', 9), g.foe + [g.mad]
        if g.plea:
            yield 'plea: village, line', (v('p_village'), v('p_pick')), (w['v'], w['pick'])
            if g.plea in (5, 6, 7, 9): yield 'plea: town', v('p_town'), w['town']
            if g.plea in (3, 5, 6, 13): yield 'plea: sum', v('p_sum', ctypes.c_uint16), w['sum']
            if g.plea in (5, 13): yield 'plea: good', v('p_good'), w['good']
            if g.plea in (4, 9, 10): yield 'plea: said', v('p_say'), w['say']
            if g.plea in (10, 11) or g.plea == 4 and w['say'] > 3: yield 'plea: who', v('p_who'), w['who']
            if g.plea in (3, 11): yield 'plea: against', v('p_foe'), w['foe']
            if g.plea == 14: yield 'plea: where, how many villages', (v('p_unit'), v('p_first'), v('p_sum', ctypes.c_uint16)), (w['x'], w['y'], w['sum'])
            if g.plea in (5, 6): yield 'plea: who came, how', (v('p_brave'), v('brave_says')), (w['unit'], w['mood'])
            if g.plea == 5: yield 'plea: worth', v('p_worth'), w['worth']
        if g.visit:
            n = g.nat
            yield 'visit: who, line', (v('n_unit'), v('n_vil'), v('n_pick'), v('n_lines')), (n['unit'], n['v'], n['pick'], n['n'])
            if g.visit in (na.SELL, na.BUY):
                yield 'visit: price', (v('n_price', i16), v('n_limit', i16), v('n_good'), v('n_tons')), (n['price'], n['limit'], n['good'], n['tons'])
            if g.visit == na.SELL:
                yield 'visit: offer', (v('n_kind'), v('n_round'), v('n_mood', i16)), (n['kind'], n['round'], n['mood'])
            if g.visit == na.BUY_WHICH:
                yield 'visit: goods', a('n_offer', 3), g.offer
            if g.visit == na.SAID:
                if n['said'] == na.TRIBUTE_PAID: yield 'visit: tribute', (v('n_good'), v('n_tons')), (n['good'], n['tons'])
                yield 'visit: said', (v('n_said'), v('n_arg')), (n['said'], n['arg'])
                if n['said'] in (na.NO_NEED, na.EMPTY, na.CHIEF_BORED, na.CHIEF_GUIDES, na.CHIEF_TALES, na.CHIEF_GIFT):
                    yield 'visit: wants', a('n_wants', 3), g.wants
        yield 'flags', a('uflag', len(g.units)), g.flag
        yield 'pilgrims', a('pilgrims', 4, i16)[1:], g.pilgrims[1:]
        yield 'purses', a('purse', 4, ctypes.c_uint16), [g.arms] + g.purse[1:]
        yield 'jobs', a('uwork', len(g.units)), g.work
        for name, got, want in (('terrain', 'terrain_map', g.land.t), ('prime resources', 'resource_map', g.land.res), ('roads', 'road_bits', g.land.road), ('plowed land', 'plow_bits', g.land.plow), ('seen squares', 'seen_bits', g.seen)):
            yield name, bytes(self.arr(got, len(want))), bytes(want)
        yield 'fight', v('fight'), g.fight
        if 0 < v('fight') < cb.OFFER: yield 'the table of the fight', *table_of(self.c)
        if g.fight >= cb.OFFER:
            yield 'treasure', tuple(v(n) for n in (('h_unit', 'h_pick', 'h_pct') if g.fight == cb.OFFER else ('h_pct',))) + ((v('h_sum', ctypes.c_uint16),) if g.fight == cb.CASHED else ()), tuple(g.haul[n] for n in (('unit', 'pick', 'pct') if g.fight == cb.OFFER else ('pct', 'sum')))
        elif g.fight:
            w = g.bat
            yield 'fight: lines', v('f_lines') if g.fight == cb.ASK else 0, w['n'] if g.fight == cb.ASK else 0
            yield 'fight: who, strengths', (v('f_unit'), v('f_x'), v('f_y'), v('f_pick'), v('f_who'), v('f_att', i16), v('f_def', i16)), \
                tuple(w[x] for x in ('unit', 'x', 'y', 'pick', 'who', 'att', 'dfn'))
            if g.fight == cb.RESULT:
                yield 'fight: end', (v('f_end'), v('f_sum', ctypes.c_uint16)), (w['end'], w['sum'])
                if True:
                    yield 'fight: result', (v('f_fate'), v('f_town'), v('f_extra')), (w['fate'], w['town'], w['extra'])
                    if w['fate'] == cb.DEMOTED and w['end'] == cb.LOST: yield 'fight: demoted to', v('f_now'), g.units[w['unit']][2]
        if g.prize or g.fight == cb.PRIZE: yield 'the beaten ship\'s cargo', (v('prizes'), list(zip(a('prize_good', v('prizes')), a('prize_tons', v('prizes')))), v('prize_pick')), (len(g.prize), [tuple(h) for h in g.prize], g.prize_pick)
        yield 'rumours', v('rumours'), g.rumours
        yield 'ally', a('aid', 7), [g.ally, g.hirer] + g.aid + [g.plots]
        yield 'disk', (v('disk'),) + ((v('disk_pick'), v('disk_said') if g.disk == 2 else 0, a('slot_turn', SLOTS, ctypes.c_uint16)) if g.disk else ()), (g.disk,) + ((g.disk_pick, g.disk_said if g.disk == 2 else 0, [s[0] if s else 0 for s in g.slots]) if g.disk == 1 else (g.disk_pick, g.disk_said, a('slot_turn', SLOTS, ctypes.c_uint16)) if g.disk else ())
        if g.envoy == 9: yield 'tribes to choose from', a('e_list', 8)[:v('e_n')], g.env['list']
        yield 'crown', a('crown', 5), g.crown
        if g.talk in (15, 16): yield 'support', (v('t_town'), v('t_good')), g.shown
        yield 'pacts', (a('pact', 6), a('pact_until', 6, ctypes.c_uint16), v('talk')), (g.pact, g.until, g.talk)
        if g.fight == cb.ASK:
            yield 'fight: breaks the peace', v('f_breaks'), int(g.breaks)
            at, n = (g.bat['x'], g.bat['y']), g.village_at(g.bat['x'], g.bat['y'])
            k = g.town_at(*at)
            d = g.odds(g.bat['unit'], *at)[2]                   # the one who defends the square
            who = [(g.units[d][3], g.spec[d])] if d is not None else []
            yield 'fight: the enemy', v('f_foe'), 8 + g.village[n]['tribe'] if n is not None else 8 + g.village[who[0][1]]['tribe'] if who and who[0][0] == 4 else who[0][0] if who else g.cols[k][2]
        if g.talk:
            yield 'talk', (v('t_them'), v('t_say')) + ((v('t_gold', ctypes.c_uint16),) if g.talk in (2, 8, 9, 10, 11, 13, 15, 16) else ()), (g.them, g.reply) + ((g.demand,) if g.talk in (2, 8, 9, 10, 11, 13, 15, 16) else ())
            m = g.matter
            for name in {4: (), 5: (), 6: ('village',), 7: ('third', 'firm'), 8: ('town', 'good'), 10: ('third',), 11: ('third',), 14: ('third',)}.get(g.talk, ()): yield 'talk: ' + name, v('t_' + name), m[name]
        yield 'claim', (v('claim'),) + ((v('c_say'), v('c_price', ctypes.c_uint16), v('c_dir')) if g.claim else ()), (g.claim,) + ((g.claim_say, g.claim_price, g.claim_dir) if g.claim else ())
        f = g.found_there
        yield 'lost city', (v('rumor'), v('fountain')) + ((v('r_unit'), v('r_pick'), v('r_tribe'), v('r_sum', ctypes.c_uint16) if f['sum'] else 0) if g.rumor else ()), (g.rumor, g.fountain) + ((f['unit'], f['pick'], f['tribe'], f['sum']) if g.rumor else ())
        m = g.deal
        yield 'barter', (v('barter'),) + ((v('m_unit'), v('m_town'), v('m_pick')) if g.barter else ()), (g.barter,) + ((m['unit'], m['town'], m['pick']) if g.barter else ())
        if g.barter in (2, 3):
            yield 'bargain', (v('m_good'), v('m_tons'), v('m_cash', ctypes.c_uint16) if g.barter == 2 else 0, v('m_swap'), v('m_swap_tons')), (m['good'], m['tons'], m['cash'] if g.barter == 2 else 0, m['swap'], m['swap_tons'])
        yield 'score', (v('scoring'), v('burned')), (g.scoring, g.burned)
        if g.scoring:
            u16 = ctypes.c_uint16
            yield 'points', (v('s_people', u16), v('s_congress', u16), v('s_gold', u16), v('rebels'), v('s_lost', u16), v('s_bells', u16), v('s_total', u16), v('s_rating', u16)), g.score()
            yield 'named', self.small_row(18).strip(), score.honours((bytes(a('regions', 8192)[score_names:score_names + 24]).split(b'\0')[0].decode() or score.leaders()[g.realm]).split()[-1])[g.honour()][1]
        yield 'war', self.arr('cause', 7)[:], [g.rebellion, g.going, g.levy] + g.force
        if g.sel != 255 and g.units[g.sel][0] < 240: yield 'can sail, found', (self.c.can_sail(g.sel) & 255, self.c.can_found(g.sel) & 255), (int(g.can_sail(g.sel)), int(g.can_found(g.sel)))
        yield 'declaration', (v('declaring'),) + ((v('w_pick'),) if g.declaring else ()), (g.declaring,) + ((g.liberty_or_death,) if g.declaring else ())
        yield 'sailing', (v('sailing'),) + ((v('l_pick'), v('l_dir')) if g.sailing else ()), (g.sailing,) + ((g.sail_pick, g.sail_dir) if g.sailing else ())
        yield 'woodcuts', (v('cuts_seen', ctypes.c_uint16), v('cuts_due', ctypes.c_uint16)), (g.cuts, g.due)
        if not g.rebellion and g.open is None and not g.in_europe: yield 'ready', self.c.ready() & 255, int(g.ready())
        yield 'port', [v('port_x'), v('port_y')], list(g.port)
        yield 'events', v('ev_count'), len(news_lines(g))
        yield 'text off the screen', v('off_screen', ctypes.c_int), 0


def play(lib, seed, nkeys, seen):
    war = seed % 2                                      # (every other game is a war)
    b = Both(lib, seed, seed >> 1 & 1)                  # (and of four games two are from the beginning)
    ctypes.c_uint8.in_dll(b.c, 'options').value = (seed % 5 and 7 | seed % 2 << 3)      # the moves are shown (src/slide.c)
    r, log = b.rnd, []
    if seed >> 1 & 1 and not b.settle(seen): return False
    over = 0
    for n in range(nkeys):
        g = b.g
        over += g.rebellion > revolution.WAR
        if over > 8: break                              # (the war is over, and so is the game: the keys do nothing)
        if over:
            b.plan, b.toward = [], None
        quiet = g.open is None and g.aim == 255 and not (g.orders or g.asked or g.choosing or g.visit or g.plea or g.fight or g.talk or g.claim or g.barter or g.envoy or g.rumor or g.sailing or g.declaring or g.scoring or g.disk or g.in_europe or g.in_congress) and b.toward is None and g.turn <= g.last_turn
        if quiet and r.random() < .02:
            b.disks(lib, seen)
            log.append('(disks)')
        elif war and quiet and r.random() < .15:
            b.war()
        elif quiet and r.random() < .08:
            b.dig()
        elif quiet and r.random() < .08:
            b.rivalry()
        elif quiet and not b.plan and r.random() < .06:
            b.plot()
        elif quiet and not b.plan and r.random() < .06:
            b.market()
        elif quiet and not b.plan and r.random() < .06:
            b.scouting()
        elif quiet and not b.plan and r.random() < .06:
            b.city()
        elif quiet and not b.plan and r.random() < .06:
            b.forts()
        elif quiet and not b.plan and r.random() < .06:
            b.school()
        elif quiet and not b.plan and not g.rebellion and r.random() < .015:
            b.council()
        elif quiet and not b.plan and r.random() < (.2 if g.rebellion else .01):
            b.uprising()
        elif r.random() < .05 and not over and not g.orders and g.aim == 255 and not g.fight and not g.asked and not g.choosing and not g.visit and not g.plea and not g.talk and not g.claim and not g.barter and not g.envoy and not g.rumor and not g.declaring and not g.scoring and not g.disk:
            b.gift()
        elif r.random() < .1 and quiet:
            b.native_gift()
        if quiet and g.sel != 255 and g.units[g.sel][3] != 0:       # (a set-up took the chosen unit away: the game itself never leaves one that is gone chosen)
            g.sel = b.val('sel').value = 255
        if b.plan and not (g.asked or g.choosing or g.visit or g.plea or g.fight or g.talk or g.claim or g.barter or g.envoy or g.rumor or g.sailing or g.declaring or g.scoring or g.disk or g.in_europe or g.in_congress):
            k = b.plan.pop(0)
        elif g.asked:
            k = r.choice('bbt') if r.random() < .8 else 'enter'
        elif g.disk:
            k = r.choice(('w', 'x', 'x', 'b', 't')) if g.disk == 1 else r.choice(('b', 'x', 'enter', 't'))
        elif g.choosing or g.in_congress:
            k = r.choice(('w', 'x', 'b', 'enter', 'l', 't', 's', 'g'))
        elif g.fight:
            k = r.choice(('x', 'x', 'b', 'w', 'enter')) if g.fight == cb.ASK and not g.bat['pick'] else r.choice(('b', 'b', 'enter', 'x', 't'))
        elif g.talk:
            k = r.choice(('w', 'x', 'b', 'enter', 't'))
        elif g.plea:
            seen[f'plea {g.plea}' + (f' {g.wish["say"]}' if g.plea in (4, 9, 10) else '')] += 1
            k = r.choice(('w', 'x', 'x', 'b', 'enter', 't'))
        elif g.envoy:
            seen[f'envoy {g.envoy}' + (f' {g.env["say"]}' if g.envoy == 7 else '')] += 1
            k = r.choice(('w', 'x', 'x', 'b', 'enter', 't'))
        elif g.orders:
            seen[f'orders {g.orders}'] += 1
            k = r.choice(('w', 'x', 'x', 'x', 'b', 'b', 'b', 'enter', 't')) if g.orders != 7 else r.choice(('w', 'w', 'x', 'b', 'b', 'enter'))
        elif g.aim != 255:
            k = r.choice(('w', 'd', 'x', 'a', 'e', 'z', 'd', 'x', 'b', 'enter', 't'))
        elif not b.plan and not g.busy() and r.random() < .06:
            k = 'o'
        elif g.barter:
            k = r.choice(('w', 'x', 'x', 'b', 'b', 'enter', 't')) if g.barter < 3 else r.choice(('b', 'enter', 'x'))
        elif g.scoring:
            k = r.choice(('b', 'enter', 't', 'x'))
        elif g.sailing:
            k = r.choice(('w', 'x', 'x', 'b', 'enter', 't'))
        elif g.declaring:
            k = r.choice(('w', 'x', 'x', 'b', 'enter', 't'))
        elif g.rumor:
            k = r.choice(('w', 'x', 'b', 'b', 'enter', 't'))
        elif g.claim:
            if r.random() < .3:                         # just enough, or just not
                g.gold = b.val('gold', ctypes.c_uint32).value = g.claim_price - (r.randrange(2) if g.claim_say != 1 else 0)
            k = r.choice(('w', 'x', 'x', 'b', 'enter', 't'))
        elif g.visit:
            k = r.choice(('w', 'x', 'x', 'b', 'b', 'enter', 't')) if g.nat['pick'] == g.nat['n'] - 1 and g.visit != na.SAID else r.choice(('x', 'b', 'b', 'b', 'enter'))
        elif b.toward is not None and g.sel != 255 and g.open is None and not g.in_europe and not g.in_congress:
            k, b.toward = {v: n for n, v in game_ref.KEY_DIR.items()}[b.toward], None
        elif g.in_europe:
            k = r.choice('lluubbttgwxxxdaaxs') if r.random() < .93 else r.choice(('space', 'enter'))
        elif g.open is not None:
            k = r.choice(('space', 'enter', 's', 'g', 'g', 'l', 'l', 'l', 'u', 't', 't', 'b', r.choice('oppp$$'), r.choice('wedcxzaq')))
        elif b.bound and g.sel != 255:
            d = tuple(p - q for p, q in zip(b.bound, g.units[g.sel]))
            b.bound = None
            k = {game_ref.mv.DIRS[v]: n for n, v in game_ref.KEY_DIR.items()}.get(d, 'space')
        elif g.sel != 255 and g.can_sail(g.sel) and r.random() < .6:
            k = 'b'
        elif g.sel == 255 and not over and r.random() < .4:              # the cursor to one of the player's towns
            c = min((c for c in g.cols if c[2] == 0), key=lambda c: max(abs(c[0] - g.cur[0]), abs(c[1] - g.cur[1])))
            dx, dy = ((p > q) - (p < q) for p, q in zip(c, g.cur))
            k = 'enter' if (dx, dy) == (0, 0) else next(n for n, v in game_ref.KEY_DIR.items() if game_ref.mv.DIRS[v] == (dx, dy))
        else:
            k = r.choice(('t', 't', 's', 'b', 'space', 'l', 'enter', 'u', 'g', r.choice('wedcxzaq'), r.choice('wedcxzaq')))
        if g.open is None and r.random() < .05:
            got, want = b.probe_party()
            seen['party probes'] += 1
            if got != want:
                print(f'game {seed}, key {n}: the party would be (rise, good, colony) C {got}, reference {want}')
                return False
        if g.open is None and r.random() < .02:
            got, want = b.probe_anger()
            seen['anger probes'] += 1
            if got != want:
                print(f'game {seed}, key {n}: who angers a village and how much (village, C, reference): {[(i, x, y) for i, (x, y) in enumerate(zip(got, want)) if x != y][:4]}')
                return False
        asking = g.claim, g.claim_say
        finding, uprising, taking = g.rumor, g.rebellion, g.fight == cb.PRIZE
        selling = g.barter, g.deal['pick'], len(g.holds)
        had, before = g.boycott, (g.turn, g.gold, len(g.holds), g.in_europe, len(g.units), sum(map(bool, g.board)))
        fighting = g.fight == cb.RESULT
        b.follows = True
        b.key(k)
        b.follows = False
        log.append(k)
        for name, got, want in b.state():
            if got != want:
                if isinstance(want, (list, bytes)) and len(want) == len(got) and len(want) > 4:
                    got, want = zip(*((( i, x), (i, y)) for i, (x, y) in enumerate(zip(got, want)) if x != y))
                print(f'game {seed}, key {n} ({k}), turn {g.turn}: {name}: C {got}, reference {want}\n  last keys {" ".join(log[-12:])}')
                return False
        for n in range(13):
            if g.due >> n & 1: seen[f'woodcut {n}'] += 1
        g.cuts_shown()
        b.val('cuts_due', ctypes.c_uint16).value = 0
        if g.sailing: seen[('the way home', 'no way home', 'landfall?', 'landfall, a river?')[g.sailing - 1]] += 1
        if g.rebellion != uprising: seen[f'war {uprising} -> {g.rebellion}'] += 1
        for e in g.events if g.turn != before[0] else ():
            pass
        for e in g.events:
            if e[1] in ('fort', 'guns') and (g.turn != before[0] or e[1] == 'fort' and k in game_ref.KEY_DIR): seen[f'{e[1]} {e[2]}'] += 1
        if g.rumor and g.rumor != finding:
            seen[f'lost city {g.rumor}'] += 1
            if g.slot() >= 160: seen['lost city, no room'] += 1
        if g.fight == cb.PRIZE and not taking: seen[f'which cargo, of {len(g.prize)}'] += 1
        if g.barter != selling[0] and g.barter > 1:
            seen[f'barter {g.barter}'] += 1
        if selling[0] == 2 and g.barter < 2:
            seen[f'bargain {selling[1]}'] += 1
        if asking[0] and not g.claim:
            seen[f'claim {asking[0]}, answer {asking[1]}'] += 1
        if g.boycott != had:
            seen['tea party' if g.boycott > had else 'back taxes paid'] += 1
        if g.visit == na.SAID:
            seen[f'said {g.nat["said"]}'] += 1
        elif g.fight == cb.RESULT and k in ('b', 'enter', 'w', 'e', 'd', 'c', 'x', 'z', 'a', 'q') and not fighting:
            seen['fight ' + ' '.join(str(g.bat[x]) for x in ('end', 'fate', 'town', 'extra'))] += 1
        elif g.talk and g.turn != before[0]:
            seen[f'talk {g.talk}'] += 1
        elif g.visit:
            seen[f'visit {g.visit}'] += 1
        if g.turn != before[0]:
            seen.update('father ' + congress.NAMES[e[2]].split()[-1] if e[1] == 'father' else f'land {e[2]}' if e[1] == 'land' else e[1] for e in g.events)
        elif before[3]:
            seen['sold' if k == 'u' and g.gold > before[1] else 'bought' if k == 'l' and len(g.holds) > before[2] else 'hired or built' if len(g.units) > before[4] else 'other in Europe'] += 1
        elif sum(map(bool, g.board)) < before[5] and g.sel != 255 and g.units[g.sel][2] in eu.SHIPS:
            seen['landed passengers'] += 1
        elif len(g.holds) > before[2]:
            seen['loaded'] += 1
        elif len(g.holds) < before[2]:
            seen['unloaded'] += 1
        elif k == 'b' and any(u[0] == eu.TO_EUROPE for u in g.units):
            seen['sailed'] += 1
    seen['turns'] += g.turn
    return True


def check_tribute(lib, seed, count=1500):
    """tribute demanded of random villages by random bands of soldiers"""
    b = Both(lib, seed)
    g, r, seen, i16 = b.g, b.rnd, Counter(), ctypes.c_int16
    nations = [c[2] for c in g.cols]
    for n in range(count):
        q = r.randrange(len(g.village))
        v, t = g.village[q], g.village[q]['tribe']
        v['flags'] = b.arr('v_flags', 64)[q] = r.choice((0, 2, 4, 8)) | (r.random() < .15) * 16
        v['size'] = b.arr('v_size', 64)[q] = r.randint(1, 11)
        v['anger'] = b.arr('v_anger', 64, i16)[q] = r.choice((0, 30, 70, 200))
        g.tribe[t]['anger'] = b.arr('t_anger', 8, i16)[t] = r.choice((0, 10, 40, 70, 72, 74, 80, 97))
        g.fathers = r.choice((0, 1 << na.FATHERS['pocahontas']))
        b.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        for d in range(16): g.tribe[t]['drift'][d] = b.arr('t_drift', 128, i16)[t * 16 + d] = r.choice((0, 0, 0, 600, 3000, -900))
        none = r.random() < .05                         # (no town at all)
        for k, c in enumerate(g.cols):
            c[2] = b.arr('cnation', 64)[k] = 1 if none else r.choice((nations[k], nations[k], 0, 1))
            for s in range(1, 16):
                o = ec.R_GOODS + 2 * s
                ec.put16(g.recs[k], o, r.choice((0, 0, 50, 88, 99, 100)))
                b.arr('page', 8192)[k * ec.SIZE + o] = g.recs[k][o]
                b.arr('page', 8192)[k * ec.SIZE + o + 1] = g.recs[k][o + 1]
        for i in range(8):
            b.put_unit(i, max(0, v['x'] + r.randint(-3, 3)), max(0, v['y'] + r.randint(-3, 3)), r.choice((0, 1, 1, 4, 4, 5, 7, 9, 11)), 28, r.choice((0, 0, 0, 1)), 3)
        g.fight = b.val('fight').value = 0
        g.demand_of(0, q)
        b.c.demand_of(0, v['x'], v['y'])
        said, k = g.nat['said'], g.nat['arg']
        mine = [b.val('n_said').value, b.val('n_arg').value, b.arr('v_flags', 64)[q], b.arr('v_anger', 64, i16)[q], b.arr('t_anger', 8, i16)[t], b.arr('umoves', 160)[0], b.val('rng', ctypes.c_uint16).value]
        ref = [said, k, v['flags'], v['anger'], g.tribe[t]['anger'], g.moves[0], g.rng]
        if said == na.TRIBUTE_PAID:
            mine += [b.val('n_good').value, b.val('n_tons').value]
            ref += [g.nat['good'], g.nat['tons']]
        goods = lambda rec, at: bytes(rec[at + ec.R_GOODS:at + ec.R_GOODS + 32])
        if mine != ref or any(goods(b.arr('page', 8192), j * ec.SIZE) != goods(g.recs[j], 0) for j in range(len(g.cols))):
            print(f'game {seed}, tribute {n}: C {mine}, reference {ref}')
            return False
        seen[{na.TRIBUTE_PAID: 'paid', na.TRIBUTE_POOR: 'poor', na.TRIBUTE_LAUGH: 'laughed', na.TRIBUTE_NO: 'not again'}[said]] += 1
    print(f'{count} demands for tribute agree: {dict(seen)}')
    return len(seen) == 4


def check_angry(lib, seed, count=1200):
    """a wagon train at the villages of angry tribes: is it lost, turned away or taken in with a grudge, and then the trade; and ships under repair in a town"""
    b = Both(lib, seed)
    g, r, seen, i16 = b.g, b.rnd, Counter(), ctypes.c_int16
    for n in range(count):
        q = r.randrange(len(g.village)); v, t = g.village[q], g.village[q]['tribe']
        g.tribe[t]['met'] = b.arr('t_met', 8)[t] = 1
        g.tribe[t]['anger'] = b.arr('t_anger', 8, i16)[t] = r.choice((0, 40, 74, 75, 90, 200, 260))
        b.put_unit(0, max(0, v['x'] - 1), v['y'], 12, 28, 0, 6)
        g.enter_village(0, q); b.c.enter_village(0, q)
        for step in range(3):
            if not g.visit: break
            g.native_key('b'); b.c.native_key(0x400)
            mine = [b.val('visit').value, b.val('n_said').value, b.val('n_lines').value, b.arr('unation', 160)[0], b.val('rng', ctypes.c_uint16).value]
            ref = [g.visit, g.nat.get('said', mine[1]) if g.visit == na.SAID else mine[1], g.nat['n'], g.units[0][3], g.rng]
            if mine != ref:
                print(f'game {seed}, wagon {n}, step {step}: C {mine}, reference {ref}')
                return False
            if g.visit == na.SAID: seen[{na.WAGON_LOST: 'lost', na.NO_TRADE: 'turned away', na.GRUDGED: 'grudged', na.EMPTY: 'nothing to sell'}.get(g.nat['said'], 'other')] += 1
        g.visit = b.val('visit').value = 0
    c = next(c for c in g.cols if c[2] == 0)
    for kind in range(13, 19):
        for by in (0, 1, 2, 5, 8, 16, 24, 48):
            b.put_unit(0, c[0] - 1, c[1], kind, 28, 0, 6)
            k = g.cols.index(c)
            g.recs[k][0] = b.arr('page', 8192)[k * ec.SIZE] = g.recs[k][0] & 0x7F | r.choice((0, 128, 128))        # (a drydock?)
            g.send_home(0, by); b.c.send_home(0, by)
            for turn in range(20):
                mine = [b.arr(a, 160)[0] for a in ('ux', 'uy', 'uflag', 'umoves', 'uwork')]
                ref = [g.units[0][0], g.units[0][1], g.flag[0], g.moves[0], g.work[0]]
                if mine != ref or bool(b.c.full_moves(0)) != bool(g.full_moves(0)):
                    print(f'game {seed}, ship {kind} hit by {by}, turn {turn}: C {mine}, reference {ref}')
                    return False
                if g.units[0][0] < 58 and not g.flag[0] & 2: seen['repaired'] += 1; break
                if g.units[0][0] >= 240: seen['to Europe'] += 1; break
                g.mend(); b.c.mend()
    print(f'{count} wagon trains and 48 damaged ships agree: {dict(seen)}')
    return {'lost', 'turned away', 'grudged'} <= set(seen)


def check_forts(lib, seed, count=400):
    """a ship beside a fort, at sea or in a town that stands next to it: do the guns fire, and what becomes of her?"""
    b = Both(lib, seed)
    g, r, seen = b.g, b.rnd, Counter()
    i = min(len(g.units) - 1, 100)
    for n in range(count):
        k, j = r.sample(range(len(g.cols)), 2)
        x, y = g.cols[k][0], g.cols[k][1]
        old, where = g.cols[j][:2], (x + 1, y + r.choice((-1, 0, 1)))
        if g.town_at(*where) is not None or not 2 < x < 54: continue
        g.recs[k][0] = b.arr('page', 8192)[k * ec.SIZE] = g.recs[k][0] & 0xF8 | r.choice((0, 1, 3, 7))
        port = r.random() < .5
        if port: g.cols[j][:2] = b.arr('cx', 64)[j], b.arr('cy', 64)[j] = where
        nation = r.randrange(4)
        for p in range(6): g.pact[p] = b.arr('pact', 6)[p] = r.choice((0, 2))
        b.put_unit(i, *where, r.randrange(13, 19), 28, nation, 12)
        war = g.at_war(nation, g.cols[k][2]) and g.forts(k) > 1
        want = bool(g.fort_fire(i))
        got = bool(b.c.fort_fire(i))
        mine = got, b.arr('ux', 160)[i], b.arr('uy', 160)[i], b.arr('unation', 160)[i], b.arr('umoves', 160)[i]
        ref = want, g.units[i][0], g.units[i][1], g.units[i][3], g.moves[i]
        if mine != ref:
            print(f'game {seed}, fort {n}, in port {port}: C {mine}, reference {ref}')
            return False
        if war: seen['in port' if port else 'at sea'] += 1
        g.cols[j][:2] = b.arr('cx', 64)[j], b.arr('cy', 64)[j] = old
    print(f'{sum(seen.values())} ships beside an enemy fort agree: {dict(seen)}')
    return min(seen['in port'], seen['at sea']) > 0


def check_grudges(lib, seed, count=1500):
    """who may join us in the war and with what; and powers that drop a treaty in secret, and their sneak attacks: on random units and towns"""
    r, b, u16, seen = random.Random(seed), Both(lib, seed), ctypes.c_uint16, Counter()
    g, c = b.g, b.c
    pact, until, aid = b.arr('pact', 6), b.arr('pact_until', 6, u16), b.arr('aid', 7)
    towns, missions = [x[2] for x in g.cols], [v['mission'] for v in g.village]
    for n in range(count):
        for k, x in enumerate(towns): g.cols[k][2] = b.arr('cnation', 64)[k] = x
        for k, x in enumerate(missions): g.village[k]['mission'] = b.arr('v_mission', 64)[k] = x
        g.crown[:] = b.arr('crown', 5)[:] = [0, 0, r.choice((0, 0, 1)), 0, 0]
        g.talk = b.val('talk').value = 0
        g.hard = b.arr('setup', 4)[0] = r.randrange(5)
        g.turn = b.val('turn', u16).value = r.randrange(1, 500)
        for i in range(len(g.units)):
            if r.random() < .3 and not g.is_ship(i) and g.units[i][3] < 4 and g.units[i][2] < 12: b.put_unit(i, *g.units[i][:2], r.choice((0, 1, 1, 4, 11, 5)), r.choice((21, 28)), r.randrange(4), 3)
        for p in range(3): g.pact[p], g.until[p] = pact[p], until[p] = r.randrange(3), r.choice((0, 1, g.turn, g.turn + 1))
        big = [r.choice((1, 3, 12)) for _ in range(4)]
        for k, col in enumerate(g.cols):
            if col[2] < 4: col[3] = b.arr('cpop', 64)[k] = big[col[2]]
        g.plots = aid[6] = r.randrange(8) << 1
        who = r.randint(1, 3)
        g.find_allies(); c.find_allies()
        got, want = (list(b.arr('cnation', 64)[:len(g.cols)]), list(b.arr('v_mission', 64)[:len(g.village)]), b.val('talk').value), ([x[2] for x in g.cols], [v['mission'] for v in g.village], g.talk)
        if got != want: print(f'grudges {seed}, state {n}: the succession: C {got}, reference {want}'); return False
        seen['succession' if g.talk else 'no succession'] += 1
        for _ in range(3): g.piracy(who); c.piracy(who)
        g.plot_now = list(g.pact)
        g.kings_army(); c.kings_army()
        if g.pact != g.plot_now: seen['treaty dropped in secret'] += 1
        c.hint_forget()
        i = next((i for i, u in enumerate(g.units) if u[3] == who and not g.is_ship(i)), None)
        if i is not None:
            was = g.secret(who)
            g.betrayed(who); c.betrayed(i, 1)
            if bool(c.sneak_due() & 255) != was: print(f'grudges {seed}, state {n}: only one of the two is told of the attack'); return False
            if was: seen['sneak attack'] += 1
        want = [g.ally, g.hirer] + g.aid + [g.plots], g.pact, g.until, g.rng
        got = list(aid), list(pact), list(until), b.val('rng', u16).value
        if got != want: print(f'grudges {seed}, state {n}: C {got}, reference {want}'); return False
        seen[f'ally {g.ally}'] += 1
    print(f'{count} states of grudges and allies agree: {dict(sorted(seen.items()))}')
    return all(seen[w] for w in ('succession', 'treaty dropped in secret', 'sneak attack', 'ally 1', 'ally 2', 'ally 3'))


def check_score(lib, seed, count=1500):
    """the score alone, on random people, purses and pasts"""
    b, u16 = Both(lib, seed), ctypes.c_uint16
    g, r = b.g, b.rnd
    for n in range(count):
        for i, u in enumerate(g.units):
            u[2:], g.spec[i] = [r.randrange(23), r.choice((0, 0, 1, 4, 5, 7))], r.randrange(29)
            b.arr('utype', 160)[i], b.arr('unation', 160)[i], b.arr('uspec', 160)[i] = *u[2:], g.spec[i]
        few = r.random() < .3                           # (little but burned villages)
        for k, c in enumerate(g.cols): c[2] = b.arr('cnation', 64)[k] = 1 if few else r.randrange(6)
        g.fathers = 0 if few else r.getrandbits(25)
        g.gold = r.choice((0, 999, 1000, 65999, 9998999, 9999000, 20000000)) * (not few)
        g.burned, g.rebels, g.rebellion = r.choice((0, 1, 5, 40, 255)), r.randrange(101) * (not few), r.randrange(4)
        g.next_father, g.liberty = r.choice((100, 255)), r.choice((0, 1, 700, 32000))
        g.crown[0] = b.arr('crown', 5)[0] = r.choice((0, 0, 2, 4, 8, 6, 10, 12, 14))
        b.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        b.val('gold', ctypes.c_uint32).value, b.val('burned').value, b.val('rebels').value, b.arr('cause', 7)[0] = g.gold, g.burned, g.rebels, g.rebellion
        b.val('next_father').value, b.val('liberty', ctypes.c_int16).value = g.next_father, g.liberty
        b.c.count_score()
        got = tuple(b.val(x, u16).value for x in ('s_people', 's_congress', 's_gold')) + (b.val('rebels').value,) + tuple(b.val(x, u16).value for x in ('s_lost', 's_bells', 's_total', 's_rating'))
        if got != g.score():
            print(f'game {seed}, score {n}: C {got}, reference {g.score()}')
            return False
    print(f'{count} random scores agree')
    return True


def check_treasure(lib, seed, count=3000):
    """treasure in a port and in Europe: whether the King offers, what he keeps, which ships have room for it, and the voyage in a galleon"""
    b, seen = Both(lib, seed), Counter()
    g, r, gold = b.g, b.rnd, b.val('gold', ctypes.c_int32)
    port, inland = (next(c[:2] for c in g.cols if g.land.coastal(*c[:2]) == want) for want in (True, False))
    fields = ('ux', 'uy', 'utype', 'unation')
    n = 12
    del g.units[n:], g.spec[n:], g.moves[n:], g.board[n:], g.flag[n:], g.work[n:], g.home[n:]
    b.val('nu').value = n
    for t in range(count):
        g.hard = b.arr('setup', 2)[0] = r.randrange(5)
        g.tax = b.val('tax').value = r.choice((0, 5, 24, 25, 30, 36, 45, 49, 50, 51, 75, 90))
        g.rebellion = b.arr('cause', 7)[0] = 2 * (r.random() < .2)
        g.fathers = (r.random() < .3) << cb.CORTES
        b.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        g.holds[:] = []
        b.val('nhold').value = 0
        for i, u in enumerate(g.units):
            ship = 6 <= i
            u[:] = [*(port if r.random() < .8 else inland), r.choice((13, 14, 15, 15, 16, 17) if ship else (0, 10, 10, 10)), r.choice((0, 0, 0, 1))] if r.random() < .7 else [255, 255, 0, 7]
            g.spec[i], g.board[i], g.flag[i] = r.choice((1, 21, 36, 160)), 0, 0
        for i in range(6):                                          # some are aboard, and some of the ships at sea
            s = r.randrange(6, 12)
            if g.units[i][3] == g.units[s][3] == 0 and r.random() < .5 and g.takes(s, i): g.board[i], g.units[i][:2] = s + 1, g.units[s][:2]
        for s in range(6, 12):
            if g.units[s][3] == 0 and r.random() < .5:
                for i in range(12):
                    if i == s or g.board[i] == s + 1: g.units[i][:2] = [240, r.choice((1, 1, 2)) if i == s else 0]
        for i, u in enumerate(g.units):
            for name, v in zip(fields, u): b.arr(name, 160)[i] = v
            b.arr('uspec', 160)[i], b.arr('uboard', 160)[i], b.arr('uflag', 160)[i] = g.spec[i], g.board[i], g.flag[i]
        g.fight = b.val('fight').value = g.gold = gold.value = 0
        def differs(what):
            mine = [[b.arr(name, 160)[i] for name in fields] for i in range(n)], list(b.arr('uboard', 160)[:n]), gold.value, b.val('fight').value
            want = [list(u) for u in g.units], g.board, g.gold, g.fight
            if g.fight == cb.OFFER: mine, want = mine + (b.val('h_unit').value, b.val('h_pick').value, b.val('h_pct').value), want + tuple(g.haul[k] for k in ('unit', 'pick', 'pct'))
            if g.fight == cb.CASHED: mine, want = mine + (b.val('h_pct').value, b.val('h_sum', ctypes.c_uint16).value), want + (g.haul['pct'], g.haul['sum'])
            if mine != want: print(f'treasure, case {t}, {what}: the C has\n  {mine}\nnot\n  {want}')
            return mine != want
        for s in range(6, 12):
            for i in range(6):
                if g.units[s][3] == 0 and (b.c.takes(s, i) & 255) != g.takes(s, i): return print(f'treasure: has ship {g.units[s]} room for {g.units[i]}?')
        if not g.rebellion:
            g.ships_turn(), b.c.ships_turn()
            if differs('the voyage'): return False
            if g.fight: seen['sold in Europe'] += 1
        g.fight = b.val('fight').value = 0
        i = next((i for i, u in enumerate(g.units) if u[3] == 0 and u[2] == 10 and u[0] < 58 and not g.board[i]), None)
        if i is None: continue
        if bool(b.c.treasure_home(i) & 255) != g.treasure_home(i) or differs('in town'): return print('treasure: what happens in town')
        seen[{0: 'nothing', cb.OFFER: 'the King offers', cb.CASHED: 'sold to agents'}[g.fight]] += 1
        while g.fight:
            was, k = g.fight, r.choice(('w', 'x', 'b', 'enter'))
            g.fight_key(k)
            b.c.fight_key(ctypes.c_uint16(KEYS[k]))
            if differs(f'key {k}'): return False
            if was == cb.OFFER and g.fight != was: seen['taken' if g.fight else 'refused'] += 1
    print(f'treasure: {count} cases, ' + ', '.join(f'{k} {v}' for k, v in sorted(seen.items())))
    return min(seen[k] for k in ('sold in Europe', 'nothing', 'the King offers', 'sold to agents', 'taken', 'refused')) > 20


def check_siege(lib, seed, count=3000):
    """a town with friends and enemies around it: who may leave it, by key, by the menu of professions and with gear in hand; and why not"""
    b, seen = Both(lib, seed), Counter()
    g, c, r, ec = b.g, b.c, b.rnd, game_ref.economy
    k = next(k for k, x in enumerate(g.cols) if x[2] == 0 and g.land.coastal(*x[:2]))
    x0, y0 = g.cols[k][:2]
    sides = [(x, y) for dx, dy in game_ref.mv.DIRS for x, y in [(x0 + dx, y0 + dy)]]
    n = 16
    del g.units[n:], g.spec[n:], g.moves[n:], g.board[n:], g.flag[n:], g.work[n:], g.home[n:]
    fields, rec = ('ux', 'uy', 'utype', 'unation'), b.arr('rec', ec.SIZE)
    for t in range(count):
        for a in (g.units, g.spec, g.moves, g.board, g.flag, g.work, g.home): del a[n:]
        b.val('nu').value = n
        g.cols[k][2] = b.arr('cnation', 64)[k] = 0
        g.turn = b.val('turn', ctypes.c_uint16).value = r.randrange(1, 300)
        g.rebellion = b.arr('cause', 7)[0] = 2 * (r.random() < .3)
        g.fathers = (r.random() < .3) << cb.DRAKE
        b.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        for p in range(3):
            g.pact[p] = b.arr('pact', 6)[p] = r.choice((0, 1, 2, 2))
            g.until[p] = b.arr('pact_until', 6, ctypes.c_uint16)[p] = r.choice((0, g.turn + 1, revolution.SECRET))
        g.holds[:] = []
        b.val('nhold').value = 0
        few = r.random() < .3
        for i in range(n):
            x, y = r.choice(sides + [(x0, y0)] * 2 + [(x0 + 2, y0), (255, 255)])
            sea, home = g.land.is_water(x, y) if x < 58 else False, (x, y) == (x0, y0)
            who = 0 if home else 7 if x > 57 or few and r.random() < .7 else r.choice((0, 0, 1, 1, 2, 3, 4, 5))
            if who in (0, 7) or x > 57: pass
            elif any(u[:2] == [x, y] and u[3] != who for u in g.units[:i]): who = next(u[3] for u in g.units[:i] if u[:2] == [x, y])
            kind = r.choice((13, 14, 15, 16, 17, 18) if sea or home and r.random() < .3 else (0, 1, 1, 2, 3, 4, 5, 6, 8, 10, 11, 11, 12) if who != 4 else (19, 20, 21, 22))
            g.units[i][:], g.spec[i], g.board[i], g.flag[i], g.work[i] = [x, y, kind, who], r.choice((21, 21, 28, 3)), 0, r.choice((0, 0, cb.HURT)) if kind == 11 else 0, 0
        for i, u in enumerate(g.units):                             # some are aboard, in the port and at sea
            if u[0] < 58 and g.land.is_water(*u[:2]) and not g.is_ship(i): u[:] = [255, 255, 0, 7]
            s = next((s for s, v in enumerate(g.units) if g.is_ship(s) and v[3] == u[3] < 4), None) if r.random() < .3 and not g.is_ship(i) and u[2] < 12 else None
            if s is not None: u[:2], g.board[i] = g.units[s][:2], s + 1
        for i, u in enumerate(g.units):
            for name, v in zip(fields, u): b.arr(name, 160)[i] = v
            b.arr('uspec', 160)[i], b.arr('uboard', 160)[i], b.arr('uflag', 160)[i], b.arr('uwork', 160)[i] = g.spec[i], g.board[i], g.flag[i], 0
        q = g.recs[k]
        pop = q[ec.R_POP] = g.cols[k][3] = b.arr('cpop', 64)[k] = r.choice((1, 2, 3, 3, 4, 6))
        q[0] = q[0] & ~7 | r.choice((0, 1))
        q[ec.R_FIELD:ec.R_FIELD + 8] = bytes([ec.NOBODY] * 8)
        for i in range(32): q[ec.R_FOLK + 2 * i:ec.R_FOLK + 2 * i + 2] = bytes((ec.IDLE, r.choice((21, 28, 3)))) if i < pop else bytes(2)
        for good in (ec.MUSKETS, ec.HORSES, ec.TOOLS): ec.put16(q, ec.R_GOODS + 2 * good, r.choice((0, 50, 100, 200)))
        rec[:] = list(q)
        g.open = b.val('open_col').value = b.val('rec_col').value = k
        c.save_colony()
        g.csel = b.val('csel').value = r.randrange(pop)
        g.sure = b.val('sure').value = r.choice((0, 0, 2))
        b.val('refused').value = 0
        town = g.colony(k)
        for armed in (0, 1):
            if (got := c.must_stay(armed) & 255) != (want := g.must_stay(town, armed)): return print(f'siege, case {t}: C {got}, reference {want}, armed {armed}: units {g.units}, {g.pact}, {g.until}')
        why, what = g.must_stay(town), r.choice(('o', 'equip', 'leave'))
        seen[('may leave', 'the last', 'the stockade', 'a siege')[why]] += 1
        was = len(g.outside(k))
        if what == 'o': g.more_key('o'); c.town_key(2)
        elif what == 'equip':
            good, who = r.choice((ec.MUSKETS, ec.HORSES, ec.TOOLS)), g.csel
            g.by_hand('equip', who, good); c.equip(who, good)
        else:
            kind = r.randrange(2) if ec.u16(q, ec.R_GOODS + 2 * ec.MUSKETS) >= 50 else 0
            if pop == 1: continue                                   # (the menu does not offer it)
            g.sure = b.val('sure').value = 0
            old = [tuple(u) for u in g.units]
            g.by_hand('leave', g.csel, kind)
            i = next((i for i, u in enumerate(g.units) if i >= len(old) or tuple(u) != old[i]), None)
            if kind and i is not None: g.by_hand('take', i, ec.MUSKETS)
            b.val('outsider').value = 255
            c.go_out_as((0, 2)[kind])
            if why == 3: seen['a soldier leaves a siege' if i is not None else 'refused in a siege'] += 1
            if b.val('refused').value != (g.must_stay(town, kind == 1) if i is None else 0): return print(f'siege, case {t}: refused is {b.val("refused").value}')
        seen[what] += 1
        m = len(g.units)
        mine = [[b.arr(name, 160)[i] for name in fields] for i in range(m)], list(b.arr('uspec', 160)[:m]), list(rec) if g.open is not None else 0, b.val('sure').value, b.val('open_col').value, b.val('csel').value
        want = [list(u) for u in g.units], g.spec, list(g.recs[k]) if g.open is not None else 0, g.sure, 255 if g.open is None else k, g.csel
        bad = [(x, y) for x, y in zip(mine, want) if x != y]
        if bad: return print(f'siege, case {t}, {what}, {why}: the C has\n  {bad[0][0]}\nnot\n  {bad[0][1]}')
        if g.open is None: g.cols[k][0], g.cols[k][1] = b.arr('cx', 64)[k], b.arr('cy', 64)[k] = x0, y0
    print(f'siege: {count} cases, ' + ', '.join(f'{k} {v}' for k, v in sorted(seen.items())))
    return min(seen[x] for x in ('may leave', 'the last', 'the stockade', 'a siege', 'a soldier leaves a siege', 'refused in a siege')) > 10


def check_block(lib, seed, count=1200):
    """soldiers beside towns, dug in or not, of every power, at war and at peace: who stays there, which squares are kept from whom, and what the people do who worked them"""
    b, seen = Both(lib, seed), Counter()
    g, c, r, a = b.g, b.c, b.rnd, b.arr
    for t in range(count):
        for p in range(6): g.pact[p] = a('pact', 6)[p] = r.choice((1, 1, 2)) if p < 3 else r.choice((0, 1, 2))
        g.fight = b.val('fight').value = g.plea = b.val('plea').value = g.talk = b.val('talk').value = 0
        land = [i for i, u in enumerate(g.units) if not g.is_ship(i) and u[2] < 12 and u[3] not in (4, 7)]
        for i in r.sample(land, min(12, len(land))):
            k = r.choice([k for k, x in enumerate(g.cols) if x[2] == 0 or x[2] < 4 and r.random() < .4] or [0])
            dx, dy = r.choice([d for n, d in enumerate(game_ref.mv.DIRS) if g.recs[k][ec.R_FIELD + n] != ec.NOBODY] * 3 + list(game_ref.mv.DIRS))
            x, y = g.cols[k][0] + dx, g.cols[k][1] + dy
            if g.land.is_water(x, y) or any(u[:2] == [x, y] for u in g.units) or g.village_at(x, y) is not None: continue
            who = r.randrange(4)
            flag = r.choice((0, 0, 1, 17)) if who else r.choice((0, 1, 1, 16))
            b.put_unit(i, x, y, r.choice((0, 1, 1, 2, 4, 5, 11)), 28, who, 3 * game_ref.mv.UNIT_MOVES[1], flag)
            g.home[i] = x, y
            a('uhx', 160)[i], a('uhy', 160)[i] = x, y
            if g.cols[k][2] == 0 and who and not g.recs[k][ec.R_FIELD:ec.R_FIELD + 8].count(0) > 1 and r.random() < .5:      # (his first man works there)
                q = g.recs[k]
                for d in range(8):
                    if q[ec.R_FIELD + d] == 0: q[ec.R_FIELD + d] = ec.NOBODY
                q[ec.R_FIELD + game_ref.mv.DIRS.index((dx, dy))], q[ec.R_FOLK] = 0, ec.FARMER
                a('page', 8192)[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(q)
        for i in range(len(g.units)): g.moves[i] = a('umoves', 160)[i] = g.full_moves(i)
        for k in r.sample(range(len(g.cols)), 6):
            for d in range(8):
                x, y = g.cols[k][0] + game_ref.mv.DIRS[d][0], g.cols[k][1] + game_ref.mv.DIRS[d][1]
                n = next((i for i, u in enumerate(g.units) if u[:2] == [x, y] and u[3] != g.cols[k][2] and g.keeps_land(i)), None)
                if (got := c.holder(x, y, g.cols[k][2]) & 255) != (0 if n is None else n + 1): return print(f'blocked land, case {t}: {x},{y} is kept by {got}, not {n}')
        worked = [bytes(q[ec.R_FIELD:ec.R_FIELD + 8]) for q in g.recs]
        if t % 2:
            g.ai_turn(); c.ai_turn()
            seen['dug in beside a town'] += sum(f & 17 == 17 and u[3] in (1, 2, 3) for u, f in zip(g.units, g.flag))
            worked = [bytes(q[ec.R_FIELD:ec.R_FIELD + 8]) for q in g.recs]
        g.hold_land(); c.hold_land()
        now = [bytes(q[ec.R_FIELD:ec.R_FIELD + 8]) for q in g.recs]
        for k, (x, y) in enumerate(zip(worked, now)):
            if x != y: seen[f'moved in a town of {"ours" if g.cols[k][2] == 0 else "theirs"}'] += 1
        if list(a('uflag', 160)[:len(g.units)]) != g.flag: return print(f'blocked land, case {t}: the flags: C {list(a("uflag", 160)[:len(g.units)])}, reference {g.flag}')
        if b.differs(f'blocked land, case {t}'): return False
        g.events = []; b.val('ev_kind').value = b.val('ev_count').value = 0
    print(f'blocked land: {count} cases, ' + ', '.join(f'{k} {v}' for k, v in sorted(seen.items())))
    return len(seen) == 3 and min(seen.values()) > 10


def check_sight(lib, seed, count=300):
    """units and towns strewn over the map: what is in the player's sight, what the status line says is under the cursor, and whether Enter opens the town there"""
    b, seen = Both(lib, seed), Counter()
    g, r = b.g, b.rnd
    names, trades = ((ctypes.c_char_p * k).in_dll(b.c, name) for k, name in ((23, 'unit_name'), (29, 'job_name')))
    def called(t, who):                                         # a colonist by his trade, if he has one; the others as what they are, and what they were
        if t > 5 or who in ec.FREE: return names[t].decode()
        if t == 0: return trades[who].decode()
        return ('Veteran ' if who == 21 and t in (1, 4) else 'Seasoned ' if who == 22 and t == 5 else '') + names[t].decode() + (', ' + trades[who].decode() if who < 18 else '')
    n, bits = len(g.units), b.arr('seen_bits', 522)
    clamp = lambda v, top: max(0, min(top, v))
    for t in range(count):
        middle = r.randrange(58), r.randrange(72)               # (half of them close together, so that they see each other)
        for i, u in enumerate(g.units):
            near = i % 2 or i > 40
            u[:] = [clamp(middle[0] + r.randrange(-6, 7), 57) if near else r.randrange(58), clamp(middle[1] + r.randrange(-5, 6), 71) if near else r.randrange(72), r.randrange(23), r.choice((0, 1, 2, 3, 4, 7) if i < 60 else (1, 4))]
            if u[3] == 7 or r.random() < .1: u[0] = u[1] = 255
            g.board[i] = b.arr('uboard', 160)[i] = 0        # (nobody is aboard a ship that is not there)
            for name, v in zip(('ux', 'uy', 'utype', 'unation'), u): b.arr(name, 160)[i] = v
            if u[3] < 4:
                g.spec[i] = b.arr('uspec', 160)[i] = r.choice((20, 21, 22, 24, r.randrange(29)))
                b.arr('uflag', 160)[i] = r.choice((0, 2))
        for k, c in enumerate(g.cols): c[2] = b.arr('cnation', 64)[k] = r.choice((0, 1, 2, 3))
        g.fathers = r.choice((0, 1 << 7))
        b.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        g.seen[:] = bytes(522)
        bits[:] = [0] * 522
        g.look()
        b.c.look()
        if list(bits) != list(g.seen):
            print(f'game {seed}, sight {t}: squares {[(i, x, y) for i, (x, y) in enumerate(zip(bits, g.seen)) if x != y][:8]}')
            return False
        now = [g.has_seen(x, y) for y in range(72) for x in range(58)]
        some = [r.getrandbits(8) | r.getrandbits(8) for _ in range(522)]
        g.seen[:] = bytes(x | y for x, y in zip(some, g.seen))
        bits[:] = list(g.seen)
        for i, u in enumerate(g.units):                         # (each of his as the one to move: is there room for all of it?)
            if u[3] or u[0] > 57: continue
            b.arr('umoves', 160)[i], b.val('sel').value, was = r.randrange(13), i, b.val('off_screen', ctypes.c_int).value
            b.c.draw_where()
            if b.val('off_screen', ctypes.c_int).value != was:
                print(f'game {seed}, sight {t}: no room to say what this is: {called(u[2], g.spec[i])}')
                return False
        g.sel = b.val('sel').value = 255
        for _ in range(12):
            x, y = r.choice([u[:2] for u in g.units if u[0] < 58] + [c[:2] for c in g.cols] * 3 + [[v['x'], v['y']] for v in g.village])
            g.cur = [x, y]
            b.val('curx').value, b.val('cury').value = x, y
            b.val('vx').value, b.val('vy').value = clamp(x - r.randrange(16), 58 - 16), clamp(y - r.randrange(11), 72 - 11)
            b.c.draw_view()
            shown, known = (b.arr('vis_over', 176)[:], b.arr('vis_pri', 176)[:]), bits[:]           # under a question the same units are seen, and nothing is discovered
            bits[:] = [n & r.getrandbits(8) for n in known]
            less, b.val('box_bare').value = bits[:], 1
            b.c.draw_view()
            b.val('box_bare').value = 0
            if (b.arr('vis_over', 176)[:], b.arr('vis_pri', 176)[:]) != shown or bits[:] != less:
                print(f'game {seed}, sight {t}: under a question the map is not the same')
                return False
            bits[:] = known
            b.c.draw_view(); b.c.draw_where()
            line = bytes(((ctypes.c_uint8 * 65) * 24).in_dll(b.c, 'small')[23])[1:64].replace(b'\0', b' ').decode('latin1')
            town = g.town_at(x, y)
            here = next((u for u in g.units if u[:2] == [x, y] and (u[3] == 0 or now[y * 58 + x])), None)
            hidden = here is None and any(u[:2] == [x, y] for u in g.units)
            if not g.has_seen(x, y): what, ok = 'unexplored', line.startswith('Unexplored')
            elif town is not None: what, ok = 'town', '  population ' in line and (')  p' in line) != ('Enter: go in' in line)            # (whose it is, unless it is the player's)
            elif any((v['x'], v['y']) == (x, y) for v in g.village): what, ok = 'village', line.startswith('Native village')
            elif here: what, ok = 'unit', line.startswith(called(here[2], g.spec[g.units.index(here)]) + ' (')
            else: what, ok = 'hidden unit' if hidden else 'land', '(' not in line and not line.startswith('Unexp')
            pic = b.arr('vis_over', 176)[(y - b.val('vy').value) * 16 + x - b.val('vx').value]
            if what in ('unit', 'hidden unit', 'land', 'unexplored') and town is None and not any((v['x'], v['y']) == (x, y) for v in g.village) and bool(pic) != bool(here): what, ok = what + f', picture {pic}', False
            if ok and what == 'unit':                       # its picture: the first ship's there, or the first unit's
                there = [i for i, u in enumerate(g.units) if u[:2] == [x, y] and (u[3] == 0 or now[y * 58 + x])]
                i = next((i for i in there if 13 <= g.units[i][2] <= 18), there[0])
                want = terrain.unit_picture(g.units[i][2], g.spec[i], b.arr('uflag', 256)[i] & 2)
                if pic != want: what, ok = f'unit {i}, {g.units[i]}, specialty {g.spec[i]}: picture {pic}, not {want}', False
                seen['picture: ' + ('a trade' if want < 186 and want >= 158 else 'ordinary' if want >= 186 else 'expert' if g.units[i][2] in terrain.EXPERT_AT else 'other')] += 1
            if town is not None and ok:
                b.key('enter')
                ok = b.val('open_col').value == (255 if g.open is None else g.open)
                what += ', opened' if g.open is not None else ', not opened'
                if g.open is not None: b.key('enter')
            if not ok:
                print(f'game {seed}, sight {t}: at {x},{y}, {what}: the status line is "{line}", open {b.val("open_col").value}, reference {g.open}')
                return False
            seen[what] += 1
    print(f'{count} random maps: what is in sight, and what the status line shows of it, agree: {dict(seen)}')
    return min(seen[k] for k in ('unexplored, not opened', 'town, opened', 'town, not opened', 'hidden unit', 'unit', 'village')) > 0


def check_mayors(lib, seed, count=1200):
    """one answer of a mayor at a time, the armies often equal or just twice as large, their soldiers in and round the towns of both, the purses at the limits"""
    import envoys as en
    b, seen, u16 = Both(lib, seed), Counter(), ctypes.c_uint16
    g, r = b.g, b.rnd
    r.seed(seed)
    n = len(g.units)
    at0 = [(v['x'], v['y']) for v in g.village]
    for t in range(count):
        for k, c in enumerate(g.cols): c[2] = b.arr('cnation', 64)[k] = 1 + k % 3 if k % 4 else 0
        k = r.choice([k for k, c in enumerate(g.cols) if c[2]])
        them = g.cols[k][2]
        beside = r.random() < .3                        # their town next to one of ours, and soldiers in it
        old = g.cols[k][:2]
        if not beside and r.random() < .1: g.cols[k][:2] = b.arr('cx', 64)[k], b.arr('cy', 64)[k] = 3, 3        # (the villages that are gone are at 255, 255)
        for m, v in enumerate(g.village):
            v['x'], v['y'] = at0[m] if r.random() < .7 else (255, 255)
            b.arr('wx', 64)[m], b.arr('wy', 64)[m] = v['x'], v['y']
            g.vils[m] = (v['x'], v['y'], *g.vils[m][2:])
        if beside: g.cols[k][:2] = b.arr('cx', 64)[k], b.arr('cy', 64)[k] = g.cols[4][0] + 1, g.cols[4][1]
        mine, theirs = r.choice(((1, 1), (2, 1), (1, 2), (3, 1), (3, 2), (0, 0), (5, 2), (4, 2), (2, 4), (2, 5), (0, 30)))
        near = r.random() < .7
        for i, u in enumerate(g.units):
            here = r.choice(g.cols)
            whose = 0 if i < 6 else them if i < 46 else r.randrange(1, 4)
            armed = i < mine or 6 <= i < 6 + theirs or i >= 46 and whose != them and r.random() < .3
            c = r.choice([c for c in g.cols if c[2] in (0, them)])
            x, y = (c[0] + r.randrange(-2, 3), c[1] + r.randrange(-2, 3)) if near else (28, 36)
            other = g.town_at(x, y)
            if not (1 <= x <= 56 and 1 <= y <= 70) or other is not None and g.cols[other][2] != whose or i < 6: x, y = g.cols[k][0], max(1, g.cols[k][1] - 1)
            u[:] = [x, y, r.choice((1, 1, 1, 4) if i >= 46 else (1,)) if armed else r.choice((0, 0, 3)), whose]
            if i == 0: u[2] = 5; g.units[0][:2] = [g.cols[k][0], max(1, g.cols[k][1] - 1)]
            if beside and 6 <= i < 9: u[:2] = g.cols[k][:2]
            if i == 5 and mine: u[2] = 1                # (the scout's number is one of the armed)
            g.moves[i], g.board[i], g.flag[i], g.work[i], g.home[i], g.spec[i] = 0, 0, 0, 0, (u[0], u[1]), 28
            for name, v in (('ux', u[0]), ('uy', u[1]), ('uhx', u[0]), ('uhy', u[1]), ('utype', u[2]), ('unation', u[3]), ('uspec', 28), ('umoves', 0), ('uboard', 0), ('uflag', 0), ('uwork', 0)): b.arr(name, 160)[i] = v
        g.holds[:] = []
        b.put_holds()
        for p in range(6):
            g.pact[p] = b.arr('pact', 6)[p] = r.choice((0, 1, 1, 1, 2)) if p > 2 else 1
            g.until[p] = b.arr('pact_until', 6, u16)[p] = r.choice((0, g.turn, g.turn + 1))
        for m in range(1, 4): g.purse[m] = b.arr('purse', 4, u16)[m] = r.choice((0, 199, 200, 300, 390, 1000, 3999, 4000, 4400, 60000))
        a = g.env
        g.envoy = b.val('envoy').value = r.choice((en.MAYOR, en.MAYOR, en.MAYOR, en.WHOM, en.PRICE, en.COST, en.TRIBE))
        a['list'] = r.sample(range(8), r.randint(1, 8))
        b.val('e_n').value = len(a['list'])
        for i, tribe in enumerate(a['list']): b.arr('e_list', 8)[i] = tribe
        for i in range(8): g.foe[i] = b.arr('tribe_foe', 9)[i] = r.choice((0, 0, them, them + 4, them % 3 + 5))
        a.update(unit=0, town=k, pick=r.randrange(en.LINES.get(g.envoy) or len(a['list']) + 1), sum=r.choice((150, 750, 20750)), enemy=r.choice([m for m in (1, 2, 3) if m != them] + [4, 7, 11]), dir=0)
        g.gold = b.val('gold', ctypes.c_uint32).value = r.choice((0, a['sum'] - 1, a['sum'], a['sum'] + 1, 70000))
        for name, v in (('e_unit', 0), ('e_town', k), ('e_pick', a['pick']), ('e_enemy', a['enemy']), ('e_dir', 0)): b.val(name).value = v
        b.val('e_sum', u16).value = a['sum']
        g.sel = b.val('sel').value = 0
        was, line, enemy = g.envoy, a['pick'], sum(u[2] == 1 for u in g.units if u[3] == 0)
        if was == en.WHOM and r.random() < .5:                  # the enemy with a huge army: the price has a limit
            foe = g.others()[line] if line < 2 else 0
            for i, u in enumerate(g.units):
                if i > 5 and foe:
                    u[2] = b.arr('utype', 160)[i] = 11
                    u[3] = b.arr('unation', 160)[i] = foe
        b.key(key := r.choice('bbbbbbbwx'))
        for what, got, want in b.state():
            if got != want:
                print(f'game {seed}, mayor {t}, screen {was}, line {line}: {what}: C {got}, reference {want}'[:300])
                return False
        homes = [(p, q) for p, q in zip(b.arr('uhx', 160)[:n], b.arr('uhy', 160)[:n])]
        if homes != [tuple(h) for h in g.home]:
            print(f'game {seed}, mayor {t}, screen {was}, line {line}: homes differ')
            return False
        seen[f'{was}.{line if key == "b" else key} -> ' + (f"{g.envoy}" + (f".{a['say']}" if g.envoy == en.REPLY else ''))] += 1
        g.envoy = b.val('envoy').value = 0
        g.cols[k][:2] = b.arr('cx', 64)[k], b.arr('cy', 64)[k] = old
        if g.talk or g.open is not None: return print('mayor: something else is open')
    print(f'{count} answers of mayors agree: {dict(sorted(seen.items()))}')
    return True


def check_tribes(lib, seed, count=2500):
    """one step of tools/tribes.py at a time: an answer, the missionaries of a rival, what is asked for when the turn ends, a brave who comes to a town, a brave on the warpath.  Towns near the villages, tempers,
    stores and purses at the limits"""
    import tribes as tr
    b, seen, i16, u32 = Both(lib, seed), Counter(), ctypes.c_int16, ctypes.c_uint32
    g, r, c = b.g, b.rnd, b.c
    r.seed(seed)
    braves = [i for i, u in enumerate(g.units) if u[3] == 4]
    others = [i for i, u in enumerate(g.units) if u[3] != 4]
    spots = {n: [(x, y) for x in range(max(1, v['x'] - 10), min(57, v['x'] + 11)) for y in range(max(1, v['y'] - 10), min(71, v['y'] + 11)) if not g.land.is_water(x, y) and not any((x, y) == w[:2] for w in g.vils)] for n, v in enumerate(g.village)}
    home = {i: tuple(g.units[i][:2]) for i in braves}
    kinds = {i: g.units[i][2] for i in braves}
    whose = {i: g.spec[i] for i in braves}
    at0 = [(v['x'], v['y']) for v in g.village]
    for t in range(count):
        what = r.choice(('key', 'key', 'key', 'rivals', 'rivals', 'asks', 'visit', 'visit', 'raid', 'raid', 'raid', 'raid', 'raid', 'threat', 'grudges', 'fall', 'father', 'smite', 'smite', 'smite', 'treasure', 'finds', 'wagon', 'wagon'))
        for j in braves: g.spec[j] = b.arr('uspec', 160)[j] = whose[j]
        i = r.choice(braves)
        n = g.spec[i] if what != 'rivals' else None
        rng = r.randrange(1, 65536)
        if what == 'rivals' and r.random() < .8:        # (a seed that gives them something to do)
            while True:
                g.rng = rng
                if g.rnd() & 7 == 0: break
                rng = r.randrange(1, 65536)
        if what == 'rivals':
            g.rng = rng
            g.rnd(), g.rnd()
            n = g.rnd() % len(g.village)
        g.rng = b.val('rng', ctypes.c_uint16).value = rng
        for m, v in enumerate(g.village):               # everything as it was, some villages gone
            v['x'], v['y'] = at0[m] if r.random() < .9 or m == n and r.random() < .9 or what not in ('key', 'rivals') else (255, 255)
            b.arr('wx', 64)[m], b.arr('wy', 64)[m] = v['x'], v['y']
            g.vils[m] = (v['x'], v['y']) + tuple(g.vils[m][2:])
            v['mission'] = b.arr('v_mission', 64)[m] = r.choice((0, 16, 255, 1, 2, 3, 17, 18, 19))
            v['anger'] = b.arr('v_anger', 64, i16)[m] = r.choice((0, 5, 40, 100, 127, 128, 200))
            v['flags'] = b.arr('v_flags', 64)[m] = r.choice((0, 0, 4, 16, 20, 32))
            v['size'] = b.arr('v_size', 64)[m] = r.choice((1, 3, 5, 9))
        near = r.sample(spots[n], 6)
        for k, w in enumerate(g.cols):
            if what in ('visit', 'raid') and r.random() < .5: w[2] = r.choice((0, 1, 2, 3))
            else: w[2] = k % 4
            if len(near) > k: w[:2] = near[k]
            else: w[:2] = (50 if t % 3 else 1) + k % 7, 1 + k // 7       # (a village that is gone is at 255, 255, which is near the corner if one is careless)
            while len(near) <= k and tuple(w[:2]) in near: w[1] += 9             # (never two on one square)
            pop = r.choice((1, 1, 2, 5))
            rec = g.recs[k]
            rec[ec.R_FIELD:ec.R_FIELD + 8] = bytes([255] * 8)
            rec[ec.R_FOLK:ec.R_FOLK + 64] = bytes([ec.IDLE, 28] * pop + [0, 0] * (32 - pop))
            rec[ec.R_POP], rec[0] = pop, r.choice((0, 0, 1, 3))
            w[3] = b.arr('cpop', 64)[k] = pop
            most = r.choice((19, 20, 21, 101, 300))
            for a in range(16): ec.put16(rec, ec.R_GOODS + 2 * a, r.choice((0, most, r.randrange(most + 1))) if a else r.choice((0, 49, 50, 99, 100, 101, 180, 399, 405)))
            if r.random() < .15:
                for a in range(1, 16): ec.put16(rec, ec.R_GOODS + 2 * a, r.randrange(20))
                if r.random() < .5: ec.put16(rec, ec.R_GOODS, 0)
            for name, x in (('cx', w[0]), ('cy', w[1]), ('cnation', w[2])): b.arr(name, 64)[k] = x
        b.arr('page', 8192)[:len(g.recs) * ec.SIZE] = b''.join(map(bytes, g.recs))
        g.world.colonies.clear()
        g.world.colonies.update((w[0], w[1]) for w in g.cols)
        for j in others:                                # a few of them near, most out of the way
            g.units[j][:] = [57, 71, 0, 1 + j % 3]
        for j in r.sample(others, 6):
            w = r.choice(g.cols[:6]) if r.random() < .5 else r.choice(spots[n])
            at = g.town_at(*w[:2])
            g.units[j][:] = [w[0], w[1], r.choice((0, 0, 1, 3, 4, 5, 11, 12)), r.randrange(4) if at is None else g.cols[at][2]]
        for j in braves: g.units[j][:] = [*home[j], kinds[j], 4]
        if what == 'raid':
            w = r.choice(g.cols[:6] + [u for u in (g.units[j] for j in others) if u[0] < 57])
            d = r.choice(game_ref.mv.DIRS)
            x, y = w[0] + d[0], w[1] + d[1]
            if r.random() < .9 and 1 <= x <= 56 and 1 <= y <= 70 and not g.land.is_water(x, y) and g.town_at(x, y) is None: g.units[i][:2] = x, y
            g.units[i][2] = r.choice((19, 20, 21, 22))
        for j, u in enumerate(g.units):
            if u[3] != 4: g.spec[j] = r.choice((28, 24, 25))
            g.moves[j], g.board[j], g.flag[j], g.work[j] = 3, 0, 0, 0
            for name, x in (('ux', u[0]), ('uy', u[1]), ('utype', u[2]), ('unation', u[3]), ('uspec', g.spec[j]), ('umoves', 3), ('uboard', 0), ('uflag', 0), ('uwork', 0)): b.arr(name, 160)[j] = x
        g.holds[:] = []
        wagon = next(j for j in others if g.units[j][0] == 57)
        if what in ('wagon', 'key'):                    # a wagon train beside the brave, and what is in it
            d = r.choice(game_ref.mv.DIRS)
            stop = [max(1, min(56, g.units[i][0] + d[0])), max(1, min(70, g.units[i][1] + d[1]))]
            for q, name in zip((*stop, 12, 0), ('ux', 'uy', 'utype', 'unation')): b.arr(name, 160)[wagon] = q
            g.units[wagon][:] = [*stop, 12, 0]
            g.holds[:] = [[wagon, r.randrange(16), r.choice((1, 20, 100))] for _ in range(r.randrange(3))]
        b.put_holds()
        for p in range(6): g.pact[p] = b.arr('pact', 6)[p] = r.choice((0, 1, 2, 2))
        for m, q in enumerate(g.tribe):
            q['met'], q['anger'] = r.choice((0, 1, 1, 1)), r.choice((0, 0, 20, 49, 50, 74, 75, 76, 100))
            b.arr('t_met', 8)[m], b.arr('t_anger', 8, i16)[m] = q['met'] + 2 * g.sold_land[m], q['anger']
            q['muskets'], q['herds'], q['horses'] = r.choice((0, 0, 3, 9)), r.choice((0, 0, 2)), r.choice((0, 24, 30, 50))
            g.mood[m] = b.arr('brave_mood', 8)[m] = r.choice((0, 0, 0, 1, 2))
            for name in ('muskets', 'herds', 'horses'): b.arr('t_' + name, 8, i16)[m] = q[name]
            g.foe[m] = b.arr('tribe_foe', 9)[m] = r.choice((0, 0, 5, 6, 7, 9, 81, 82, 83))
            g.count[m] = b.arr('t_count', 8)[m] = r.choice((0, 4, 4, 4, 4) if what == 'asks' else (4,)) if any(v['tribe'] == m for v in g.village) else 0
        g.mad = b.arr('tribe_foe', 9)[8] = r.choice((0, 0, 255, r.randrange(256)))
        g.fathers = r.choice((0, 0, 0, 1 << 22, 1 << 16))
        b.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        w = g.wish
        w.update(v=n, town=r.randrange(6), pick=0, say=0, sum=r.choice((25, 50, 100)), good=r.choice((r.randrange(16), 8, 15)), who=1, foe=r.randrange(1, 4), first=0, unit=i, mood=r.randint(1, 3), worth=r.randrange(60))
        g.plea = 0
        if what in ('visit', 'raid') and r.random() < .1: g.plea = tr.WAR
        if what == 'key':
            g.plea = r.choice((tr.MISSIONS, tr.MISSIONS, tr.MISSIONS, tr.WHOM, tr.WHOM, tr.WHOM, tr.PRICE, tr.GOODS, tr.GOODS, tr.BEG, tr.BEG, tr.WAR, tr.WAGONS, tr.WAGONS, tr.WELCOME, tr.WELCOME, tr.PIPE, tr.SHUNNED))
            w['pick'] = r.randrange(tr.LINES.get(g.plea, 1))
            j = next(j for j in others if g.units[j][0] == 57)
            g.units[j][2:] = [3, 0]
            b.arr('utype', 160)[j], b.arr('unation', 160)[j] = 3, 0
            g.nat.update(unit=j, v=n)
            for name in ('n_unit', 'p_unit'): b.val(name).value = j
            b.val('n_vil').value = n
            if g.plea == tr.WAGONS:
                w.update(x=stop[0] + (r.random() < .1), y=stop[1], good=g.holds[0][1] if g.holds and r.random() < .9 else w['good'])
                b.val('stop_x').value, b.val('stop_y').value = w['x'], w['y']
            if g.plea == tr.GOODS: ec.put16(g.recs[w['town']], ec.R_GOODS + 2 * w['good'], 120)
            if g.plea == tr.BEG: ec.put16(g.recs[w['town']], ec.R_GOODS, 120)
            b.arr('page', 8192)[:len(g.recs) * ec.SIZE] = b''.join(map(bytes, g.recs))
            if g.village[n]["x"] == 255: g.plea = 0
        if what == 'asks': g.plea = r.choice((tr.GOODS, tr.BEG, tr.COMMENT, 0, tr.SPIES))
        g.gold = b.val('gold', u32).value = r.choice((0, 99, 100, 101, w['sum'], w['sum'] - 1, 700, 70000))
        for name, x in (('plea', g.plea), ('p_village', n), ('p_town', w['town']), ('p_pick', w['pick']), ('p_good', w['good']), ('p_who', 1), ('p_foe', w['foe']), ('p_say', 0), ('p_first', 0), ('visit', 0), ('p_delta', 0), ('ev_count', 0)): b.val(name).value = x
        b.val('p_sum', ctypes.c_uint16).value = w['sum']
        b.val('p_brave').value, b.val('p_worth').value, b.val('brave_says').value = i, w['worth'], w['mood']
        if g.plea == tr.WELCOME:                        # (a town is in the same place in both)
            w['x'], w['y'] = b.val('p_unit').value, b.val('p_first').value = g.cols[w['town']][:2]
        g.events, g.visit = [], 0
        was, line = g.plea, w['pick']
        if what == 'key' and not g.plea: continue
        if what == 'fall':                              # the player takes a village: whose mission was it?
            m = g.spec[i]
            j = next(j for j in others if g.units[j][0] == 57)
            at = [(d, at0[m][0] - dx, at0[m][1] - dy) for d, (dx, dy) in enumerate(game_ref.mv.DIRS)]
            at = [(d, x, y) for d, x, y in at if 1 <= x <= 56 and 1 <= y <= 70 and not g.land.is_water(x, y) and not g.blocked_for(0, x, y)]
            if not at or g.village[m]['x'] == 255: continue
            d, x, y = r.choice(at)
            b.put_unit(j, x, y, 11, 28, 0, 3)
            for q in braves:
                if g.units[q][:2] == list(at0[m]): b.put_unit(q, 255, 255, 19, g.spec[q], 7, 0)
            if r.random() < .5: g.village[m]['size'] = b.arr('v_size', 64)[m] = 1
            g.sel = b.val('sel').value = j
            keys = [{v: q for q, v in game_ref.KEY_DIR.items()}[d], 'x', 'b']
        elif what == 'key':
            g.sel = b.val('sel').value = r.choice((255, g.nat['unit']))
            keys = [r.choice('bbbbbbwx')]
        else: keys = []
        extra = []
        if what == 'smite':
            m = g.village[g.spec[i]]['tribe']
            g.turn = b.val('turn').value = 96 + m
            if g.foe[m]:
                for j in r.sample(others, r.randrange(12)):
                    g.units[j][2:] = [r.choice((1, 4, 11)), g.foe[m] & 3]
                    b.arr('utype', 160)[j], b.arr('unation', 160)[j] = g.units[j][2:]
            lost = sum(v['x'] == 255 for v in g.village)
            sizes = sum(v['size'] for v in g.village)
            if r.random() < .2: g.plea = b.val('plea').value = tr.WAR
            g.smite()
            c.smite()
            if b.val('p_lost').value != 255: c.lose_village(b.val('p_lost').value, 0)
            seen['smite: burnt' if sum(v['x'] == 255 for v in g.village) > lost else 'smite: smaller' if sum(v['size'] for v in g.village) < sizes else 'smite: no'] += 1
        if what == 'rivals':
            g.rival_missions()
            c.rival_missions()
            if b.val('p_delta', ctypes.c_int8).value: c.temper()
        elif what == 'asks':
            g.natives_ask()
            c.natives_ask()
        elif what == 'father':
            k = r.choice((16, 22, 22))
            g.natives_father(k)
            c.natives_father(k)
        elif what == 'visit':
            k = r.randrange(6)
            g.cols[k][2] = b.arr('cnation', 64)[k] = 0
            g.brave_meets(i, k)
            c.brave_in_town(i, k)
        elif what == 'grudges':
            g.rebellion = b.arr('cause', 3)[0] = 1
            g.mood = [0] * 8; g.grudges(); c.new_moods()
            g.rebellion = b.arr('cause', 3)[0] = 0
        elif what == 'threat':
            for q in range(8 * r.randrange(2)): b.put_unit(r.choice(others), *r.choice(spots[n]), r.choice((1, 4, 7, 9, 11)), r.choice((21, 28)), 0, 3)
            g.realm = b.arr('setup', 2)[1] = r.randrange(4); c.name_nations()
            extra = [('the threat', c.threat(n) & 255, g.threat(g.village[n]))]
            seen[f'threat: {extra[0][2]}'] += 1
        elif what in ("treasure", "finds"):             # somebody of another power with a treasure, near a town of theirs; or in a lost city
            who, near = r.randrange(1, 4), [k for k in g.cols if 0 < k[2] < 4]
            x, y = r.choice(near)[:2] if near and r.random() < .7 else g.units[i][:2]
            g.units[i][:] = [max(1, min(56, x + r.randrange(-3, 4))), max(1, min(70, y + r.randrange(-3, 4))), 10 if what == 'treasure' else 1, who]
            for name, v in zip(('ux', 'uy', 'utype', 'unation'), g.units[i]): b.arr(name, 160)[i] = v
            g.spec[i] = b.arr('uspec', 160)[i] = r.randrange(2, 241)
            units, rich = len(g.units), g.purse[who]
            if what == 'finds': g.rival_finds(i); c.rival_finds(i)
            else: extra = [('his turn', c.brave_fights(i) & 255, int(g.rival_turn(i)))]
            seen[f'{what}: ' + ('gold' if g.purse[who] > rich else 'a treasure' if len(g.units) > units else 'nothing' if what == 'finds' else 'on its way')] += 1
        elif what == 'wagon': g.brave_at(i, *stop); c.brave_at(i, *stop)
        elif what == 'raid':
            g.work[i] = b.arr('uwork', 160)[i] = r.choice((0, 0, g.turn & 255, g.turn - 8 & 255))
            g.hard = b.arr('setup', 2)[0] = r.randrange(5)
            did = int(g.brave_turn(i))
            extra = [('his turn', c.brave_fights(i) & 255, did)]
        for k in keys: b.key(k)
        extra += [('moods', list(b.arr('brave_mood', 8)), g.mood), ('plea', b.val('plea').value, g.plea)]
        if g.plea in (tr.GOODS, tr.BEG, tr.WAGONS): extra += [('what they want', (b.val('p_sum', ctypes.c_uint16).value, b.val('p_village').value), (w['sum'], w['v']))] + ([('which', b.val('p_good').value, w['good'])] if g.plea != tr.BEG else []) + ([('worth', b.val('p_worth').value, w['worth'])] if g.plea == tr.GOODS and what != 'asks' else [])
        for name, got, want in extra + list(b.state()):
            if got != want:
                if isinstance(want, (list, bytes)) and len(want) == len(got) and len(want) > 4:
                    got, want = zip(*(((q, x), (q, y)) for q, (x, y) in enumerate(zip(got, want)) if x != y))
                print(f'tribes {seed}, case {t} ({what}), screen {was}, line {line}: {name}: C {got}, reference {want}'[:400])
                return False
        if what == 'raid' and g.plea == tr.SPIES and b.val('p_first').value != g.cols[w['town']][2] and g.cols[w['town']][2] < 4: return print('the spies name the wrong power')
        seen[f'{what} {was or ""}' + (f'.{line}' if what == 'key' and keys[0] == 'b' else '.' if keys == ['w'] or keys == ['x'] else '') + f' -> {g.plea}' + (f'.{w["say"]}' if g.plea in (tr.SAID, tr.SPIES, tr.HERESY) else '')] += 1
        g.fight = b.val('fight').value = 0
        g.plea = b.val('plea').value = g.visit = b.val('visit').value = 0
        if len(g.units) != b.val('nu').value or g.talk or g.open is not None: return print('tribes: something else is open')
        for a in (g.units, g.spec, g.moves, g.board, g.flag, g.work, g.home):      # (converts and treasures who came)
            del a[len(home) + len(others):]
        b.val('nu').value = len(g.units)
        for j in braves:                                # (who they were, and where from)
            if g.home[j] != tuple(g.home[j]): return print('homes')
    print(f'{count} cases of the natives and missionaries agree: {dict(sorted(seen.items()))}')
    return True


def check_smites(lib, seed, turns=24):
    """whole turns with every tribe at war with a power near it, and its villages small: the villages burn, and what is said about it"""
    b = Both(lib, seed)
    g, burnt = b.g, 0
    for n, v in enumerate(g.village):
        v['size'] = b.arr('v_size', 64)[n] = 1
        near = [m for m in (1, 2, 3) if g.town_near(m, n)]
        if near: g.foe[v['tribe']] = b.arr('tribe_foe', 9)[v['tribe']] = near[0] + 4 * 60
    before = sum(v['x'] != 255 for v in g.village)
    end = g.turn + turns
    for n in range(turns * 8):
        if g.turn >= end: break
        busy = g.asked or g.choosing or g.talk or g.claim or g.rumor or g.fight or g.visit or g.plea
        k = 'enter' if g.asked else 'b' if busy else 't'
        burnt += g.plea == game_ref.tribes.SMOTE
        b.key(k)
        for name, got, want in b.state():
            if got != want:
                print(f'smites {seed}, key {n} ({k}), turn {g.turn}: {name}: C {got}, reference {want}'[:300])
                return False
    print(f'{turns} turns of the powers against the tribes agree: {before - sum(v["x"] != 255 for v in g.village)} villages burnt, {burnt} reports')
    return True


def check_orders(lib, seed, count=700):
    """units with orders of every kind on random maps of towns, rivals and routes: a few turns' worth of carrying them out, and the screens"""
    import orders as od
    b, seen, u16, u32 = Both(lib, seed), Counter(), ctypes.c_uint16, ctypes.c_uint32
    g, r, c = b.g, b.rnd, b.c
    r.seed(seed)
    size = len(g.units)
    others = [i for i, u in enumerate(g.units) if u[3] != 4]
    at0, towns = [u[:] for u in g.units], [w[:] for w in g.cols]
    for i, u in enumerate(g.units): g.flag[i] = b.arr('uflag', 160)[i] = 0
    sea = [(x, y) for x in range(58) for y in range(72) if g.land.bit(g.land.ocean, x, y) and not g.blocked_for(9, x, y)]
    land = [(x, y) for x in range(1, 57) for y in range(1, 71) if not g.land.is_water(x, y) and not g.blocked_for(9, x, y)]
    masks = lambda: sum(1 << n for n in r.sample(range(16), r.randrange(7)))
    for t in range(count):
        for k, w in enumerate(g.cols):
            w[2] = b.arr('cnation', 64)[k] = r.choice((0, 0, 0, towns[k][2]))
            for a in range(16): ec.put16(g.recs[k], ec.R_GOODS + 2 * a, r.choice((0, 5, 100, 150, 300)))
        b.arr('page', 8192)[:len(g.recs) * ec.SIZE] = b''.join(map(bytes, g.recs))
        for n in range(522): g.land.road[n] = b.arr('road_bits', 522)[n] = r.choice((0, 0, r.randrange(256)))
        for n in range(522): g.land.plow[n] = b.arr('plow_bits', 522)[n] = r.choice((0, 0, 0, r.randrange(256)))
        for n in range(58 * 72): g.world.m[n] = g.world.m[n] & ~8 | (g.land.road[n >> 3] >> (n & 7) & 1) << 3
        g.holds[:] = []
        ours = [w[:2] for w in g.cols if w[2] == 0]
        ports = [w for w in ours if g.land.coastal(*w)]
        for i in range(size):
            u = at0[i]
            if u[3] == 4 or i % 3 and u[3]: b.put_unit(i, *u[:3], 28, u[3], 0)
            else: b.put_unit(i, 255, 255, 0, 28, 7, 0)
        for p in range(12):
            route = g.routes[p]
            route['kind'] = b.arr('book', 412)[160 + p] = r.choice((0, 1, 1, 2, 2, 2))
            own = [k + 1 for k, w in enumerate(g.cols) if w[2] == 0 and (route['kind'] == 1 or g.land.coastal(*w[:2]))]
            for s in range(4):
                route['town'][s] = r.choice(own) if r.random() < .6 else 100 if r.random() < .5 and route['kind'] == 2 else r.choice((0, 0, 1 + r.randrange(len(g.cols))))
                route['out'][s], route['load'][s] = masks(), masks()
                b.arr('book', 412)[172 + 4 * p + s] = route['town'][s]
                for h, side in ((0, 'out'), (48, 'load')): b.arr('book', 412)[220 + 2 * (h + 4 * p + s)], b.arr('book', 412)[221 + 2 * (h + 4 * p + s)] = route[side][s] & 255, route[side][s] >> 8
        mine, shunned = r.sample(others, 8), 0
        for q, i in enumerate(mine):
            kind = r.choice((13, 14, 15, 16, 12, 12, 0, 1, 4, 5, 10))
            ship = kind >= 13
            where = r.choice(sea) if ship and r.random() < .5 else r.choice(ports) if ship else r.choice(ours) if r.random() < .6 else r.choice(land)
            if ship and r.random() < .15: where = (241, 0)
            b.put_unit(i, *where, kind, r.choice((28, 1, 3)), 0, 0)
            g.moves[i] = b.arr('umoves', 160)[i] = g.full_moves(i)
            what = r.random()
            if what < .15: g.flag[i] = od.SENTRY
            elif what < .9: g.flag[i] = od.ROUTED
            b.arr('uflag', 160)[i] = g.flag[i]
            fit = [p for p in range(12) if g.routes[p]['kind'] == (2 if ship else 1)]
            order = 16 + 4 * r.choice(fit) + r.randrange(4) if kind >= 12 and fit and r.random() < .7 else 1 if ship and r.random() < .3 else 0
            g.order[i] = b.arr('book', 412)[i] = order
            g.home[i] = r.choice(ours) if r.random() < .5 else r.choice(sea if ship else land) if r.random() < .8 else (r.randrange(1, 57), r.randrange(1, 71))
            g.home[i] = tuple(g.home[i])
            b.arr('uhx', 160)[i], b.arr('uhy', 160)[i] = g.home[i]
            if ship or kind == 12:
                for _ in range(r.randrange(3)):
                    good = r.randrange(16)
                    if order >= 16 and r.random() < .7:         # something of its stop's lists, and perhaps nobody in Europe wants it
                        p, s = divmod(order - 16, 4)
                        good = r.choice([n for n in range(16) if (g.routes[p]['out'][s] | g.routes[p]['load'][s]) >> n & 1] or [good])
                        if r.random() < .3: shunned |= 1 << good
                    if g.free_holds(i): g.stow(i, good, r.choice((20, 100)))
            if ship and q < 7 and r.random() < .4 and g.free_holds(i): 
                j = next(j for j in others if j not in mine and g.units[j][3] == 7)
                b.put_unit(j, *where, 1, 28, 0, 0)
                if where[0] < 58 and list(where) not in ours: g.board[j] = b.arr('uboard', 160)[j] = i + 1
                g.flag[j] = b.arr('uflag', 160)[j] = r.choice((0, od.SENTRY))
        b.put_holds()
        g.turn = b.val('turn').value = r.choice((3, 100))
        g.gold = b.val('gold', u32).value = r.choice((0, 300, 5000, 100000))
        g.boycott = b.val('boycott', u16).value = r.choice((0, shunned, shunned | masks()))
        g.rebellion = b.arr('cause', 7)[0] = r.choice((0, 0, 0, 0, 1))
        g.port = list(r.choice(sea))
        b.val('port_x').value, b.val('port_y').value = g.port
        g.rng = b.val('rng', u16).value = r.randrange(1, 65536)
        g.sel = b.val('sel').value = r.choice((255, *mine))
        g.cur = list(r.choice(ours)); b.val('curx').value, b.val('cury').value = g.cur
        g.events = []; b.val('ev_count').value = 0
        g.aim = b.val('aim').value = 255
        keys = []
        if r.random() < .5:                             # the turn begins
            g.at_order = b.val('at_order').value = 0
            g.end_order = b.val('end_order').value = 255
            keys = ['enter' if g.sel != 255 else 'w']
            if keys == ['enter']: g.cur = list(g.units[g.sel][:2]) if g.units[g.sel][0] < 58 else g.cur
        else:
            if g.sel != 255 and (g.units[g.sel][0] > 57 or g.flag[g.sel]): g.sel = b.val('sel').value = 255
            g.at_order = b.val('at_order').value = 255
            keys = ['o'] + ['x'] * r.randrange(7) + ['b'] + ['x'] * r.randrange(20) + ['b'] + ['x'] * r.randrange(8) + ['b', 'x', 'b', 'enter', 'b', 'w', 'b']
            i = r.choice(mine)
            passenger = next((j for j in others if g.board[j]), None)
            if r.random() < .35 and g.units[i][2] >= 12 and g.units[i][0] < 58:                       # to a route by the menu, or whatever a passenger is asked
                g.flag[i] = b.arr('uflag', 160)[i] = 0
                g.sel = b.val('sel').value = i
                keys = ['o'] + ['x'] * (3 if g.units[i][2] == 12 else 4 if g.rebellion else 4) + ['b'] + ['x'] * r.randrange(4) + ['b'] + ['x'] * r.randrange(4) + ['b']
                if g.units[i][2] == 12 or g.rebellion: keys = ['o'] + ['x'] * 3 + keys[4 if g.units[i][2] == 12 else 5:]
            elif passenger is not None:
                g.flag[passenger] = b.arr('uflag', 160)[passenger] = 0
                g.sel = b.val('sel').value = passenger
                keys = ['o', 'x', 'b']
            elif g.units[i][2] > 11 and g.units[i][0] < 58 and r.random() < .5:        # G
                g.flag[i] = b.arr('uflag', 160)[i] = 0
                g.sel = b.val('sel').value = i
                keys = ['g'] + r.choice((['w', 'w', 'b'], ['w', 'b'], ['b'], ['x', 'b']))
                seen['G'] += 1
            if r.random() < .5:                         # pillage, cargo overboard, disbanding
                i = r.choice(mine + [passenger] * 3 if passenger is not None else mine)
                if r.random() < .4:                     # somebody ashore, by a road or a field, perhaps beside a town
                    i = r.choice(mine)
                    by = [q for q in land if any(max(abs(q[0] - w[0]), abs(q[1] - w[1])) == 1 for w in g.cols)] if r.random() < .5 else land
                    at = r.choice([q for q in by if g.land.bit(g.land.plow, *q) or g.land.bit(g.land.road, *q)] + ours)
                    b.put_unit(i, *at, r.choice((1, 1, 4, 5, 11, 0, 2)), 28, 0, 0)
                    g.moves[i] = b.arr('umoves', 160)[i] = 3
                    for j in range(160):
                        if j < len(g.board) and g.board[j] == i + 1: g.board[j] = b.arr('uboard', 160)[j] = 0
                    g.holds = [h for h in g.holds if h[0] != i]
                    b.put_holds()
                if g.units[i][0] < 58 and g.moves[i]:
                    if r.random() < .3: g.moves[i] = b.arr('umoves', 160)[i] = 1
                    g.flag[i] = b.arr('uflag', 160)[i] = 0
                    g.sel = b.val('sel').value = i
                    g.crown[3] = b.arr('crown', 5)[3] = r.choice((0, i + 1, i))
                    for p in range(6): g.pact[p] = b.arr('pact', 6)[p] = r.choice((0, 1, 1, 2))
                    what = r.choice((od.DO_PILLAGE, od.DO_PILLAGE, od.DO_DUMP, od.DO_DUMP, od.DO_DISBAND))
                    g.look(); c.look()
                    g.open_orders()
                    if what not in g.menu['list']: what = od.DO_DISBAND
                    keys = ['o'] + ['x'] * g.menu['list'].index(what) + ['b'] + ([] if what == od.DO_PILLAGE else r.choice((['x', 'b'], ['w', 'b'], ['b'], ['b', 'b', 'b', 'b'], ['x', 'b', 'b'])))
                    seen[f'asked {what}' + (' aboard' if g.board[i] else ' with units' if i + 1 in g.board else '')] += 1
                    g.orders = 0
        if g.sel != 255 and g.units[g.sel][0] > 57: g.sel = b.val('sel').value = 255; keys = ['w']
        g.look(); c.look()
        did = [g.order[i] if g.flag[i] & 32 else -1 for i in mine]
        was = [tuple(g.units[i][:2]) for i in mine]
        for n, k in enumerate(keys):
            if n and not g.orders and (g.busy() or k == 'b' and g.aim == 255): break
            b.key(k)
            if g.orders: seen[f'screen {g.orders}'] += 1
            for name, got, want in sorted(b.state(), key=lambda x: x[0] in ('seen squares', 'random')):         # (first what tells most)
                if got != want:
                    if isinstance(want, (list, bytes)) and len(want) == len(got) and len(want) > 4:
                        got, want = zip(*(((q, x), (q, y)) for q, (x, y) in enumerate(zip(got, want)) if x != y))
                    print(f'orders {seed}, case {t}, keys {keys[:n + 1]}: {name}: C {got}, reference {want}'[:500])
                    return False
        for i, o, w in zip(mine, did, was):
            seen[('idle' if o < 0 else 'go' if o == 0 else 'to Europe' if o == 1 else 'route') + (' done' if o >= 0 and not g.flag[i] & 32 else ' moved' if tuple(g.units[i][:2]) != w else ' stays')] += 1
        for name in ('rumor', 'fight', 'orders', 'talk', 'plea', 'choosing', 'claim', 'visit', 'envoy', 'barter'): setattr(g, name, 0); b.val(name).value = 0
        for a in (g.units, g.spec, g.moves, g.board, g.flag, g.work, g.home): del a[size:]
        b.val('nu').value = size
        if g.open is not None or g.in_europe or g.in_congress: b.key('enter')
        if g.open is not None or g.in_europe: return print('orders: something is open')
    print(f'{count} cases of standing orders agree: {dict(sorted(seen.items()))}')
    return True


def check_landings(lib, seed, count=400):
    """a ship with people aboard goes against the shore, a river or a sea lane (tools/lane.py): the question, and every answer to it"""
    import lane
    b, seen, u8 = Both(lib, seed), Counter(), ctypes.c_uint8
    g, r, c = b.g, b.rnd, b.c
    r.seed(seed)
    dirs = {d: k for k, d in game_ref.KEY_DIR.items()}
    water = lambda x, y: g.land.is_water(x, y)
    shore = [(x, y, d) for x in range(2, 56) for y in range(2, 68) if water(x, y) for d, (p, q) in enumerate(game_ref.mv.DIRS) if not water(x + p, y + q)]
    rivers = [q for q in shore if g.world.terrain(q[0] + game_ref.mv.DIRS[q[2]][0], q[1] + game_ref.mv.DIRS[q[2]][1]) & 0x40]
    size = len(g.units)
    for t in range(count):
        for a in (g.units, g.spec, g.moves, g.board, g.flag, g.work, g.home): del a[size:]
        b.val('nu').value = size
        for name in ('rumor', 'fight', 'orders', 'talk', 'plea', 'choosing', 'claim', 'visit', 'envoy', 'barter', 'sailing'): setattr(g, name, 0); b.val(name).value = 0
        if g.open is not None or g.in_europe or g.in_congress: b.key('enter')
        x, y, d = r.choice(rivers if r.random() < .4 else shore)
        ship, crew = size, r.randrange(4)
        for _ in range(crew + 1): g.new_unit(1, x, y, 28); b.c.new_unit(1, x, y, 28)
        b.put_unit(ship, x, y, r.choice((14, 15, 13)), 28, 0, 4)
        g.moves[ship] = b.arr('umoves', 160)[ship] = r.choice((4, 4, 4, 0))
        for j in range(size + 1, size + 1 + crew):
            b.put_unit(j, x, y, r.choice((0, 1, 2, 5)), 28, 0, 1)
            g.board[j] = b.arr('uboard', 160)[j] = ship + 1
            g.moves[j] = b.arr('umoves', 160)[j] = r.choice((0, 1, 1))
            g.flag[j] = b.arr('uflag', 160)[j] = r.choice((0, 16))
        g.sel = b.val('sel').value = ship
        g.look(); c.look()
        for n, k in enumerate([dirs[d]] + r.choice((['b'], ['x', 'b'], ['x', 'b'], ['x', 'enter'], ['x', 'x', 'enter']))):
            if n and not g.sailing: break
            b.key(k)
            if not n: seen[('no question', 'the way home', 'no way home', 'landfall?', 'landfall, a river?')[g.sailing]] += 1
            elif not g.sailing: seen['ashore' if g.sel != ship else 'stays'] += 1
            for name, got, want in b.state():
                if got != want:
                    print(f'landings {seed}, case {t}, {x},{y} to {d}, key {n} {k}: {name}: C {got}, reference {want}'[:500])
                    return False
    assert min(seen[k] for k in ('landfall?', 'landfall, a river?', 'ashore', 'stays', 'no question')) > 9, seen
    print(f'{count} ships at the shore agree: {dict(sorted(seen.items()))}')
    return True


def check_demands(lib, seed, count=2500):
    """what the powers come with (tools/powers.py), on states that give them a reason, and the answer; and the player's privateers and frigates attack"""
    import powers as pw, tribes as tr
    b, seen, u16, u32 = Both(lib, seed), Counter(), ctypes.c_uint16, ctypes.c_uint32
    g, r, c = b.g, b.rnd, b.c
    r.seed(seed)
    others = [i for i, u in enumerate(g.units) if u[3] != 4]
    at0 = [(v['x'], v['y']) for v in g.village]
    towns = [w[:2] for w in g.cols]
    size = len(g.units)
    sea = [(x, y) for x in range(2, 56) for y in range(2, 70) if all(g.land.is_water(x + p, y + q) for p in (-1, 0, 1) for q in (-1, 0, 1)) and all(max(abs(w[0] - x), abs(w[1] - y)) > 2 for w in g.cols)
           and x > 40]
    for t in range(count):
        them, cap = r.randrange(1, 4), r.choice((39, 40, 300, 300, 300))
        for k, w in enumerate(g.cols):
            w[:2] = towns[k]
            w[2] = b.arr('cnation', 64)[k] = k % 4 if k % 8 else r.choice((0, 0, them))
            rec, pop = g.recs[k], r.choice((1, 2, 5))
            rec[ec.R_FIELD:ec.R_FIELD + 8] = bytes([255] * 8)
            rec[ec.R_FOLK:ec.R_FOLK + 64] = bytes([ec.IDLE, 28] * pop + [0, 0] * (32 - pop))
            rec[ec.R_POP], w[3] = pop, pop
            b.arr('cpop', 64)[k] = pop
            most = min(cap, r.choice((0, 30, 40, 41, 100, 199, 200, 201, 300)))
            for a in range(16): ec.put16(rec, ec.R_GOODS + 2 * a, r.choice((0, most, min(39, most))))
        b.arr('page', 8192)[:len(g.recs) * ec.SIZE] = b''.join(map(bytes, g.recs))
        theirs = [w for w in g.cols if w[2] == them]
        beside = r.random() < .3                        # a town of the player's next to one of theirs, with the soldiers in it
        if beside: g.cols[4][:2] = theirs[-1][0], theirs[-1][1] - 1
        for k, w in enumerate(g.cols): b.arr('cx', 64)[k], b.arr('cy', 64)[k] = w[:2]
        foes, mine = r.choice(((12, 4), (12, 4), (6, 1), (1, 8), (1, 8), (1, 4), (0, 0), (0, 3)))
        siege, pirates = r.random() < .4, r.random() < .4
        for q, j in enumerate(others):
            u = [57, 71, 0, 1 + q % 3]
            if q < foes: u = [57, 71, 1, them]
            elif q < foes + mine:
                u = [57, 71, r.choice((1, 4, 11)), 0]
                if beside: u[:2] = g.cols[4][:2]
                elif siege:
                    w = r.choice(theirs)
                    x, y = w[0] + r.randrange(-2, 3), w[1] + r.randrange(-2, 3)
                    k = g.town_at(x, y)
                    if 1 <= x <= 56 and 1 <= y <= 70 and (k is None or g.cols[k][2] == 0): u[:2] = x, y
            elif q < foes + mine + 3: u = [r.choice((20, 20, 240, 242)) if pirates else 241, 1, r.choice((16, 16, 17)), 0]
            elif q < foes + mine + 5: u = [r.choice(g.cols[1:4])[0], 1, r.choice((0, 1)), 0]
            g.units[j][:] = u
        if siege and r.random() < .5: g.units[others[foes + mine]][:2] = theirs[-1][0] + 1, theirs[-1][1]        # their coast, and soldiers aboard the ship
        aboard = [j for q, j in enumerate(others) if foes + mine + 3 <= q < foes + mine + 5]
        ship = others[foes + mine]
        for j in range(size):
            u = g.units[j]
            g.moves[j], g.board[j], g.flag[j], g.work[j] = 3, 0, r.choice((0, 1)) if u[3] == 0 else 0, 0
            if j in aboard and g.units[ship][2] == 16 and r.random() < .6: u[:2], g.board[j] = g.units[ship][:2], ship + 1
            for name, x in (('ux', u[0]), ('uy', u[1]), ('utype', u[2]), ('unation', u[3]), ('uspec', g.spec[j]), ('umoves', 3), ('uboard', g.board[j]), ('uflag', g.flag[j]), ('uwork', 0)): b.arr(name, 160)[j] = x
        for m, v in enumerate(g.village):
            v['x'], v['y'] = at0[m] if r.random() < .8 else (255, 255)
            b.arr('wx', 64)[m], b.arr('wy', 64)[m] = v['x'], v['y']
            g.vils[m] = (v['x'], v['y'], *g.vils[m][2:])
            v['anger'] = b.arr('v_anger', 64, ctypes.c_int16)[m] = 0
        for m in range(8):
            g.foe[m] = b.arr('tribe_foe', 9)[m] = r.choice((0, 0, 0, them, them + 4, them % 3 + 5))
            g.tribe[m]['anger'] = b.arr('t_anger', 8, ctypes.c_int16)[m] = 0
        g.mad = b.arr('tribe_foe', 9)[8] = r.choice((0, 0, 255, r.randrange(256)))
        g.fathers = r.choice((0, 0, 0, 1 << 19))
        b.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        g.turn = b.val('turn').value = r.choice((41, 85, 120, 120))
        for p in range(6):
            g.pact[p] = b.arr('pact', 6)[p] = r.choice((0, 1, 1, 1, 2)) if p < 3 else r.choice((0, 1, 2, 2))
            g.until[p] = b.arr('pact_until', 6, u16)[p] = 0
        for m in range(1, 4): g.purse[m] = b.arr('purse', 4, u16)[m] = r.choice((0, 199, 200, 1000, 3999, 4000, 5000, 60000))
        g.gold = b.val('gold', u32).value = r.choice((0, 299, 300, 4999, 5000, 5001, 70000))
        g.rng = b.val('rng', u16).value = r.randrange(1, 65536)
        g.talk = b.val('talk').value = 0
        g.events = []
        b.val('ev_count').value = 0
        g.sel = b.val('sel').value = r.choice((255, others[foes])) if mine else 255
        if t % 5:
            g.parley(them); c.parley(them)
            was, keys = g.talk, r.choice(('b', 'b', 'xb', 'xxb')) if g.talk else ''
        else:                                           # a privateer or a frigate goes for one of their ships
            was, d = 'sea', r.randrange(8)
            x, y = r.choice(sea)
            i, j = others[-1], others[-2]
            b.put_unit(i, x, y, r.choice((16, 16, 17)), 28, 0, 3)
            b.put_unit(j, x + game_ref.mv.DIRS[d][0], y + game_ref.mv.DIRS[d][1], r.choice((13, 14, 15, 16, 17)), 28, them, 3)
            if g.units[i][2] == 16: seen['privateers'] += 1
            for q in (i, j): g.board[q] = b.arr('uboard', 160)[q] = 0
            g.sel = b.val('sel').value = i
            keys = [{v: q for q, v in game_ref.KEY_DIR.items()}[d], 'x', 'b']
        for step, k in enumerate([' ', *keys]):
            if k != ' ': b.key(k)
            for name, got, want in b.state():
                if got != want:
                    if isinstance(want, (list, bytes)) and len(want) == len(got) and len(want) > 4:
                        got, want = zip(*(((q, x), (q, y)) for q, (x, y) in enumerate(zip(got, want)) if x != y))
                    print(f'demands {seed}, case {t}, talk {was}, keys {keys[:step]!r}: {name}: C {got}, reference {want}'[:400])
                    return False
        if was == 'sea':
            if not g.fight: return print('demands: no fight at sea')
            g.fight = b.val('fight').value = 0
            keys = f'type {g.bat["end"]}'
        seen[f'{was}{" " + ("no" if keys == "xb" else "yes") if was else ""}' + (f' -> pact {g.pact[them - 1]}' if was else '')] += 1
        for a in (g.units, g.spec, g.moves, g.board, g.flag, g.work, g.home): del a[size:]
        b.val('nu').value = size
        if g.open is not None: return print('demands: something is open')
    print(f'{count} demands of the powers and the answers agree: {dict(sorted(seen.items()))}')
    return True


WARNINGS = dict(ports=21, towns=22, people=23)            # src/game.h TALE_PORTS ...


def check_tide(lib, seed, count=1500):
    """tide alone: when the war is won or lost, on states at the very limits of its rules"""
    b, R, ends = Both(lib, seed), revolution, Counter()
    g, r = b.g, b.rnd
    was = [c[:] for c in g.cols], [u[:] for u in g.units]
    cause = b.arr('cause', 7)
    for n in range(count):
        g.cols, g.units = [c[:] for c in was[0]], [u[:] for u in was[1]]
        towns = r.sample(range(len(g.cols)), 4)
        for c in g.cols: c[2] = 1
        for k in towns[:r.randrange(5)]: g.cols[k][2] = 0
        for k in towns[4 - r.choice((0, 0, 0, 1, 2)):]: g.cols[k][2] = R.KING
        ours, his = ([c for c in g.cols if c[2] == x] for x in (0, R.KING))
        if ours and his:                                # nine tenths of the people, or one more or fewer
            for c in ours + his: c[3] = 1
            his[0][3] = max(1, 9 * len(ours) - len(his) + 1 + r.choice((-1, 0, 1)))
        for i in r.sample(range(len(g.units)), r.randrange(12)): g.units[i][2:] = [r.choice((6, 8, 11, 18)), R.KING]
        g.force = [r.choice((0, 0, 1, 5)) for _ in range(4)]
        g.turn = r.choice((100, 100, 100, 607, 608))
        left = sum(u[3] == R.KING and u[2] != 18 for u in g.units)
        g.rebellion, g.going, g.levy = R.WAR, 1, r.choice((1, 2))
        cause[:] = [g.rebellion, g.going, g.levy] + g.force
        b.val('turn').value = g.turn
        for k, c in enumerate(g.cols): b.arr('cnation', 64)[k], b.arr('cpop', 64)[k] = c[2:]
        for i, u in enumerate(g.units): b.arr('utype', 160)[i], b.arr('unation', 160)[i] = u[2:]
        g.tide(); b.c.tide()
        b.c.hint_forget()
        was_told = g.warned
        g.warn(); b.c.warn()
        kind, told = b.arr('warned', 2)[:], b.c.tale_due() & 255
        ends[g.warned and g.warned[0]] += 1
        if kind[0] != (WARNINGS[g.warned[0]] if g.warned else 0) or g.warned and kind[1] != g.warned[1] or told != (g.warned is not None and g.warned != was_told):
            print(f'game {seed}, war {n}: the warning: C {kind} told {told}, reference {g.warned}, before {was_told}')
            return False
        ends[g.rebellion] += 1
        if cause[:] != [g.rebellion, g.going, g.levy] + g.force:
            print(f'game {seed}, war {n}: C {cause[:]}, reference {[g.rebellion, g.going, g.levy] + g.force}; towns {[c for c in g.cols if c[2] != 1]}, left {left}, turn {g.turn}')
            return False
    print(f'{count} random states of the war agree: it goes on in {ends[1]}, is won in {ends[2]}, lost in {ends[3]}; warnings of ports {ends["ports"]}, towns {ends["towns"]}, people {ends["people"]}')
    return True


def check_talks(lib, seed, count=4000):
    """powers_turn alone, on random powers that are often exactly at the limits of its rules"""
    b = Both(lib, seed)
    g, r, i16, u16 = b.g, b.rnd, ctypes.c_int16, ctypes.c_uint16
    for y in range(1, 71):                              # and which squares are sites for a town, and how good (src/voyages.c)
        for x in range(1, 57):
            b.val('g_x').value, b.val('g_y').value, b.val('g_nation').value = x, y, 2
            got, want = (b.c.is_site() & 255, b.c.rate_site() & 255), (int(g.is_site(2, x, y)), g.rate_site(x, y))
            if got != want:
                print(f'talks, sites: {x},{y}: C {got}, reference {want}')
                return False
            got, want = (b.val('l_x').value, b.val('l_y').value) if b.c.find_lane() & 255 else None, g.find_lane(x, y)
            if got != want:
                print(f'talks, sea lanes: {x},{y}: C {got}, reference {want}')
                return False
    said = Counter()
    for n in range(count):
        few = r.randint(1, 12)
        g.units = [[10 + i, 10, r.choice((0, 1, 1, 4, 11, 13)), r.choice((0, 0, 1, 2, 3, 7))] for i in range(few)]
        g.cols = [[10 + r.randrange(20), r.choice((10, 12, 13)), r.choice((0, 0, 0, 1, 2, 3)), r.randint(1, 5)] for _ in range(r.randint(1, 9))]
        for k, name in enumerate(('ux', 'uy', 'utype', 'unation')):
            to = b.arr(name, 160)
            for i, u in enumerate(g.units): to[i] = u[k]
        for k, name in enumerate(('cx', 'cy', 'cnation', 'cpop')):
            to = b.arr(name, 64)
            for i, c in enumerate(g.cols): to[i] = c[k]
        b.val('nu').value, b.val('nc').value = few, len(g.cols)
        g.turn = b.val('turn').value = r.choice((39, 40, 41, 79, 80, 81, 82, r.randint(1, 180), r.randint(180, 508)))
        g.gold = b.val('gold', ctypes.c_uint32).value = r.choice((0, 299, 300, 301, 499, 500, 1000, 70000, 200000))
        g.fathers = r.choice((0, 0, 0, 1 << 19))
        b.arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        g.pact, g.until, g.talk = [r.randrange(3) for _ in range(6)], [r.choice((0, g.turn, g.turn + 1)) for _ in range(6)], 0
        b.arr('pact', 6)[:], b.arr('pact_until', 6, u16)[:], b.val('talk').value = g.pact, g.until, 0
        g.powers_turn(); b.c.powers_turn()
        got = list(b.arr('pact', 6)), list(b.arr('pact_until', 6, u16)), b.val('talk').value, b.val('t_gold', u16).value if g.talk == 2 else 0, b.val('rng', u16).value
        want = g.pact, g.until, g.talk, g.demand if g.talk == 2 else 0, g.rng
        said[g.talk] += 1
        if got != want:
            print(f'talks, state {n}: C {got}, reference {want}')
            return False
    print(f'{count} random states of the powers: the talks agree (none, offers, demands, declarations: {[said[i] for i in range(4)]})')
    return True


def check_war(lib, seed, count=700):
    """warships, the towns' men who take up arms, storms of towns and the hire of mercenaries, on random states"""
    b, R, seen = Both(lib, seed), revolution, Counter()
    g, r, u16 = b.g, b.rnd, ctypes.c_uint16
    news = dict(slowed=29, evaded=30, mustered=32, shiphit=16, lost=21, beaten=15)
    page, val, arr = b.arr('page', 8192), b.val, b.arr
    ocean = [(x, y) for y in range(2, 70) for x in range(2, 56) if g.land.bit(g.land.ocean, x, y)]

    def town(k, bells, folk=None, muskets=None):
        t = g.colony(k)
        if folk is not None:
            t.r[ec.R_POP] = g.cols[k][3] = arr('cpop', 64)[k] = r.choice((1, 2, 3, 6, 10))
            for i in range(8): t.r[ec.R_FIELD + i] = 255
            for i in range(t.pop()): t.r[ec.R_FOLK + 2 * i], t.r[ec.R_FOLK + 2 * i + 1] = ec.STATESMAN, r.choice(folk)
        ec.put16(t.r, ec.R_BELLS_CAP, 200)
        ec.put16(t.r, ec.R_BELLS, bells * 2)
        if folk is not None:
            ec.put16(t.r, ec.R_GOODS + 2 * ec.MUSKETS, muskets)
        page[k * ec.SIZE:(k + 1) * ec.SIZE] = bytes(g.recs[k])

    for n in range(count):
        what = ('sea', 'sea', 'rally', 'storm', 'fleet', 'hire', 'landing')[n % 7]
        g.rebellion = arr('cause', 7)[0] = r.choice((0, 1)) if what in ('sea',) else what not in ('fleet',)
        g.going = arr('cause', 7)[1] = 1
        g.pact = [r.randrange(3) for _ in range(6)]
        arr('pact', 6)[:] = g.pact
        for p in range(3): g.until[p] = arr('pact_until', 6, u16)[p] = r.choice((R.SECRET, 0, 20))
        g.next_father = val('next_father').value = r.choice((R.HELP, 255))
        g.turn = val('turn').value = r.choice((12, 48, 60, 64, 65, 72, 76, 84, 88, 100, 204, 220, 256, 264, 300, 508, 560))
        g.events, g.talk, g.fight = [], 0, 0
        val('ev_kind').value = val('ev_count').value = val('talk').value = val('fight').value = 0
        for i in range(140, min(len(g.units), 160)): b.put_unit(i, 255, 255, 0, 28, 7, 0)
        ports = [k for k, c in enumerate(g.cols) if c[2] == 0 and g.land.coastal(*c[:2])]
        if not ports: break
        k = r.choice(ports)
        if what == 'sea':
            k = r.choice([j for j, c in enumerate(g.cols) if g.land.coastal(*c[:2])] + ports)
            for i, u in enumerate(g.units):             # the ships that were here, away
                if g.is_ship(i) and u[0] < 240: b.put_unit(i, 255, 255, 0, 28, 7, 0)
            near = [p for p in ocean if max(abs(p[0] - g.cols[k][0]), abs(p[1] - g.cols[k][1])) <= r.choice((3, 6, 9))]
            ships = [i for i, u in enumerate(g.units) if u[3] == 7][:r.randint(2, 7)]
            for i in ships:
                x, y = r.choice(near + [g.cols[k][:2]] * (len(near) // 4))
                nation = r.choice((0, 0, 1, 2, 3, R.KING)) if [x, y] != g.cols[k][:2] else g.cols[k][2]
                if g.blocked_for(nation, x, y) or any(u[:2] == [x, y] for u in g.units): continue
                b.put_unit(i, x, y, r.choice((13, 14, 15, 16, 16, 17, 17, 18)), 28, nation, r.choice((3, 9, 12, 18)))
                for _ in range(r.randrange(3)):
                    if len(g.holds) < 60: g.holds.append([i, r.randrange(16), r.choice((100, 40))])
            b.put_holds()
            for i in ships:
                if g.units[i][3] == 7: continue
                if g.units[i][3] and r.random() < .8:
                    done = bool(g.rival_turn(i))
                    if bool(b.c.rival_turn(i) & 255) != done:
                        print(f'war {seed}, state {n}: only one of the two has moved warship {i}')
                        return False
                else: g.fort_fire(i); b.c.fort_fire(i)
            beside = [p for p in ocean if max(abs(p[0] - g.cols[k][0]), abs(p[1] - g.cols[k][1])) == 1 and not g.blocked_for(5, *p)]
            free = [i for i, u in enumerate(g.units) if u[3] == 7]
            if beside and len(free) > 1 and g.cols[k][2] < 4:       # a warship in port, who lets an enemy pass
                b.put_unit(free[0], *g.cols[k][:2], 17, 28, g.cols[k][2], 6)
                b.put_unit(free[1], *r.choice(beside), 14, 28, R.KING if g.cols[k][2] == 0 else 0, 9)
                g.fort_fire(free[1]); b.c.fort_fire(free[1])
        elif what == 'rally':
            g.levy = arr('cause', 7)[2] = r.choice((0, 0, 1))
            g.force = [r.randrange(9) for _ in range(4)]
            arr('cause', 7)[3:] = g.force
            for j, c in enumerate(g.cols):
                if c[2] == 0: town(j, r.choice((0, 30, 49, 50, 51, 60, 90, 100)), (21, 28, 28), r.choice((0, 49, 50, 99, 100, 199)))
            for i in [i for i, u in enumerate(g.units) if u[3] == 0 and u[2] in (0, 1, 4) and not g.board[i]]:
                b.put_unit(i, *(g.cols[k][:2] if r.random() < .5 else g.units[i][:2]), r.choice((0, 1, 4)), r.choice((21, 21, 28)), 0, 3)
            g.rally(); b.c.rally()
        elif what == 'storm':
            town(k, r.choice((0, 33, 50, 77, 100)))
            i = next((i for i, u in enumerate(g.units) if u[3] == 7), None)
            x, y = g.cols[k][:2]
            at = [(d, x - dx, y - dy) for d, (dx, dy) in enumerate(game_ref.mv.DIRS) if not g.land.is_water(x - dx, y - dy) and not g.blocked_for(R.KING, x - dx, y - dy)]
            if i is None or not at: continue
            d, x, y = r.choice(at)
            if r.random() < .5:                         # the King's man, or one of ours against a town of his
                b.put_unit(i, x, y, r.choice((6, 8, 11, 1)), 28, R.KING, 3)
                g.rival_turn(i); b.c.rival_turn(i)
            else:
                b.put_unit(i, x, y, r.choice((9, 7, 11, 1)), 28, 0, 3)
                for j, u in enumerate(g.units):
                    if j != i and u[:2] == g.cols[k][:2]: b.put_unit(j, 255, 255, 0, 28, 7, 0)
                g.cols[k][2] = arr('cnation', 64)[k] = R.KING
                if g.can_attack(i, d):
                    g.ask_fight(i, d); b.c.ask_fight(i, d)
                    if table_of(b.c)[0] != table_of(b.c)[1]: print(f'war {seed}, state {n}: the table of the fight', table_of(b.c)); return False
                    got, want = (val('f_att', ctypes.c_int16).value, val('f_def', ctypes.c_int16).value), (g.bat['att'], g.bat['dfn'])
                    seen['our odds'] += 1
                    if got != want:
                        print(f'war {seed}, state {n}: the odds: C {got}, reference {want}')
                        return False
                    g.fight = val('fight').value = 0
                g.cols[k][2] = arr('cnation', 64)[k] = 0
        elif what == 'fleet':
            for j in (1, 2, 3): g.purse[j] = arr('purse', 4, u16)[j] = r.choice((699, 999, 1000, 2499, 6000))
            nation = r.randint(1, 3)
            for i, u in enumerate(g.units):
                if u[3] == nation and g.is_ship(i) and r.random() < .8: b.put_unit(i, 255, 255, 0, 28, 7, 0)
            val('g_nation').value = nation
            g.crown[0] = arr('crown', 5)[0] = r.choice((0, 0, 0, 1 << nation))
            g.turn = val('turn').value = r.choice((90, 101, 201))
            ours = [c for c in g.cols if c[2] == nation]
            for i in r.sample(range(len(g.units)), 14):
                who = r.choice((0, 0, 1, 2, 3))
                x, y = r.choice(ours or g.cols)[:2]
                x, y = min(max(x + r.randint(-7, 7), 1), 56), min(max(y + r.randint(-7, 7), 1), 70)
                if g.world.can_enter(13, x, y) and (who == nation) < .3 + r.random() and g.units[i][2] < 13: b.put_unit(i, x, y, r.choice((16, 16, 17)), 28, who, 0)
            had = Counter(u[2] for u in g.units)
            g.send_warship(nation); b.c.send_warship()
            got = Counter(u[2] for u in g.units)
            seen['privateer sent' if got[16] > had[16] else 'frigate sent' if got[17] > had[17] else 'none sent'] += 1
            if b.differs(f'war {seed}, state {n}, warship'): return False
            g.send_ship(nation); b.c.send_ship()
        elif what == 'landing':
            g.force = [r.choice((0, 1, 2, 5, 9, 31)), r.choice((0, 1, 9, 40)), r.choice((0, 1, 9)), r.choice((0, 1, 9))]
            arr('cause', 7)[3:] = g.force
            for j, c in enumerate(g.cols):
                if c[2] == 0: town(j, r.choice((0, 20, 49, 60, 90, 100)), (21, 28, 28), r.choice((0, 49, 50, 450, 1200)))
            for i in [i for i, u in enumerate(g.units) if u[3] == 0 and not g.is_ship(i) and not g.board[i]]:         # a garrison, or people about the town
                x, y = g.cols[k][:2]
                if r.random() < .5: x, y = r.choice([(x + dx, y + dy) for dx, dy in game_ref.mv.DIRS if g.beach(x + dx, y + dy) and not g.blocked_for(0, x + dx, y + dy)] or [(x, y)])
                b.put_unit(i, x, y, r.choice((0, 1, 1, 4, 9, 11)), r.choice((21, 28)), 0, 3)
            g.joined = val('joined').value = r.choice((255, 255, R.HELP))
            g.ally, g.hirer = r.randint(1, 3), 2
            g.aid = [r.choice((0, 1, 4, 9)) for _ in range(3)] + [r.choice((0, 1, 2, 5))]
            arr('aid', 7)[:6] = [g.ally, g.hirer] + g.aid
            had = g.aid[3]
            for i in [i for i, u in enumerate(g.units) if u[3] == 7][:r.randrange(7)]:
                x, y = r.choice(ocean)
                if not g.blocked_for(R.KING, x, y): b.put_unit(i, x, y, r.choice((18, 18, 18, 17)), 28, R.KING, 6)
            x, y = g.cols[k][:2]
            for i in [i for i, u in enumerate(g.units) if u[3] == 7][:r.choice((0, 0, 3))]:             # and some of his men beside it
                near = [(x + dx, y + dy) for dx, dy in game_ref.mv.DIRS if g.beach(x + dx, y + dy) and not g.blocked_for(R.KING, x + dx, y + dy)]
                if near: b.put_unit(i, *r.choice(near), r.choice((6, 8, 11)), 28, R.KING, 3)
            b.c.hint_forget()
            joins = g.joined == R.HELP
            g.revolution_turn(); b.c.revolution_turn()
            landed = g.aid[3] != had
            want = min(8, joins + landed + sum(e[1] in ('invasion', 'tories', 'seized') for e in g.events))
            if b.c.tale_due() & 255 != want:
                print(f'war {seed}, state {n}: C tells {b.c.tale_due() & 255} tales, the reference {want}: {g.events}')
                return False
            if g.aid[3] != had: seen['help lands'] += 1
            b.c.hint_forget()
        else:
            good, tons = r.randrange(1, 16), r.choice((1, 7, 50))
            g.earn(good, tons); b.c.earn(good, tons)    # (to smugglers)
            g.earn(good, 0); b.c.earn(good, 0)
            if b.differs(f'war {seed}, state {n}, smugglers'): return False
            g.gold = val('gold', ctypes.c_uint32).value = r.choice((2399, 4000, 6000, 9000))
            g.aid = [1, 1, 1, r.choice((0, 2))]
            arr('aid', 7)[2:6] = g.aid
            g.hirelings(); b.c.powers_turn()
            seen['hired out' if g.talk else 'nobody to hire'] += 1
            if g.talk and (val('t_gold', u16).value, val('t_them').value) != (g.demand, g.them):
                print(f'war {seed}, state {n}: the price: C {val("t_gold", u16).value}, reference {g.demand}')
                return False
            g.talk = val('talk').value = 0
        for e in g.events: seen[e[1]] += 1
        g.events = news_lines(g)
        if what in ('sea', 'rally', 'landing') and all(e[1] in news for e in g.events):
            top = max((news[e[1]] for e in g.events), default=0)
            if (val('ev_kind').value, val('ev_count').value) != (top, len(g.events)):
                print(f'war {seed}, state {n}, {what}: news: C {val("ev_kind").value} of {val("ev_count").value}, reference {g.events}')
                return False
        val('news').value = 0
        if b.differs(f'war {seed}, state {n}, {what}'): return False
    print(f'{n + 1} random states of the sea and the war agree: {dict(sorted(seen.items()))}')
    return True


def check_king(lib, seed, count=1200):
    """the King's matters and the other powers' independence, on random states, often at the limits of the rules"""
    b, seen = Both(lib, seed), Counter()
    g, r, u16, val, arr = b.g, b.rnd, ctypes.c_uint16, b.val, b.arr
    page = arr('page', 8192)
    b.key('space')
    was = [c[:] for c in g.cols], [bytes(x) for x in g.recs], [u[:] for u in g.units]
    for n in range(count):
        g.cols, g.recs = [c[:] for c in was[0]], [bytearray(x) for x in was[1]]
        some, even, most = r.sample((1, 2, 3), r.choice((2, 3, 3))), r.random() < .2, r.choice((6, 6, 25))
        for k, c in enumerate(g.cols):
            if r.random() < .3: c[2] = r.choice((0, *some))
            elif c[2] and c[2] not in some: c[2] = some[0]
            c[3] = g.recs[k][ec.R_POP] = 2 if even else r.randint(1, most)
            if even and c[2]: c[2] = 1 + k % 3
            ec.put16(g.recs[k], ec.R_BELLS_CAP, 200)
            ec.put16(g.recs[k], ec.R_BELLS, r.choice((0, 40, 100, 200)))
        page[:len(g.cols) * ec.SIZE] = b''.join(map(bytes, g.recs))
        g.units = [u[:] for u in was[2]]
        for i, u in enumerate(g.units):
            if u[2] >= 13 and u[2] <= 18 and u[0] < 240 or r.random() < .02:
                if g.world.terrain(*u[:2]) & 31 in (25, 26): u[2], u[3] = r.choice((13, 14, 15, 16, 17)), r.choice((0, 0, 0, *some))
            if u[3] == 0 and u[2] in (16, 17) and r.random() < .8: u[2] = 14
        for k, name in enumerate(('ux', 'uy', 'utype', 'unation')):
            for i, u in enumerate(g.units): arr(name, 160)[i] = u[k]
        for k, name in enumerate(('cx', 'cy', 'cnation', 'cpop')):
            for i, c in enumerate(g.cols): arr(name, 64)[i] = c[k]
        for v, m in enumerate(g.village): m['mission'] = arr('v_mission', 64)[v] = r.choice((255, 255, 1, 2, 3, 17, 18, 0))
        for t in range(8): g.foe[t] = arr('tribe_foe', 9)[t] = r.choice((0, 0, 0, 5, 6, 7, 9))
        for m in (1, 2, 3): g.purse[m] = arr('purse', 4, u16)[m] = r.choice((0, 500, 40000))
        g.pact, g.until = [r.choice((0, 1, 1, 2) if n & 1 else (0, 1, 1, 1)) for _ in range(6)], [0] * 6
        arr('pact', 6)[:], arr('pact_until', 6, u16)[:] = g.pact, g.until
        g.turn = val('turn').value = r.choice((49, 56, 72, 99, 100, 101, 107, 108, 109, 111, 120, 136, 139, 152, 168, 191, 195, 199, 230, 255, 256, 260, 300, 349, 351, 507))
        g.rebellion = arr('cause', 7)[0] = r.choice((0, 0, 0, 1, 2))
        g.scoring, g.going = 0, 1
        val('scoring').value, arr('cause', 7)[1] = 0, 1
        g.rebels, g.tax = r.choice((49, 50, 80)), r.choice((0, 1, 2, 30))
        val('rebels').value, val('tax').value = g.rebels, g.tax
        g.fathers = r.choice((0, 0, 0, 1 << 19))
        arr('father_bits', 4)[:] = list(g.fathers.to_bytes(4, 'little'))
        g.crown = [r.choice((0, 0, 2, 4, 8, 14)), *(r.choice((0, 0, 12, 19, 25, 40, 45, 60)) for _ in range(4))]
        g.hard = arr('setup', 2)[0] = r.randrange(5)
        g.asked = None; val('tax_rise').value = 0
        arr('crown', 5)[:] = g.crown
        g.gold = val('gold', ctypes.c_uint32).value = r.choice((0, 700))
        g.rng = val('rng', u16).value = r.randrange(1, 65536)
        g.talk = val('talk').value = r.choice((0,) * 20 + (3,))
        had = g.talk
        g.king_turn(); b.c.king_turn()
        if b.differs(f'king {seed}, state {n}, turn {g.turn}, talk {g.talk}'): return False
        if g.talk and not had:
            keys = r.choice(('b', 'xb', 'xxb'))
            seen[f'{g.talk}' + (f' {keys}' if g.talk == 12 else '')] += 1
            b.c.draw_talk()
            for k in keys: b.key(k)
            if b.differs(f'king {seed}, state {n}, answered {keys}'): return False
        g.talk = val('talk').value = 0
        for a in (g.spec, g.moves, g.board, g.flag, g.work, g.home): del a[len(was[2]):]
        val('nu').value = len(was[2])
    print(f'{count} states of the King and the other powers agree: {dict(sorted(seen.items()))}')
    return all(any(k.startswith(str(w)) for k in seen) for w in (11, 12, 14, 15, 16))


def check_levies(lib, seed, count=700):
    """a turn of the other powers' towns, on random states about what they arm themselves with, the gold they are given and their warships"""
    b, seen = Both(lib, seed), Counter()
    g, r, u16, val, arr = b.g, b.rnd, ctypes.c_uint16, b.val, b.arr
    page = arr('page', 8192)
    b.key('space')
    lists = lambda: (g.spec, g.moves, g.board, g.flag, g.work, g.home)
    was = [c[:] for c in g.cols], [bytes(x) for x in g.recs], [u[:] for u in g.units], [a[:] for a in lists()]
    for n in range(count):
        g.cols, g.recs, g.units = [c[:] for c in was[0]], [bytearray(x) for x in was[1]], [u[:] for u in was[2]]
        for a, old in zip(lists(), was[3]): a[:] = old
        for k, c in enumerate(g.cols):
            rec = g.recs[k]
            c[2] = r.choice((0, 1, 1, 2, 2, 3))
            c[3] = rec[ec.R_POP] = r.choice((2, 3, 4, 5, 6, 9, 16))
            ec.put16(rec, ec.R_GOODS + 2 * ec.MUSKETS, r.choice((0, 0, 49, 50, 99)))
            rec[ec.ARMORY >> 3] = rec[ec.ARMORY >> 3] & ~(1 << (ec.ARMORY & 7)) | r.choice((0, 1)) << (ec.ARMORY & 7)
        theirs = [c for c in g.cols if c[2]]
        for i in range(r.choice((20, 60, 135, 139, 140, 142)) - len(g.units)):                 # (up to where they leave the rest to others)
            c = r.choice(theirs)
            g.units.append([c[0], c[1], r.choice((1, 1, 4, 11)), c[2]])
            for a, v in zip(lists(), (255, 3, 0, r.choice((0, 1)), 0, (c[0], c[1]))): a.append(v)
        page[:len(g.cols) * ec.SIZE] = b''.join(map(bytes, g.recs))
        for k, name in enumerate(('ux', 'uy', 'utype', 'unation')):
            for i, u in enumerate(g.units): arr(name, 160)[i] = u[k]
        for a, name in zip(lists(), ('uspec', 'umoves', 'uboard', 'uflag', 'uwork')): arr(name, 160)[:len(a)] = a
        for i, h in enumerate(g.home): arr('uhx', 160)[i], arr('uhy', 160)[i] = h
        val('nu').value = len(g.units)
        for k, name in enumerate(('cx', 'cy', 'cnation', 'cpop')):
            for i, c in enumerate(g.cols): arr(name, 64)[i] = c[k]
        for m in (1, 2, 3):
            g.purse[m] = arr('purse', 4, u16)[m] = r.choice((0, 300, 999, 1000, 4095, 4096, 9999, 10000, 30000, 59990))
            g.pilgrims[m] = arr('pilgrims', 4, ctypes.c_int16)[m] = 0
        g.price[ec.MUSKETS], g.price[ec.HORSES] = r.randint(1, 20), r.randint(1, 20)
        arr('price', 16)[:] = g.price
        g.pact, g.until = [r.choice((0, 1, 2)) for _ in range(6)], [0] * 6
        arr('pact', 6)[:], arr('pact_until', 6, u16)[:] = g.pact, g.until
        g.turn = val('turn').value = r.choice((19, 20, 39, 40, 57, 58, 99, 100, 107, 108, 207, 208, 307, 308, 407, 408, 507, 607)) + r.choice((0, 0, r.randrange(16)))
        g.hard = arr('setup', 2)[0] = r.randrange(5)
        g.rng = val('rng', u16).value = r.randrange(1, 65536)
        kinds, gold, had = Counter(u[2] for u in g.units), g.purse[:], len(g.units)
        foot = [i for i, u in enumerate(g.units) if u[2] == 1]
        g.rivals_turn(); b.c.rivals_turn()
        if b.differs(f'levies {seed}, state {n}, turn {g.turn}, level {g.hard}'): return False
        late = 'later' if g.turn >= 100 else 'early'
        seen[f'horsemen, {late}'] += sum(g.units[i][2] == 4 for i in foot)
        seen[f'guns, level {g.hard}'] += sum(u[2] == 11 for u in g.units) - kinds[11]
        seen['soldiers'] += max(0, len(g.units) - had)
        seen['no room'] += had >= 140
        seen['richer after 1700' if g.turn >= 308 else 'richer'] += any(x > y for x, y in zip(g.purse, gold))
        # and who of them gets a warship (tools/voyages.py send_warship)
        m = r.choice((1, 2, 3))
        mine = [c for c in g.cols if c[2] == m] or g.cols
        for i in r.sample(range(len(was[2])), r.choice((0, 3, 8, 16))):
            x, y = r.choice(mine)[:2]
            x, y = min(max(x + r.randint(-7, 7), 1), 56), min(max(y + r.randint(-7, 7), 1), 70)
            who = r.choice((0, 0, 0, 1, 2, 3, m))
            if (g.world.can_enter(13, x, y) or who == 0 and r.random() < .2) and not g.board[i]: b.put_unit(i, x, y, r.choice((16, 16, 17)), 28, who, 0)
        g.purse[m] = arr('purse', 4, u16)[m] = r.choice((0, 999, 1000, 1999, 2000, 2499, 2500, 9000))
        g.turn = val('turn').value = r.choice((59, 60, 100, 100, 101, 200, 201, 300))
        g.crown[0] = arr('crown', 5)[0] = r.choice((0,) * 9 + (1 << m,))
        val('g_nation').value, gold, had = m, g.purse[m], sum(u[3] == m and u[2] in (16, 17) for u in g.units)
        g.send_warship(m); b.c.send_warship()
        if b.differs(f'navies {seed}, state {n}, power {m}, turn {g.turn}'): return False
        cost = gold - g.purse[m]
        seen['ship: ' + ('none' if had == sum(u[3] == m and u[2] in (16, 17) for u in g.units) else 'for nothing, or less' if cost < 1000 or 1000 < cost < 2500 else 'privateer' if cost == 1000 else 'frigate')] += 1
        g.crown[0] = arr('crown', 5)[0] = 0
    print(f'{count} turns of the other powers\' towns agree: {dict(sorted(seen.items()))}')
    return len(seen) >= 15 and all(seen.values())


def check_leftovers(lib, seed, count=250):
    """the last colonist of a town leaves (or cannot, with a ship in port); idle converts; rivals' wagons, ships and people on lost cities; mines; no town left from 1600 on"""
    b, seen, u16 = Both(lib, seed), Counter(), ctypes.c_uint16
    g, r, arr, val = b.g, b.rnd, b.arr, b.val
    b.key('space')
    size, was = len(g.units), ([u[:] for u in g.units], [c[:] for c in g.cols], [bytes(x) for x in g.recs], bytes(g.land.res), bytes(g.land.road), bytes(g.land.plow))
    homes = [(u[0], u[1]) for u in was[0]]
    land = [(x, y) for x in range(2, 56) for y in range(2, 70) if not g.land.is_water(x, y) and not g.blocked_for(9, x, y) and g.town_at(x, y) is None]
    for n in range(count):
        for a in (g.units, g.spec, g.moves, g.board, g.flag, g.work, g.home): del a[size:]
        val('nu').value = size
        for i, u in enumerate(was[0]):
            if u[3] == 4: b.put_unit(i, *u[:3], g.spec[i], 4, 0)
            elif r.random() < .5: b.put_unit(i, *u[:3], 28, u[3], r.choice((0, 0, 1)) if u[3] and u[2] < 12 else 0)
            else: b.put_unit(i, 255, 255, 0, 28, 7, 0)
            g.board[i] = arr('uboard', 160)[i] = 0
        g.cols[:], g.recs[:] = [c[:] for c in was[1]], [bytearray(x) for x in was[2]]
        g.holds = []; b.put_holds()
        for name, m, old in (('road_bits', g.land.road, was[4]), ('plow_bits', g.land.plow, was[5])): m[:] = old; arr(name, 522)[:] = old
        res = bytearray(was[3])
        for x, y in r.sample(land, 250):                # lost cities and mines all about
            at = y * 58 + x
            res[at >> 1] = res[at >> 1] & 0xF0 >> 4 * (at & 1) | r.choice((14, 14, 7, 10, 11)) << 4 * (at & 1)
        for k, c in enumerate(g.cols):
            for d in range(8):
                x, y = c[0] + ec.DIRS[d][0], c[1] + ec.DIRS[d][1]
                if not g.land.is_water(x, y) and r.random() < .8:
                    at = y * 58 + x
                    res[at >> 1] = res[at >> 1] & 0xF0 >> 4 * (at & 1) | r.choice((7, 10, 11)) << 4 * (at & 1)
        g.land.res[:] = res; arr('resource_map', 2088)[:] = res
        for i in range(58 * 72): g.world.m[i] = g.world.m[i] & ~8 | (g.land.road[i >> 3] >> (i & 7) & 1) << 3
        none = r.random() < .15
        for k, c in enumerate(g.cols):
            if none and c[2] == 0: c[2] = 1
            rec = g.recs[k]
            for a in range(16): ec.put16(rec, ec.R_GOODS + 2 * a, r.choice((0, 19, 20, 60, 100)))
            if c[2] == 0:
                if r.random() < .5: rec[0] &= ~1
                for i in range(c[3]): rec[ec.R_FOLK + 1 + 2 * i] = r.choice((28, 7, 5, 26))
            elif c[2] < 4 and r.random() < .5:            # planters in the woods
                for d in range(8):
                    if rec[ec.R_FIELD + d] == ec.NOBODY and d < c[3] and not g.land.is_water(c[0] + ec.DIRS[d][0], c[1] + ec.DIRS[d][1]): rec[ec.R_FIELD + d], rec[ec.R_FOLK + 2 * d] = d, r.choice((0, 1, 2, 3))
            for d in range(8):                          # miners
                if rec[ec.R_FIELD + d] != ec.NOBODY and r.random() < .6: rec[ec.R_FOLK + 2 * rec[ec.R_FIELD + d]] = r.choice((6, 7))
        g.world.colonies = {(c[0], c[1]) for c in g.cols}
        arr('page', 8192)[:len(g.recs) * ec.SIZE] = b''.join(map(bytes, g.recs))
        for q, name in enumerate(('cx', 'cy', 'cnation', 'cpop')):
            for k, c in enumerate(g.cols): arr(name, 64)[k] = c[q]
        free = [i for i in range(size) if g.units[i][3] == 7]
        r.shuffle(free)
        for i in free[:24]:
            what = r.choice(('convert', 'convert', 'wagon', 'ship', 'walker'))
            if what == 'convert':
                b.put_unit(i, *r.choice(land), r.choice((0, 0, 0, 1)), r.choice((27, 27, 28)), 0, 0)
                g.work[i] = arr('uwork', 160)[i] = r.choice((0, 5, 6, 7))
            elif what == 'ship': b.put_unit(i, *r.choice([c[:2] for c in g.cols if g.land.coastal(*c[:2])]), r.choice((13, 14, 15, 16)), r.choice((28, 28, 101)), 0, 0)
            else: b.put_unit(i, *r.choice(land), 12 if what == 'wagon' else r.choice((0, 5)), 28, r.choice((1, 2, 3)), 0)
            if what == 'ship':
                k = g.town_at(*g.units[i][:2]); g.units[i][3] = arr('unation', 160)[i] = g.cols[k][2]
            elif g.units[i][3] and g.blocked_for(g.units[i][3], *g.units[i][:2]): b.put_unit(i, 255, 255, 0, 28, 7, 0)
            g.home[i] = tuple(g.units[i][:2]); arr('uhx', 160)[i], arr('uhy', 160)[i] = g.home[i]
        for i in range(size): g.moves[i] = arr('umoves', 160)[i] = g.full_moves(i)
        for p in range(6): g.pact[p] = arr('pact', 6)[p] = r.choice((0, 1, 2)); g.until[p] = arr('pact_until', 6, u16)[p] = 0
        g.turn = val('turn').value = r.choice((3, 39, 40, 64, 107, 108, 109, 110, 150, 256, 308, 400))
        g.going = arr('cause', 7)[1] = 1
        g.rng = val('rng', u16).value = r.randrange(1, 65536)
        g.sel = val('sel').value = 255
        for name in ('talk', 'rumor', 'fight', 'plea', 'claim', 'visit', 'choosing', 'orders', 'scoring'): setattr(g, name, 0); val(name).value = 0
        g.asked = None; val('tax_rise').value = 0
        g.at_order = val('at_order').value = 255
        g.look(); b.c.look()
        mine = [k for k, c in enumerate(g.cols) if c[2] == 0]
        if mine and r.random() < .7:
            k = r.choice(mine)
            pop = g.cols[k][3]
            at = g.cols[k][:2]
            g.cur = list(at); val('curx').value, val('cury').value = at
            keys = ['enter'] + r.choice((['o', 'o'], ['o', 'o'], ['o', 'p', 'o', 'o'], ['o', 'space', 'o'], ['o', 'o', 'o'], ['p', 'o', 'p']))
        else: keys = ['t']
        for q, k in enumerate(keys):
            towns = sum(c[2] == 7 for c in g.cols)
            b.key(k)
            if b.differs(f'leftovers {seed}, state {n}, keys {keys[:q + 1]}'): return False
            if sum(c[2] == 7 for c in g.cols) > towns: seen['abandoned'] += 1
            elif g.sure == 2: seen['asked'] += 1
        if keys == ['t']: seen.update(e[1] for e in g.events if e[1] in ('depleted', 'faith', 'rivals at war', 'rivals at peace')); seen['over'] += not g.going
        if g.open is not None: b.key('enter')
        if keys != ['t']:                               # and a turn after it
            for name in ('talk', 'fight', 'plea', 'claim', 'visit'): setattr(g, name, 0); val(name).value = 0
            b.key('t')
            if b.differs(f'leftovers {seed}, state {n}, the turn after'): return False
        seen['cities taken'] += sum(1 for x, y in land if (res[(y * 58 + x) >> 1] >> 4 * (x & 1) & 15) == 14 and g.land.resource(x, y) != 14)
        if not g.going or g.disk or g.title: g.going = arr('cause', 7)[1] = 1
        for name in ('talk', 'rumor', 'fight', 'plea', 'claim', 'visit', 'choosing', 'scoring'): setattr(g, name, 0); val(name).value = 0
    print(f'{count} states with last colonists, converts, mines and wagons agree: {dict(sorted(seen.items()))}')
    return True


def main(games=12, nkeys=2500, first=1):
    seen = Counter()
    with tempfile.TemporaryDirectory(prefix='colon_play_') as tmp:
        lib = build(tmp)
        copy = Path(tmp) / 'talks.so'
        copy.write_bytes(lib.read_bytes())
        if not check_talks(copy, first):
            return 1
        copy = Path(tmp) / 'tide.so'
        copy.write_bytes(lib.read_bytes())
        if not check_tide(copy, first):
            return 1
        for n in range(4):                              # (new games: the towns are used up)
            copy = Path(tmp) / f'war{n}.so'
            copy.write_bytes(lib.read_bytes())
            if not check_war(copy, 10 * first + n):
                return 1
        copy = Path(tmp) / 'left.so'
        copy.write_bytes(lib.read_bytes())
        if not check_leftovers(copy, first):
            return 1
        copy = Path(tmp) / 'king.so'
        copy.write_bytes(lib.read_bytes())
        if not check_king(copy, first):
            return 1
        copy = Path(tmp) / 'levies.so'
        copy.write_bytes(lib.read_bytes())
        if not check_levies(copy, first):
            return 1
        copy = Path(tmp) / 'score.so'
        copy.write_bytes(lib.read_bytes())
        if not check_grudges(copy, first) or not check_score(copy, first):
            return 1
        copy = Path(tmp) / 'tribute.so'
        copy.write_bytes(lib.read_bytes())
        if not check_angry(copy, first): return 1
        if not check_tribute(copy, first):
            return 1
        copy = Path(tmp) / 'forts.so'
        copy.write_bytes(lib.read_bytes())
        if not check_sight(copy, first):
            return 1
        copy = Path(tmp) / 'treasure.so'
        copy.write_bytes(lib.read_bytes())
        if not check_treasure(copy, first):
            return 1
        if not check_forts(copy, first):
            return 1
        copy = Path(tmp) / 'siege.so'
        copy.write_bytes(lib.read_bytes())
        if not check_siege(copy, first):
            return 1
        copy = Path(tmp) / 'block.so'
        copy.write_bytes(lib.read_bytes())
        if not check_block(copy, first):
            return 1
        copy = Path(tmp) / 'mayors.so'
        copy.write_bytes(lib.read_bytes())
        if not check_mayors(copy, first):
            return 1
        copy = Path(tmp) / 'tribes.so'
        copy.write_bytes(lib.read_bytes())
        if not check_tribes(copy, first):
            return 1
        copy = Path(tmp) / 'demands.so'
        copy.write_bytes(lib.read_bytes())
        if not check_demands(copy, first):
            return 1
        copy = Path(tmp) / 'smites.so'
        copy.write_bytes(lib.read_bytes())
        if not check_smites(copy, first):
            return 1
        copy = Path(tmp) / 'orders.so'
        copy.write_bytes(lib.read_bytes())
        if not check_orders(copy, first):
            return 1
        copy = Path(tmp) / 'landings.so'
        copy.write_bytes(lib.read_bytes())
        if not check_landings(copy, first):
            return 1
        for s in range(first, first + games):
            copy = Path(tmp) / f'game{s}.so'                # (a fresh copy each: the state is the library's variables)
            copy.write_bytes(lib.read_bytes())
            if not play(copy, s, nkeys, seen):
                return 1
    seen.update({f'told: {k}': v for k, v in TOLD.items()})
    print(f'{games} games of {nkeys} random keys: the C game and tools/game_ref.py have the same state after every key\n  ' + ', '.join(f'{k} {v}' for k, v in sorted(seen.items())))
    return 0


if __name__ == '__main__':
    sys.exit(main(*map(int, sys.argv[1:])))
