/* The rules. docs/map.md has them in words, with the original's addresses. */
#include <stdint.h>
#include <string.h>
#include "rules/rules.h"
#include "rules/inside.h"

/* --- the original's tables --------------------------------------------------- */

#define O_ROOMS     0x6400      /* the address of each room */
#define O_COLOURS   0x6300
#define O_FIGURES   0xCB1C      /* the records of ninja and Yamo */
#define O_BRUCE     0xCCA5
#define O_SHAPES    18          /* in a record: a pointer to the shape of each state, every 4 bytes */
#define O_RIGHT     0xA000      /* the cells of the figures */
#define O_LEFT      0xA800
#define O_JUMP      0xD018      /* the height of each step of a jump */
#define P_FALL      0xC96B      /* points: six digits */
#define P_NINJA_KICK 0xC971
#define P_HIT       0xC977
#define P_LAMP      0xC97D
#define P_NINJA     0xC983
#define P_YAMO      0xC989
#define P_ROOM      0xC98F
#define P_WIZARD    0xC995

#define word(a) ((uint16_t)orig8(a) | (uint16_t)orig8((uint16_t)((a) + 1)) << 8)

/* --- the state that only the rules need ---------------------------------------- */

static uint8_t f_now;           /* the figure that moves: its number, */
static figure_t *f;             /* its record, */
static uint8_t w, h;            /* and the size of its shape in cells */
static uint16_t shape;          /* the cells of the shape */

static uint8_t pace;            /* counts the interrupts: the things in some rooms */
static uint8_t idle_lo, idle;   /* the time since the second player did a thing */
static uint8_t osc_wait, osc;   /* the streams: the time to the next step, and the speed */
static uint8_t streamed;        /* the streams moved in this pass */
static uint8_t quick;           /* the enemies come sooner, after the end of the game */
static uint8_t leave;
static uint8_t gifts;           /* the extra lives of room 14 */
#define T_ROOM0     0x00
#define T_ROOM4B    0x02
#define T_ROOM6A    0x04
#define T_ROOM6B    0x06
#define T_ROOM7     0x08
#define T_ROOM9     0x0A
#define T_ROOM10    0x0C
#define T_ROOM12    0x0E
#define T_ROOM13A   0x10
#define T_ROOM13B   0x12
#define T_ROOM14    0x14
#define T_ROOM5     0x16
#define T_LIGHT     0x18        /* the light by the first door, and the clock of the gate */
#define T_ROOM8     0x1A
#define T_BALL      0x1C        /* the wizard's fire, and the flash */
#define T_END       0x1E
#define T(n)        taken[0][n]

static uint8_t ball_x, ball_y, ball_dx;

#define M_ROOM6     0
#define M_ROOM8     1
#define M_ROOM15    3
#define M_ROOM17    11

static uint8_t read_once;

/* --- cells ------------------------------------------------------------------- */

static void cell_put(uint8_t x, uint8_t y, uint8_t c)
{
    uint16_t at = (uint16_t)y << 5 | x;

    area[at] = c;
    if (changed_n != CHANGED_MAX)
        changed[changed_n++] = at;
}

static void cell_back(uint8_t x, uint8_t y)
{
    cell_put(x, y, under[(uint16_t)y << 5 | x]);
}

static uint8_t *place(void)
{
    return area + (((uint16_t)(f->y & 31) << 5) + f->x);
}

static void size_get(void)
{
    uint16_t at = f_now == BRUCE ? O_BRUCE : O_FIGURES + (f_now ? 0xA2 : 0);

    shape = word((uint16_t)(at + O_SHAPES + ((uint16_t)f->state << 2)));
    w = orig8(shape++);
    h = orig8(shape++);
}

static void figure_is(uint8_t n)
{
    f_now = n;
    f = figure + n;
}

/* Something to stand on under it: 1. */
static uint8_t on_ground(void)
{
    uint8_t *p, n, c;

    size_get();
    p = place() + ((uint16_t)h << 5);
    for (n = w; n; --n) {
        c = *p++;
        if (c >= 0x40 || (c >= 0x18 && c < 0x20))
            return 1;
    }
    return 0;
}

/* Room over its head: 1. */
static uint8_t free_up(void)
{
    uint8_t *p, n;

    if (f->y < 3)
        return 0;
    size_get();
    p = place() - 32;
    for (n = w; n; --n)
        if (*p++ >= 0x40)
            return 0;
    return 1;
}

static uint8_t column_free(uint8_t *p)
{
    uint8_t n = h;

    if (f->sub)
        ++n;
    for (; n; --n, p += 32)
        if (*p >= 0x40)
            return 0;
    return 1;
}

/* Ninja and Yamo do not leave a room, and Bruce does. */
static uint8_t free_left(void)
{
    if (!f->x)
        return f_now == BRUCE;
    size_get();
    return column_free(place() - 1);
}

static uint8_t free_right(void)
{
    size_get();
    if ((uint8_t)(f->x + w) >= 32)
        return f_now == BRUCE;
    return column_free(place() + w);
}

static uint8_t free_ahead(void)
{
    return f->left & 1 ? free_left() : free_right();
}

/* The same for a blow, which moves nobody out of the room. */
static uint8_t thrown_left(void)
{
    return free_left() && f->x > 1;
}

static uint8_t thrown_right(void)
{
    return free_right() && (uint8_t)(f->x + w) < 32;
}

