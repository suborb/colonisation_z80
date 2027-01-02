/* The platform API: everything the game needs from a machine.  The game (src/) is portable C written against
   this; each target (target/<name>/) implements it.  Routines are called the smallc way (first argument first). */
#ifndef PLAT_H
#define PLAT_H

#include <stdint.h>

/* the map view, in 16x16 tiles: the screen's top 11 rows; the bottom two rows of 8x8 characters are the status line */
#define VIEW_W 16
#ifdef AQPLUS
#define VIEW_H 11                       /* what the lines say is in a panel beside it (target/aqplus/panel.c); below it is wood.  (12 would fit, but not have tiles enough) */
#else
#define VIEW_H 11
#endif

/* what game_key() is given, one of these at a time: the low byte the eight directions (a unit moves, or the view pans) ... */
#define DIR_N  0x0001
#define DIR_NE 0x0002
#define DIR_E  0x0004
#define DIR_SE 0x0008
#define DIR_S  0x0010
#define DIR_SW 0x0020
#define DIR_W  0x0040
#define DIR_NW 0x0080
#define KEY_DIRS    0x00FF
/* ... and the high byte the actions */
#define KEY_SELECT  0x0100
#define KEY_ENDTURN 0x0200
#define KEY_BUILD   0x0400
#define KEY_OPEN    0x0800      /* Enter */
#define KEY_SHIPS   0x1000      /* S */
#define KEY_GOOD    0x2000      /* G */
#define KEY_LOAD    0x4000      /* L */
#define KEY_UNLOAD  0x8000      /* U */
#define KEY_IDLE    (KEY_SELECT | KEY_ENDTURN)      /* on the map: no orders this turn */
/* ... and more_key(): */
#define KEY_TRADE 1             /* P */
#define KEY_OUT 2               /* O */

