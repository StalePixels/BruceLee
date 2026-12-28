/* What the files of bank view share. */
#ifndef INSIDE_VIEW_H
#define INSIDE_VIEW_H

#include <stdint.h>
#include "game/game.h"

/* WORKAROUND(z88dk #3217): the plain form is  static type name[size];
 * An array in a 16K bank makes z80asm warn "integer range" where the code takes
 * the high byte of its address. Through a pointer it does not. */
#define BANK_ARRAY(type, name, size) \
    static type name##_room[size]; \
    static type *name = name##_room

/* cells.asm. Rows of 8 pixels; the rows of a screen are 256 bytes apart. */
extern uint8_t *put_to;
extern const uint8_t *put_from;
extern uint8_t put_rows;
void rows_over(void);                   /* put_rows rows over what is there: 227 is open */
void rows_copy(void);                   /* the same with every pixel */
void rows_back(void);                   /* 8 rows from the same place in window 1 */

extern uint8_t draw_page;               /* the first page of the screen that is drawn on */
extern uint8_t shown_page;              /* and of the one that shows */

/* view.c */
void palette_put(uint8_t select, uint8_t first, uint8_t n, uint16_t from);  /* from: in PAGE_DATA */
void backdrop_load(uint8_t n);          /* to PAGE_BACK */
void backdrop_copy(void);               /* to the screen that is drawn on */
void screens_swap(uint8_t n);           /* shows it, with the colours of backdrop n */
void *cell_draw(uint16_t at, uint8_t code, uint8_t back);

/* text.c. Colours: the first of 8 from dark to light. */
void letter_put(uint8_t c, uint8_t x, uint8_t y, uint8_t colour, uint8_t solid);
void text_put(uint16_t from, uint8_t n, uint16_t at, uint8_t colour);  /* `at`: row * 32 + column */
void panel_draw(uint8_t all);

/* figures.c */
void figures_start(void);
void figures_new(void);                 /* the figures are at new places */
void figures_send(void);

#endif
