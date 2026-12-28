/* What the parts of the program share: the pages, main memory, and the calls
 * into the banks. The rules are in rules/rules.h. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "spooge.h"
#include "rules/rules.h"
#include "game/data.h"

/* --- pages ------------------------------------------------------------------
 *
 * 18 to 23    Layer 2, screen A (bank 9)
 * 28, 29      SPO/OGE: where the files are on the card
 * 32, 33      bank rules (16)
 * 34, 35      bank view (17)
 * 40 to 42    SPO/OGE: pages boot and disk, and the index of the pictures
 * 48 to 53    Layer 2, screen B (bank 24). While the game loads: the block of the tape
 * 54 to 59    the backdrop of the room, without the room
 * 60 to 64    the original from 0x6000, unpacked
 * 65 to 78    data/game.bin. The masks there become the finished pictures
 *
 * All are below 96: the game runs on a Next with 1 MB. */
#define BANK_RULES    16
#define BANK_VIEW     17
#define SCREEN_A      18
#define SCREEN_B      48
#define PAGE_BLOCK    48
#define PAGE_BACK     54
#define PAGE_ORIG     60
#define ORIG_FIRST    0x6000
#define PAGE_DATA     65
#define PAGE_TITLES   66
#define PAGE_CELLS    67
#define PAGE_FIGURES  69

/* MMU0 to MMU3 are windows of 8K after the load. A function that uses one maps
 * it first, and nothing expects to find it as it was. So there is no ROM, and no
 * file call is possible after view_load. */
#define WIN0          0x0000
#define WIN1          0x2000
#define WIN2          0x4000
#define WIN3          0x6000

/* The framework's functions for this are in page boot, out of reach. */
#define layer2_on(on) ZXN_WRITE_REG(REG_DISPLAY_CONTROL, (on) ? 0x80 : 0)

/* --- main memory: sys.c ----------------------------------------------------- */

void sys_start(void);
extern volatile uint8_t ticks;          /* frame interrupts */
extern uint8_t hz60;
void tick_wait(void);                   /* for the next frame interrupt */
uint16_t orig16(uint16_t address);
extern orig_read_t tape_block;          /* a request for orig_read must be here */

uint8_t row_read(uint8_t high);         /* the keys that are down in rows of port 0xFE */
extern uint8_t control[2];              /* 0 keyboard, 1 Protek, 2 Kempston, 3 Interface 2, 4 none */
void inputs_read(void);                 /* input_a and input_b, from both controls */
void keys_up(void);                     /* waits until no key is down */
void key_wait(void);                    /* and then for a key, until it is up again */

/* Sound: the speaker of the original as a level for each video line. */
#define TUNE_TITLE  0x935C              /* the original's data of its sounds */
#define TUNE_DEAD   0x933A
#define TUNE_LAMP   0x9346
void tune_start(uint16_t address);
void tune_more(void);                   /* call it in every frame */
void tune_stop(void);
extern uint8_t tune_on;
extern uint8_t stand_still;             /* Bruce died: play stops for the sound */

/* --- bank view ---------------------------------------------------------------- */

void *view_load(void);                  /* the original and our data to RAM. Not 0: the card failed */
void *view_start(void);                 /* palettes, sprites */
void *view_room(void);                  /* the room that the rules entered */
void *view_show(void);                  /* right after the interrupt: what the last frame made */
void *view_next(void);                  /* the figures of the next frame */
void *view_hide(void);                  /* no figures */
void *view_flash(void);                 /* a step of the end of the wizard */
void *view_message(void *address);      /* 32 characters of the original under the score. 0: none */
void *title_page(void);
void *menu_page(void);
void *menu_line(uint8_t n);             /* A to D again, after a change */

#define TEXT_PAUSE  0xE44C              /* the original's texts */
#define TEXT_END    0xE46C
#define TEXT_OVER   0xE42C

#endif