void plat_init(void);                                    /* video, palette, CPU speed */
void plat_tile(uint8_t tx, uint8_t ty, uint8_t tile) __smallc;   /* draw tile number `tile` at view cell (tx, ty) */
void plat_sprite(uint8_t tx, uint8_t ty, uint8_t sprite) __smallc; /* draw 16x16 sprite number `sprite` over view cell (tx, ty): its transparent pixels leave the tile */
void plat_line(uint8_t from_x, uint8_t from_y, uint8_t to_x, uint8_t to_y) __smallc;   /* as much of a line of the screen as goes from one place to the other; one of the two xs is 0 */
void plat_move(uint8_t from_x, uint8_t from_y, uint8_t to_x, uint8_t to_y, uint8_t lines) __smallc;   /* the same for some lines at once, where the machine can (with PLAT_MOVE defined) */
void plat_piece(uint8_t tx, uint8_t ty, uint8_t piece) __smallc;     /* a picture smaller than a square, at its place in view cell (tx, ty) */
void plat_flag(uint8_t tx, uint8_t ty, uint8_t colour) __smallc;   /* a 5x5 flag, black edged, in the top left of view cell (tx, ty): `colour` is a palette entry; 7x7 with LARGE_FLAG */
#define LARGE_FLAG 0x80
void plat_cursor(uint8_t tx, uint8_t ty, uint8_t colour) __smallc;  /* a one pixel outline of palette entry `colour` round view cell (tx, ty) */
void plat_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour);   /* a rectangle in pixels (w = 0 means 256) of palette entry `colour` */
void plat_letter(uint8_t x, uint8_t row, uint8_t ch, uint8_t ink) __smallc;     /* a letter of the Amiga's, or of the small ones, over what is there, from pixel x on */
uint8_t plat_screen(uint8_t n);                          /* one of the pictures that fill the screen (tools/screens.py), from the disc: 0 when it is not there; in wood.c's code bank */
void plat_blit(uint8_t x, uint8_t y, const uint8_t *desc);  /* a sprite at pixel (x, y): desc = page, offset (u16), w, h; pixels of the transparent colour are not drawn; y + h < 256, x + w <= 256 */
#define SPARE_ROW 154                                    /* ty of a cell that is not on the screen (with tx 0): its page is the scratch page of tools/portraits.py */
void plat_shrink(uint8_t x, uint8_t y, uint8_t step) __smallc;     /* copies that cell to pixel (x, y), one pixel of every `step` (1, 2, 4 or 8) each way; in view.c's code bank */
void plat_grow(uint8_t x, uint8_t y) __smallc;           /* copies that cell to pixel (x, y) half as large again, 24x24; there too */
void plat_edge(uint8_t x, uint8_t y) __smallc;           /* what is not see-through in that cell, in black at pixel (x, y) and one pixel further on every side; in natives.c's code bank */
void plat_unpack(uint8_t page, uint16_t off, uint8_t to);  /* unpacks (zx0) what is at offset off of 8 KB page `page` into the page `to` */
void plat_peek(uint8_t page, uint16_t off, uint8_t *dest, uint16_t len);  /* copy len bytes from 8 KB page `page`, offset off, to dest (which must be below $C000) */
void plat_poke(uint8_t page, uint16_t off, const uint8_t *src, uint16_t len);   /* and back: len bytes from src (below $C000) to the page */
uint8_t plat_find(const uint8_t *p, uint8_t v, uint8_t from, uint8_t n) __smallc;     /* the first of p[from] ... p[n - 1] that is v: its index, or 255 */
/* saved games: one file open at a time; all of these return 0 when it did not work; the memory must be below $C000 */
uint8_t plat_file_open(uint8_t slot, uint8_t write);     /* colony1.sav for 0, and so on (src/disk.c), to read; or to write, which leaves the old one alone ... */
uint8_t plat_file_read(uint8_t *to, uint8_t len);
uint8_t plat_file_write(const uint8_t *from, uint8_t len);
extern uint8_t file_error;                               /* why one of these failed: the machine's own number */
uint8_t plat_file_close(uint8_t keep);                   /* ... until now: `keep` puts what was written in its place */
void plat_clear(uint8_t colour);                         /* fill the whole screen (all 256x192) with palette entry `colour` */
/* the front end (ui.c) asks for these, once a frame, with its code bank in place */
uint8_t plat_key(void);                                  /* the key held now, 0 for none: a letter or digit as ASCII (a capital with Caps Shift), ... */
uint8_t plat_shift(void);                                /* is Shift held (the Next's Caps Shift)? */
uint8_t plat_arrows(void);                               /* the arrows held now: 1 left, 2 right, 4 up, 8 down */
#define SYM 0x80                /* ... with this added when Symbol Shift is held too, or one of */
#define K_LEFT 1
#define K_RIGHT 2
#define K_UP 3
#define K_DOWN 4
#define K_BOTH 5                /* the two shifts */
#define K_DELETE 8
#define K_ENTER 13
#define K_ESC 27                /* Break, or Edit */
#ifdef AQPLUS
#define NEXT_BANKED
#else
#define NEXT_BANKED __banked
#endif
void plat_mouse(void) NEXT_BANKED;                                   /* a mouse's counters (8 bits, they wrap; up counts up) and buttons, into: */
extern uint8_t mouse_x, mouse_y, mouse_b;                /* (without a mouse they never change) */
extern uint8_t mouse_out;                                /* how far it is to the right of the picture (the Aquarius+) or below it (the Next), where there is something to click on: 0, or from 1 on in pixels */
#define LEFT_BUTTON 1
#define RIGHT_BUTTON 2
#define BAR 16                                           /* the bar's height in pixels: it stands over the picture, which begins this far down for the pointer */
void plat_pointer_start(void) __banked;
void plat_pointer(uint8_t x, uint8_t y, uint8_t show) __smallc NEXT_BANKED;      /* the arrow; y counts from the top of the bar */
void plat_aside(uint8_t on);                             /* from now on plat_blit() draws into that cell, from line ASIDE_Y on; or (0) on the screen again */
#ifdef AQPLUS
#define ASIDE_Y 32
#else
#define ASIDE_Y 0
#endif
void plat_slide_start(void);                             /* what is in the cell of SPARE_ROW becomes the sliding picture, which is over the map */
void plat_slide(uint8_t x, uint8_t y, uint8_t show) __smallc;      /* ... at pixel (x, y) of the picture, or not to be seen */
#ifdef AQPLUS
#define DRAGGED 2                                        /* plat_slide()'s `show` for what is in the arrow's place: it is over the letters too, */
extern uint16_t drag_bits[16];                           /* if this says which of its pixels are not transparent, a line each */
#else
#define DRAGGED 1
#endif
#ifdef AQPLUS
void plat_panel(uint8_t on) __z88dk_fastcall;            /* the picture is at the screen's left edge, with a panel of 8 x 24 squares on its right; or (0) in the middle */
void plat_panel_row(uint8_t row, uint8_t line) __smallc; /* 64 x 8 pixels of the cell of SPARE_ROW, from line `line` of it on, are a row of the panel */
void plat_panel_view(uint8_t x, uint8_t y) __smallc;     /* the frame on the panel's little map: where the view begins */
extern uint8_t panel_on, panel_lost;                     /* it is there; and is to be drawn again */
void plat_make(void);                                    /* the tiles of what was drawn until now, but it is seen only with what comes next */
void plat_again(uint8_t x, uint8_t row, uint8_t w) __smallc;     /* w pixels (0: 256) of that row of 8 x 8 squares, from pixel x on, are as those three rows above */
extern uint8_t plat_mark;                                /* what draws now is: the map (1), or over it (0x81) */
uint8_t plat_hidden(uint8_t *anew) __z88dk_fastcall;     /* which squares of the view something was drawn over since: 1 in each one's byte, 20 bytes a row; are there any? */
void plat_unwrite(uint8_t x, uint8_t row, uint8_t w) __smallc;   /* no letters there: w pixels (0: 256) of a row */
#else
#define plat_unwrite(x, row, w)
#define plat_panel(on) PLAT_PANEL_##on                   /* (the Next: the strip below the map is gone; show_panel() shows it) */
#define PLAT_PANEL_0 strip_off()
#define PLAT_PANEL_1
void strip_off(void) __banked;
#endif
void plat_bar(const char *text);                         /* a line of up to 64 small letters over the picture */
void plat_small(uint8_t col, uint8_t row, uint8_t ch, uint8_t ink, uint8_t paper) __smallc; /* the same with the small letters, in the 4x8 cell (col 0-63, row 0-23) */
void plat_sign(uint8_t col, uint8_t row, uint8_t ch, uint8_t ink) __smallc;       /* the same over what is there, with a black edge (where the machine can) */
extern uint8_t quiet;                                    /* 1: plat_small, plat_fill and plat_blit do nothing */
void plat_tune(uint8_t page, uint16_t off);              /* plays a tune (tools/music.py), packed at offset off of 8 KB page `page`, from its beginning, by itself from now on */
void plat_sound(uint8_t n);                               /* a sound effect (SND_... of tools/sounds.py), instead of the last one; it plays by itself, once.  Nothing when its file is not there */
extern uint8_t tune_on;                                  /* 0: no tune (it has ended); 1: it plays; set to 2, it fades away in a second */
extern uint8_t view_on;                                  /* the map is on the screen, and nothing over it: whatever draws sets it to 0, draw_all() to 1 */
void plat_restart(void);                                 /* the whole program is read again from its file, and begins; in ui.c's code bank */
void plat_frame(void);                                   /* wait for the next video frame (50 or 60 Hz) */

#endif
