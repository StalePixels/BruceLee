/* Layer 2: the backdrop, the cells of the room before it, and what changes. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <compress/zx7.h>

#include "dma/dma.h"
#include "view/inside.h"

uint8_t draw_page = SCREEN_B, shown_page = SCREEN_A;
static uint8_t flow_now;                /* how far the streams on the screen are */
static uint8_t flow_wait;
static uint8_t lit_now;
static uint8_t clock, pulse;
static uint8_t flash_step;

/* The colours that move, from the palette in PAGE_DATA. */
#define MOVING 32
BANK_ARRAY(uint8_t, moving, 2 * MOVING);
BANK_ARRAY(uint8_t, glows, 16);
BANK_ARRAY(uint8_t, sky, 64);

#define EDIT_LAYER2  0x10               /* NextReg 0x43: the first palette of Layer 2 */

/* --- colours ----------------------------------------------------------------- */

void palette_put(uint8_t select, uint8_t first, uint8_t n, uint16_t from)
{
    const uint8_t *p = SP_PTR(WIN3 + from);

    ZXN_WRITE_MMU3(PAGE_DATA);
    ZXN_WRITE_REG(REG_PALETTE_CONTROL, select);
    ZXN_WRITE_REG(REG_PALETTE_INDEX, first);
    do {
        ZXN_WRITE_REG(REG_PALETTE_VALUE_16, *p++);
        ZXN_WRITE_REG(REG_PALETTE_VALUE_16, *p++);
    } while (--n);
    ZXN_WRITE_REG(REG_PALETTE_CONTROL, EDIT_LAYER2);
}

/* Eight colours from `p`, the first of them being number `turn`. */
static void turn_put(uint8_t first, const uint8_t *p, uint8_t turn)
{
    uint8_t n, k = (turn & 7) << 1;

    ZXN_WRITE_REG(REG_PALETTE_INDEX, first);
    for (n = 8; n; --n) {
        ZXN_WRITE_REG(REG_PALETTE_VALUE_16, p[k]);
        ZXN_WRITE_REG(REG_PALETTE_VALUE_16, p[k + 1]);
        k = (k + 2) & 15;
    }
}

/* Lamps, streams, sparks and gold: one of them in a frame. */
static void colours_move(void)
{
    uint8_t n, k;

    switch (++clock & 3) {
    case 0:
        turn_put(C_STREAM, moving, clock >> 2);
        break;
    case 1:
        turn_put(C_SPARK, moving + 16, clock >> 2);
        break;
    case 2:
        turn_put(C_HOARD, moving + 32, clock >> 3);
        break;
    default:
        /* the lamps go between dark and light */
        pulse = (pulse + 1) & 31;
        n = pulse < 16 ? pulse >> 2 : (31 - pulse) >> 2;
        ZXN_WRITE_REG(REG_PALETTE_INDEX, C_GLOW);
        for (k = 0; k != 8; ++k) {
            uint8_t i = k + n > 8 ? 14 : k + n ? (k + n - 1) << 1 : 0;

            ZXN_WRITE_REG(REG_PALETTE_VALUE_16, glows[i]);
            ZXN_WRITE_REG(REG_PALETTE_VALUE_16, glows[i + 1]);
        }
    }
}

/* --- screens ------------------------------------------------------------------ */

void backdrop_load(uint8_t n)
{
    uint8_t k, page;
    uint16_t from = P_PLACES + 18 * (uint16_t)n;
    const uint8_t *p;

    for (k = 0; k != 6; ++k, from += 3) {
        ZXN_WRITE_MMU3(PAGE_DATA);
        p = SP_PTR(WIN3 + from);
        page = PAGE_DATA + p[0];
        p = SP_PTR(WIN2 + ((uint16_t)p[2] << 8 | p[1]));
        ZXN_WRITE_MMU2(page);
        ZXN_WRITE_MMU3(page + 1);
        ZXN_WRITE_MMU1(PAGE_BACK + k);
        dzx7_standard(p, SP_PTR(WIN1));
    }
}

