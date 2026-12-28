/* Letters, the line with the scores, and the pages of the menu. The texts are the
 * original's, in the player's file. The letters are those of the ROM, as there. */
#include <stdint.h>
#include <arch/zxn.h>

#include "view/inside.h"

#define T_FIRST   0xE24F                /* the texts of the menu start here */
#define TEXTS(a)  (T_FIRST + ((a) - 0xFB00))
#define T_PANEL   0xE48C                /* the line with the scores */

/* A letter has its first pixel at (x, y). Row 0 is the lightest. `solid` puts it on
 * black, without its last row, which only small letters use. Otherwise it has a shadow. It uses windows 0 and 3. */
void letter_put(uint8_t c, uint8_t x, uint8_t y, uint8_t colour, uint8_t solid)
{
    const uint8_t *g = SP_PTR(WIN3 + P_FONT + ((uint16_t)(c - 32) << 3));
    uint8_t *to;
    uint8_t row, bits, shade, n;

    for (row = 0; row != (solid ? 7 : 8); ++row, ++y) {
        ZXN_WRITE_MMU3(PAGE_DATA);
        ZXN_WRITE_MMU0(draw_page + (y >> 5));
        bits = *g++;
        to = SP_PTR((uint16_t)(y & 31) << 8 | x);
        shade = colour + 7 - (row >> 1);
        for (n = 8; n; --n, ++to, bits <<= 1) {
            if (bits & 0x80) {
                *to = shade;
                if (!solid && (uint8_t)(y & 31) != 31)
                    to[257] = C_STEEL;
            } else if (solid)
                *to = C_STEEL;
        }
    }
}

void text_put(uint16_t from, uint8_t n, uint16_t at, uint8_t colour)
{
    uint8_t c;

    for (; n; --n, ++from, ++at) {
        c = orig8(from);
        if (c != 32)
            letter_put(c, (uint8_t)at << 3, (uint8_t)(at >> 5) << 3, colour, 0);
    }
}

/* The characters of the line that is on the screen. */
BANK_ARRAY(uint8_t, panel_now, 32);

static void panel_put(uint8_t c, uint8_t n, uint8_t colour)
{
    if (panel_now[n] == c)
        return;
    panel_now[n] = c;
    letter_put(c, n << 3, 0, colour, 1);
}

static void digits(const uint8_t *p, uint8_t n, uint8_t at)
{
    for (; n; --n)
        panel_put(*p++, at++, C_TEXT);
}

/* The player, the score, the best score and the falls: our digits between the
 * original's words. `all`: the screen is new. */
void panel_draw(uint8_t all)
{
    uint8_t n;

    if (all) {
        for (n = 0; n != 32; ++n)
            panel_now[n] = 0;
        for (n = 1; n != 30; ++n)
            if ((n < 4 || n >= 10) && (n < 16 || n >= 22))
                panel_put(orig8(T_PANEL + n), n, C_STEEL);
    }
    panel_put('0' + player, 0, C_STEEL);
    digits(score[player - 1], 6, 4);
    digits(best, 6, 16);
    digits(falls, 2, 30);
}

void *view_message(void *address)
{
    uint8_t n;

    for (n = 0; n != 32; ++n)
        letter_put(address ? orig8((uint16_t)address + n) : 32, n << 3, 7, C_TEXT, 1);
    return 0;
}

/* --- the pages ------------------------------------------------------------------- */

void *page_open(void);
void *page_show(void);

/* A picture of the title, in cells: w across and h down. */
static void picture_put(uint16_t mask, uint8_t w, uint8_t h, uint16_t at)
{
    uint8_t x;

    for (; h; --h, at += 32 - w)
        for (x = w; x; --x, ++at, mask += 64) {
            ZXN_WRITE_MMU0(draw_page + (uint8_t)(at >> 7));
            ZXN_WRITE_MMU2(PAGE_TITLES);
            put_to = SP_PTR(((at >> 5) & 3) << 11 | (at & 31) << 3);
            put_from = SP_PTR(WIN2 + mask);
            put_rows = 8;
            rows_over();
        }
}

static void heading(void)
{
    page_open();
    picture_put(0, 18, 3, 3 * 32 + 7);
    text_put(TEXTS(0xFB00), 0x12, 0x27, C_TEXT);
}

void *title_page(void)
{
    heading();
    text_put(TEXTS(0xFC17), 0x12, 0xE7, C_STEEL);
    text_put(TEXTS(0xFC29), 0x36, 0x107, C_STEEL);
    text_put(TEXTS(0xFC5F), 0x10, 0x168, C_TEXT);
    text_put(TEXTS(0xFC6F), 0x1E, 0x1A1, C_STEEL);
    text_put(TEXTS(0xFC8D), 0x1E, 0x1E1, C_TEXT);
    text_put(TEXTS(0xFCAB), 0x32, 0x2A4, C_STEEL);
    picture_put(18 * 3 * 64, 8, 3, 17 * 32 + 12);
    page_show();
    return 0;
}

/* The two parts of a line of the menu: from column 7, and from column 19. */
static void parts(uint16_t from, uint16_t at, uint8_t which)
{
    text_put(from + 5, 8, at + 5, which == 0 ? C_TEXT : C_STEEL);
    text_put(from + 17, (at == 0xE2 ? 9 : at == 0x122 ? 8 : 11), at + 17, which == 1 ? C_TEXT : C_STEEL);
}

static void control_lines(uint8_t n, uint16_t at)
{
    uint8_t which = control[n];
    uint16_t from = TEXTS(0xFB45);

    parts(from, at, which);
    /* the second line of the same text is 32 characters later */
    parts(from + 32, at + 32, which - 2);
}

void *menu_line(uint8_t n)
{
    switch (n) {
    case 0:
        parts(TEXTS(0xFB12), 0xE2, two_players);
        break;
    case 1:
        parts(TEXTS(0xFB2C), 0x122, human_yamo);
        control_lines(1, 0x1C2);
        text_put(TEXTS(0xFC14), 3, 0x1C2, human_yamo ? C_TEXT : C_STEEL);
        break;
    case 2:
        control_lines(0, 0x162);
        break;
    case 3:
        control_lines(1, 0x1C2);
        break;
    }
    return 0;
}

void *menu_page(void)
{
    uint8_t n;

    heading();
    text_put(TEXTS(0xFB12), 1, 0xE2, C_TEXT);
    text_put(TEXTS(0xFB2C), 1, 0x122, C_TEXT);
    text_put(TEXTS(0xFB45), 3, 0x162, C_TEXT);
    for (n = 0; n != 4; ++n)
        menu_line(n);
    text_put(TEXTS(0xFB81), 0x13, 0x226, C_TEXT);
    text_put(TEXTS(0xFB94), 0x80, 0x280, C_STEEL);
    page_show();
    return 0;
}
