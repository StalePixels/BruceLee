"""Shows rooms with the painted cells and the backdrops, as the program draws them.

usage: mock.py [ROOM ...]    build/art/roomNN.png, and all of them on one sheet
"""
import os
import sys

from PIL import Image

from common import CLEAR, MEM, PALETTE, ROOT, SKY, at, rgb, word
from cells import all_cells, SKIES

OUT = os.path.join(ROOT, 'build', 'art')


def cells_of(n):
    a = word(0x6400 + 2 * n)
    s, out = a + 64, []
    while MEM[s]:
        c = MEM[s] & 127
        if MEM[s] < 128:
            out += [MEM[s + 1]] * c
            s += 2
        else:
            out += MEM[s + 1:s + 1 + c]
            s += 1 + c
    p = word(a + 6)
    while MEM[p] != 255:
        if MEM[p] & 128:
            p += 1
        out[(MEM[p + 1] - 2) * 32 + MEM[p]] = MEM[p + 2]
        p += 3
    return out


def room(n, tiles, backdrop):
    """The indexes of a room: 256 x 176. `backdrop` is rows of indexes."""
    out = [row[:] for row in backdrop]
    for i, c in enumerate(cells_of(n)):
        for y in range(8):
            for x in range(8):
                v = tiles[c][y][x]
                if v == SKY:
                    v = SKY + (i // 32 * 8 + y) // 4 if i // 32 < 6 else at('dim', 1)
                if v != CLEAR:
                    out[i // 32 * 8 + y][i % 32 * 8 + x] = v
    return out


def picture(rows, palette):
    im = Image.new('RGB', (len(rows[0]), len(rows)))
    im.putdata([rgb(palette[v]) for row in rows for v in row])
    return im


if __name__ == '__main__':
    from backdrops import backdrop
    os.makedirs(OUT, exist_ok=True)
    tiles = all_cells()
    which = [int(a) for a in sys.argv[1:]] or list(range(20))
    big = Image.new('RGB', (2 * 516, (len(which) + 1) // 2 * 356))
    for k, n in enumerate(which):
        rows, colours = backdrop(n)
        im = picture(room(n, tiles, rows), PALETTE[:128] + colours + PALETTE[192:])
        im.save(os.path.join(OUT, 'room%02d.png' % n))
        big.paste(im.resize((512, 352), 0), (k % 2 * 516, k // 2 * 356))
    big.save(os.path.join(OUT, 'rooms.png'))
