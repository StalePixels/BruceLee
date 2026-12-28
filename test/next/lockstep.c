/* The rules on this computer, from the log of lockstep.lua: the state must be
 * that of the program on the Next before each pass. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rules/rules.c"

static uint8_t memory[65536], random_value;
uint8_t orig8(uint16_t a) { return memory[a]; }
void orig_set(uint16_t a, uint8_t v) { memory[a] = v; }
void sound(uint8_t n) { (void)n; }
uint8_t random_now(void) { return random_value; }

static const struct { const char *name; void *at; int n; } parts[] = {
    { "figures", figure, 54 }, { "room", &room, 1 }, { "player", &player, 1 }, { "rooms", rooms, 2 }, { "taken", taken, 64 },
    { "sparks", sparks, 18 }, { "runners", runners, 15 }, { "movers", movers, 72 }, { "best", best, 6 }, { "falls", falls, 2 },
    { "score", score, 12 }, { "flow", &flow, 1 }, { "life_lit", &life_lit, 1 }, { "area", area, 0x300 } };

int main(int argc, char **argv)
{
    static char line[8000];
    FILE *f = fopen(argv[1], "rb"), *log = fopen(argv[2], "r");
    int start = atoi(argv[3]), mode = atoi(argv[4]), pass = 0, lost = 0, r, seen[20] = { 0 };
    unsigned v, a, b, c;

    if (argc < 5 || !f || !log || fread(memory + 0x5B00, 1, 0xA500, f) != 0xA500) return 2;
    two_players = mode & 1; human_yamo = mode >> 1 & 1; sound_on = 1;
    game_new();
    if (start) {
        uint16_t p = word(O_ROOMS + 2 * start);
        rooms[0] = rooms[1] = (uint8_t)start;
        figure[BRUCE].x = other_bruce.x = memory[p + 8]; figure[BRUCE].y = other_bruce.y = memory[p + 9];
    }
    room_enter();
    while (fgets(line, sizeof line, log)) {
        if (line[0] == 'S') {
            char *s = strtok(line, " \n");
            for (unsigned k = 0; k != sizeof parts / sizeof *parts; ++k) {
                if (!(s = strtok(0, " \n"))) return printf("the log ends in pass %d\n", pass), 1;
                if ((int)strlen(s) != 2 * parts[k].n) return printf("the run was cut off in pass %d", pass), 1;
                for (int i = 0; i != parts[k].n; ++i) {
                    sscanf(s + 2 * i, "%2x", &v);
                    if (((uint8_t *)parts[k].at)[i] != v)
                        return printf("pass %d room %d: %s+%d is %02x here and %02x on the Next\n", pass, room, parts[k].name, i, ((uint8_t *)parts[k].at)[i], v), 1;
                }
            }
            ++pass; ++seen[room];
        } else if (sscanf(line, "I %u %u %u", &a, &b, &c) == 3) {
            input_a = (uint8_t)a; input_b = (uint8_t)b; random_value = (uint8_t)c;
            rules_tick();
            r = (int)(uintptr_t)rules_pass();
            if (r == PASS_FLASH) r = (int)(uintptr_t)room_leave();
            if (r == PASS_WON) { game_again(); r = PASS_ROOM; }
            if (r == PASS_LOST) { ++lost; if (!life_lost()) break; r = PASS_ROOM; }
            if (r == PASS_ROOM) room_enter();
        }
    }
    printf("%d passes equal, %d lost, rooms", pass, lost);
    for (int i = 0; i != 20; ++i) if (seen[i]) printf(" %d", i);
    printf("\n");
    return 0;
}