/* On a ladder: 1. ladder_n is then the number of its cells in the row. */
static uint8_t ladder_n;
static uint8_t on_ladder(void)
{
    uint8_t *p, rows, n, c;

    size_get();
    p = place();
    rows = h;
    if (f->sub)
        ++rows;
    for (; rows; --rows) {
        ladder_n = 0;
        for (n = w; n; --n) {
            c = *p++;
            if (c >= 0x18 && c < 0x20 && ++ladder_n == 2)
                return 1;
        }
        if (ladder_n == (uint8_t)(w - 1))
            return 1;
        p += 32 - w;
    }
    return 0;
}

/* --- score --------------------------------------------------------------------- */

static void life_add(void)
{
    uint8_t *p = falls;

    if (++p[1] >= '9' + 1) {
        p[1] = '0';
        ++p[0];
    }
    if (p[0] >= '9' + 1)
        p[0] = p[1] = '9';
    panel_new = 1;
}

/* Adds six digits of the original. A life comes with 40000, 70000, 130000 and so
 * on: when the first two digits change to d, u with u not 0 and d + u - 1 of 3, 6
 * or 9. Above 9 the sum wraps as the original's does. */
static void points(uint16_t from)
{
    uint8_t *s = score[player - 1], old0 = s[0], old1 = s[1], n, c, carry = 0;

    for (n = 6; n--;) {
        c = s[n] + orig8(from + n) - '0' + carry;
        carry = 0;
        if (c >= '9' + 1) {
            c -= 10;
            carry = 1;
        }
        s[n] = c;
    }
    for (n = 0; n != 6 && s[n] == best[n]; ++n)
        ;
    if (n != 6 && s[n] > best[n])
        for (; n != 6; ++n)
            best[n] = s[n];
    panel_new = 1;
    if ((s[0] == old0 && s[1] == old1) || !(s[1] & 15))
        return;
    c = ((s[1] & 15) - 1 + s[0]) & 15;
    if (c >= 10)
        c -= 9;
    if (0x0248 >> c & 1)                /* bits 3, 6 and 9 */
        life_add();
}

/* --- hits ------------------------------------------------------------------------ */

/* Does the shape cover a pixel of the cell? `c` is the code of the room's cell,
 * `s` that of the figure's. */
static uint8_t touches(uint8_t c, uint8_t s)
{
    uint16_t a = ((uint16_t)area[1] << 8 | area[0]) + ((uint16_t)c << 3) + f->sub;
    uint16_t b = (f->left & 1 ? O_LEFT : O_RIGHT) + ((uint16_t)s << 3);

    do
        if (orig8(a) & orig8(b))
            return 1;
    while (++b, ++a & 7);
    return 0;
}

/* A hit from the figure that moves, for one of the others. */
static void strike(uint8_t n, uint8_t harm)
{
    figure_t *t = figure + n;
    uint8_t d;

    if (n == f_now || t->dying || !t->state)
        return;
    d = f->y - t->y;
    if (d > 1)
        return;
    if (f->left & 1) {
        d = f->x - t->x;
        if (d > 1)
            return;
        t->left = 0;
    } else {
        d = t->x - f->x;
        if (d != 1 && d != 2)
            return;
        t->left = 1;
    }
    t->harm += harm;
    if (f_now != NINJA)
        t->harm += harm;
    t->state = S_STRUCK;
    t->wait = 1;
    if (sound_on)
        sound(SND_STRIKE);
    if (f_now == BRUCE)
        t->hit = harm;
    if (harm == 8)
        f->count = 3;
}

static void strike_all(uint8_t harm)
{
    strike(NINJA, harm);
    strike(YAMO, harm);
    strike(BRUCE, harm);
}

/* After a hit: 0 when it was the last one. */
static uint8_t survives(void)
{
    uint8_t hit = f->hit;

    f->hit = 0;
    if (f->harm >= 0x35 || (f_now == NINJA && f->harm >= 0x23)) {
        f->dying = 1;
        f->harm = 0;
        if (f_now != BRUCE && hit)
            points(f_now == NINJA ? P_NINJA : P_YAMO);
        return 0;
    }
    if (f_now != BRUCE && hit)
        points(hit == 8 ? P_NINJA_KICK : P_HIT);
    return 1;
}

/* --- lamps and what they open --------------------------------------------------- */

/* The list of a room: for each thing a byte with bit 7 and a bit for each player,
 * then x, y and the cell, for each of its cells. */
static uint16_t list_of(uint8_t n)
{
    return word((uint16_t)(word(O_ROOMS + (n << 1)) + 6));
}

/* The thing with a cell at (x, y) of room n is gone for this player. */
static void thing_take(uint8_t n, uint8_t x, uint8_t y)
{
    uint16_t p = list_of(n), group = p;
    uint8_t c;

    for (;; p += 3) {
        c = orig8(p);
        if (c == 0xFF)
            return;
        if (c & 0x80)
            group = p++;
        if (orig8(p) == x && orig8(p + 1) == y)
            break;
    }
    orig_set(group, orig8(group) & ~player);
    if (n != room)
        return;
    p = group + 1;
    do {
        cell_back(orig8(p), orig8(p + 1));
        p += 3;
    } while (!(orig8(p) & 0x80));
}

static void streams_down(void)
{
    osc_wait = 0x10;
    osc = 0xC8;
}

static void streams_up(void)
{
    osc_wait = 0x10;
    osc = 0x48;
}

