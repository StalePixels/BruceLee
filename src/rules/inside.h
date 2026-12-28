/* Arrays that only the rules use. They are in main memory, with the state. */
#ifndef INSIDE_H
#define INSIDE_H

#include <stdint.h>

/* Counters of each player, by the low five bits of their address in the original. */
extern uint8_t taken[2][32];

/* A floor that sparks: the time since a figure stood on it, and its place. */
typedef struct { uint8_t time, x, y; } spark_t;
extern spark_t sparks[6];

/* A small flame that runs along a floor. */
typedef struct { uint8_t wait, count, unused, x, cell; } runner_t;
extern runner_t runners[3];

/* Things that go from left to right and back: six bytes in the original's data. */
typedef struct { uint8_t y, x, from, to, left, cell; } mover_t;
#define MOVERS 12
extern mover_t movers[MOVERS];
extern const uint16_t mover_at[4];
extern const uint8_t mover_n[4];

/* The streams of each room. */
extern const uint8_t stream_room[];

#endif