void backdrop_copy(void)
{
    uint8_t k;

    for (k = 0; k != 6; ++k) {
        ZXN_WRITE_MMU2(draw_page + k);
        ZXN_WRITE_MMU1(PAGE_BACK + k);
        sp_dma_copy(SP_PTR(WIN1), SP_PTR(WIN2), 0x2000);
    }
}

void screens_swap(uint8_t n)
{
    uint8_t t = draw_page;

    draw_page = shown_page;
    shown_page = t;
    tick_wait();
    ZXN_WRITE_REG(REG_LAYER_2_RAM_BANK, shown_page >> 1);
    palette_put(EDIT_LAYER2, 128, 64, P_ROOMS + 128 * (uint16_t)n);
}

/* --- cells ---------------------------------------------------------------------- */

/* A cell of the room on the screen that is drawn on. With `back` the backdrop
 * comes first. It uses windows 0 to 2. */
void *cell_draw(uint16_t at, uint8_t code, uint8_t back)
{
    uint8_t row = (uint8_t)(at >> 5), page = row >> 2, n, v;
    uint8_t *q;

    ZXN_WRITE_MMU0(draw_page + page);
    put_to = SP_PTR((uint16_t)(row & 3) << 11 | (at & 31) << 3);
    if (back) {
        ZXN_WRITE_MMU1(PAGE_BACK + page);
        rows_back();
    }
    if (room == 18 && !code)
        code = 0xD5;                    /* the wizard's fire */
    if (code == 0x20)
        return 0;
    ZXN_WRITE_MMU2(PAGE_CELLS + (code >> 7));
    put_from = SP_PTR(WIN2 + ((uint16_t)(code & 127) << 6));
    put_rows = 8;
    if (code == 0x25 || code == 0x7A || code == 0x7B || (code >= 0x80 && code < 0x8A)) {
        /* the sky gets lighter to the ground, and is dark in the last room */
        q = sky;
        for (n = 0; n != 64; ++n) {
            v = put_from[n];
            if (v == C_SKY)
                v = row < 8 ? C_SKY + ((row - 2) << 1) + (n >> 5) : C_DIM + 1;
            *q++ = v;
        }
        put_from = sky;
    }
    rows_over();
    return 0;
}

static uint8_t code_at(uint16_t at)
{
    uint8_t c = area[at];

    /* the extra lives of room 14 */
    if (room == 14 && !life_lit && c >= 0x71 && c < 0x75 && at >= 18 * 32)
        return 0x20;
    return c;
}

/* The cells of the streams, turned by flow_now rows. A step of the streams has some
 * frames of time, so each frame draws a part: stream_n and stream_y say where it is. */
#define STREAM_PART 44
static uint8_t stream_n, stream_y;

static void streams_draw(void)
{
    uint8_t left = STREAM_PART, x, y, c, up = (8 - flow_now) << 3;
    stream_t *s = streams + stream_n;
    const uint8_t *cell = area, *p;

    ZXN_WRITE_MMU2(PAGE_CELLS);         /* both cells are in the first half */
    while (stream_n != streams_n) {
        y = s->y + stream_y;
        ZXN_WRITE_MMU0(draw_page + (y >> 2));
        put_to = SP_PTR((uint16_t)(y & 3) << 11 | s->x << 3);
        cell = area + ((uint16_t)y << 5) + s->x;
        for (x = s->w; x; --x, put_to += 8) {
            c = *cell++;
            if (c != 0x1A && c != 0x1B)
                continue;
            p = SP_PTR(WIN2 + ((uint16_t)c << 6));
            put_rows = 8 - flow_now;
            put_from = p;
            if (flow_now) {
                put_to += (uint16_t)flow_now << 8;
                rows_copy();
                put_to -= (uint16_t)flow_now << 8;
                put_from = p + up;
                put_rows = flow_now;
            }
            rows_copy();
        }
        if (++stream_y == s->h) {
            stream_y = 0;
            ++stream_n;
            ++s;
        }
        if (left <= 4)                  /* no stream is wider */
            return;
        left -= s->w;
    }
}

/* --- for the main loop -------------------------------------------------------------- */