/* What a lamp at (x, y) does, after it is gone. */
static void lamp_taken(uint8_t x, uint8_t y)
{
    uint8_t n;

    switch (room) {
    case 0: case 1: case 2:
        if (++T(T_ROOM0) == 0x15)
            thing_take(1, 0x0F, 0x17);
        break;
    case 4:
        if (y >= 0x10) {
            n = ++T(T_ROOM4B);
            if (n == 4)
                thing_take(4, 0, 0x12);
            else if (n == 2)
                thing_take(4, 0x12, 0x11);
        } else if (x >= 0x1B) {
            T(T_LIGHT) = 1;
            thing_take(2, 0x1F, 0x11);
        }
        break;
    case 5:
        if (++T(T_ROOM5) == 8)
            thing_take(5, 0, 3);
        break;
    case 6:
        if (y < 0x0F) {
            n = ++T(T_ROOM6A);
            if (n == 5)
                thing_take(6, 0x1B, 3);
            else if (n == 0x0A)
                thing_take(6, 0x1F, 9);
        } else if (++T(T_ROOM6B) >= 2) {
            movers[M_ROOM6].from = 0x1C;
            movers[M_ROOM6].to = 5;
            movers[M_ROOM6].left = 1;
            thing_take(7, 0x0B, 0x0B);
        }
        break;
    case 7:
        if (x < 6) {
            movers[M_ROOM6].from = 5;
            movers[M_ROOM6].to = 0x1C;
            movers[M_ROOM6].left = 0;
            thing_take(7, 0, 0x11);
        } else if (x < 0x15 && ++T(T_ROOM7) >= 2) {
            streams_down();
            thing_take(7, 0x14, 0x0B);
        }
        break;
    case 8:
        if (y < 6)
            streams_down();
        else if (y >= 0x11) {
            if (x >= 0x19)
                streams_up();
            else if (++T(T_ROOM8) == 2) {
                movers[M_ROOM8 + 1].x = movers[M_ROOM8].x;
                thing_take(7, 0x1F, 3);
            }
        }
        break;
    case 9:
        if (++T(T_ROOM9) >= 2)
            thing_take(9, 0x18, 0x17);
        break;
    case 10:
        if (++T(T_ROOM10) == 3)
            thing_take(10, 0x1F, 4);
        break;
    case 12:
        if (++T(T_ROOM12) == 3)
            thing_take(12, 0x1F, 0x0B);
        break;
    case 13:
        if (y < 0x10) {
            if (++T(T_ROOM13A) == 2)
                thing_take(13, 0x1F, 4);
        } else if (++T(T_ROOM13B) == 2)
            thing_take(13, 0x1F, 0x12);
        break;
    case 14:
        if (++T(T_ROOM14) == 2)
            thing_take(14, 0, 0x0B);
        break;
    case 18:
        points(P_WIZARD);
        flash = 1;
        break;
    }
}

/* A figure on the floor that sparks. */
static void spark_new(uint16_t at)
{
    spark_t *s = sparks;
    uint8_t n;

    if (room != 5 && room != 6 && (room < 10 || room > 14))
        return;
    for (n = 6; n; --n, ++s)
        if (!s->time) {
            s->time = 1;
            s->x = (uint8_t)at & 31;
            s->y = (uint8_t)(at >> 5);
            cell_put(s->x, s->y, 0x20);
            return;
        }
}

/* What the shape of a figure touches: codes below 0x10 kill, 0x10 to 0x16 are
 * lamps, 0x17 is a floor that sparks. */
static void touch_cells(void)
{
    uint8_t *p = place(), row, n, c;
    uint16_t s, at;

    size_get();
    s = shape;
    for (row = h; row; --row, p += 32 - w)
        for (n = w; n; --n, ++p, ++s) {
            c = *p;
            if (c >= 0x18)
                continue;
            at = (uint16_t)(p - area);
            if (c == 0x17)
                spark_new(at);
            else if (c < 0x10) {
                if (touches(c, orig8(s))) {
                    f->dying = 1;
                    f->kept = f->state;
                }
            } else if (f_now == BRUCE && touches(c, orig8(s))) {
                points(P_LAMP);
                if (sound_on)
                    sound(SND_LAMP);
                thing_take(room, (uint8_t)at & 31, (uint8_t)(at >> 5));
                lamp_taken((uint8_t)at & 31, (uint8_t)(at >> 5));
            }
        }
}

/* --- what a figure wants ----------------------------------------------------------- */

static uint8_t turn(void)
{
    f->left ^= 1;
    f->wait = 0x32;
    return 0;
}

static uint8_t go_on(void)
{
    return f->left & 1 ? IN_LEFT : IN_RIGHT;
}

/* Yamo and the ninja go after Bruce. */
static uint8_t follow(void)
{
    figure_t *t;
    uint8_t bx = figure[BRUCE].x, by = figure[BRUCE].y, x = f->x;

    if (f->state >= S_KICK && (f->state < S_DUCK || f->state >= S_PRAY))
        return 0;
    if (f->state >= S_KICK) {
        if (free_up()) {
            if (f->sub || !free_left() || !free_right() || by < f->y)
                return IN_UP;
            if (by != f->y)
                goto to_bruce;
        } else
            goto to_bruce;
    } else if (by != f->y) {
        if ((uint8_t)(by + 1) < f->y && f_now == YAMO) {
            uint8_t up;

            --f->y;
            up = on_ladder() && ladder_n == 2;
            ++f->y;
            if (up)
                return IN_UP;
        }
        if (!(random_now() & 3)) {
            t = figure + (f_now == NINJA ? YAMO : NINJA);
            if (t->y == f->y) {
                if ((uint8_t)(x - 2) == t->x) {
                    f->left = 1;
                    return IN_FIRE;
                }
                if ((uint8_t)(x + 2) == t->x) {
                    f->left = 0;
                    return IN_FIRE;
                }
            }
        }
        return free_ahead() ? go_on() : turn();
    }
    if ((uint8_t)(bx - 2) == x) {
        f->left = 0;
        return IN_FIRE;
    }
    if ((uint8_t)(bx - 4) == x)
        return IN_FIRE | IN_RIGHT;
    if ((uint8_t)(bx + 2) == x) {
        f->left = 1;
        return IN_FIRE;
    }
    if ((uint8_t)(bx + 4) == x)
        return IN_FIRE | IN_LEFT;
to_bruce:
    if (bx < x ? !(f->left & 1) : f->left & 1)
        return turn();
    return free_ahead() ? go_on() : 0;
}

