#!/usr/bin/env python3
"""src/view.c draws again only what has changed, and moves the rest along: is the picture always what drawing all of it gives?
  scroll_check.py [views] [first seed]     random changes of the map and its people, and moves of the view, with plat_line() and with plat_move()"""
import re, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'assets/common'
C = '''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "game.h"
const int8_t DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, DY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
void wood_line(uint8_t c, uint8_t r, uint8_t w, uint8_t h, uint8_t p) {}
uint8_t nu, nc, nv, nc0, hidden = 255, arriving, sel = 255, curx, cury, vx, vy, box_up, box_bare, quiet, view_on;
uint8_t ux[MAXU], uy[MAXU], utype[MAXU], unation[MAXU], uspec[MAXU], uboard[MAXU], uflag[MAXU];
uint8_t cx[MAXC], cy[MAXC], cnation[MAXC], wx[MAXV], wy[MAXV], wpic[MAXV], wflag[MAXV];
uint16_t cuts_seen = 0xFFFF;
uint8_t bit(const uint8_t *map, uint16_t at) { if (at >= MAP_W * MAP_H) abort(); return map[at >> 3] >> (at & 7) & 1; }
uint8_t is_ship(uint8_t t) { return t >= 13 && t <= 18; }
uint8_t plat_find(const uint8_t *p, uint8_t v, uint8_t from, uint8_t n) { for (; from < n; from++) if (p[from] == v) return from; return 255; }
uint8_t has_father(uint8_t f) { return 0; }
uint8_t power_of(uint8_t n) { return n; }
@FLAGS@
void cut(uint8_t n) { }
void sights(uint8_t x, uint8_t y, uint8_t ship) { }
uint8_t colony_at(uint8_t x, uint8_t y) { for (int i = 0; i < nc; i++) if (cx[i] == x && cy[i] == y) return i; return 255; }
/* the screen: for every line of every square, what has been drawn there, one after another, as a number */
static uint32_t scr[176][16], full[176][16];
static void part(int x, int y, int h, uint32_t what) { if (y < 0 || y + h > 176) abort(); for (; h--; y++) scr[y][x / 16] = (scr[y][x / 16] ^ what) * 2654435761u + 13; drawn++; }
static void mark(int tx, int ty, uint32_t what, int anew) { if (tx > 15 || ty > 10) abort(); for (int l = ty * 16; l < ty * 16 + 16; l++) scr[l][tx] = ((anew ? 7 : scr[l][tx]) ^ what) * 2654435761u + 13; drawn++; }
void plat_tile(uint8_t x, uint8_t y, uint8_t n) { mark(x, y, n, 1); }
void plat_sprite(uint8_t x, uint8_t y, uint8_t n) { mark(x, y, 256 + n, 0); }
void plat_piece(uint8_t x, uint8_t y, uint8_t n) { mark(x, y, 512 + n, 0); }
void plat_flag(uint8_t x, uint8_t y, uint8_t n) { mark(x, y, 768 + n, 0); }
void plat_cursor(uint8_t x, uint8_t y, uint8_t n) { mark(x, y, 1024 + n, 0); }
void plat_line(uint8_t fx, uint8_t fy, uint8_t x, uint8_t y) { if (fx % 16 || x % 16 || fy > 175 || y > 175) abort(); memmove(scr[y] + x / 16, scr[fy] + fx / 16, 4 * (16 - (fx | x) / 16)); }
void plat_move(uint8_t fx, uint8_t fy, uint8_t x, uint8_t y, uint8_t n) { if (y > fy) while (n--) plat_line(fx, fy + n, x, y + n); else for (int i = 0; i < n; i++) plat_line(fx, fy + i, x, y + i); }
void plat_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c) { if (x % 16 + w > 16 || y % 16 + h > 16) abort(); part(x, y, h, 2048 + c + 256 * w + (x % 16 << 16)); }
void plat_sign(uint8_t x, uint8_t y, uint8_t ch, uint8_t c) { part(x * 4, y * 8, 8, 4096 + ch + 256 * c + (x % 4 << 16)); }
/* src/signs.c */
uint8_t cpop[MAXC], rebel[MAXC], v_mark[MAXV], v_flags[MAXV], v_mission[MAXV], wtribe[MAXV]; int16_t v_anger[MAXV], t_anger[8], n_strength;
uint8_t d_get(const uint8_t *p) { return *p; }
int16_t d_get16(const int16_t *p) { return *p; }
void plat_peek(uint8_t page, uint16_t at, uint8_t *to, uint16_t n) { *to = rebel[at / REC_SIZE]; }
void colony_worths(void) { }
uint8_t anger_by(uint8_t v) { return 255; }
uint8_t put_colony_name(char *s, uint8_t at, uint8_t k) { return sprintf(s, "Town %d%.*s", k, k % 12, "and more of it"); }
void plat_grow(uint8_t x, uint8_t y) {} void plat_edge(uint8_t x, uint8_t y) {} void plat_shrink(uint8_t x, uint8_t y, uint8_t s) { }
void plat_blit(uint8_t x, uint8_t y, const uint8_t *d) { }
uint8_t naming, name_col;
static void load(void)
{
    const uint8_t *p = scenario; int i;
    nc = p[0]; nv = p[1]; nu = p[2]; p += 3;
    for (i = 0; i < nc; i++, p += 4) { cx[i] = p[0]; cy[i] = p[1]; cnation[i] = p[2]; }
    for (i = 0; i < nv; i++, p += 4) { wx[i] = p[0]; wy[i] = p[1]; wpic[i] = p[2]; wflag[i] = p[3]; }
    for (i = 0; i < nu; i++, p += 4) { ux[i] = p[0]; uy[i] = p[1]; utype[i] = p[2]; unation[i] = p[3] & 7; uspec[i] = p[3] >> 3; }
}
#define R(n) (rand() % (n))
int main(int argc, char **argv)
{
    int views = atoi(argv[1]), seed = atoi(argv[2]), n, i, what; long some = 0, all = 0;
    srand(seed); load(); memset(v_mission, 255, MAXV); vx = 20; vy = 8;
    for (n = 0; n < views; n++) {
        for (what = R(4); what; what--) {
            int x = R(3) ? vx - 1 + R(18) : R(MAP_W), y = R(3) ? vy - 1 + R(13) : R(MAP_H);
            if (x < 1) x = 1; if (y < 1) y = 1; if (x > MAP_W - 2) x = MAP_W - 2; if (y > MAP_H - 2) y = MAP_H - 2;
            int at = y * MAP_W + x;
            switch (R(12)) {
            case 10: if (R(2)) cpop[R(nc)] = 1 + R(32); else rebel[R(nc)] = R(4); break;
            case 11: i = R(nv); if (R(2)) v_mark[i] = R(3) ? R(5) + 8 * R(2) + 16 * R(4) : 64 + 16 * R(4); else v_mission[i] = R(2) ? 255 : R(4) + 16 * R(2); break;
            case 9: i = R(nu); uflag[i] = (uflag[i] & 192) | (R(3) ? 1 << R(6) & ~2 : 0); break;            /* (orders: the letter on his flag) */
            case 0: road_bits[at >> 3] ^= 1 << (at & 7); break;
            case 1: plow_bits[at >> 3] ^= 1 << (at & 7); break;
            case 2: seen_bits[at >> 3] |= 1 << (at & 7); break;
            case 3: if ((terrain_map[at] & 31) < 24) terrain_map[at] ^= 8; break;          /* (trees are cut; the ground itself never changes) */
            case 4: resource_map[at >> 1] ^= R(16) << 4 * (at & 1); break;
            case 5: i = R(nu); ux[i] = x; uy[i] = y; break;
            case 6: i = R(nu); if (!R(3)) unation[i] = R(5); else utype[i] = R(19); break;
            case 7: if (R(4)) cnation[R(nc)] = R(4); else nc = scenario[0] - R(3); break;    /* (a town never moves) */
            case 8: if (sel != 255) uboard[sel] = 0; sel = R(2) ? 255 : R(nu); if (sel != 255) uboard[sel] = R(2); hidden = R(6) ? 255 : R(2) ? 254 : R(nu); break;
            }
        }
        if (!R(40)) { vx = R(MAP_W - VIEW_W + 1); vy = R(MAP_H - VIEW_H + 1); }
        else if (R(3)) { i = vx + R(3) - 1 + (!R(8)) * (R(9) - 4); vx = i < 0 ? 0 : i > MAP_W - VIEW_W ? MAP_W - VIEW_W : i; i = vy + R(3) - 1 + (!R(8)) * (R(7) - 3); vy = i < 0 ? 0 : i > MAP_H - VIEW_H ? MAP_H - VIEW_H : i; }
        if (!R(4)) blink(R(2));
        curx = vx + R(16); cury = vy + R(11);
        drawn = 0; draw_view(); view_on = 1; some += drawn;
        memcpy(full, scr, sizeof scr);
        view_on = 0; drawn = 0; draw_view(); view_on = 1; all += drawn;
        for (i = 0; i < 176 * 16; i++)
            if (full[0][i] != scr[0][i]) { printf("view %d of seed %d, at %d,%d: square %d,%d is not what it should be\\n", n, seed, vx, vy, i % 16, i / 256); return 1; }
    }
    printf("%d views: the same as drawn from the beginning, with %ld%% of the drawing\\n", views, some * 100 / all);
    return 0;
}
'''


