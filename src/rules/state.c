/* The state of the game, in main memory: the rules, the view and the tests
 * read it. */
#include "rules/rules.h"
#include "rules/inside.h"

figure_t figure[3], other_bruce;
uint8_t area[0x400], under[0x300];
uint8_t room, player, rooms[2];
uint16_t changed[CHANGED_MAX];
uint8_t changed_n;
uint8_t flow, life_lit, flash;
uint8_t streams_n;
stream_t streams[STREAMS_MAX];
uint8_t two_players, human_yamo, sound_on;
uint8_t input_a, input_b;
uint8_t score[2][6], best[6], falls[2];
uint8_t panel_new;

uint8_t taken[2][32];
spark_t sparks[6];
runner_t runners[3];
mover_t movers[MOVERS];
const uint16_t mover_at[4] = { 0xDAF9, 0xDBA4, 0xDCBE, 0xDD07 };
const uint8_t mover_n[4] = { 1, 2, 8, 1 };

const uint8_t stream_room[] = {
    /* room, how many, then x, y, w, h */
    3, 1, 17, 4, 3, 18,
    4, 1, 27, 4, 2, 20,
    7, 3, 1, 8, 2, 15, 14, 4, 4, 18, 29, 8, 2, 15,
    8, 10, 1, 13, 2, 4, 3, 11, 2, 4, 5, 9, 2, 4, 7, 7, 2, 4, 9, 7, 2, 2,
           20, 11, 2, 6, 22, 9, 2, 6, 24, 7, 2, 6, 26, 7, 2, 4, 29, 4, 2, 19,
    11, 1, 1, 4, 4, 19,
    0xFF
};
