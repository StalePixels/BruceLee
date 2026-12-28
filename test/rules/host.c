/* The rules on this computer, with the inputs of a log of the original. It
 * writes the state at each pass in the order of original.lua. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rules/rules.c"

static uint8_t memory[65536];
static FILE *log_file;
static char line[70000];
static int number;

uint8_t orig8(uint16_t a) { return memory[a]; }
void orig_set(uint16_t a, uint8_t v) { memory[a] = v; }
void sound(uint8_t n) { (void)n; }

static int next(void)
{
    ++number;
    return fgets(line, sizeof line, log_file) != 0;
}

/* The random numbers are in the log at the place where they are used. */
static int random_at, random_n;
static uint8_t randoms[8];
uint8_t random_now(void)
{
    if (random_at == random_n) {
        printf("line %d: one random number more\n", number);
        exit(1);
    }
    return randoms[random_at++];
}

static uint8_t *get(const char *s, uint8_t *to, int n)
{
    unsigned v;
    for (int i = 0; i != n; ++i, s += 2) { sscanf(s, "%2x", &v); to[i] = (uint8_t)v; }
    return to;
}

static uint8_t theirs[0x300];
static const char *names[] = { "ninja", "yamo", "bruce", "room,player,idle", "rooms", "taken", "sparks", "runners", "gifts", "pace",
    "osc", "best", "falls", "score", "mover6", "mover8", "mover15", "mover17" };

static int compare(int pass)
{
    uint8_t t[64], mine[64];
    char *s = strtok(line, " \n");
    int bad = 0, n;

    s = strtok(0, " \n");
    for (int k = 0; k != 18; ++k) {
        s = strtok(0, " \n");
        n = (int)strlen(s) / 2;
        get(s, t, n);
        memset(mine, 0, sizeof mine);
        switch (k) {
        case 0: case 1: case 2: memcpy(mine, figure + k, 18); break;
        case 3: mine[0] = room; mine[1] = player; mine[2] = idle_lo; mine[3] = idle; break;
        case 4: memcpy(mine, rooms, 2); break;
        case 5: memcpy(mine, taken[0], 32); break;
        case 6: memcpy(mine, sparks, 18); break;
        case 7: memcpy(mine, runners, 15); break;
        case 8: mine[0] = gifts; break;
        case 9: mine[0] = pace; break;
        case 10: mine[0] = osc_wait; mine[1] = osc; break;
        case 11: memcpy(mine, best, 6); break;
        case 12: memcpy(mine, falls, 2); break;
        case 13: memcpy(mine, score, 12); break;
        case 14: memcpy(mine, movers, 6); break;
        case 15: memcpy(mine, movers + 1, 12); break;
        case 16: memcpy(mine, movers + 3, 48); break;
        case 17: memcpy(mine, movers + 11, 6); break;
        }
        for (int i = 0; i != n; ++i)
            if (t[i] != mine[i]) { printf("pass %d room %d: %s+%d is %02x, not %02x\n", pass, room, names[k], i, mine[i], t[i]); ++bad; }
    }
    for (int i = 0; i != 0x300; ++i)
        if (i != 11 && theirs[i] != area[i]) { printf("pass %d room %d: cell %d,%d is %02x, not %02x\n", pass, room, i & 31, i >> 5, area[i], theirs[i]); if (++bad > 20) break; }
    return bad;
}

/* `queue` has a bit for each interrupt that no pass has used yet. */
static int waits, enter, start, lost, wins, over;
static uint8_t queue;

static void warp(void)
{
    uint16_t p = word(O_ROOMS + 2 * start);

    rooms[0] = rooms[1] = (uint8_t)start;
    if (!start) return;
    figure[BRUCE].x = other_bruce.x = memory[p + 8];
    figure[BRUCE].y = other_bruce.y = memory[p + 9];
}

static int go(int pass)
{
    long at = ftell(log_file);
    int keep = number, r;

    random_n = random_at = 0;
    while (next() && line[0] == 'V') if (random_n != 8) randoms[random_n++] = (uint8_t)atoi(line + 2);
    fseek(log_file, at, SEEK_SET); number = keep;
    changed_n = 0;
    r = (int)(uintptr_t)rules_pass();
    if (random_at != random_n) { printf("pass %d: a random number less\n", pass); return 1; }
    if (r == PASS_FLASH) r = (int)(uintptr_t)room_leave();
    if (r == PASS_LOST) { ++lost; over = !life_lost(); r = PASS_ROOM; }
    if (r == PASS_WON) { ++wins; game_again(); warp(); r = PASS_ROOM; }
    enter = r == PASS_ROOM;
    return 0;
}

int main(int argc, char **argv)
{
    int mode = atoi(argv[4]), pass = 0, rooms_seen[20] = { 0 }, lamps = 0, states[3][23] = { { 0 } };
    FILE *f = fopen(argv[1], "rb");
    unsigned a, b;

    (void)argc;
    start = atoi(argv[3]);
    if (!f || fread(memory + 0x5B00, 1, 0xA500, f) != 0xA500) return 2;
    fclose(f);
    log_file = fopen(argv[2], "r");
    two_players = mode & 1; human_yamo = mode >> 1 & 1; sound_on = !(mode & 4);
    game_new();
    warp();
    while (!over && next()) {
        switch (line[0]) {
        case 'R':
            room_enter(); enter = queue = 0; ++rooms_seen[room];
            break;
        case 'A': {
            char *s = strtok(line, " \n");
            while ((s = strtok(0, " \n"))) if (sscanf(s, "%x:%x", &a, &b) == 2) theirs[a] = (uint8_t)b;
            break; }
        case 'W': {
            figure_t *f3 = figure + BRUCE;
            sscanf(line, "W %u %u", &a, &b);
            f3->wait = f3->state = 1; f3->sub = f3->dying = f3->harm = 0; f3->x = (uint8_t)a; f3->y = (uint8_t)b;
            falls[0] = '0'; falls[1] = '9'; ++lamps;
            break; }
        case 'P':
            if (enter) { printf("pass %d: the original did not change the room, from %d\n", pass, room); return 1; }
            if (compare(pass)) return 1;
            for (int i = 0; i != 3; ++i) ++states[i][figure[i].state];
            ++pass;
            if (!(queue & 1)) { waits = 1; break; }
            queue >>= 1;
            if (go(pass)) return 1;
            break;
        case 'T':
            rules_tick();
            sscanf(line, "T %u %u", &a, &b);
            input_a = (uint8_t)a; input_b = (uint8_t)b;
            if (!waits) { queue = (uint8_t)(queue << 1 | 1); break; }
            waits = 0;
            if (go(pass)) return 1;
            break;
        case 'S': if (!enter) { printf("%s", line); } break;
        }
    }
    printf("%s, %d passes, %d lost, %d won, %d warps, rooms", over ? "over" : "on", pass, lost, wins, lamps);
    for (int i = 0; i != 20; ++i) if (rooms_seen[i]) printf(" %d", i);
    printf("; states");
    for (int i = 0; i != 3; ++i) { printf(" %c", "NYB"[i]); for (int k = 0; k != 23; ++k) if (states[i][k]) printf(" %d", k); }
    printf("\n");
    return 0;
}