void *view_start(void)
{
    ZXN_WRITE_MMU3(PAGE_DATA);
    memcpy(moving, SP_PTR(WIN3 + P_ALL + 2 * C_STREAM), 16);
    memcpy(moving + 16, SP_PTR(WIN3 + P_ALL + 2 * C_SPARK), 16);
    memcpy(moving + 32, SP_PTR(WIN3 + P_ALL + 2 * C_HOARD), 16);
    memcpy(glows, SP_PTR(WIN3 + P_ALL + 2 * C_GLOW), 16);
    figures_start();
    return 0;
}

/* The colours that all scenes have. */
static uint8_t common_done;
static void common_colours(void)
{
    if (common_done)
        return;
    common_done = 1;
    palette_put(EDIT_LAYER2, 0, 128, P_ALL);
    palette_put(EDIT_LAYER2, 192, 35, P_ALL + 384);
    ZXN_WRITE_REG(REG_GLOBAL_TRANSPARENCY_COLOR, 0xE3);
    layer2_on(1);
}

/* A page of the menu: the backdrop is on the hidden screen, and goes on. */
void *page_open(void)
{
    view_hide();
    room = 255;
    streams_n = 0;
    changed_n = 0;
    panel_new = 0;
    backdrop_load(20);
    backdrop_copy();
    return 0;
}

void *page_show(void)
{
    if (!common_done) {
        /* from the colours of the loading screen to ours: dark in between */
        layer2_on(0);
        common_colours();
    }
    screens_swap(20);
    draw_page = shown_page;             /* from now on on the screen that shows */
    return 0;
}

void *view_room(void)
{
    uint16_t at;
    uint8_t c, old = shown_page;

    view_hide();
    draw_page = shown_page == SCREEN_A ? SCREEN_B : SCREEN_A;
    backdrop_load(room);
    backdrop_copy();
    for (at = 64; at != 0x300; ++at) {
        c = code_at(at);
        if (c != 0x20)
            cell_draw(at, c, 0);
    }
    flow_now = 0;
    stream_n = streams_n;
    lit_now = life_lit;
    changed_n = 0;
    panel_draw(1);
    panel_new = 0;
    shown_page = old;
    screens_swap(room);
    draw_page = shown_page;
    figures_new();
    return 0;
}

void *view_show(void)
{
    uint8_t n, d;
    uint16_t at;

    figures_send();
    colours_move();
    for (n = 0; n != changed_n; ++n) {
        at = changed[n];
        cell_draw(at, code_at(at), 1);
    }
    changed_n = 0;
    if (streams_n && room != 255) {
        if (flow_wait)
            --flow_wait;
        if (stream_n != streams_n)
            streams_draw();
        else if (!flow_wait && flow_now != flow) {
            /* half of a step of the original at a time */
            d = (flow - flow_now) & 7;
            flow_now = (flow_now + (d < 5 ? 1 : 7)) & 7;
            flow_wait = 3;
            stream_n = stream_y = 0;
            streams_draw();
        }
    }
    if (room == 14 && lit_now != life_lit) {
        lit_now = life_lit;
        for (at = 18 * 32 + 29; at < 23 * 32; at += 32) {
            cell_draw(at, code_at(at), 1);
            cell_draw(at + 1, code_at(at + 1), 1);
        }
    }
    if (panel_new) {
        panel_new = 0;
        panel_draw(0);
    }
    return 0;
}

/* The end of the wizard: its cells go white and come back. */
void *view_flash(void)
{
    uint8_t x, y, n;
    uint8_t *q;
    uint16_t at;

    flash_step ^= 1;
    for (y = 3; y != 11; ++y)
        for (x = 11; x != 21; ++x) {
            at = (uint16_t)y << 5 | x;
            if (area[at] == 0x20)
                continue;
            cell_draw(at, area[at], 1);
            if (!flash_step)
                continue;
            q = put_to;
            for (n = 0; n != 64; ++n) {
                if (*q < 128)
                    *q ^= 7;            /* light and dark of each material change places */
                ++q;
                if ((n & 7) == 7)
                    q += 248;
            }
        }
    return 0;
}