static uint8_t wish(void)
{
    if (f_now == BRUCE)
        return input_a;
    if (human_yamo && f_now == YAMO) {
        if (idle < 6) {
            if (input_b)
                idle = 0;
            return input_b;
        }
        idle = 6;
    }
    return follow();
}

/* --- the states ----------------------------------------------------------------------- */

static void click(void)
{
    if (f_now == BRUCE && sound_on)
        sound(SND_CLICK);
}

static uint8_t no_ground(void)
{
    if (on_ladder())
        return S_CLIMB1;
    if (f_now != NINJA)
        f->left = 1;
    return S_FALL;
}

static uint8_t stand(void)
{
    uint8_t in = f->input;

    f->count = f->run = 0;
    if (f_now != NINJA && (in == (IN_UP | IN_RIGHT) || in == (IN_UP | IN_LEFT))) {
        f->left = in == (IN_UP | IN_LEFT);
        click();
        return S_WALK;
    }
    if (!on_ground())
        return no_ground();
    switch (in) {
    case IN_FIRE:
        if (!free_ahead())
            return S_STAND;
        if (f->left & 1)
            --f->x;
        return S_PUNCH;
    case IN_RIGHT:
        if (!(f->left & 1))
            return S_WALK;
        f->left = 0;
        return S_STAND;
    case IN_LEFT:
        if (f->left & 1)
            return S_WALK;
        f->left = 1;
        return S_STAND;
    case IN_UP:
        return S_DUCK;
    case IN_DOWN:
        if (f_now != BRUCE)
            return S_STAND;
        if (!free_right()) {
            if (!free_left())
                return S_STAND;
            --f->x;
        }
        f->y += 2;
        return S_LIE;
    }
    return S_STAND;
}

static uint8_t step_on(void)
{
    if (f->left & 1)
        --f->x;
    else
        ++f->x;
    click();
    return S_WALK2;
}

static uint8_t walk(void)
{
    uint8_t in = f->input, left = f->left & 1;

    f->count = 0;
    if (!on_ground())
        return no_ground();
    if (!(left ? free_left() : free_right()))
        return S_STAND;
    if (in == (left ? IN_LEFT : IN_RIGHT))
        return step_on();
    if (f_now == NINJA)
        return S_STAND;
    if (in == (IN_FIRE | (left ? IN_LEFT : IN_RIGHT))) {
        if (f->run < 2)
            return step_on();
        if (left)
            --f->x;
        return S_KICK;
    }
    if (in == (IN_UP | (left ? IN_LEFT : IN_RIGHT))) {
        if (!free_up())
            return step_on();
        if (left)
            --f->x;
        --f->y;
        f->sub = 7;
        return S_JUMP2;
    }
    return S_STAND;
}

static uint8_t walk_end(void)
{
    if (!on_ground())
        return on_ladder() ? S_CLIMB1 : S_FALL;
    ++f->run;
    return S_WALK;
}

static uint8_t kick(void)
{
    strike_all(8);
    return S_KICK2;
}

static uint8_t kick_on(void)
{
    if (++f->count < 4 && (f->left & 1 ? free_left() : free_right())) {
        if (f->left & 1)
            --f->x;
        else
            ++f->x;
        return S_KICK;
    }
    f->run = 0;
    return S_WALK;
}

static uint8_t lie_hurt(void)
{
    f->sub = 0;
    if (!on_ground())
        ++f->y;
    if (f->count == 2) {
        f->wait = 0x14;
        if (survives()) {
            --f->y;
            if (f_now != BRUCE)
                f->wait = 0x32;
            return S_STAND;
        }
        f->kept = S_DOWN;
        return S_DOWN;
    }
    f->wait = 3;
    if (f->left & 1) {
        if (thrown_right()) {
            ++f->x;
            return S_DOWN2;
        }
    } else if (thrown_left()) {
        --f->x;
        return S_DOWN2;
    }
    f->count = 2;
    return S_DOWN;
}

static uint8_t slide(void)
{
    ++f->count;
    f->wait = 3;
    return S_DOWN;
}

static uint8_t lie(void)
{
    if (f->input == IN_DOWN)
        return S_LIE;
    f->y -= 2;
    return S_STAND;
}

static uint8_t jump_height(void)
{
    ++f->count;
    return f->sub = orig8(O_JUMP + f->count);
}

static uint8_t jump(void)
{
    if (jump_height()) {
        if (f->left & 1) {
            if (free_left()) {
                --f->x;
                return S_JUMP2;
            }
        } else if (free_right())
            return S_JUMP2;
    }
    ++f->y;
    f->sub = 0;
    click();
    return S_WALK;
}

static uint8_t jump_on(void)
{
    jump_height();
    if (!(f->left & 1))
        ++f->x;
    return S_JUMP;
}

static uint8_t punch_end(void)
{
    f->wait = 0x0A;
    if (!(f->left & 1))
        return S_STAND;
    ++f->x;
    return S_STAND;
}

