/* the zoomed out map (view.c draws it, ui.c moves it), as the Amiga's levels: 0 is the view itself, then 8, 4 and 2 pixels a square.  The last shows all of the map */
extern uint8_t face_seen, cut_seen;      /* (code bank L) what portrait.c and woodcut.c have drawn since the last frame, 255: nothing */
#define ZOOMS 3
static const uint8_t zoom_size[ZOOMS + 1] = { 16, 8, 4, 2 };
static const uint8_t zoom_w[ZOOMS + 1] = { 16, 32, 58, 58 }, zoom_h[ZOOMS + 1] = { VIEW_H, 2 * VIEW_H, 4 * VIEW_H, 72 };         /* squares */
static const uint8_t zoom_left[ZOOMS + 1] = { 0, 0, 12, 70 }, zoom_top[ZOOMS + 1] = { 0, 0, 0, 16 };         /* pixels */
