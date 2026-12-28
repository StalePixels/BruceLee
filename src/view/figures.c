/* The three figures: hardware sprites with 16 colours each.
 *
 * The rules move a figure by whole cells. Here it goes to the new place over the
 * passes until its next step. The original has its half steps inside the pictures:
 * in some states the body is 4 pixels further on. `place` is that of the body, so
 * these pictures move as evenly as the others.
 *
 * A figure is at most 24 x 24 pixels, so 4 sprites. It has 8 patterns: 4 that show,
 * and 4 for the next picture. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "sprite/sprite.h"
#include "view/inside.h"

#define O_SHAPES(n)  ((n) == BRUCE ? 0xCCA5 + 18 : (n) ? 0xCBBE + 18 : 0xCB1C + 18)
#define NONE         0xFFFF
#define SPRITES      12

typedef struct {
    uint16_t shape;             /* the original's address of the cells on the sprites, or NONE */
    uint8_t left;
    uint8_t set;                /* the patterns that show: 0 or 1 */
    uint8_t height;
    int16_t x, y;               /* the place of the body, in 1/16 of a pixel */
    int16_t to_x, to_y;
    int16_t step_x, step_y;
    uint8_t steps;
    uint8_t new;                /* no way from the old place */
} seen_t;
static seen_t seen_room[3];
static seen_t *seen_all = seen_room;

BANK_ARRAY(uint8_t, tiles, 512);
BANK_ARRAY(uint8_t, sprites, 5 * SPRITES);

/* The states with the body 4 pixels further on. */
static uint8_t half_step(uint8_t state)
{
    return state == S_WALK || state == S_KICK2 || state == S_DOWN2 || state == S_JUMP2 || state == S_CLIMB2 ? 4 : 0;
}

void figures_start(void)
{
    palette_put(0x20, 0, 48, P_SPRITES);
    sp_spr_transparency_set(3);
    sp_spr_clip_set(0, 255, 16, 191);
    /* The sprite with the lowest number is on top. */
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU | 0x40);
    figures_new();
}

void figures_new(void)
{
    uint8_t n;

    for (n = 0; n != 3; ++n) {
        seen_all[n].shape = NONE;
        seen_all[n].new = 1;
    }
    view_next();
}

/* The cells of a shape to the four patterns that do not show. */
static void shape_load(uint8_t n, seen_t *s, uint16_t shape, uint8_t w, uint8_t h)
{
    uint8_t cx, cy, k, c;
    uint8_t *to;
    const uint8_t *from;

    memset(tiles, 0x33, 512);
    for (cy = 0; cy != h; ++cy)
        for (cx = 0; cx != w; ++cx) {
            c = orig8(shape++);
            ZXN_WRITE_MMU2(PAGE_FIGURES + s->left);
            from = SP_PTR(WIN2 + ((uint16_t)c << 5));
            to = tiles + ((uint16_t)((cy & 2) | cx >> 1) << 7) + ((cy & 1) << 6) + ((cx & 1) << 2);
            for (k = 8; k; --k, to += 4) {
                *to++ = *from++;
                *to++ = *from++;
                *to++ = *from++;
                *to++ = *from++;
            }
        }
    s->set ^= 1;
    sp_spr_4bpp_pattern_upload((n << 3) + (s->set << 2), 4, tiles);
}

static void figure_next(uint8_t n)
{
    figure_t *f = figure + n;
    seen_t *s = seen_all + n;
    uint8_t *b = sprites + (uint16_t)(2 - n) * 20;      /* Bruce is on top */
    uint8_t w, h, k, k4, left = f->left & 1;
    uint16_t shape, at;
    int16_t x, y, d;

    if (!f->state) {
        for (k = 0; k != 4; ++k, b += 5)
            b[3] = 0x40;
        if (!f->dying)
            s->new = 1;
        return;
    }
    shape = orig16(O_SHAPES(n) + ((uint16_t)f->state << 2));
    w = orig8(shape);
    h = orig8(shape + 1);
    shape += 2;
    if (shape != s->shape || left != s->left) {
        s->shape = shape;
        s->left = left;
        shape_load(n, s, shape, w, h);
    }

    k = half_step(f->state);
    d = left ? (int16_t)(w << 3) - 16 - k : k;          /* the body in the picture */
    x = (((int16_t)f->x << 3) + d) << 4;
    y = (((int16_t)f->y << 3) + f->sub) << 4;
    if (h != s->height) {
        s->height = h;
        s->y = s->to_y = y;
        s->step_y = 0;
    }
    if (s->new) {
        s->new = 0;
        s->x = s->to_x = x;
        s->y = s->to_y = y;
        s->steps = 0;
    } else if (x != s->to_x || y != s->to_y) {
        s->to_x = x;
        s->to_y = y;
        x -= s->x;
        y -= s->y;
        if (x > 320 || x < -320 || y > 320 || y < -320) {
            s->x = s->to_x;
            s->y = s->to_y;
            s->steps = 0;
        } else {
            k = f->wait < f->period ? f->wait : f->period;
            if (!k)
                k = 1;
            s->steps = k;
            s->step_x = x / k;
            s->step_y = y / k;
        }
    }
    if (s->steps) {
        if (!--s->steps) {
            s->x = s->to_x;
            s->y = s->to_y;
        } else {
            s->x += s->step_x;
            s->y += s->step_y;
        }
    }

    x = (s->x >> 4) - d + 32;
    y = (s->y >> 4) + 32;
    for (k = 0; k != 4; ++k, b += 5) {
        if ((k & 1 && w < 3) || (k & 2 && h < 3)) {
            b[3] = 0x40;
            continue;
        }
        at = x + (k & 1 ? 16 : 0);
        b[0] = (uint8_t)at;
        b[1] = (uint8_t)(y + (k & 2 ? 16 : 0));
        b[2] = n << 4 | (at >> 8 & 1);
        k4 = (n << 3) + (s->set << 2) + k;
        b[3] = 0xC0 | k4 >> 1;
        b[4] = 0x80 | (k4 & 1) << 6;
    }
}

void *view_next(void)
{
    figure_next(NINJA);
    figure_next(YAMO);
    figure_next(BRUCE);
    return 0;
}

void *view_hide(void)
{
    uint8_t n;

    for (n = 0; n != SPRITES; ++n)
        sprites[n * 5 + 3] = 0x40;
    figures_send();
    return 0;
}

void figures_send(void)
{
    const uint8_t *p = sprites;
    uint8_t n;

    IO_SPRITE_SLOT = 0;
    for (n = 5 * SPRITES; n; --n)
        IO_SPRITE_ATTRIBUTE = *p++;
}