static uint8_t duck(void)
{
    f->wait = 6;
    return free_up() ? S_RISE : S_STAND;
}

static uint8_t rise(void)
{
    --f->y;
    f->sub = 7;
    f->left = 0;
    f->count = 0;
    return S_CLIMB;
}

static uint8_t hop(void)
{
    if (!jump_height()) {
        ++f->y;
        f->wait = 7;
        return S_STAND;
    }
    if (f->count == 3 && on_ladder()) {
        f->sub = 0;
        return S_CLIMB1;
    }
    return S_CLIMB;
}

static uint8_t climbed(uint8_t state)
{
    f->left = (f->left ^ 1) & 1;
    f->wait = 8;
    click();
    return state;
}

static uint8_t climb(uint8_t state)
{
    uint8_t s;

    if (!on_ladder()) {
        s = f->sub;
        f->sub = 0;
        if (s)
            ++f->y;
        return S_FALL;
    }
    switch (f->input) {
    case IN_UP:
        s = f->sub;
        if (s < 4) {
            if (!free_up()) {
                f->sub = 0;
                return climbed(state);
            }
            --f->y;
        }
        f->sub = (s - 4) & 6;
        return climbed(state);
    case IN_DOWN:
        size_get();
        if ((uint8_t)(f->y + h) < 0x17) {
            f->sub = (f->sub + 4) & 4;
            if (!f->sub)
                ++f->y;
        }
        return climbed(state);
    case IN_RIGHT:
        if (state == S_CLIMB2)
            ++f->x;
        else if (free_right())
            return climbed(S_CLIMB2);
        return climbed(S_CLIMB1);
    case IN_LEFT:
        if (state != S_CLIMB2 && free_left()) {
            --f->x;
            return climbed(S_CLIMB2);
        }
        return climbed(S_CLIMB1);
    }
    f->wait = 8;
    return state;
}

static uint8_t fall(void)
{
    if (f->sub) {
        f->sub = (f->sub + 2) & 6;
        if (!f->sub)
            ++f->y;
    } else if (!on_ground())
        f->sub = 2;
    else {
        if (f_now == BRUCE
            && ((figure[NINJA].x == f->x && figure[NINJA].y == f->y)
                || (figure[YAMO].x == f->x && figure[YAMO].y == f->y)))
            points(P_FALL);
        f->wait = 6;
        click();
        return S_STAND;
    }
    f->wait = 2;
    return S_FALL;
}

static uint8_t knocked(void)
{
    f->count = 0;
    f->wait = 3;
    if (f->left & 1) {
        if (!thrown_right())
            goto stop;
        /* its shape is wider now, and starts at the same place */
    } else {
        if (!thrown_left())
            goto stop;
        --f->x;
    }
    f->state = S_DOWN;
    if (!on_ground())
        ++f->y;
    f->sub = 0;
    return S_DOWN;
stop:
    survives();
    f->kept = S_STAND;
    return S_STAND;
}

static uint8_t struck(void)
{
    if (f->harm >= 0x0A)
        return knocked();
    f->wait = 0x0A;
    if (f->left & 1) {
        if (!thrown_right())
            return S_STAND;
        ++f->x;
    } else {
        if (!thrown_left())
            return S_STAND;
        --f->x;
    }
    return S_BACK;
}

static uint8_t struck_end(void)
{
    survives();
    f->kept = S_STAND;
    return S_STAND;
}

static uint8_t punch(void)
{
    strike_all(9);
    f->wait = 0x0F;
    return S_HIT;
}

static uint8_t act(void)
{
    switch (f->state) {
    case S_WALK:
        return walk();
    case S_WALK2:
        return walk_end();
    case S_KICK:
        return f_now == NINJA ? stand() : kick();
    case S_KICK2:
        return f_now == NINJA ? stand() : kick_on();
    case S_DOWN:
        return lie_hurt();
    case S_DOWN2:
        return slide();
    case S_LIE:
        return f_now == BRUCE ? lie() : stand();
    case S_JUMP:
        return jump();
    case S_JUMP2:
        return jump_on();
    case S_HIT:
        return punch_end();
    case S_DUCK:
        return f_now == NINJA ? stand() : f_now == YAMO ? rise() : duck();
    case S_CLIMB:
        return f_now == NINJA ? stand() : hop();
    case S_CLIMB1:
    case S_CLIMB2:
        return f_now == NINJA ? stand() : climb(f->state);
    case S_PRAY:
        return f_now == NINJA ? stand() : S_PRAY;
    case S_FALL:
        return fall();
    case S_RISE:
        return f_now == NINJA ? stand() : rise();
    case S_STRUCK:
        return struck();
    case S_BACK:
        return struck_end();
    case S_KNOCKED:
        return knocked();
    case S_PUNCH:
        return punch();
    }
    return stand();
}

/* An enemy that is not there comes in at the place where Bruce starts again. */
static void come_again(void)
{
    uint8_t *r;

    if (f_now == BRUCE)
        return;
    r = area + (figure[BRUCE].y >= 0x12 ? R_AGAIN : R_AGAIN_UP);
    if (r[2] & 0x80 || --f->back)
        return;
    f->left = r[2] & 1;
    f->y = r[1];
    f->x = r[0];
    f->wait = 1;
    f->state = S_STAND;
    f->sub = 0;
    f->dying = 0;
    if (f_now == YAMO)
        f->wait = 0x4B;
}

