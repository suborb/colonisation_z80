/* What the advisers' reports (reports.c) and the Colonizopedia (pedia.c) share, both in code bank N (bank 6).  ui.c only knows `leaf` (game.h). */
#define HOT 15                          /* dark red: what stands out in a text, and headings */
#define ROW_PIXELS(r) ((uint8_t)((r) << 3))

void sheet(const char *title);          /* an empty page */
void heading(uint8_t row, const char *text);
const char *expert_of(uint8_t job);     /* "Master Weavers" */
void pen(uint8_t col, uint8_t row);     /* writes in the small letters from there on, over whatever there is, and no more than it is told to: */
void pen_to(uint8_t col);
void say(const char *text);
void say_num(uint16_t n);
void say_town(uint8_t k);
void say_right(uint8_t col, int32_t n); /* n ends before column col; from 10000 on in thousands, with a K */

extern uint8_t leaf_page, pages;             /* which page is shown, and how many there are (the drawing says) */

/* a list to choose from, in columns: */
extern uint8_t list_n, list_pick;
void list_shape(uint8_t n, uint8_t rows, uint8_t wide, uint8_t high);   /* so many lines, in columns of so many, `wide` letters by `high` rows of characters each */
void draw_list(void);                   /* list_line() writes each */
void labor_line(uint8_t i);             /* reports.c: line i of the labor report, */
void labor_picture(uint8_t i, uint8_t x, uint8_t y);
void draw_report(void);
void draw_labor(void);
void draw_job(uint8_t i);               /* and more of it */
