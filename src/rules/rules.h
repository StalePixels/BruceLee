/* The rules of the game, and the state that they change. docs/map.md describes
 * them, with the names that are used here. Nothing here draws.
 *
 * With HOST the rules compile on a PC, where test/rules/ compares the state with
 * the original's. The records have the bytes of the original in their order. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

/* --- the three figures ---------------------------------------------------- */

typedef struct {
    uint8_t wait;           /* passes to the next step */
    uint8_t period;         /* passes for a step */
    uint8_t state;          /* S_* */
    uint8_t left;           /* bit 0: it looks to the left */
    uint8_t sub;            /* pixels below row y */
    uint8_t colour;
    uint8_t x, y;           /* in cells of the screen: the top left one */
    uint8_t old_x, old_y;
    uint8_t dying;          /* 0, or it counts to DEAD */
    uint8_t input;          /* IN_* */
    uint8_t count;          /* steps of a jump, a slide, a fall */
    uint8_t run;            /* steps of a run */
    uint8_t harm;           /* the harm of all hits */
    uint8_t kept;           /* the state to go back to */
    uint8_t back;           /* steps until it comes again */
    uint8_t hit;            /* the harm of the last hit of Bruce */
} figure_t;

#define NINJA   0
#define YAMO    1
#define BRUCE   2
extern figure_t figure[3];
extern figure_t other_bruce;    /* the other player's */

enum {
    S_NONE, S_STAND, S_WALK, S_WALK2, S_KICK, S_KICK2, S_DOWN, S_DOWN2, S_LIE,
    S_JUMP, S_JUMP2, S_HIT, S_DUCK, S_CLIMB, S_CLIMB1, S_CLIMB2, S_PRAY, S_FALL,
    S_RISE, S_STRUCK, S_BACK, S_KNOCKED, S_PUNCH
};

#define IN_RIGHT 0x01
#define IN_LEFT  0x02
#define IN_DOWN  0x04
#define IN_UP    0x08
#define IN_FIRE  0x10

#define DEAD     0x64

/* --- the room -------------------------------------------------------------- */

/* The original's memory from 0x6000 to 0x63FF: 64 bytes about the room, its
 * cells, and the colours of the cells. Cell (x, y) of the screen is at
 * y * 32 + x, and the room starts in row 2. A figure at the edge can look at the
 * bytes on both sides of the cells, as in the original. */
extern uint8_t area[0x400];
#define CELLS       0x40
#define R_AGAIN     8           /* where Bruce starts again: x, y, side */
#define R_AGAIN_UP  0x2D        /* the same, when he was in the upper part */

extern uint8_t under[0x300];    /* what shows when a thing in a cell goes */
extern uint8_t room;
extern uint8_t player;          /* 1 or 2 */
extern uint8_t rooms[2];

/* Cells that changed since the view looked, as y * 32 + x. */
#define CHANGED_MAX 64
extern uint16_t changed[CHANGED_MAX];
extern uint8_t changed_n;

extern uint8_t flow;            /* the streams of a room: moved down by this, 0 to 7 */
extern uint8_t life_lit;        /* room 14: the extra lives, 0 or 1 */
extern uint8_t flash;           /* the last lamp goes out: counts to 255 */

#define STREAMS_MAX 10
typedef struct { uint8_t x, y, w, h; } stream_t;
extern uint8_t streams_n;
extern stream_t streams[STREAMS_MAX];

/* --- the game ---------------------------------------------------------------- */

extern uint8_t two_players;     /* they take turns */
extern uint8_t human_yamo;      /* the other player is Yamo */
extern uint8_t sound_on;
extern uint8_t input_a, input_b;
extern uint8_t score[2][6], best[6], falls[2];  /* the characters of the digits */
extern uint8_t panel_new;       /* the top line changed */

/* A pass of the original's main loop, and what its interrupt counts. */
#define PASS_ON     0           /* go on */
#define PASS_ROOM   1           /* another room: room_enter */
#define PASS_LOST   2           /* Bruce is dead: life_lost */
#define PASS_FLASH  3           /* the lamp of the wizard: show it, then room_leave */
#define PASS_WON    4           /* the end: play the tune, then game_again */
void *game_new(void);
void *game_again(void);
void *room_enter(void);
void *rules_tick(void);
void *rules_pass(void);
void *room_leave(void);
void *life_lost(void);          /* 0: the game is over. 1: room_enter */

/* --- what the rules need ------------------------------------------------------ */

uint8_t orig8(uint16_t address);
void orig_set(uint16_t address, uint8_t value);
uint8_t random_now(void);       /* the R register */

#define SND_CLICK   0           /* the speaker changes once */
#define SND_STRIKE  1
#define SND_DEAD    2
#define SND_LAMP    3
void sound(uint8_t n);

#endif