static void figure_step(uint8_t n)
{
    uint8_t x, y;

    figure_is(n);
    if (f->dying) {
        if (++f->dying == 2 && sound_on) {
            if (n == BRUCE) {
                f->dying = 0x4B;
                sound(SND_DEAD);
            }
            f->state = f->kept;
        } else
            f->state = f->dying & 2 ? S_NONE : f->kept;
        return;
    }
    if (--f->wait)
        return;
    f->wait = f->period;
    if (!f->state) {
        come_again();
        return;
    }
    f->input = wish();
    touch_cells();
    x = f->x;
    y = f->y;
    f->state = act();
    /* the part of the screen that the original restores */
    if (f->x < x)
        x = f->x;
    f->old_x = x < 0x1D ? x : 0x1C;
    if (f->y < y)
        y = f->y;
    if (y >= 0x14)
        y = 0x13;
    f->old_y = y < 2 ? 2 : y;
}

/* --- things in the rooms ------------------------------------------------------------- */

/* The streams go faster and slower, and turn. 1: they move in this pass. */
static uint8_t streams_go(void)
{
    uint8_t c, way;

    if (figure[BRUCE].dying || --osc_wait)
        return 0;
    c = osc & 0x3F;
    way = osc & 0xC0;
    osc_wait = (c >> 2) + 6;
    if (way & 0x40) {
        if (!--c)
            way &= 0x80;
        osc = way | c;
    } else if (++c & 0x40)
        osc = (osc | 0x7F) ^ 0x80;
    else
        osc = way | c;
    return 1;
}

/* A stream carries a figure that is in it. A fault of the original: on the way
 * up it carries only the first one that it finds. Returns 1 to look for more. */
static uint8_t stream_carry(stream_t *s, uint8_t n)
{
    figure_is(n);
    if (f->dying || !f->state)
        return 1;
    size_get();
    if ((uint8_t)(f->x + w - 1) < s->x || (uint8_t)(s->x + s->w - 1) < f->x
        || (uint8_t)(s->y + s->h - 1) < f->y || (uint8_t)(f->y + h - 1) < s->y)
        return 1;
    if (osc & 0x80) {
        if ((uint8_t)(f->y + h) >= 0x17)
            return 1;
        f->sub = (f->sub + 2) & 6;
        if (!f->sub)
            ++f->y;
        return 1;
    }
    if (f->y < 3)
        return 1;
    if (!free_up())
        return 0;
    f->sub = (f->sub - 2) & 6;
    if (f->sub == 6 && --f->y < 2) {
        f->y = 2;
        f->sub = 0;
    }
    return 0;
}

static void streams_step(void)
{
    uint8_t n;

    if (!streams_go())
        return;
    streamed = 1;
    flow = (flow + (osc & 0x80 ? 2 : 6)) & 7;
    for (n = 0; n != streams_n; ++n) {
        if (stream_carry(streams + n, NINJA) && stream_carry(streams + n, YAMO))
            stream_carry(streams + n, BRUCE);
    }
}

static void streams_find(void)
{
    const uint8_t *p = stream_room;

    streams_n = 0;
    for (; *p != 0xFF; p += 2 + (p[1] << 2))
        if (*p == room) {
            streams_n = p[1];
            memcpy(streams, p + 2, (uint8_t)(streams_n << 2));
        }
}

/* Two pictures for each cell: 6 and 7. */
static void mover_step(mover_t *m)
{
    uint8_t c = m->cell;

    if (c != (m->left & 1 ? 7 : 6)) {
        cell_back(m->x, m->y);
        if (m->left & 1) {
            if (m->to >= m->x)
                m->x = m->from;
            else
                --m->x;
        } else if (m->x >= m->to)
            m->x = m->from;
        else
            ++m->x;
    }
    m->cell = c == 7 ? 6 : 7;
    if (c != 6 && c != 7)
        m->cell = m->left & 1 ? 7 : 6;
    cell_put(m->x, m->y, m->cell);
}

/* The small flames that run along a floor. */
static void runners_step(void)
{
    uint8_t *r = area + 0x30, n;
    runner_t *t = runners;

    for (n = 3; n; --n, r += 4, ++t) {
        if (!*r)
            continue;
        if (t->wait) {
            --t->wait;
            continue;
        }
        if (t->count < 4)
            continue;
        t->count = 0;
        if (t->cell == 4) {
            t->cell = 5;
            cell_put(t->x, *r, 5);
            continue;
        }
        if (!t->cell)
            t->x = r[1];
        else {
            cell_back(t->x, *r);
            if (r[2] < ++t->x) {
                t->wait = r[3];
                t->cell = 0;
                continue;
            }
        }
        t->cell = 4;
        cell_put(t->x, *r, 4);
    }
}

/* The six cells of a flash over a floor. */
static void burst(spark_t *s, uint16_t from)
{
    uint8_t n, y = s->y - 1, x = s->x - 1;

    for (n = 0; n != 6; ++n) {
        if (n == 3) {
            ++y;
            x = s->x - 1;
        }
        cell_put(x++, y, orig8(from + n));
    }
}

static void sparks_step(void)
{
    spark_t *s = sparks;
    uint8_t n;

    for (n = 6; n; --n, ++s) {
        if (!s->time)
            continue;
        switch (++s->time) {
        case 0x14:
            cell_put(s->x, s->y, 8);
            break;
        case 0x32:
            cell_put(s->x, s->y, 0x20);
            break;
        case 0x37:
            cell_back(s->x, s->y);
            s->time = 0;
            break;
        case 0x19:
        case 0x28:
            burst(s, 0xDA51);
            break;
        case 0x1E:
            burst(s, 0xDA57);
            break;
        case 0x2D:
            burst(s, 0xDA5D);
            break;
        }
    }
}