def main(views=20000, seed=1):
    names = dict(terrain_map='terrain', resource_map='resource_map', road_bits='road', plow_bits='plow', seen_bits='seen', scenario='scenario')
    arrays = '#include <stdint.h>\nstatic long drawn;\n' + ''.join(f'uint8_t {n}[] = {{{",".join(map(str, (DATA / f"{f}.bin").read_bytes()))}}};\n' for n, f in names.items())
    with tempfile.TemporaryDirectory() as d:
        game = (ROOT / 'src/game.c').read_text()
        own = '#include "atlas.h"\n' + re.search(r'^#define LETTERS.*', game, re.M)[0] + '\n' + '\n'.join(re.search(rf'^\w+ {n}\(.*?^\}}', game, re.M | re.S)[0] for n in ('orders_of', 'flag_of', 'draw_flag'))
        (Path(d) / 't.c').write_text(arrays + C.replace('@FLAGS@', own))
        for how in ([], ['-DPLAT_MOVE']):
            subprocess.run(['cc', '-O1', '-w', '-fsanitize=address', '-D__smallc=', '-D__banked=', *how, f'-I{ROOT}/src', f'-I{DATA}', '-o', f'{d}/t', f'{d}/t.c', str(ROOT / 'src/view.c'), str(ROOT / 'src/signs.c'), str(ROOT / 'src/picture.c')], check=True)
            r = subprocess.run([f'{d}/t', str(views), str(seed)], capture_output=True, text=True, timeout=100)
            print(r.stdout.strip() or r.stderr[:1500])
            if r.returncode: return 1
    return 0


if __name__ == '__main__': sys.exit(main(*map(int, sys.argv[1:])))
