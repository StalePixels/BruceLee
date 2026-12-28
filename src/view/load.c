/* What the game needs in RAM: the original's memory, and our pictures. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "file/file.h"
#include "view/inside.h"

#define ROM_LETTERS 0x3D00
#define BLOCK_FIRST 0x60D8              /* the address of the tape's block in the original */

/* A byte of the block, while it is in PAGE_BLOCK on. */
static uint8_t block_page;
static uint8_t block8(uint16_t a)
{
    uint8_t page;

    a -= BLOCK_FIRST;
    page = PAGE_BLOCK + (uint8_t)(a >> 13);
    if (page != block_page) {
        block_page = page;
        ZXN_WRITE_MMU2(page);
    }
    return *SP_PTR(WIN2 + (a & 0x1FFF));
}

static uint16_t block16(uint16_t a)
{
    uint8_t low = block8(a);

    return (uint16_t)block8(a + 1) << 8 | low;
}

static uint8_t *out_at;
static uint8_t out_page;
static void put(uint8_t v)
{
    if (out_at == SP_PTR(WIN3)) {
        out_at = SP_PTR(WIN3 + 0x2000);
        ZXN_WRITE_MMU3(--out_page);
    }
    *--out_at = v;
}

/* The block has the memory below 0x10000, from the end to the start. The bytes
 * low, high, value, 37, ED, CB are a run, and all others are as they are. */
static void unpack(void)
{
    uint16_t first = block16(0x60EF), a = block16(0x60F7), n;
    uint8_t v;

    out_page = PAGE_ORIG + 4;
    ZXN_WRITE_MMU3(out_page);
    out_at = SP_PTR(WIN3 + 0x2000);
    while (a > first) {
        v = block8(--a);
        if (v == 0xCB && block8(a - 1) == 0xED && block8(a - 2) == 0x37) {
            v = block8(a - 3);
            a -= 5;
            for (n = block16(a); n; --n)
                put(v);
        } else
            put(v);
    }
}

static uint8_t own_read(void)
{
    uint8_t n;

    if (sp_nex_data_seek(0UL - DATA_SIZE))
        return 1;
    for (n = 0; n != DATA_PAGES; ++n) {
        ZXN_WRITE_MMU3(PAGE_DATA + n);
        if (sp_nex_data_read(SP_PTR(WIN3), 0x2000) != 0x2000)
            return 1;
    }
    return 0;
}

/* A mask of n cells of 64 pixels, and the original's cells from `from`: 1 bit for a
 * pixel. Both are inside one page. */
static void cells_make(uint8_t *mask, uint16_t from, uint8_t n)
{
    uint8_t row, bit, v;

    do
        for (row = 8; row; --row) {
            v = orig8(from++);
            for (bit = 8; bit; --bit, ++mask, v <<= 1)
                if (v & 0x80)
                    *mask = ~*mask;
        }
    while (--n);
}

/* The same for the figures, with 4 bits for a pixel. */
static void figures_make(uint8_t *mask, uint16_t from)
{
    uint8_t n = 0, row, k, v;

    do
        for (row = 8; row; --row) {
            v = orig8(from++);
            for (k = 4; k; --k, ++mask, v <<= 2) {
                if (v & 0x80)
                    *mask ^= 0xF0;
                if (v & 0x40)
                    *mask ^= 0x0F;
            }
        }
    while (++n);
}

void *view_load(void)
{
    uint8_t old2 = ZXN_READ_MMU2(), old3 = ZXN_READ_MMU3(), bad;

    bad = own_read() || (uint8_t)(uint16_t)sp_far8_ptr(orig_read, &tape_block, SPO_PAGE_DISK);
    if (!bad) {
        /* the characters 32 to 127, while the ROM is still in its place */
        ZXN_WRITE_MMU3(PAGE_DATA);
        memcpy(SP_PTR(WIN3 + P_FONT), SP_PTR(ROM_LETTERS), 96 * 8);
        block_page = 0;
        unpack();
        ZXN_WRITE_MMU2(PAGE_TITLES);
        cells_make(SP_PTR(WIN2), 0xE000, 18 * 3);
        cells_make(SP_PTR(WIN2 + 18 * 3 * 64), 0x9200, 8 * 3);
        ZXN_WRITE_MMU2(PAGE_CELLS);
        cells_make(SP_PTR(WIN2), 0x9800, 128);
        ZXN_WRITE_MMU2(PAGE_CELLS + 1);
        cells_make(SP_PTR(WIN2), 0x9C00, 128);
        ZXN_WRITE_MMU2(PAGE_FIGURES);
        figures_make(SP_PTR(WIN2), 0xA000);
        ZXN_WRITE_MMU2(PAGE_FIGURES + 1);
        figures_make(SP_PTR(WIN2), 0xA800);
    }
    ZXN_WRITE_MMU2(old2);
    ZXN_WRITE_MMU3(old3);
    return (void *)(uint16_t)bad;
}