static void light_step(uint8_t x)
{
    if (!T(T_LIGHT))
        return;
    T(T_LIGHT) = (T(T_LIGHT) + 1) | 1;
    cell_put(x, 0x0F, T(T_LIGHT) & 0x40 ? 0x79 : 0x53);
}

static void gate_step(void)
{
    uint8_t a, b, n;

    n = ++T(T_LIGHT);
    if (n == 0x40)
        a = 0x20;
    else if (n == 0xC0)
        a = 0x6C;
    else
        return;
    b = a ^ (0x20 ^ 0x6C);
    for (n = 8; n != 14; ++n)
        cell_put(n, 9, a);
    for (n = 16; n != 22; ++n)
        cell_put(n, 9, b);
}

static uint8_t paced(uint8_t n)
{
    if (pace < n)
        return 0;
    pace = 0;
    return 1;
}

static void gifts_step(void)
{
    uint8_t g = gifts;

    if (!g)
        return;
    if (g == 0xC0) {
        gifts = 0;
        life_lit = 0;
        return;
    }
    gifts &= ~0x40;
    if (!(g & 0x80))
        return;
    if (g & 0x40) {
        life_lit = 1;
        return;
    }
    if (figure[BRUCE].y < 0x11 || figure[BRUCE].x != 0x1A || !(g & 7))
        return;
    gifts = g - 1;
    life_add();
    life_lit = 0;
}

static void ball_step(void)
{
    uint8_t x;

    if (T(T_BALL)) {
        if (++T(T_BALL) < 0x1E)
            return;
        cell_back(ball_x, ball_y);
        if (ball_y >= 0x15) {
            T(T_BALL) = 0;
            return;
        }
        ++ball_y;
        ball_x += ball_dx;
        cell_put(ball_x, ball_y, 0);
        return;
    }
    ball_x = 0x10;
    ball_y = 8;
    x = figure[BRUCE].x;
    ball_dx = x < 0x0A ? 0xFF : x < 0x12 ? 0 : 1;
    T(T_BALL) = 1;
}

/* What each room does in a pass. Returns PASS_ON or PASS_WON. */
static uint8_t room_step(void)
{
    figure_t *b = figure + BRUCE;
    uint8_t n;

    switch (room) {
    case 0:
        light_step(5);
        break;
    case 2:
        light_step(0x1A);
        break;
    case 3: case 4: case 7:
        streams_step();
        runners_step();
        break;
    case 6:
        if (paced(3))
            mover_step(movers + M_ROOM6);
        sparks_step();
        runners_step();
        break;
    case 8:
        streams_step();
        if (paced(2))
            mover_step(movers + M_ROOM8 + (T(T_ROOM8) == 2));
        else
            runners_step();
        break;
    case 9:
        gate_step();
        break;
    case 10:
        sparks_step();
        runners_step();
        break;
    case 11:
        streams_step();
        sparks_step();
        if (b->x >= 8 && b->x < 0x1B && b->y == 0x0D && !b->sub)
            leave = 1;
        break;
    case 13:
        gifts |= 0xC0;
        /* fall through */
    case 5: case 12:
        sparks_step();
        break;
    case 14:
        gifts_step();
        sparks_step();
        break;
    case 15:
        if (paced(3))
            for (n = 0; n != 8; ++n)
                mover_step(movers + M_ROOM15 + n);
        break;
    case 17:
        if (paced(3))
            mover_step(movers + M_ROOM17);
        runners_step();
        break;
    case 18:
        ball_step();
        break;
    case 19:
        n = T(T_END)++;
        if (n == 3) {
            quick = 1;
            return PASS_WON;
        }
        input_a = input_b = 0;
        b->left = 0;
        b->wait = 1;
        b->state = S_PRAY;
        break;
    }
    return PASS_ON;
}

/* --- the interrupt and the pass --------------------------------------------------------- */

void *rules_tick(void)
{
    if (!++idle_lo)
        ++idle;
    ++pace;
    ++runners[0].count;
    ++runners[1].count;
    ++runners[2].count;
    return 0;
}

/* An enemy below the room dies, and a dead one goes away. */
static void enemy_end(uint8_t n)
{
    figure_is(n);
    size_get();
    if ((uint8_t)(f->y + h) >= 0x17 && f->sub >= 4 && !f->dying) {
        f->kept = f->state;
        f->dying = 0x5F;
    }
    if (f->dying >= DEAD) {
        f->state = S_NONE;
        f->dying = 0;
        f->back = 0x32;
    }
}

static uint8_t bruce_out(void)
{
    uint8_t y;

    figure_is(BRUCE);
    size_get();
    y = f->y;
    if (y < 3) {
        if (f->sub < 4)
            return 1;
        y = f->sub;
    }
    if ((uint8_t)(y + h) >= 0x18)
        return 1;
    if (f->left)
        return f->x >= 0x80;
    return (uint8_t)(f->x + w) >= 0x21;
}

void *rules_pass(void)
{
    uint8_t n;

    leave = 0;
    n = room_step();
    if (n != PASS_ON)
        return (void *)(uintptr_t)n;
    if (streamed)
        streamed = 0;
    else {
        figure_step(NINJA);
        figure_step(YAMO);
        figure_step(BRUCE);
        if (flash) {
            T(T_BALL) = 0xFF;
            return (void *)PASS_FLASH;
        }
    }
    if (figure[BRUCE].dying >= DEAD)
        return (void *)PASS_LOST;
    enemy_end(NINJA);
    enemy_end(YAMO);
    if (leave || bruce_out())
        return room_leave();
    return (void *)PASS_ON;
}

