/* menu.c, for ui.c: the menus that are pulled down, and those of the town and of Europe */
enum { NO_MENU, GAME_MENU, VIEW_MENU, ORDERS_MENU, REPORTS_MENU, TRADE_MENU, PEDIA_MENU, ITEM_MENU, BUY_MENU, FIND_MENU, MUSIC_MENU, OPTIONS_MENU, DOCK_MENU, JOB_MENU, CLEAR_MENU, QUIT_MENU, CUSTOM_MENU, LOAD_MENU, UNLOAD_MENU, RECRUIT_MENU, PURCHASE_MENU, TRAIN_MENU,
    MORE_MENU, OTHER_MENU };
/* (MORE_MENU: FIND_MENU, the towns after those; OTHER_MENU: the other page of JOB_MENU) */
#define MORE_TOWNS 254                  /* keys of lines */
#define NO_TOWNS 255
#define JOB_OUTSIDE 19                  /* and on: a colonist outside, a pioneer ... */
#define JOB_CLEAR 253
#define JOB_MORE 254

enum { MENU_STAYS, MENU_TAKES, MENU_CLOSES, MENU_LEFT };            /* what menu_does() answers */
enum { JOB_HERE, JOB_BEST, JOB_WHERE, JOB_OPEN };                   /* job_yield(): what he makes on his own square (255: he has none), on the best one or indoors, which square that is, and whether there is a place for him */

extern uint8_t menu, menu_pick, menu_key;                           /* which is open; the line that is chosen, and its key */
void open_menu(uint8_t which) __banked;
void menu_again(void) __banked;                                     /* the chosen line has changed */
uint8_t menu_does(uint8_t key, uint8_t row, uint8_t what) __banked; /* what: 1 the pointer has moved, 2 the right button, 4 the left one */
uint8_t job_yield(uint8_t i, uint8_t job, uint8_t what) __banked;   /* economy.c; i 255: the one outside */
void go_out_as(uint8_t what) __banked;                              /* the chosen colonist, or the one outside, takes up another trade out there */
void customs(uint8_t click) __banked;                               /* what the custom house sells, if there is one; click: and the pointer is on it */