/* --- from room to room ------------------------------------------------------------------- */

/* The way out: the edges of the room are in three parts each. */
void *room_leave(void)
{
    uint8_t *r = area + 0x12, x = figure[BRUCE].x + 1, y = figure[BRUCE].y;

    flash = 0;
    if (area[0x0E] < x) {
        r += 3;
        if (area[0x0F] < x)
            r += 3;
    }
    if (area[0x10] < y) {
        r += 9;
        if (area[0x11] < y)
            r += 9;
    }
    if (*r == 0xFF)
        return (void *)PASS_LOST;
    rooms[player - 1] = r[0];
    figure[BRUCE].x = r[1];
    figure[BRUCE].y = r[2];
    return (void *)PASS_ROOM;
}

void *room_enter(void)
{
    uint16_t p;
    uint8_t *to, n, c, keep;
    figure_t *t;

    panel_new = 1;
    room = rooms[player - 1];
    p = word(O_ROOMS + (room << 1));
    for (n = 0; n != 0x40; ++n)
        area[n] = orig8(p + n);
    orig_set(p + 0x0B + player, 1);

    /* the cells: a count and a cell, or 0x80 and a count, and the cells */
    p += 0x40;
    to = area + CELLS;
    while ((n = orig8(p++)) != 0) {
        keep = n & 0x80;
        n &= 0x7F;
        c = orig8(p);
        do {
            *to++ = c;
            if (keep)
                c = orig8(++p);
        } while (--n);
        if (!keep)
            ++p;
    }
    memcpy(under, area, 0x300);
    for (p = 0; p != 0x100; ++p)
        area[0x300 + p] = orig8(O_COLOURS + p);

    /* what this player did not take yet */
    p = list_of(room);
    keep = 0;
    while ((c = orig8(p)) != 0xFF) {
        if (c & 0x80) {
            keep = c & player;
            c = orig8(++p);
        }
        if (keep)
            area[((uint16_t)orig8(p + 1) << 5) + c] = orig8(p + 2);
        p += 3;
    }

    for (n = 0, t = figure; n != 3; ++n, ++t)
        t->state = t->sub = t->harm = t->dying = t->hit = 0;
    figure[BRUCE].state = S_STAND;
    memset(runners, 0, sizeof runners);
    memset(sparks, 0, sizeof sparks);
    if (room && room != 19 && !area[0x0B + player])
        points(P_ROOM);
    figure[NINJA].back = figure[YAMO].back = quick ? 0x0A : 0x28;
    idle = idle_lo = 0;
    streams_up();
    streams_find();
    flow = 0;
    life_lit = 1;
    flash = 0;
    changed_n = 0;
    return 0;
}

static void swap(void *a, void *b, uint8_t n)
{
    uint8_t *p = a, *q = b, c;

    for (; n; --n) {
        c = *p;
        *p++ = *q;
        *q++ = c;
    }
}

/* One fall less. The next one is the other player's, when there are two. */
void *life_lost(void)
{
    uint8_t *r;
    figure_t *b = figure + BRUCE;

    if (falls[0] == '0' && falls[1] == '0')
        return 0;
    if (--falls[1] < '0') {
        falls[1] = '9';
        --falls[0];
    }
    panel_new = 1;
    r = area + (b->y >= 0x12 ? R_AGAIN : R_AGAIN_UP);
    b->x = r[0];
    b->y = r[1];
    b->left = r[2] & 1;
    b->state = S_NONE;
    if (two_players) {
        player = player == 1 ? 2 : 1;
        swap(b, &other_bruce, sizeof other_bruce);
        swap(taken[0], taken[1], sizeof taken[0]);
    }
    return (void *)1;
}

/* All things are back in all rooms. The score and the falls stay. */
void *game_again(void)
{
    uint8_t n;
    uint16_t p, q;

    idle = idle_lo = 0;
    figure[BRUCE].x = 4;
    figure[BRUCE].y = 6;
    other_bruce = figure[BRUCE];
    memset(taken, 0, sizeof taken);
    for (n = 0; n != 20; ++n) {
        p = word(O_ROOMS + (n << 1));
        orig_set(p + 0x0C, 0);
        orig_set(p + 0x0D, 0);
        for (q = list_of(n); orig8(q) != 0xFF; q += 3)
            if (orig8(q) & 0x80) {
                orig_set(q, orig8(q) | 3);
                ++q;
            }
    }
    rooms[0] = rooms[1] = 0;
    return 0;
}

/* The records as the original has them at its start. */
static void records_read(void)
{
    uint8_t n, i, k = 0;

    for (n = 0; n != 3; ++n)
        for (i = 0; i != sizeof(figure_t); ++i)
            ((uint8_t *)(figure + n))[i] = orig8((n == BRUCE ? O_BRUCE : O_FIGURES + (n ? 0xA2 : 0)) + i);
    for (n = 0; n != 4; ++n)
        for (i = 0; i != mover_n[n]; ++i, ++k)
            for (uint8_t j = 0; j != 6; ++j)
                ((uint8_t *)(movers + k))[j] = orig8(mover_at[n] + 6 * i + j);
    memset(best, '0', sizeof best);
}

void *game_new(void)
{
    if (!read_once) {
        read_once = 1;
        records_read();
    }
    player = 1;
    memset(score, '0', sizeof score);
    falls[0] = '0';
    falls[1] = two_players ? '9' : '4';
    gifts = 5;
    return game_again();
}
